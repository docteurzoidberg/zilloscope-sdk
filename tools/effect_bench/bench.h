#pragma once
// The effect bench (tools/bench_effects.py): each effect of a project's YAML rendered on its own, outside a display's
// loop (no screens, no LEDs, no network), at the display's size. The same code on the PC and on a bare board of the
// display's chip: the hash of every frame (the same pixels before and after an optimisation?) and the render times.
#include <cstdint>
#include <vector>

#include "zilloscope/params.h"
#include "zilloscope/registry.h"

namespace zilloscope_bench {

struct BenchEffect {
  const char *name;  // as the YAML names it
  const char *type;
  zilloscope::Params params;
};

struct BenchResult {
  const char *name;
  bool known;         // its type is registered
  uint32_t hash;      // FNV-1a of every frame, in order
  uint32_t renders;
  uint64_t total_us;
  uint32_t max_us;
};

struct BenchHost {
  uint32_t (*clock_us)();                     // a microsecond clock (wrapping)
  void (*report)(const BenchResult &result);  // after each effect
  void (*pause)();                            // between batches of renders (a board's watchdog), or nullptr
};

// Each effect, started as the controller starts one (start(), then draw_step() from 0 ms, every capability present,
// the sensed values of bench.cpp): `steps` steps of 33 ms from the start, then as many a day later and 23 days later (large times: phases
// that grow, 32-bit wraps), with the same Rng seed for every effect.
void run(zilloscope::Registry &registry, const std::vector<BenchEffect> &effects, uint16_t width, uint16_t height,
         uint32_t steps, const BenchHost &host);

}  // namespace zilloscope_bench
