#pragma once
// Written by art/generate.mjs: change the drawings there, not here.
// Who fights, and the poses they are drawn in.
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

struct Character {
  const char *name;
  zilloscope::Rgb hue;
};
constexpr Character kCharacters[kFighters] = {
    {"SQUALL", {255, 214, 64}},
    {"KILN", {255, 132, 60}},
    {"BRINE", {120, 226, 220}},
    {"THISTLE", {176, 226, 100}},
    {"VOLTA", {255, 150, 70}},
    {"MOTH", {220, 160, 250}},
};

}  // namespace fighters
}  // namespace megazillo
