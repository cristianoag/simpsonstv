// Host tests for the portable player code. Run with tools/test.py.
// With an AVI path as argument, also checks that file.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "../lib/player/avi.h"
#include "../lib/player/playlist.h"

using namespace tv;

namespace {
struct MemoryReader : Reader {
  std::vector<uint8_t> data;
  size_t position = 0;
  size_t read(void* out, size_t size) override {
    const size_t left = position < data.size() ? data.size() - position : 0;
    if (size > left) size = left;
    memcpy(out, data.data() + position, size);
    position += size;
    return size;
  }
  bool seek(uint32_t to) override {
    position = to;
    return true;
  }
};

std::string le(uint32_t value, int bytes) {
  std::string out;
  for (int i = 0; i < bytes; ++i) out += static_cast<char>(value >> (8 * i));
  return out;
}
std::string chunk(const char* id, const std::string& body) {
  return std::string(id, 4) + le(body.size(), 4) + body + (body.size() & 1 ? std::string(1, '\0') : "");
}
std::string list(const char* type, const std::string& body) {
  return chunk("LIST", std::string(type, 4) + body);
}

std::string sampleAvi(const char* codec) {
  std::string avih = le(66666, 4) + std::string(52, '\0');
  std::string vids = std::string("vids") + codec + std::string(12, '\0') + le(1, 4) + le(15, 4) +
                     std::string(20, '\0');
  std::string bitmap = le(40, 4) + le(240, 4) + le(180, 4) + le(1, 2) + le(24, 2) + codec +
                       std::string(20, '\0');
  std::string auds = std::string("auds") + std::string(44, '\0');
  std::string wave = le(1, 2) + le(1, 2) + le(22050, 4) + le(22050, 4) + le(1, 2) + le(8, 2);
  std::string hdrl = chunk("avih", avih) + list("strl", chunk("strh", vids) + chunk("strf", bitmap)) +
                     list("strl", chunk("strh", auds) + chunk("strf", wave));
  std::string movi = chunk("00dc", "abc") + chunk("JUNK", "zz") +
                     list("rec ", chunk("01wb", "12345") + chunk("00dc", "")) + chunk("00dc", "defg");
  std::string riff = std::string("AVI ") + list("hdrl", hdrl) + chunk("JUNK", "x") + list("movi", movi) +
                     chunk("idx1", std::string(16, 'i'));
  // A second RIFF block, as written for files above 1 GB.
  return chunk("RIFF", riff) + chunk("RIFF", std::string("AVIX") + list("movi", chunk("01wb", "67")));
}

std::string payload(Avi& avi, uint32_t size) {
  std::string out(size, '\0');
  if (size) out.resize(avi.read(&out[0], size));
  return out;
}

void testAvi() {
  MemoryReader reader;
  const std::string file = sampleAvi("MJPG");
  reader.data.assign(file.begin(), file.end());
  Avi avi;
  AviInfo info;
  assert(avi.open(reader, info) == nullptr);
  assert(info.width == 240 && info.height == 180 && info.rate == 15 && info.scale == 1);
  assert(info.hasPcm() && info.sampleRate == 22050 && info.bits == 8 && info.channels == 1);
  assert(info.frameTimeUs(15) == 1000000);

  uint32_t size = 0;
  assert(avi.next(size) == Chunk::Video && payload(avi, size) == "abc");
  assert(avi.next(size) == Chunk::Audio);
  char part[2];
  assert(avi.read(part, 2) == 2);  // the rest of a partly read chunk is skipped
  assert(avi.next(size) == Chunk::Video && size == 0);
  assert(avi.next(size) == Chunk::Video && payload(avi, size) == "defg");
  assert(avi.next(size) == Chunk::Audio && payload(avi, size) == "67");
  assert(avi.next(size) == Chunk::End);

  // Truncated in the middle of the last chunk.
  reader.data.resize(file.size() - 1);
  assert(avi.open(reader, info) == nullptr);
  Chunk type;
  std::string last;
  while ((type = avi.next(size)) != Chunk::End) last = payload(avi, size);
  assert(last == "6");

  const std::string h264 = sampleAvi("H264");
  reader.data.assign(h264.begin(), h264.end());
  assert(avi.open(reader, info) != nullptr);
  reader.data.assign(64, 'x');
  assert(avi.open(reader, info) != nullptr);
  reader.data.assign(file.begin(), file.begin() + 80);
  assert(avi.open(reader, info) != nullptr);
}

void testPlaylist() {
  const std::string text =
      "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:1,x\r\nintro.avi\r\n\r\n  s1\\e01.AVI  \n/shows/e02.avi\n"
      "../top.avi\nC:\\Videos\\pc.avi\n\"quoted name.avi\"\nnotes.doc\n../../../up.avi";
  const std::vector<std::string> got = parsePlaylist(text, "/sdcard/lists", "/sdcard");
  const std::vector<std::string> want = {
      "/sdcard/lists/intro.avi", "/sdcard/lists/s1/e01.AVI",  "/sdcard/shows/e02.avi",
      "/sdcard/top.avi",         "/sdcard/lists/pc.avi",      "/sdcard/lists/quoted name.avi",
      "/sdcard/up.avi"};
  assert(got == want);
}

void testQueue() {
  Queue queue;
  assert(!queue.advance(Repeat::All));
  queue.items = {"a", "b"};
  assert(queue.advance(Repeat::Off) && queue.current() == "b");
  assert(!queue.advance(Repeat::Off) && queue.current() == "b");
  assert(queue.advance(Repeat::One) && queue.current() == "b");
  assert(queue.advance(Repeat::All) && queue.current() == "a");
  queue.step(-1);
  assert(queue.current() == "b");
  queue.step(1);
  assert(queue.current() == "a");
}

void testNames() {
  assert(fileKind("A.AVI") == Kind::Video && fileKind("l.m3u") == Kind::List);
  assert(fileKind("x.mp4") == Kind::Other && fileKind(".avi") == Kind::Other);
  assert(entryLess({"e2.avi", Kind::Video}, {"E10.avi", Kind::Video}));
  assert(!entryLess({"E10.avi", Kind::Video}, {"e2.avi", Kind::Video}));
  assert(entryLess({"z", Kind::Folder}, {"a.m3u", Kind::List}));
  assert(entryLess({"z.m3u", Kind::List}, {"a.avi", Kind::Video}));
  assert(displayName("Epis\xC3\xB3""dio \xC3\x87 \xE2\x80\x93.avi") == "Episodio C ?.avi");
  assert(parentFolder("/sdcard/a/b") == "/sdcard/a" && baseName("/sdcard/a/b") == "b");
}

struct FileReader : Reader {
  FILE* file = nullptr;
  size_t read(void* data, size_t size) override { return fread(data, 1, size, file); }
  bool seek(uint32_t position) override { return fseek(file, position, SEEK_SET) == 0; }
};

int checkFile(const char* path) {
  FileReader reader;
  reader.file = fopen(path, "rb");
  if (!reader.file) {
    printf("cannot open %s\n", path);
    return 1;
  }
  Avi avi;
  AviInfo info;
  const char* error = avi.open(reader, info);
  if (error) {
    printf("%s: %s\n", path, error);
    return 1;
  }
  std::vector<uint8_t> buffer;
  unsigned frames = 0, largest = 0, bad = 0;
  unsigned long long audio = 0;
  uint32_t size = 0;
  Chunk type;
  while ((type = avi.next(size)) != Chunk::End) {
    buffer.resize(size);
    if (size && avi.read(buffer.data(), size) != size) ++bad;
    if (type == Chunk::Audio) audio += size;
    if (type != Chunk::Video) continue;
    ++frames;
    if (size > largest) largest = size;
    if (size && (size < 2 || buffer[0] != 0xFF || buffer[1] != 0xD8)) ++bad;
  }
  fclose(reader.file);
  printf("%ux%u %.2f fps, %u frames, largest %u bytes, audio %u Hz %u ch %u bit, %llu bytes, %u bad\n",
         info.width, info.height, static_cast<double>(info.rate) / info.scale, frames, largest,
         info.sampleRate, info.channels, info.bits, audio, bad);
  return bad || !frames ? 1 : 0;
}
}  // namespace

int main(int argc, char** argv) {
  testAvi();
  testPlaylist();
  testQueue();
  testNames();
  puts("All tests passed");
  return argc > 1 ? checkFile(argv[1]) : 0;
}
