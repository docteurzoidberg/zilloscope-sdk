// The effect bench on a bare board of the display's chip (tools/bench_effects.py --port): no ESPHome, no LEDs, no
// network; the results on the serial console, then again every minute (a console opened late still gets them). The
// first round waits a few seconds: a console on the chip's own USB (the ESP32-S3's USB Serial/JTAG) disappears at the
// reset and the computer needs that long to open it again (through usbipd on WSL).
#include <cstdio>

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bench.h"
#include "effects.inc"

namespace {
uint32_t clock_us() { return uint32_t(esp_timer_get_time()); }
void report(const zilloscope_bench::BenchResult &r) {
  if (!r.known)
    std::printf("BENCH %s unknown\n", r.name);
  else
    std::printf("BENCH %s %08x %u %.1f %u\n", r.name, (unsigned) r.hash, (unsigned) r.renders,
                r.renders ? double(r.total_us) / r.renders : 0.0, (unsigned) r.max_us);
}
void pause() { vTaskDelay(1); }  // lets the idle task feed the watchdog; outside the timed render
}  // namespace

extern "C" void app_main() {
  zilloscope::Registry registry;
  register_effects(registry);
  vTaskDelay(pdMS_TO_TICKS(5000));
  for (unsigned round = 1;; round++) {
    std::printf("BENCH begin %u steps %u\n", round, (unsigned) kSteps);
    zilloscope_bench::run(registry, kEffects, kWidth, kHeight, kSteps, {clock_us, report, pause});
    std::printf("BENCH end %u\n", round);
    vTaskDelay(pdMS_TO_TICKS(60000));
  }
}
