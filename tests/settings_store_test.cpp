// Native tests of the stores of the extensions' declared settings (components/zilloscope/settings_store.h): in memory
// and in a file per extension (the simulator's); a value read back under its version only; a value with line breaks
// and backslashes kept whole; a store opened again reads what the previous one wrote; another extension's file apart;
// a folder that cannot be written. Then the controller (controller.h, add_extension_setting): the YAML's value at the
// first start, a value Home Assistant sets kept and given back at the next start, another version's value not read.
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "test_project.h"
#include "esphome/components/zilloscope_test_extension/test_extension.h"

using namespace zilloscope;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

void test_store(SettingsStore &store, const std::string &what) {
  std::string value = "unchanged";
  check(!store.load("test", "threshold", 7, value) && value == "unchanged", what + ": nothing kept at first");
  check(store.save("test", "threshold", 7, "25"), what + ": saved");
  check(store.load("test", "threshold", 7, value) && value == "25", what + ": read back");
  check(!store.load("test", "threshold", 8, value) && value == "25", what + ": not under another version");
  check(store.save("test", "note", 3, "two\nlines \\ and \r"), what + ": a text saved");
  check(store.load("test", "note", 3, value) && value == "two\nlines \\ and \r", what + ": read back whole");
  check(store.save("test", "threshold", 7, "30") && store.load("test", "threshold", 7, value) && value == "30",
        what + ": replaced");
  check(store.load("test", "note", 3, value) && value == "two\nlines \\ and \r", what + ": the other one kept");
  check(!store.load("other", "threshold", 7, value), what + ": another extension's apart");
  check(store.save("test", "empty", 1, "") && store.load("test", "empty", 1, value) && value.empty(),
        what + ": an empty value kept");
  check(store.erase("test", "note") && !store.load("test", "note", 3, value), what + ": erased, found no more");
  check(store.load("test", "threshold", 7, value) && value == "30", what + ": the others kept after an erase");
  check(store.erase("test", "missing") && store.erase("nothing", "missing"), what + ": erasing nothing is fine");
}

void test_file_reopened(const std::string &folder) {
  {
    FileSettingsStore store(folder);
    store.save("light", "floor", 0xABCDEF01u, "12");
  }
  FileSettingsStore again(folder);
  std::string value;
  check(again.load("light", "floor", 0xABCDEF01u, value) && value == "12", "file: read by a store opened again");
  FILE *file = std::fopen((folder + "/light.txt").c_str(), "rb");
  char line[64] = {};
  const bool read = file != nullptr && std::fgets(line, sizeof(line), file) != nullptr;
  check(read && std::string(line) == "floor abcdef01 12\n", "file: a line \"key version value\"");
  if (file != nullptr)
    std::fclose(file);
  FileSettingsStore nowhere(folder + "/missing");
  check(!nowhere.save("light", "floor", 1, "3") && !nowhere.load("light", "floor", 1, value),
        "file: a folder that does not exist: nothing kept");
}

// A test device with the test extension and its declared setting "threshold" (YAML: 25), kept in `store`.
struct SettingsDevice {
  Registry registry;
  std::unique_ptr<Controller> controller;
  std::vector<std::string> published;

  SettingsDevice(SettingsStore *store, uint32_t version) {
    zilloscope_test::register_all(registry);
    zilloscope_test::test_extension_register(registry);
    ControllerConfig config;
    config.width = 35;
    config.height = 25;
    controller.reset(new Controller(config, registry));
    zilloscope_test::configure(*controller);
    controller->add_extension("test");
    controller->set_extension_publisher([this](const std::string &extension, const std::string &key,
                                               const std::string &value) {
      published.push_back(extension + "." + key + "=" + value);
    });
    controller->set_settings_store(store);
    controller->add_extension_setting("test", "threshold", "25", version);
    controller->setup();
  }
  const std::string &threshold() const {
    return static_cast<const zilloscope_test::TestExtension *>(controller->extension("test"))->threshold();
  }
};

void test_controller() {
  MemorySettingsStore store;
  {
    SettingsDevice first(&store, 5);
    check(first.threshold() == "25" && *first.controller->extension_setting("test", "threshold") == "25",
          "controller: the YAML's value at the first start");
    check(first.published == std::vector<std::string>{"test.threshold=25"}, "controller: published at the start");
    check(first.controller->extension_control("test", "threshold", "40") && first.threshold() == "40" &&
              first.published.back() == "test.threshold=40",
          "controller: Home Assistant's value handed over and published");
    check(first.controller->extension_setting("test", "level") == nullptr, "controller: level is not a setting");
  }
  std::string kept;
  check(store.load("test", "threshold", 5, kept) && kept == "40", "controller: kept at once");
  SettingsDevice second(&store, 5);
  check(second.threshold() == "40", "controller: the kept value at the next start");
  SettingsDevice changed(&store, 6);
  check(changed.threshold() == "25", "controller: another declaration's value not read back");
  SettingsDevice unkept(nullptr, 5);
  check(unkept.controller->extension_control("test", "threshold", "10") && unkept.threshold() == "10",
        "controller: without a store, the value still handed over");
}

}  // namespace

int main() {
  MemorySettingsStore memory;
  test_store(memory, "memory");
  char pattern[] = "/tmp/zs_settings_XXXXXX";
  const char *made = mkdtemp(pattern);
  if (made == nullptr) {
    std::printf("FAIL no temporary folder\n");
    return 1;
  }
  const std::string folder = made;
  FileSettingsStore file(folder);
  test_store(file, "file");
  test_file_reopened(folder);
  test_controller();
  for (const char *name : {"test.txt", "light.txt"})
    std::remove((folder + "/" + name).c_str());
  rmdir(folder.c_str());
  std::printf("settings store: %d failure(s)\n", g_failures);
  return g_failures ? 1 : 0;
}
