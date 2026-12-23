// Simpsons TV: file browser, playback controls and settings.
#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>

#include "board.h"
#include "player.h"

namespace {
using tv::Entry;
using tv::Kind;
using tv::Repeat;

constexpr unsigned RowsPerPage = 5;
constexpr int OverlayTop = 310;
constexpr int ViewBottom = tv::ViewY + tv::ViewHeight;
constexpr uint32_t OverlayMs = 5000;

constexpr uint16_t Sky = RGB565(20, 70, 140), Panel = RGB565(108, 84, 160), Accent = RGB565(255, 214, 40),
                   Ink = RGB565(245, 245, 250), Dim = RGB565(170, 195, 225), Black = 0;

enum class Page { Browser, Settings, Playing, Message };

Preferences prefs;
Page page = Page::Browser;
Repeat repeat = Repeat::Off;
unsigned volume = 6;
unsigned rotation = 2;  // the case puts the board's ports on the left
std::string folder = tv::CardRoot;
std::vector<Entry> entries;
unsigned listPage = 0;
tv::Queue queue;
unsigned failures = 0;
bool overlay = false;
uint32_t overlayShown = 0;

const char* repeatName() {
  return repeat == Repeat::Off ? "off" : repeat == Repeat::One ? "one" : "all";
}

void text(int x, int y, const std::string& value, uint16_t color, int scale = 2) {
  tv::gfx().setTextSize(scale);
  tv::gfx().setTextColor(color);
  tv::gfx().setCursor(x, y);
  tv::gfx().print(value.c_str());
}

std::string fit(const std::string& value, unsigned width) {
  const std::string plain = tv::displayName(value);
  return plain.size() <= width ? plain : plain.substr(0, width - 2) + "..";
}

void button(int x, int y, int w, int h, const std::string& label, uint16_t fill = Panel,
            uint16_t color = Ink) {
  tv::gfx().fillRoundRect(x, y, w, h, 8, fill);
  text(x + (w - static_cast<int>(label.size()) * 12) / 2, y + (h - 16) / 2, label, color);
}

bool inside(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

void clearScreen(uint16_t color) {
  tv::gfx().fillScreen(Black);
  tv::gfx().fillRect(0, tv::ViewY, tv::ScreenSize, tv::ViewHeight, color);
}

void message(const std::string& title, const std::string& detail) {
  page = Page::Message;
  clearScreen(Sky);
  text(24, 100, fit(title, 24), Accent, 3);
  for (unsigned line = 0; line < 4 && line * 36 < detail.size(); ++line)
    text(24, 160 + 28 * line, fit(detail.substr(line * 36, 36), 36), Ink);
  text(24, 350, "Tap to continue", Dim);
  tv::displayFlush();
}

// ------------------------------------------------------------------ browser

bool atRoot() { return folder == tv::CardRoot; }
unsigned itemCount() { return entries.size() + (atRoot() ? 0 : 1); }
unsigned pageCount() { return std::max(1u, (itemCount() + RowsPerPage - 1) / RowsPerPage); }

void drawBrowser() {
  page = Page::Browser;
  clearScreen(Sky);
  text(20, 76, atRoot() ? "Simpsons TV" : fit(tv::baseName(folder), 24), Accent, atRoot() ? 3 : 2);
  button(314, 66, 150, 38, std::string("Repeat ") + repeatName(),
         repeat == Repeat::Off ? Panel : Accent, repeat == Repeat::Off ? Ink : Black);
  if (!itemCount()) {
    text(24, 180, "No videos here.", Ink);
    text(24, 214, "Copy .avi files made with", Dim);
    text(24, 238, "tools/convert.py to the card.", Dim);
  }
  for (unsigned row = 0; row < RowsPerPage; ++row) {
    unsigned item = listPage * RowsPerPage + row;
    if (item >= itemCount()) break;
    const int y = 112 + 48 * row;
    tv::gfx().fillRoundRect(16, y, 448, 42, 8, Panel);
    if (!atRoot() && item == 0) {
      text(28, y + 13, "< Back", Accent);
      continue;
    }
    const Entry& entry = entries[item - (atRoot() ? 0 : 1)];
    const char* tag = entry.kind == Kind::Folder ? "DIR" : entry.kind == Kind::List ? "LIST" : ">";
    text(28, y + 13, tag, Accent);
    text(90, y + 13, fit(entry.name, 30), Ink);
  }
  if (listPage > 0) button(16, 362, 100, 46, "< Prev");
  text(150, 377, std::to_string(listPage + 1) + "/" + std::to_string(pageCount()), Dim);
  if (listPage + 1 < pageCount()) button(218, 362, 100, 46, "Next >");
  button(330, 362, 134, 46, "Settings");
  tv::displayFlush();
}

void openFolder(const std::string& path) {
  folder = path;
  listPage = 0;
  if (!tv::storageList(folder, entries) && !atRoot()) {
    folder = tv::CardRoot;
    tv::storageList(folder, entries);
  }
  prefs.putString("folder", folder.c_str());
}

void browse() {
  if (!tv::storageReady()) {
    message("No SD card", "Insert a FAT32 microSD card, then tap to try again.");
    return;
  }
  drawBrowser();
}

void reloadCard() {
  clearScreen(Sky);
  text(24, 220, "Reading SD card...", Ink);
  tv::displayFlush();
  if (tv::storageBegin()) openFolder(folder);
  browse();
}

// ----------------------------------------------------------------- settings

void drawSettings() {
  page = Page::Settings;
  clearScreen(Sky);
  text(24, 76, "Settings", Accent, 3);
  if (tv::storageReady()) text(230, 82, "SD " + std::to_string(tv::storageKHz() / 1000) + " MHz", Dim);
  button(16, 112, 448, 42, std::string("Repeat: ") + repeatName());
  button(16, 160, 100, 42, "-");
  button(124, 160, 232, 42, "Volume: " + std::to_string(volume));
  button(364, 160, 100, 42, "+");
  button(16, 208, 448, 42, "Rotate screen (" + std::to_string(rotation * 90) + ")");
  button(16, 256, 448, 42, "Reload SD card");
  button(16, 362, 448, 46, "< Back");
  tv::displayFlush();
}

void cycleRepeat() {
  repeat = static_cast<Repeat>((static_cast<int>(repeat) + 1) % 3);
  prefs.putUChar("repeat", static_cast<uint8_t>(repeat));
}

void setVolume(int level) {
  volume = constrain(level, 0, 10);
  tv::playerVolume(volume);
  prefs.putUChar("volume", volume);
}

void rotate() {
  rotation = (rotation + 1) % 4;
  tv::displayRotate(rotation);
  prefs.putUChar("rotation", rotation);
}

// ----------------------------------------------------------------- playback

void drawOverlay() {
  tv::gfx().fillRect(0, OverlayTop, tv::ScreenSize, ViewBottom - OverlayTop, Black);
  std::string title = tv::baseName(queue.current());
  if (queue.items.size() > 1)
    title = std::to_string(queue.index + 1) + "/" + std::to_string(queue.items.size()) + " " + title;
  text(20, 316, fit(title, 29), Accent);
  text(386, 316, "Vol " + std::to_string(volume), Dim);
  button(16, 338, 106, 38, "Menu");
  button(130, 338, 106, 38, "|<<");
  button(244, 338, 106, 38, tv::playerPaused() ? "Play" : "Pause", Accent, Black);
  button(358, 338, 106, 38, ">>|");
  button(16, 380, 220, 34, std::string("Repeat ") + repeatName());
  button(244, 380, 106, 34, "Vol -");
  button(358, 380, 106, 34, "Vol +");
  tv::displayFlush();
}

void showOverlay() {
  overlay = true;
  overlayShown = millis();
  drawOverlay();
}

void hideOverlay() {
  overlay = false;
  tv::gfx().fillRect(0, OverlayTop, tv::ScreenSize, ViewBottom - OverlayTop, Black);
  tv::playerRedraw(ViewBottom);
  tv::displayFlush();
}

void stopToBrowser() {
  tv::playerStop();
  overlay = false;
  browse();
}

// Starts the current queue item, skipping files that cannot be played.
void playCurrent() {
  while (!queue.empty()) {
    tv::gfx().fillScreen(Black);
    tv::displayFlush();
    const char* error = tv::playerOpen(queue.current());
    if (!error) {
      page = Page::Playing;
      if (overlay) showOverlay();
      return;
    }
    const std::string name = tv::baseName(queue.current());
    Serial.printf("Player: %s: %s\n", name.c_str(), error);
    if (++failures >= queue.items.size() ||
        !queue.advance(repeat == Repeat::One ? Repeat::All : repeat)) {
      overlay = false;
      message("Cannot play", std::string(error) + ": " + name);
      return;
    }
  }
}

void playVideo(const std::string& path) {
  queue.items = {path};
  queue.index = 0;
  failures = 0;
  overlay = false;
  playCurrent();
}

void playList(const std::string& path) {
  std::string content;
  if (!tv::storageRead(path, content, 64 * 1024)) {
    message("Cannot read list", tv::baseName(path));
    return;
  }
  queue.items = tv::parsePlaylist(content, tv::parentFolder(path), tv::CardRoot);
  queue.items.erase(std::remove_if(queue.items.begin(), queue.items.end(),
                                   [](const std::string& item) { return !tv::storageExists(item); }),
                    queue.items.end());
  queue.index = 0;
  failures = 0;
  overlay = false;
  if (queue.empty()) {
    message("Empty list", "No .avi file named in " + tv::baseName(path) + " was found.");
    return;
  }
  playCurrent();
}

void play(const std::string& path) {
  if (tv::fileKind(path) == Kind::List) playList(path);
  else playVideo(path);
}

void skip(int direction) {
  queue.step(direction);
  failures = 0;
  playCurrent();
}

void togglePause() {
  tv::playerPause(!tv::playerPaused());
  showOverlay();
}

// -------------------------------------------------------------------- input

void tapBrowser(int x, int y) {
  if (inside(x, y, 314, 60, 160, 48)) {
    cycleRepeat();
    drawBrowser();
  } else if (inside(x, y, 16, 360, 100, 52) && listPage > 0) {
    --listPage;
    drawBrowser();
  } else if (inside(x, y, 218, 360, 100, 52) && listPage + 1 < pageCount()) {
    ++listPage;
    drawBrowser();
  } else if (inside(x, y, 330, 360, 140, 52)) {
    drawSettings();
  } else if (inside(x, y, 16, 112, 448, 48 * RowsPerPage)) {
    unsigned item = listPage * RowsPerPage + (y - 112) / 48;
    if (item >= itemCount()) return;
    if (!atRoot()) {
      if (item == 0) {
        openFolder(tv::parentFolder(folder));
        drawBrowser();
        return;
      }
      --item;
    }
    const Entry entry = entries[item];
    const std::string path = folder + "/" + entry.name;
    if (entry.kind == Kind::Folder) {
      openFolder(path);
      drawBrowser();
    } else {
      play(path);
    }
  }
}

void tapSettings(int x, int y) {
  if (inside(x, y, 16, 112, 448, 44)) cycleRepeat();
  else if (inside(x, y, 16, 160, 100, 44)) setVolume(static_cast<int>(volume) - 1);
  else if (inside(x, y, 364, 160, 100, 44)) setVolume(volume + 1);
  else if (inside(x, y, 16, 208, 448, 44)) rotate();
  else if (inside(x, y, 16, 256, 448, 44)) return reloadCard();
  else if (inside(x, y, 16, 360, 448, 52)) return browse();
  else return;
  drawSettings();
}

void tapPlaying(int x, int y) {
  if (!overlay) return showOverlay();
  overlayShown = millis();
  if (y >= 334 && y < 378) {
    if (x < 126) return stopToBrowser();
    if (x < 240) return skip(-1);
    if (x < 354) return togglePause();
    return skip(1);
  }
  if (y >= 378 && y < ViewBottom) {
    if (x < 240) cycleRepeat();
    else if (x < 354) setVolume(static_cast<int>(volume) - 1);
    else setVolume(volume + 1);
    drawOverlay();
    return;
  }
  // A tap on the picture hides the controls, or resumes a paused video.
  if (y < OverlayTop) {
    tv::playerPause(false);
    hideOverlay();
  }
}

// Commands for testing over the serial port.
void command(const std::string& line) {
  const size_t space = line.find(' ');
  const std::string name = line.substr(0, space);
  const std::string argument = space == std::string::npos ? "" : line.substr(space + 1);
  const bool playing = page == Page::Playing;
  if (name == "ls") {
    std::vector<Entry> found;
    const std::string path = argument.empty() ? folder : argument;
    if (!tv::storageList(path, found)) Serial.println("SD: cannot list");
    for (const Entry& entry : found)
      Serial.printf("  %s/%s%s\n", path.c_str(), entry.name.c_str(),
                    entry.kind == Kind::Folder ? "/" : "");
  } else if (name == "play" && !argument.empty()) {
    tv::playerStop();
    play(argument);
  } else if (name == "stop" && playing) {
    stopToBrowser();
  } else if (name == "pause" && playing) {
    togglePause();
  } else if (name == "next" && playing) {
    skip(1);
  } else if (name == "prev" && playing) {
    skip(-1);
  } else if (name == "repeat") {
    cycleRepeat();
    Serial.printf("Repeat %s\n", repeatName());
  } else if (name == "vol" && !argument.empty()) {
    setVolume(atoi(argument.c_str()));
  } else if (name == "rot") {
    rotate();
    if (playing) stopToBrowser();
    else browse();
  } else {
    Serial.println("Commands: ls [folder] | play <path> | stop | pause | next | prev | repeat | vol 0-10 | rot");
  }
}

void serialInput() {
  static std::string line;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (!line.empty()) command(line);
      line.clear();
    } else if (line.size() < 300) {
      line += c;
    }
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  tv::storagePrepare();
  if (!tv::displayBegin()) Serial.println("Display: initialization failed");

  prefs.begin("simpsonstv", false);
  repeat = static_cast<Repeat>(prefs.getUChar("repeat", 0) % 3);
  rotation = prefs.getUChar("rotation", rotation) % 4;
  setVolume(prefs.getUChar("volume", volume));
  if (prefs.isKey("folder")) folder = prefs.getString("folder").c_str();
  tv::displayRotate(rotation);

  clearScreen(Sky);
  text(96, 200, "Simpsons TV", Accent, 4);
  tv::displayFlush();

  tv::touchBegin();
  if (!tv::playerBegin()) {
    message("Out of memory", "Check that PSRAM is enabled.");
    while (true) delay(1000);
  }
  if (tv::storageBegin()) openFolder(folder);
  browse();
}

void loop() {
  serialInput();
  int x, y;
  if (tv::touchTap(x, y, rotation)) {
    switch (page) {
      case Page::Browser: tapBrowser(x, y); break;
      case Page::Settings: tapSettings(x, y); break;
      case Page::Playing: tapPlaying(x, y); break;
      case Page::Message:
        if (tv::storageReady()) browse();
        else reloadCard();
        break;
    }
  }
  if (page != Page::Playing) {
    delay(5);
    return;
  }

  if (overlay && !tv::playerPaused() && millis() - overlayShown > OverlayMs) hideOverlay();
  if (!tv::playerTick(overlay ? OverlayTop : ViewBottom)) {
    failures = 0;
    if (queue.advance(repeat)) {
      playCurrent();
    } else {
      overlay = false;
      browse();
    }
    return;
  }

  static uint32_t reported = 0;
  if (millis() - reported >= 5000) {
    reported = millis();
    const tv::PlayerStats stats = tv::playerStats();
    Serial.printf("Player: %u shown, %u skipped, %u bad frames\n", static_cast<unsigned>(stats.shown),
                  static_cast<unsigned>(stats.dropped), static_cast<unsigned>(stats.errors));
  }
  delay(1);
}
