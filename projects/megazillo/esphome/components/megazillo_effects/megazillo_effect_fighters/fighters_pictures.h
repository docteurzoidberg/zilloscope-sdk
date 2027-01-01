#pragma once
// The pictures of the fighters effect, in its pack of assets (fighters.zsp, written by art/generate.mjs) and read in
// place. Its sections, numbers in little-endian order, colours as fx::word:
//   <fighter>_colors     u32 each, the first unused
//   <fighter>_sprites    Sprite each: one per pose, then those half way between two poses that follow each other
//   <fighter>_betweens   Between each
//   <fighter>_runs       a byte per run of a colour: the colour in the low 6 bits (0: nothing there), the length in the
//                        high 2 (1 to 3; 0: the next byte is the length)
//   <place>_planes       PlaneData each, from the farthest
//   <place>_colors, <place>_cells   of all its planes
#include <cstdint>

#include "../zilloscope/assets.h"
#include "fighters_cast.h"
#include "fighters_places.h"

namespace megazillo {
namespace fighters {

struct Sprite {
  uint32_t run;      // where its runs begin
  uint8_t w, h;
  int8_t left, top;  // from the anchor, on the ground between the feet, to its top left corner
};
struct Between {
  uint16_t poses;    // from * 256 + to, in rising order
  uint16_t sprite;
};
struct PlaneData {
  uint32_t colors, cells;  // where its own begin
  uint16_t w, slide;
  uint8_t top, h, full, unused;
};
static_assert(sizeof(Sprite) == 8 && sizeof(Between) == 4 && sizeof(PlaneData) == 16, "as art/generate.mjs writes them");

struct Figure {
  const uint32_t *colors;
  const Sprite *sprites;
  const Between *betweens;
  size_t between_count;
  const uint8_t *runs;
};

// Where each picture is, from the pack's bytes, which must outlive it.
class Pictures {
 public:
  explicit Pictures(const zilloscope::AssetPack &pack);
  // False when the pack's bytes are not there: no picture to read.
  explicit operator bool() const { return whole_; }
  const Figure &figure(int who) const { return figures_[who]; }
  const Plane *planes(int place) const { return planes_[place]; }

 private:
  static constexpr int kMostPlanes = 5;
  Figure figures_[kFighters]{};
  Plane planes_[kPlaces][kMostPlanes]{};
  bool whole_{false};
};

}  // namespace fighters
}  // namespace megazillo
