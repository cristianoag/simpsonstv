#include "playlist.h"

#include <ctype.h>
#include <string.h>

namespace tv {
namespace {
bool endsWith(const std::string& name, const char* suffix) {
  const size_t n = strlen(suffix);
  if (name.size() <= n) return false;
  for (size_t i = 0; i < n; ++i)
    if (tolower(static_cast<unsigned char>(name[name.size() - n + i])) != suffix[i]) return false;
  return true;
}

bool digit(char c) { return c >= '0' && c <= '9'; }

int naturalCompare(const std::string& a, const std::string& b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (digit(a[i]) && digit(b[j])) {
      while (i < a.size() && a[i] == '0') ++i;
      while (j < b.size() && b[j] == '0') ++j;
      size_t endA = i, endB = j;
      while (endA < a.size() && digit(a[endA])) ++endA;
      while (endB < b.size() && digit(b[endB])) ++endB;
      if (endA - i != endB - j) return endA - i < endB - j ? -1 : 1;
      for (; i < endA; ++i, ++j)
        if (a[i] != b[j]) return a[i] < b[j] ? -1 : 1;
    } else {
      const int x = tolower(static_cast<unsigned char>(a[i++]));
      const int y = tolower(static_cast<unsigned char>(b[j++]));
      if (x != y) return x < y ? -1 : 1;
    }
  }
  if (i < a.size()) return 1;
  return j < b.size() ? -1 : 0;
}

// Collapses "." and ".." and repeated slashes; never climbs above the root.
std::string normalize(const std::string& path, const std::string& root) {
  std::vector<std::string> parts;
  size_t start = root.size();
  while (start <= path.size()) {
    size_t end = path.find('/', start);
    if (end == std::string::npos) end = path.size();
    const std::string part = path.substr(start, end - start);
    if (part == "..") {
      if (!parts.empty()) parts.pop_back();
    } else if (!part.empty() && part != ".") {
      parts.push_back(part);
    }
    start = end + 1;
  }
  std::string result = root;
  for (const std::string& part : parts) result += "/" + part;
  return result;
}
}  // namespace

Kind fileKind(const std::string& name) {
  if (endsWith(name, ".avi")) return Kind::Video;
  if (endsWith(name, ".m3u") || endsWith(name, ".m3u8") || endsWith(name, ".txt") ||
      endsWith(name, ".lst"))
    return Kind::List;
  return Kind::Other;
}

bool entryLess(const Entry& a, const Entry& b) {
  auto rank = [](Kind k) { return k == Kind::Folder ? 0 : k == Kind::List ? 1 : 2; };
  if (rank(a.kind) != rank(b.kind)) return rank(a.kind) < rank(b.kind);
  return naturalCompare(a.name, b.name) < 0;
}

std::string parentFolder(const std::string& path) {
  const size_t slash = path.rfind('/');
  return slash == std::string::npos || slash == 0 ? std::string("/") : path.substr(0, slash);
}

std::string baseName(const std::string& path) {
  const size_t slash = path.rfind('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string displayName(const std::string& text) {
  // Second byte of UTF-8 sequences starting with 0xC3 (U+00C0..U+00FF).
  static const char latin[] =
      "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
  std::string result;
  for (size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c >= 32 && c < 127) {
      result += static_cast<char>(c);
      continue;
    }
    const unsigned char second = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
    if (c == 0xC3 && second >= 0x80 && second <= 0xBF) {
      result += latin[second - 0x80];
      ++i;
      continue;
    }
    result += '?';
    while (i + 1 < text.size() && (static_cast<unsigned char>(text[i + 1]) & 0xC0) == 0x80) ++i;
  }
  return result;
}

std::vector<std::string> parsePlaylist(const std::string& text, const std::string& folder,
                                       const std::string& root) {
  std::vector<std::string> result;
  size_t start = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
  while (start < text.size() && result.size() < 500) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(start, end - start);
    start = end + 1;

    const size_t first = line.find_first_not_of(" \t\r\"");
    if (first == std::string::npos) continue;
    line = line.substr(first, line.find_last_not_of(" \t\r\"") - first + 1);
    if (line[0] == '#' || fileKind(line) != Kind::Video) continue;
    for (char& c : line)
      if (c == '\\') c = '/';
    // A path from a PC ("C:/...") cannot exist on the card: look next to the list.
    if (line.size() > 2 && line[1] == ':') line = baseName(line);

    std::string path;
    if (line.compare(0, root.size() + 1, root + "/") == 0) path = line;
    else if (line[0] == '/') path = root + line;
    else path = folder + "/" + line;
    result.push_back(normalize(path, root));
  }
  return result;
}

bool Queue::advance(Repeat repeat) {
  if (items.empty()) return false;
  if (repeat == Repeat::One) return true;
  if (index + 1 < items.size()) {
    ++index;
    return true;
  }
  if (repeat != Repeat::All) return false;
  index = 0;
  return true;
}

void Queue::step(int direction) {
  if (items.empty()) return;
  const int size = static_cast<int>(items.size());
  index = static_cast<unsigned>(((static_cast<int>(index) + direction) % size + size) % size);
}

}  // namespace tv
