// File names, playlist files and the play queue. No Arduino dependencies.
#pragma once
#include <string>
#include <vector>

namespace tv {

enum class Kind { Folder, Video, List, Other };
enum class Repeat { Off = 0, One = 1, All = 2 };

struct Entry {
  std::string name;
  Kind kind;
};

Kind fileKind(const std::string& name);
// Folders first, then lists, then videos; numbers compare by value ("E2" < "E10").
bool entryLess(const Entry& a, const Entry& b);
std::string parentFolder(const std::string& path);
std::string baseName(const std::string& path);
// Printable ASCII for the built-in font; common accented letters lose the accent.
std::string displayName(const std::string& text);

// Videos named in an .m3u/.txt list. Relative names start at the list's folder,
// names starting with "/" start at the card root.
std::vector<std::string> parsePlaylist(const std::string& text, const std::string& folder,
                                       const std::string& root);

struct Queue {
  std::vector<std::string> items;
  unsigned index = 0;

  bool empty() const { return items.empty(); }
  const std::string& current() const { return items[index]; }
  // Moves to what follows a finished video; false when playback is over.
  bool advance(Repeat repeat);
  // Skips manually, wrapping at both ends.
  void step(int direction);
};

}  // namespace tv
