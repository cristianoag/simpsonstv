// Streaming reader for AVI files with MJPEG video and PCM audio.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace tv {

struct Reader {
  virtual ~Reader() = default;
  virtual size_t read(void* data, size_t size) = 0;
  virtual bool seek(uint32_t position) = 0;
};

struct AviInfo {
  uint32_t width = 0, height = 0;
  uint32_t rate = 0, scale = 0;  // frames per second = rate / scale
  uint32_t frames = 0;
  uint16_t audioFormat = 0, channels = 0, bits = 0;
  uint32_t sampleRate = 0;
  bool mjpeg = false;

  uint64_t frameTimeUs(uint32_t frame) const {
    return static_cast<uint64_t>(frame) * scale * 1000000ULL / rate;
  }
  bool hasPcm() const {
    return (audioFormat == 1 || audioFormat == 0xFFFE) && (bits == 8 || bits == 16) &&
           (channels == 1 || channels == 2) && sampleRate >= 8000 && sampleRate <= 48000;
  }
};

enum class Chunk { Video, Audio, End };

class Avi {
 public:
  // Returns nullptr on success, otherwise a message for the user.
  const char* open(Reader& reader, AviInfo& info);
  // Moves to the next video or audio chunk and reports its payload size.
  Chunk next(uint32_t& size);
  // Reads up to `size` bytes of the current chunk; returns the bytes read.
  size_t read(void* data, size_t size);

 private:
  bool header(uint32_t& id, uint32_t& size);
  bool fetch(void* data, size_t size);
  void skipTo(uint32_t position);

  Reader* reader_ = nullptr;
  uint32_t position_ = 0;  // where the next byte will be read from
  uint32_t next_ = 0;      // start of the following chunk
  uint32_t left_ = 0;      // unread payload of the current chunk
  int video_ = -1, audio_ = -1;
  bool seekNeeded_ = false;
};

}  // namespace tv
