#pragma once
// An old jukebox, face on: a rainbow of neon runs along its arch, bubbles go up its tubes, a record turns under its arm,
// its grille dances on the beat (made up: no microphone), notes fly away on both sides. Variant 7 of the New Year
// mock-ups, second round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class JukeboxEffect : public zilloscope::Effect {
 public:
  explicit JukeboxEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "jukebox"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  // A pixel of the body, computed once: which part it is, and how far along the arch (0 at the top, about 0.8 below).
  enum Part : uint8_t { NEON, NEON_INNER, WOOD, TUBE, WINDOW, SHELF, SHELF_EDGE, GRILLE };
  struct Cell {
    uint8_t x, y;
    Part part;
    float along;
  };
  // A pixel of the record: its angle (256 a turn), its distance to the middle.
  struct Groove {
    int8_t x, y;
    float angle, distance;
  };
  std::vector<Cell> body_;
  std::vector<Groove> record_;
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "jukebox" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_jukebox(zilloscope::Registry &registry);

}  // namespace zillominee
