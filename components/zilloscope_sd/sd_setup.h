#pragma once
// The sd capability's setup assistant (setup.h; PLAN-CAPABILITIES H22), platform-free: a check, nothing kept. It shows
// the card (none, mounted, in but unreadable: FAT32 only, never formatted; or ejected), its file system, size and free
// room; a command writes then reads a witness file and gives the speeds; another ejects the card (unmounted cleanly,
// out of the volumes until it is taken out and put back).
//
// The procedure measures nothing itself: the platform tells it the card's state (set_card) and serves its requests
// (take_request, then report_test or report_eject) — on the device the binding, in the card's task (sd_esphome.h);
// in the simulator, its card volume.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "../zilloscope/setup.h"

namespace zilloscope {

enum class SdRequest : uint8_t { NONE, TEST, EJECT };

struct SdCard {
  enum State : uint8_t { NONE, MOUNTED, UNREADABLE, EJECTED } state{NONE};
  std::string file_system;  // "FAT32"... when mounted
  uint64_t total{0}, free{0};
};

// The witness test: writes `bytes` bytes to `folder`/zs-witness.bin, reads them back and compares, then removes the
// file; `now_ms` times both. Platform-free (stdio): the device runs it in its card's task, the simulator on its volume.
struct SdWitness {
  bool ok{false};
  float write_kbps{0}, read_kbps{0};  // kilobytes a second
  std::string error;                  // what failed, when not ok
};
constexpr size_t kWitnessBytes = 256 * 1024;
SdWitness sd_witness_test(const std::string &folder, size_t bytes, const std::function<double()> &now_ms);

// "29.7 GB", "512 MB", "800 kB"
std::string sd_size_text(uint64_t bytes);

class SdProcedure : public SetupProcedure {
 public:
  SdProcedure();
  const SetupInfo &info() const override { return info_; }
  void begin(const StepContext &context) override;
  void on_step(size_t index, const StepContext &context, SetupValues &live) override;
  void on_command(size_t index, const std::string &key, const std::string &value) override;

  // The platform's side
  void set_card(const SdCard &card) { card_ = card; }
  SdRequest take_request();
  void report_test(const SdWitness &witness);
  void report_eject(bool ok);

 private:
  SetupInfo info_;
  SdCard card_;
  SdRequest request_{SdRequest::NONE};
  std::string test_, last_;
};

}  // namespace zilloscope
