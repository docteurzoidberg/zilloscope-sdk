#include "clock_mode.h"

namespace zilloscope {

void ClockMode::render(Canvas &canvas, const ModeContext &ctx) {
  view_->render(canvas, ctx.clock, ViewContext{ctx.now_ms, ctx.dt_ms});
}

void zilloscope_mode_clock_register(Registry &registry) {
  registry.modes().add("clock", [](const Params &params, Registry &registry) -> std::unique_ptr<Mode> {
    std::unique_ptr<ClockView> view = registry.views<ClockView>().make(param_text(params, "view"), params, registry);
    if (!view)
      return nullptr;
    return std::unique_ptr<Mode>(new ClockMode(std::move(view)));
  });
}

}  // namespace zilloscope
