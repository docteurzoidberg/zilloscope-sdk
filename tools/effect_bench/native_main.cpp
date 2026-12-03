// The effect bench on the PC (tools/bench_effects.py): one line per effect, "<name> <hash> <renders> <avg us> <max us>".
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "bench.h"
#include "effects.inc"  // generated: register_effects(), kEffects, kWidth, kHeight

namespace {
uint32_t clock_us() {
  return uint32_t(std::chrono::duration_cast<std::chrono::microseconds>(
                      std::chrono::steady_clock::now().time_since_epoch()).count());
}
void report(const zilloscope_bench::BenchResult &r) {
  if (!r.known) {
    std::printf("%s unknown\n", r.name);
    return;
  }
  std::printf("%s %08x %u %.1f %u\n", r.name, (unsigned) r.hash, (unsigned) r.renders,
              r.renders ? double(r.total_us) / r.renders : 0.0, (unsigned) r.max_us);
}
}  // namespace

int main(int argc, char **argv) {
  const uint32_t steps = argc > 1 ? uint32_t(std::atoi(argv[1])) : 300;
  zilloscope::Registry registry;
  register_effects(registry);
  zilloscope_bench::run(registry, kEffects, kWidth, kHeight, steps, {clock_us, report, nullptr});
  return 0;
}
