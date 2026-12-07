#pragma once
// Where the extensions' declared settings are kept (PLAN-EXTENSIONS, EX5): a value as text per (extension, key), with
// the version of its declaration (registry.py, Entity.setting: a value kept under another version is not read back,
// the declaration's default is taken instead). The controller reads them at setup and writes one as soon as Home
// Assistant or the page changes it (controller.h, add_extension_setting).
//
// The device keeps them in ESPHome's preferences (NVS, zilloscope_esphome.cpp), the simulator in a file per extension
// (FileSettingsStore), the tests in memory.
#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace zilloscope {

class SettingsStore {
 public:
  virtual ~SettingsStore() = default;
  // The value kept for (extension, key) under this version; false if none.
  virtual bool load(const std::string &extension, const std::string &key, uint32_t version, std::string &value) = 0;
  // Keeps it at once; false if it could not.
  virtual bool save(const std::string &extension, const std::string &key, uint32_t version,
                    const std::string &value) = 0;
};

class MemorySettingsStore : public SettingsStore {
 public:
  bool load(const std::string &extension, const std::string &key, uint32_t version, std::string &value) override;
  bool save(const std::string &extension, const std::string &key, uint32_t version, const std::string &value) override;

 private:
  std::map<std::string, std::pair<uint32_t, std::string>> values_;  // by "extension.key"
};

// A file per extension in a folder that exists: <folder>/<extension>.txt, a line per setting, "key version value"
// (the version in hexadecimal; the value's backslashes and line breaks escaped), rewritten whole at each save.
class FileSettingsStore : public SettingsStore {
 public:
  explicit FileSettingsStore(std::string folder) : folder_(std::move(folder)) {}
  bool load(const std::string &extension, const std::string &key, uint32_t version, std::string &value) override;
  bool save(const std::string &extension, const std::string &key, uint32_t version, const std::string &value) override;

 private:
  using Lines = std::map<std::string, std::pair<uint32_t, std::string>>;  // by key
  std::string path_(const std::string &extension) const { return folder_ + "/" + extension + ".txt"; }
  Lines read_(const std::string &extension) const;
  std::string folder_;
};

}  // namespace zilloscope
