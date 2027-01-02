// Native tests of the sd capability's setup assistant (components/zilloscope_sd/sd_setup.h): the witness test in a
// folder (written, read back, removed; a folder that cannot be written), the sizes as shown, and the check led with a
// card in, taken out, ejected or unreadable (the test and the eject refused without a card mounted).
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../components/zilloscope_sd/sd_extension.h"
#include "../components/zilloscope_sd/sd_setup.h"

using namespace zilloscope;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

double now_ms() {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void test_witness() {
  char folder[] = "/tmp/zs-sd-XXXXXX";
  check(mkdtemp(folder) != nullptr, "witness: a folder");
  const SdWitness witness = sd_witness_test(folder, kWitnessBytes + 123, now_ms);
  check(witness.ok && witness.write_kbps > 0 && witness.read_kbps > 0, "witness: written and read back (" +
                                                                         witness.error + ")");
  struct stat info;
  check(stat((std::string(folder) + "/zs-witness.bin").c_str(), &info) != 0, "witness: the file removed");
  rmdir(folder);
  const SdWitness none = sd_witness_test("/nonexistent/zs-sd", 1024, now_ms);
  check(!none.ok && none.error == "cannot create the witness file", "witness: a folder that cannot be written");
}

void test_sizes() {
  check(sd_size_text(uint64_t(31) << 30) == "31.0 GB" && sd_size_text(uint64_t(64) << 20) == "64 MB" &&
            sd_size_text(800 * 1024) == "800 kB",
        "sizes: GB, MB, kB");
}

SetupValues step(SdProcedure &procedure) {
  SetupValues live;
  procedure.on_step(0, StepContext(), live);
  return live;
}

void test_check() {
  SdExtension extension{Params{}};
  SdProcedure &procedure = extension.procedure();
  check(extension.setup() == &procedure && procedure.info().results.empty(), "check: nothing kept");
  procedure.begin(StepContext());
  SetupValues live = step(procedure);
  check(live.at("card") == "none" && live.at("size") == "-", "check: no card");
  procedure.on_command(0, "test", "press");
  live = step(procedure);
  check(procedure.take_request() == SdRequest::NONE && live.at("last") == "refused: no card mounted",
        "check: no test without a card");

  SdCard card;
  card.state = SdCard::MOUNTED;
  card.file_system = "FAT32";
  card.total = uint64_t(64) << 20;
  card.free = uint64_t(60) << 20;
  procedure.set_card(card);
  live = step(procedure);
  check(live.at("card") == "mounted" && live.at("file_system") == "FAT32" && live.at("size") == "64 MB" &&
            live.at("free") == "60 MB",
        "check: a card in");
  procedure.on_command(0, "test", "press");
  check(procedure.take_request() == SdRequest::TEST && procedure.take_request() == SdRequest::NONE,
        "check: the test asked for, once");
  procedure.report_test(SdWitness{true, 900, 2048, ""});
  live = step(procedure);
  check(live.at("test") == "write 900 kB/s, read 2.0 MB/s", "check: the speeds (" + live.at("test") + ")");
  procedure.report_test(SdWitness{false, 0, 0, "read back different"});
  check(step(procedure).at("test") == "read back different", "check: a failed test");

  procedure.on_command(0, "eject", "press");
  check(procedure.take_request() == SdRequest::EJECT, "check: the eject asked for");
  procedure.report_eject(true);
  card = SdCard();
  card.state = SdCard::EJECTED;
  procedure.set_card(card);
  live = step(procedure);
  check(live.at("card") == "ejected" && live.at("last") == "ejected: take it out" && live.at("free") == "-",
        "check: ejected");
  procedure.on_command(0, "eject", "press");
  check(procedure.take_request() == SdRequest::NONE, "check: no eject without a card mounted");

  card.state = SdCard::UNREADABLE;
  procedure.set_card(card);
  check(step(procedure).at("card") == "in, but unreadable (FAT32 only)", "check: an unreadable card");
  procedure.set_card(SdCard());
  check(step(procedure).at("card") == "none", "check: taken out");
}

}  // namespace

int main() {
  test_witness();
  test_sizes();
  test_check();
  std::printf("sd setup: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
