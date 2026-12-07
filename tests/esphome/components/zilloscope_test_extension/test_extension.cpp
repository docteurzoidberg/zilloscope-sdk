#include "test_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope_test {

void TestExtension::on_control(const std::string &key, const std::string &value) {
  if (key == "threshold")
    threshold_ = value;
  if (key != "level")
    return;
  publish("level", value);
  publish("echo", "level " + value);
}

bool TestExtension::on_service(const std::string &service, const zilloscope::ServiceArgs &args) {
  if (service != "test_echo")
    return false;
  auto text = args.find("text");
  const std::string echo = text == args.end() ? std::string() : text->second;
  publish("echo", echo);
  publish("echo_length", std::to_string(echo.size()));
  return true;
}

void test_extension_register(zilloscope::Registry &registry) {
  registry.extensions().add("test", [](const zilloscope::Params &, zilloscope::Registry &) {
    return std::unique_ptr<zilloscope::Extension>(new TestExtension());
  });
}

}  // namespace zilloscope_test
