#include "bench.h"

#include <algorithm>
#include <memory>

#include "zilloscope/effect.h"
#include "zilloscope_gfx/canvas.h"
#include "zilloscope_gfx/rng.h"

namespace zilloscope_bench {

void run(zilloscope::Registry &registry, const std::vector<BenchEffect> &effects, uint16_t width, uint16_t height,
         uint32_t steps, const BenchHost &host) {
  constexpr uint32_t kStepMs = 33;
  const uint32_t starts[] = {0, 86400000u, 2000000000u};
  zilloscope::Canvas canvas(width, height);
  const size_t bytes = size_t(width) * height * 3;
  for (const BenchEffect &entry : effects) {
    BenchResult result{entry.name, registry.effects().has(entry.type), 2166136261u, 0, 0, 0};
    if (result.known) {
      for (uint32_t start : starts) {
        // As the controller starts an effect (a fresh one each time: its state from the previous run gone)
        std::unique_ptr<zilloscope::Effect> effect = registry.effects().make(entry.type, entry.params, registry);
        canvas.clear();
        zilloscope::Rng rng(12345);
        effect->start(canvas, rng);
        for (uint32_t i = 0; i < steps; i++) {
          const uint32_t t0 = host.clock_us();
          effect->render(canvas, start + i * kStepMs, kStepMs, rng);
          const uint32_t us = host.clock_us() - t0;
          result.renders++;
          result.total_us += us;
          result.max_us = std::max(result.max_us, us);
          const uint8_t *p = canvas.data();
          for (size_t k = 0; k < bytes; k++)
            result.hash = (result.hash ^ p[k]) * 16777619u;
          if (host.pause != nullptr && i % 16 == 15)
            host.pause();
        }
      }
    }
    host.report(result);
  }
}

}  // namespace zilloscope_bench
