#pragma once
// Written by art/generate.mjs: change the drawings there, not here.
// The fighters in pictures: one per pose, and one half way between two poses that follow each other.
#include <cstdint>

#include "../zilloscope_gfx/color.h"

namespace megazillo {
namespace fighters {

enum class Pose : uint8_t {
  IDLE_0,
  IDLE_1,
  WALK_0,
  WALK_1,
  WALK_2,
  WALK_3,
  JAB_A,
  JAB_B,
  KICK_A,
  KICK_B,
  CROUCH,
  LOW_B,
  UP_A,
  UP_B,
  THR_A,
  THR_B,
  GUARD,
  HURT_0,
  HURT_1,
  JUMP_0,
  JUMP_1,
  AIR_0,
  AIR_1,
  DOWN,
  DASH_0,
  DASH_1,
  CALL,
  SLAM,
  SWING_A,
  SWING_B,
  WHISTLE,
  GUARD_L,
  WIN_0,
  WIN_1,
  WIN_2,
};
constexpr int kPoses = 35;
constexpr int kFighters = 6;

struct Sprite {
  uint32_t data;     // where its runs begin
  uint8_t w, h;
  int8_t left, top;  // from the anchor, on the ground between the feet, to its top left corner
};
struct Between {
  uint16_t poses;    // from * 256 + to, in rising order
  uint16_t sprite;
};
struct Figure {
  const char *name;
  zilloscope::Rgb hue;
  const uint32_t *colors;
  const Sprite *sprites;
  const Between *betweens;
  uint16_t between_count;
  const uint8_t *data;
};
extern const Figure kFigures[kFighters];

}  // namespace fighters
}  // namespace megazillo
