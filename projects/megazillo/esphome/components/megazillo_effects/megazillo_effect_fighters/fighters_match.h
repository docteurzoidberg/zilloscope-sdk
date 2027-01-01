#pragma once
// A match that plays by itself. It is planned whole from its number and the seed (the movements of each side, the blows,
// what is thrown), then every frame is read from the plan at its time: a mirror that joins late plans the current match
// and nothing else. Times are in seconds from the start of the match, places in pixels of a quay 320 wide.
#include <cstdint>
#include <vector>

#include "fighters_sprites.h"

namespace megazillo {
namespace fighters {

constexpr uint32_t kMatchMs = 36000;
constexpr float kScale = 0.78f;       // the moves are written for a body 60 pixels tall
constexpr float kWorld = 320.0f;
constexpr float kNever = 99.0f;
constexpr float kCast = 0.4f, kFly = 0.36f, kStay = 0.55f;  // a special move: gathered, on its way, lingering

enum class Move : uint8_t {
  IDLE, WALK, BACK, DASH, HOP, JUMP, DUCK, GUARD, GUARD_LOW, JAB, KICK, LOW, UPPER, LEAP, THROW, SPECIAL_0, SPECIAL_1,
  HURT, FLOAT, KNOCK, DROP, FALL, WIN,
};

struct Segment {  // a movement of one side
  Move move;
  float from, to;    // when
  float x0, x1;      // where
  float skip;        // what is left out of its beginning
  float height;      // where a fall begins
};
struct Health {
  float at;
  int16_t left;
};
enum class Hit : uint8_t { BLOW, BLOCK, KNOCK_OUT };
struct Spark {
  float at, x, high, stop;  // stop: how long the picture is held
  Hit hit;
  int8_t way;
  bool big;
};
struct Shot {
  float from, to, x0, x1;
  uint8_t side;
  int8_t way;
};
struct Chain {
  uint8_t side, count;
  float hits[7];
};

struct Seen {  // a side at a time
  Pose before, pose;
  bool between;      // half way from `before` to `pose`
  Move move;
  float x, height, since;  // since: the time into the movement
};

class Match {
 public:
  void plan(uint32_t seed, uint32_t number);
  Seen seen(int side, float t) const;
  // The time of the match shown at a time of the display: a blow holds the picture, the last one slows what follows.
  float held(float t) const;

  uint8_t who[2]{0, 1};
  std::vector<Segment> moves[2];
  std::vector<Health> health[2];
  std::vector<Spark> sparks;
  std::vector<Shot> shots, specials;
  std::vector<Chain> chains;
  float over{kNever};
  int winner{0};

 private:
  void put_(int side, Move move, float at, float lasts, float to, float skip = 0, float height = 0);
  void stay_(int side, Move move, float at, float lasts) { put_(side, move, at, lasts, x_[side]); }
  void rest_(int side, float until);
  float filled_(int side) const { return moves[side].empty() ? 0.0f : moves[side].back().to; }
  float go_(int side, float at, float to, float speed);
  bool strike_(int side, float at, int force, float x, float high, float stop);
  void finish_(int side, float height);

  float x_[2];
  int left_[2];
};

bool attacks(Move move);

}  // namespace fighters
}  // namespace megazillo
