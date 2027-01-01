#pragma once
// A match that plays by itself, in two or three rounds. Who wins each round is drawn first, so that a match always lasts
// the same time. A round is planned whole from its number and the seed (the movements of each side, the blows, what is
// thrown), then every frame is read from the plan at its time: a mirror that joins late plans the current round and
// nothing else. Times are in seconds from the start of the round, places in pixels of a ground 320 wide.
#include <cstdint>
#include <vector>

#include "fighters_sprites.h"

namespace megazillo {
namespace fighters {

constexpr uint32_t kMatchMs = 66000;  // two rounds, or three shorter ones: the first to win two
constexpr float kScale = 0.78f;       // the moves are written for a body 60 pixels tall
constexpr float kWorld = 320.0f;
constexpr float kNever = 99.0f;
constexpr float kCast = 0.4f, kFly = 0.36f, kStay = 0.55f;  // a special move: gathered, on its way, lingering

enum class Move : uint8_t {
  IDLE, WALK, BACK, DASH, HOP, JUMP, DUCK, GUARD, GUARD_LOW, JAB, KICK, LOW, UPPER, LEAP, THROW, SPECIAL_0, SPECIAL_1,
  SPECIAL_2, SPECIAL_3, SPECIAL_4, SPECIAL_5, HURT, FLOAT, KNOCK, DROP, FALL, WIN,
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

struct Card {  // what a match is made of
  uint8_t who[2];
  uint8_t rounds;     // 2 or 3
  uint8_t winners[3];  // the side that takes each round
  uint32_t round_ms() const { return kMatchMs / rounds; }
};
// left, right: a fighter asked for on a side, -1 for any. Never the same on both; all six come in three matches.
Card card_of(uint32_t seed, uint32_t match, int left = -1, int right = -1);

class Match {
 public:
  void plan(uint32_t seed, uint32_t match, int round, const Card &card);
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
  float early_, late_;  // the last blow falls between them, or soon after
  int power_;           // of the blows, in 100ths
};

bool attacks(Move move);

}  // namespace fighters
}  // namespace megazillo
