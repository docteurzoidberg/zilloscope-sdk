#pragma once
// Base class of the effects of the "effects" mode, created by the registry (registry.h) from their type. Effects are
// time based: speed does not depend on the frame rate. They draw on their own canvas, the whole of it, and their
// state depends on nothing but (seed, effect name, start step), so that a mirror joining late can replay them.
//
// Capabilities (capabilities.h): an effect that uses some says so in capabilities(), the same ones as its Python
// registration (registry.register_effect). The controller restarts it at the step where one of them appears or goes,
// so that its state never depends on when they changed: a mirror replays it from that step. While a required one is
// missing it draws render_unavailable() instead.
#include <cstdint>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"
#include "capabilities.h"

namespace zilloscope {

// What an effect gets at each step.
struct EffectContext {
  uint64_t now_ms;  // since the effect started, a multiple of kStepMs
  uint32_t dt_ms;   // kStepMs
  Rng &rng;
  CapabilityMask present;  // the capabilities enabled and present at this step
  const Sensed &sensed;    // their values, taken at the start of the step
  bool has(Capability capability) const { return (present & capability_bit(capability)) != 0; }
};

// The capabilities an effect uses. required: without one of them it shows its unavailable screen. optional: it runs
// without them, minus what depends on them. live: those whose values it draws (a subset of the other two): its
// frames depend on values the mirrors do not receive, so they show a placeholder while one of them is present.
struct EffectCapabilities {
  CapabilityMask required{0};
  CapabilityMask optional{0};
  CapabilityMask live{0};
};

class Effect {
 public:
  virtual ~Effect() = default;
  virtual const char *type() const = 0;
  virtual void start(Canvas &canvas, Rng &rng) {}
  // The usual way to draw a step, for an effect that uses no capability.
  virtual void render(Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, Rng &rng) {}
  // Draws a step; by default render(). An effect that uses capabilities overrides this one instead (a name of its
  // own: an effect's helpers named draw() would hide it).
  virtual void draw_step(Canvas &canvas, const EffectContext &ctx) { render(canvas, ctx.now_ms, ctx.dt_ms, ctx.rng); }
  virtual EffectCapabilities capabilities() const { return {}; }
  // Draws a step while required capabilities are missing; by default the core's screen (unavailable.h). An effect
  // may draw its own, with the same rules as draw_step().
  virtual void render_unavailable(Canvas &canvas, const EffectContext &ctx, CapabilityMask missing);
};

}  // namespace zilloscope
