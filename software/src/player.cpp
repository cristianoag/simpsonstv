#include "player.h"

#include <Arduino.h>
#include <JPEGDEC.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <fcntl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/stream_buffer.h>
#include <freertos/task.h>
#include <unistd.h>

#include <atomic>

#include "avi.h"
#include "board.h"

namespace {
using tv::Chunk;

constexpr unsigned FrameCount = 6;
constexpr size_t FrameCapacity = 128 * 1024;
constexpr size_t AudioCapacity = 48 * 1024;
constexpr unsigned DmaFrames = 4 * 256;  // matches the I2S buffers

struct Frame {
  uint8_t index;
  uint32_t size;
  uint32_t number;
};

struct FileReader : tv::Reader {
  int file = -1;
  size_t read(void* data, size_t size) override {
    const ssize_t got = ::read(file, data, size);
    return got > 0 ? static_cast<size_t>(got) : 0;
  }
  bool seek(uint32_t position) override {
    return lseek(file, position, SEEK_SET) == static_cast<off_t>(position);
  }
};

uint8_t* frames[FrameCount];
QueueHandle_t freeFrames, readyFrames;
StreamBufferHandle_t audioStream;
SemaphoreHandle_t startSignal;

FileReader file;
tv::Avi avi;
tv::AviInfo info;
JPEGDEC jpeg;

std::atomic<bool> stopping{false}, demuxBusy{false}, demuxDone{false};
std::atomic<bool> audioRun{false}, audioParked{true}, paused{false};
std::atomic<uint32_t> samples{0}, session{0};
std::atomic<int> gain{64};

bool playing = false, audioOn = false;
int64_t position = 0, wallStart = 0, audioMoved = 0;
uint32_t seenSamples = 0, lastFrame = 0;
int held = -1;
uint32_t heldSize = 0;
tv::PlayerStats stats;

void demuxTask(void*) {
  static uint8_t scratch[2048];
  for (;;) {
    xSemaphoreTake(startSignal, portMAX_DELAY);
    uint32_t number = 0, size = 0;
    while (!stopping) {
      const Chunk type = avi.next(size);
      if (type == Chunk::End) break;
      if (type == Chunk::Video) {
        Frame frame = {0, 0, number++};
        bool free = false;
        while (!free && !stopping)
          free = xQueueReceive(freeFrames, &frame.index, pdMS_TO_TICKS(20)) == pdTRUE;
        if (!free) break;
        // Empty chunks repeat the previous picture but still take a frame time.
        if (size && size <= FrameCapacity && avi.read(frames[frame.index], size) == size)
          frame.size = size;
        xQueueSend(readyFrames, &frame, portMAX_DELAY);
        vTaskDelay(1);  // lets the idle task run (watchdog) even with a slow card
      } else if (audioOn) {
        size_t got;
        while (!stopping && (got = avi.read(scratch, sizeof(scratch))) > 0) {
          size_t sent = 0;
          while (!stopping && sent < got)
            sent += xStreamBufferSend(audioStream, scratch + sent, got - sent, pdMS_TO_TICKS(20));
        }
      }
    }
    demuxDone = true;
    demuxBusy = false;
  }
}

void audioTask(void*) {
  static uint8_t raw[1024];
  static int16_t out[2 * sizeof(raw)];
  size_t pending = 0;  // bytes of an incomplete sample
  uint32_t current = 0;
  for (;;) {
    audioParked = false;
    if (!audioRun || paused) {
      audioParked = true;
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    if (current != session) {
      current = session;
      pending = 0;
    }
    pending += xStreamBufferReceive(audioStream, raw + pending, sizeof(raw) - pending, pdMS_TO_TICKS(10));
    const unsigned width = info.bits / 8, align = info.channels * width;
    const size_t count = pending / align;
    if (!count) continue;
    const int level = gain;
    for (size_t i = 0; i < count; ++i) {
      int value = 0;
      for (unsigned c = 0; c < info.channels; ++c) {
        const uint8_t* p = raw + i * align + c * width;
        value += width == 1 ? (p[0] - 128) << 8 : static_cast<int16_t>(p[0] | p[1] << 8);
      }
      // One speaker: mix to mono and send it to both slots.
      value = value / info.channels * level / 256;
      out[2 * i] = out[2 * i + 1] = static_cast<int16_t>(value);
    }
    tv::audioWrite(out, count);
    samples += count;
    pending -= count * align;
    memmove(raw, raw + count * align, pending);
  }
}

bool audioDrained() { return !audioOn || xStreamBufferIsEmpty(audioStream); }

// Time into the video. Audio is the master clock while it keeps advancing;
// otherwise (no audio, or a track shorter than the video) the timer takes over.
int64_t clockUs() {
  if (paused) return position;
  const int64_t now = esp_timer_get_time();
  const uint32_t played = samples;
  if (played != seenSamples) {
    seenSamples = played;
    audioMoved = now;
  }
  if (audioOn && now - audioMoved < 300000) {
    const int64_t time =
        (static_cast<int64_t>(played) - DmaFrames) * 1000000 / static_cast<int64_t>(info.sampleRate);
    if (time > position) position = time;
  } else {
    position = now - wallStart;
  }
  wallStart = now - position;
  return position;
}

int originX, originY, scale, clipBottom;

int drawBlock(JPEGDRAW* block) {
  static uint16_t pixels[MAX_BUFFERED_PIXELS * 4];
  const int width = block->iWidthUsed, y = originY + block->y * scale;
  int height = block->iHeight;
  if (y + height * scale > clipBottom) height = (clipBottom - y) / scale;
  if (width <= 0 || height <= 0) return 1;
  const int x = originX + block->x * scale;
  if (scale == 1 && width == block->iWidth) {
    tv::gfx().draw16bitRGBBitmap(x, y, block->pPixels, width, height);
    return 1;
  }
  uint16_t* out = pixels;
  for (int row = 0; row < height; ++row) {
    const uint16_t* in = block->pPixels + row * block->iWidth;
    uint16_t* line = out;
    for (int i = 0; i < width; ++i)
      for (int s = 0; s < scale; ++s) *out++ = in[i];
    for (int s = 1; s < scale; ++s, out += width * scale)
      memcpy(out, line, width * scale * sizeof(uint16_t));
  }
  tv::gfx().draw16bitRGBBitmap(x, y, pixels, width * scale, height * scale);
  return 1;
}

void drawFrame(int bottom) {
  if (held < 0 || !heldSize) return;
  if (!jpeg.openRAM(frames[held], heldSize, drawBlock)) {
    ++stats.errors;
    return;
  }
  jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  int width = jpeg.getWidth(), height = jpeg.getHeight(), options = 0;
  if (width > 960 || height > 960) options = JPEG_SCALE_QUARTER;
  else if (width > tv::ScreenSize || height > tv::ScreenSize) options = JPEG_SCALE_HALF;
  if (options) {
    width /= options;
    height /= options;
  }
  // Half size videos are doubled to fill the window.
  scale = width * 2 <= tv::ScreenSize && height * 2 <= tv::ViewHeight ? 2 : 1;
  originX = (tv::ScreenSize - width * scale) / 2;
  originY = tv::ViewY + (tv::ViewHeight - height * scale) / 2;
  clipBottom = bottom;
  if (jpeg.decode(0, 0, options)) ++stats.shown;
  else ++stats.errors;
  jpeg.close();
  tv::displayFlush();
}

void release() {
  if (held < 0) return;
  const uint8_t index = held;
  xQueueSend(freeFrames, &index, 0);
  held = -1;
  heldSize = 0;
}
}  // namespace

namespace tv {

bool playerBegin() {
  for (uint8_t*& frame : frames) {
    frame = static_cast<uint8_t*>(heap_caps_malloc(FrameCapacity, MALLOC_CAP_SPIRAM));
    if (!frame) return false;
  }
  static StaticStreamBuffer_t control;
  uint8_t* storage = static_cast<uint8_t*>(heap_caps_malloc(AudioCapacity + 1, MALLOC_CAP_SPIRAM));
  if (!storage) return false;
  audioStream = xStreamBufferCreateStatic(AudioCapacity, 1, storage, &control);
  freeFrames = xQueueCreate(FrameCount, sizeof(uint8_t));
  readyFrames = xQueueCreate(FrameCount, sizeof(Frame));
  startSignal = xSemaphoreCreateBinary();
  return audioStream && freeFrames && readyFrames && startSignal &&
         xTaskCreatePinnedToCore(demuxTask, "demux", 6144, nullptr, 3, nullptr, 0) == pdPASS &&
         xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 5, nullptr, 0) == pdPASS;
}

void playerStop() {
  if (!playing) return;
  stopping = true;
  audioRun = false;
  while (demuxBusy || !audioParked) delay(1);
  audioSilence();
  ::close(file.file);
  file.file = -1;
  playing = false;
}

const char* playerOpen(const std::string& path) {
  playerStop();
  file.file = ::open(path.c_str(), O_RDONLY);
  if (file.file < 0) return "Cannot open the file";
  const char* error = avi.open(file, info);
  if (error) {
    ::close(file.file);
    file.file = -1;
    return error;
  }

  xQueueReset(freeFrames);
  xQueueReset(readyFrames);
  xStreamBufferReset(audioStream);
  for (uint8_t i = 0; i < FrameCount; ++i) xQueueSend(freeFrames, &i, 0);
  held = -1;
  heldSize = 0;
  lastFrame = 0;
  stats = PlayerStats();
  samples = 0;
  ++session;
  stopping = false;
  demuxDone = false;
  paused = false;
  position = 0;
  wallStart = audioMoved = esp_timer_get_time();
  seenSamples = 0;
  audioOn = info.hasPcm() && audioOpen(info.sampleRate);
  if (info.audioFormat && !audioOn) Serial.println("Player: audio format not played");
  Serial.printf("Player: %s %ux%u %.2f fps, audio %u Hz\n", path.c_str(),
                static_cast<unsigned>(info.width), static_cast<unsigned>(info.height),
                static_cast<double>(info.rate) / info.scale,
                audioOn ? static_cast<unsigned>(info.sampleRate) : 0u);
  playing = true;
  audioRun = audioOn;
  demuxBusy = true;
  xSemaphoreGive(startSignal);
  return nullptr;
}

void playerPause(bool pause) {
  if (!playing || pause == paused) return;
  if (pause) {
    clockUs();
    paused = true;
    while (!audioParked && audioOn) delay(1);
    audioSilence();
  } else {
    audioMoved = esp_timer_get_time();
    wallStart = audioMoved - position;
    paused = false;
  }
}

bool playerPaused() { return paused; }

void playerVolume(unsigned level) {
  if (level > 10) level = 10;
  gain = static_cast<int>(level * level * 256 / 100);
}

bool playerTick(int bottom) {
  if (!playing) return false;
  if (paused) return true;
  const bool fileDone = demuxDone;  // read before the queue to avoid a race
  Frame frame;
  if (xQueuePeek(readyFrames, &frame, 0) != pdTRUE) {
    if (!fileDone || !audioDrained()) {
      clockUs();
      return true;
    }
    if (clockUs() < static_cast<int64_t>(info.frameTimeUs(lastFrame + 1))) return true;
    playerStop();
    return false;
  }
  const int64_t now = clockUs(), due = info.frameTimeUs(frame.number);
  if (now < due) return true;
  xQueueReceive(readyFrames, &frame, 0);
  lastFrame = frame.number;
  if (!frame.size) {
    xQueueSend(freeFrames, &frame.index, 0);
    return true;
  }
  release();
  held = frame.index;
  heldSize = frame.size;
  // Skip pictures to catch up with the sound.
  if (now > due + 2 * static_cast<int64_t>(info.frameTimeUs(1)) && uxQueueMessagesWaiting(readyFrames))
    ++stats.dropped;
  else
    drawFrame(bottom);
  return true;
}

void playerRedraw(int bottom) {
  if (playing) drawFrame(bottom);
}

PlayerStats playerStats() { return stats; }

}  // namespace tv
