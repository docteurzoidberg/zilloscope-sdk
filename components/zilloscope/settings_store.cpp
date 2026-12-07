#include "settings_store.h"

#include <cstdio>
#include <cstdlib>

namespace zilloscope {

bool MemorySettingsStore::load(const std::string &extension, const std::string &key, uint32_t version,
                               std::string &value) {
  const auto found = values_.find(extension + "." + key);
  if (found == values_.end() || found->second.first != version)
    return false;
  value = found->second.second;
  return true;
}

bool MemorySettingsStore::save(const std::string &extension, const std::string &key, uint32_t version,
                               const std::string &value) {
  values_[extension + "." + key] = {version, value};
  return true;
}

bool MemorySettingsStore::erase(const std::string &extension, const std::string &key) {
  values_.erase(extension + "." + key);
  return true;
}

namespace {

std::string escape(const std::string &text) {
  std::string out;
  for (char c : text) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '\n')
      out += "\\n";
    else if (c == '\r')
      out += "\\r";
    else
      out += c;
  }
  return out;
}

std::string unescape(const std::string &text) {
  std::string out;
  for (size_t i = 0; i < text.size(); i++) {
    if (text[i] != '\\' || i + 1 == text.size()) {
      out += text[i];
      continue;
    }
    const char c = text[++i];
    out += c == 'n' ? '\n' : c == 'r' ? '\r' : c;
  }
  return out;
}

}  // namespace

FileSettingsStore::Lines FileSettingsStore::read_(const std::string &extension) const {
  Lines lines;
  FILE *file = std::fopen(path_(extension).c_str(), "rb");
  if (file == nullptr)
    return lines;
  std::string text;
  char buffer[256];
  size_t n;
  while ((n = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
    text.append(buffer, n);
  std::fclose(file);
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos)
      end = text.size();
    const std::string line = text.substr(start, end - start);
    start = end + 1;
    const size_t a = line.find(' '), b = a == std::string::npos ? a : line.find(' ', a + 1);
    if (b == std::string::npos)
      continue;  // not a setting's line: skipped
    const uint32_t version = uint32_t(std::strtoul(line.substr(a + 1, b - a - 1).c_str(), nullptr, 16));
    lines[line.substr(0, a)] = {version, unescape(line.substr(b + 1))};
  }
  return lines;
}

bool FileSettingsStore::load(const std::string &extension, const std::string &key, uint32_t version,
                             std::string &value) {
  const Lines lines = read_(extension);
  const auto found = lines.find(key);
  if (found == lines.end() || found->second.first != version)
    return false;
  value = found->second.second;
  return true;
}

bool FileSettingsStore::save(const std::string &extension, const std::string &key, uint32_t version,
                             const std::string &value) {
  Lines lines = read_(extension);
  lines[key] = {version, value};
  return write_(extension, lines);
}

bool FileSettingsStore::erase(const std::string &extension, const std::string &key) {
  Lines lines = read_(extension);
  if (lines.erase(key) == 0)
    return true;
  return write_(extension, lines);
}

bool FileSettingsStore::write_(const std::string &extension, const Lines &lines) const {
  std::string text;
  for (const auto &line : lines) {
    char hex[9];
    std::snprintf(hex, sizeof(hex), "%08x", (unsigned) line.second.first);
    text += line.first + " " + hex + " " + escape(line.second.second) + "\n";
  }
  // Written beside, then put in place: a stop in the middle leaves the previous file.
  const std::string path = path_(extension), partial = path + ".part";
  FILE *file = std::fopen(partial.c_str(), "wb");
  if (file == nullptr)
    return false;
  const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size();
  if (std::fclose(file) != 0 || !written || std::rename(partial.c_str(), path.c_str()) != 0) {
    std::remove(partial.c_str());
    return false;
  }
  return true;
}

}  // namespace zilloscope
