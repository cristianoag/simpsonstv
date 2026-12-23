#include "avi.h"

#include <string.h>

namespace tv {
namespace {
constexpr uint32_t id4(char a, char b, char c, char d) {
  return static_cast<uint32_t>(a) | static_cast<uint32_t>(b) << 8 | static_cast<uint32_t>(c) << 16 |
         static_cast<uint32_t>(d) << 24;
}
uint16_t le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t le32(const uint8_t* p) {
  return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24;
}
bool isMjpeg(uint32_t codec) {
  codec |= 0x20202020;  // lower case
  return codec == id4('m', 'j', 'p', 'g') || codec == id4('j', 'p', 'e', 'g');
}
}  // namespace

void Avi::skipTo(uint32_t position) {
  if (position != position_) {
    position_ = position;
    seekNeeded_ = true;
  }
}

bool Avi::fetch(void* data, size_t size) {
  if (seekNeeded_) {
    if (!reader_->seek(position_)) return false;
    seekNeeded_ = false;
  }
  const size_t got = reader_->read(data, size);
  position_ += static_cast<uint32_t>(got);
  return got == size;
}

bool Avi::header(uint32_t& id, uint32_t& size) {
  uint8_t raw[8];
  if (!fetch(raw, sizeof(raw))) return false;
  id = le32(raw);
  size = le32(raw + 4);
  return true;
}

const char* Avi::open(Reader& reader, AviInfo& info) {
  reader_ = &reader;
  info = AviInfo();
  position_ = next_ = left_ = 0;
  video_ = audio_ = -1;
  seekNeeded_ = true;

  uint32_t id, size;
  uint8_t data[56];
  if (!header(id, size) || !fetch(data, 4) || id != id4('R', 'I', 'F', 'F') ||
      le32(data) != id4('A', 'V', 'I', ' '))
    return "Not an AVI file";

  int stream = -1;
  uint32_t streamType = 0, usPerFrame = 0;
  // A damaged header must not loop forever.
  for (int guard = 0; guard < 200; ++guard) {
    if (!header(id, size)) break;
    const uint32_t end = position_ + size + (size & 1);
    if (id == id4('L', 'I', 'S', 'T')) {
      if (!fetch(data, 4)) break;
      const uint32_t type = le32(data);
      if (type == id4('h', 'd', 'r', 'l') || type == id4('s', 't', 'r', 'l')) continue;
      if (type == id4('m', 'o', 'v', 'i')) {
        if (video_ < 0 || !info.width || !info.height) return "No video stream";
        if (!info.mjpeg) return "Video is not MJPEG (convert it first)";
        if (!info.rate || !info.scale) {
          if (!usPerFrame) return "Unknown frame rate";
          info.rate = 1000000;
          info.scale = usPerFrame;
        }
        next_ = position_;
        return nullptr;
      }
    } else if (id == id4('a', 'v', 'i', 'h') && size >= 40) {
      if (!fetch(data, 40)) break;
      usPerFrame = le32(data);
      info.frames = le32(data + 16);
    } else if (id == id4('s', 't', 'r', 'h') && size >= 36) {
      if (!fetch(data, 36)) break;
      ++stream;
      streamType = le32(data);
      if (streamType == id4('v', 'i', 'd', 's') && video_ < 0) {
        video_ = stream;
        info.mjpeg = isMjpeg(le32(data + 4));
        info.scale = le32(data + 20);
        info.rate = le32(data + 24);
        if (le32(data + 32)) info.frames = le32(data + 32);
      }
    } else if (id == id4('s', 't', 'r', 'f')) {
      if (streamType == id4('v', 'i', 'd', 's') && stream == video_ && size >= 20) {
        if (!fetch(data, 20)) break;
        info.width = le32(data + 4);
        const int32_t height = static_cast<int32_t>(le32(data + 8));
        info.height = static_cast<uint32_t>(height < 0 ? -height : height);
        info.mjpeg = info.mjpeg || isMjpeg(le32(data + 16));
      } else if (streamType == id4('a', 'u', 'd', 's') && audio_ < 0 && size >= 16) {
        if (!fetch(data, 16)) break;
        audio_ = stream;
        info.audioFormat = le16(data);
        info.channels = le16(data + 2);
        info.sampleRate = le32(data + 4);
        info.bits = le16(data + 14);
      }
    }
    skipTo(end);
  }
  return "Damaged AVI header";
}

Chunk Avi::next(uint32_t& size) {
  left_ = size = 0;
  if (!reader_) return Chunk::End;
  for (;;) {
    skipTo(next_);
    uint32_t id, length;
    if (!header(id, length)) return Chunk::End;
    // LIST and the extra RIFF blocks of large files are containers: step inside.
    if (id == id4('L', 'I', 'S', 'T') || id == id4('R', 'I', 'F', 'F')) {
      uint8_t type[4];
      if (!fetch(type, 4)) return Chunk::End;
      const uint32_t name = le32(type);
      if (name == id4('m', 'o', 'v', 'i') || name == id4('r', 'e', 'c', ' ') ||
          name == id4('A', 'V', 'I', 'X'))
        next_ = position_;
      else
        next_ = position_ - 4 + length + (length & 1);
      continue;
    }
    const uint32_t following = position_ + length + (length & 1);
    if (following < position_) return Chunk::End;  // size overflows the file
    next_ = following;

    const char tens = static_cast<char>(id & 255), ones = static_cast<char>((id >> 8) & 255);
    if (tens < '0' || tens > '9' || ones < '0' || ones > '9') continue;
    const int stream = (tens - '0') * 10 + (ones - '0');
    const uint32_t kind = id >> 16;
    Chunk chunk;
    if (stream == video_ && (kind == (id4('d', 'c', 0, 0)) || kind == id4('d', 'b', 0, 0)))
      chunk = Chunk::Video;
    else if (stream == audio_ && kind == id4('w', 'b', 0, 0))
      chunk = Chunk::Audio;
    else
      continue;
    left_ = size = length;
    return chunk;
  }
}

size_t Avi::read(void* data, size_t size) {
  if (size > left_) size = left_;
  if (!size) return 0;
  const uint32_t before = position_;
  if (!fetch(data, size)) left_ = static_cast<uint32_t>(size);  // short read: end of file
  const size_t got = position_ - before;
  left_ -= static_cast<uint32_t>(got);
  return got;
}

}  // namespace tv
