#pragma once
// The test extension (__init__.py): an extension without hardware, for the native tests and the testbed.
#include <string>

#include "../zilloscope/extension.h"
#include "../zilloscope/setup.h"

namespace zilloscope {
class Registry;
}

namespace zilloscope_test {

// Its service test_echo(text) publishes the text on its text sensor "echo" and its length in bytes on its sensor
// "echo_length"; its number "level" is echoed back, and told by "echo" ("level <value>"); its declared setting
// "threshold" is kept here (the display keeps and publishes it).
//
// Its setup assistant: "press the button" (the step goes on once it is pressed; live: the presses), then "set the
// offset" (a slider, 0 to 10, from the offset in use: its live value); its result, the offset, kept by the display.
// Without one kept, the offset is 0.
class TestProcedure : public zilloscope::SetupProcedure {
 public:
  TestProcedure();
  const zilloscope::SetupInfo &info() const override { return info_; }
  void begin(const zilloscope::StepContext &context) override;
  void on_step(size_t index, const zilloscope::StepContext &context, zilloscope::SetupValues &live) override;
  void on_command(size_t index, const std::string &key, const std::string &value) override;
  bool ready(size_t index) const override { return index != 0 || presses_ > 0; }
  zilloscope::SetupValues result() const override { return {{"offset", offset_}}; }
  void use(const zilloscope::SetupValues &kept) override;
  const std::string &offset() const { return used_; }

 private:
  zilloscope::SetupInfo info_;
  int presses_{0};
  std::string offset_, used_{"0"};
};

class TestExtension : public zilloscope::Extension {
 public:
  TestExtension() : Extension("test") {}
  void on_control(const std::string &key, const std::string &value) override;
  bool on_service(const std::string &service, const zilloscope::ServiceArgs &args) override;
  zilloscope::SetupProcedure *setup() override { return &procedure_; }
  const std::string &threshold() const { return threshold_; }
  const std::string &offset() const { return procedure_.offset(); }

 private:
  std::string threshold_;
  TestProcedure procedure_;
};

void test_extension_register(zilloscope::Registry &registry);

}  // namespace zilloscope_test
