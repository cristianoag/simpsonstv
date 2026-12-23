#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <dirent.h>
#include <esp_heap_caps.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <algorithm>

#include "board.h"

namespace {
SPIClass card(HSPI);
bool ready = false;
uint32_t speedKHz = 0;

// Signal problems show up as read errors at high clocks, so compare two reads.
bool readsReliably() {
  constexpr unsigned sectors = 32;
  uint8_t* data = static_cast<uint8_t*>(heap_caps_malloc(1024, MALLOC_CAP_INTERNAL));
  if (!data) return false;
  bool good = true;
  for (unsigned i = 0; i < sectors && good; ++i)
    good = SD.readRAW(data, i) && SD.readRAW(data + 512, i) && !memcmp(data, data + 512, 512) &&
           (i != 0 || (data[510] == 0x55 && data[511] == 0xAA));
  free(data);
  return good;
}
}  // namespace

namespace tv {

void storagePrepare() {
  // SCK and MOSI also drive the LCD setup; keep the card deselected during it.
  pinMode(42, OUTPUT);
  digitalWrite(42, HIGH);
}

bool storageBegin() {
  SD.end();
  storagePrepare();
  card.begin(48, 41, 47, 42);
  ready = false;
  for (uint32_t speed : {20000000u, 10000000u, 4000000u, 1000000u, 400000u}) {
    if (SD.begin(42, card, speed, CardRoot, 8) && readsReliably()) {
      ready = true;
      speedKHz = speed / 1000;
      Serial.printf("SD: %llu MiB at %lu kHz\n", SD.cardSize() / (1024 * 1024),
                    static_cast<unsigned long>(speedKHz));
      return true;
    }
    SD.end();
    delay(100);
  }
  Serial.println("SD: mount failed (FAT32 card inserted?)");
  return false;
}

bool storageReady() { return ready; }
uint32_t storageKHz() { return speedKHz; }

bool storageList(const std::string& folder, std::vector<Entry>& entries) {
  entries.clear();
  if (!ready) return false;
  DIR* dir = opendir(folder.c_str());
  if (!dir) return false;
  while (dirent* item = readdir(dir)) {
    if (entries.size() >= 1000) break;
    if (item->d_name[0] == '.' || !strcmp(item->d_name, "System Volume Information")) continue;
    const Kind kind = item->d_type == DT_DIR ? Kind::Folder : fileKind(item->d_name);
    if (kind != Kind::Other) entries.push_back({item->d_name, kind});
  }
  closedir(dir);
  std::sort(entries.begin(), entries.end(), entryLess);
  return true;
}

bool storageRead(const std::string& path, std::string& text, size_t limit) {
  text.clear();
  FILE* file = fopen(path.c_str(), "rb");
  if (!file) return false;
  char block[512];
  size_t got;
  while (text.size() < limit && (got = fread(block, 1, sizeof(block), file)) > 0)
    text.append(block, got);
  fclose(file);
  return true;
}

bool storageExists(const std::string& path) {
  struct stat info;
  return ready && stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

}  // namespace tv
