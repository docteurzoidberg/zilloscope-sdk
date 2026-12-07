#pragma once
// The test extension (__init__.py): an extension without hardware, for the native tests and the testbed.
#include <string>

#include "../zilloscope/extension.h"

namespace zilloscope {
class Registry;
}

namespace zilloscope_test {

// Its service test_echo(text) publishes the text on its text sensor "echo" and its length in bytes on its sensor
// "echo_length"; its number "level" is echoed back, and told by "echo" ("level <value>"); its declared setting
// "threshold" is kept here (the display keeps and publishes it).
class TestExtension : public zilloscope::Extension {
 public:
  TestExtension() : Extension("test") {}
  void on_control(const std::string &key, const std::string &value) override;
  bool on_service(const std::string &service, const zilloscope::ServiceArgs &args) override;
  const std::string &threshold() const { return threshold_; }

 private:
  std::string threshold_;
};

void test_extension_register(zilloscope::Registry &registry);

}  // namespace zilloscope_test
