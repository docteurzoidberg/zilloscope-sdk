#pragma once
// Base class of the effects of the "effects" mode, created by the registry (registry.h) from their type. Effects are
// time based: speed does not depend on the frame rate. They draw on their own canvas, the whole of it, and their
// state depends on nothing but (seed, effect name, start step), so that a mirror joining late can replay them.
#include <cstdint>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"

namespace zilloscope {

class Effect {
 public:
  virtual ~Effect() = default;
  virtual const char *type() const = 0;
  virtual void start(Canvas &canvas, Rng &rng) {}
  virtual void render(Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, Rng &rng) = 0;
};

}  // namespace zilloscope
