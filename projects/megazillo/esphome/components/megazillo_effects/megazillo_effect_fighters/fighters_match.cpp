#include "../zilloscope_fx/hot.h"

#include "fighters_match.h"

#include <cmath>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {
namespace fighters {

using namespace zilloscope;

namespace {

struct Key {
  Pose pose;
  float lasts, blend;  // blend: how long the picture half way from the pose before is shown
};
struct Animation {
  Key keys[5];
  uint8_t count;
  bool loop;
  float at{0}, reach{0}, high{0};  // the contact, or the release; between the two anchors; above the ground
  int8_t weak{0}, strong{0};       // what it takes away
  float air_from{0}, air_to{0}, air{0};
  float lasts() const {
    float sum = 0;
    for (int i = 0; i < count; i++)
      sum += keys[i].lasts;
    return sum;
  }
};

constexpr float kLong = 99.0f, kStep = 0.11f;
using P = Pose;
constexpr Animation kAnimations[] = {
    /* IDLE */ {{{P::IDLE_0, 0.19f, 0.13f}, {P::IDLE_1, 0.19f, 0.13f}}, 2, true},
    /* WALK */ {{{P::WALK_0, kStep, kStep}, {P::WALK_1, kStep, kStep}, {P::WALK_2, kStep, kStep}, {P::WALK_3, kStep, kStep}}, 4, true},
    /* BACK */ {{{P::WALK_3, kStep, kStep}, {P::WALK_2, kStep, kStep}, {P::WALK_1, kStep, kStep}, {P::WALK_0, kStep, kStep}}, 4, true},
    /* DASH */ {{{P::DASH_0, 0.07f, 0.05f}, {P::DASH_1, 0.07f, 0.05f}}, 2, true},
    /* HOP */ {{{P::HURT_1, kLong, 0.05f}}, 1, false, 0, 0, 0, 0, 0, 0, 0.2f, 5},
    /* JUMP */ {{{P::CROUCH, 0.07f, 0.05f}, {P::JUMP_0, 0.13f, 0.05f}, {P::JUMP_1, 0.26f, 0.1f}, {P::JUMP_0, 0.11f, 0.08f}, {P::CROUCH, kLong, 0.05f}}, 5, false, 0, 0, 0, 0, 0, 0.07f, 0.57f, 22},
    /* DUCK */ {{{P::CROUCH, kLong, 0.07f}}, 1, false},
    /* GUARD */ {{{P::GUARD, kLong, 0.06f}}, 1, false},
    /* GUARD_LOW */ {{{P::GUARD_L, kLong, 0.06f}}, 1, false},
    /* JAB */ {{{P::JAB_A, 0.1f, 0.06f}, {P::JAB_B, 0.16f, 0.03f}, {P::IDLE_0, 0.12f, 0.12f}}, 3, false, 0.132f, 39, 42, 6, 9},
    /* KICK */ {{{P::KICK_A, 0.14f, 0.09f}, {P::KICK_B, 0.2f, 0.04f}, {P::KICK_A, 0.09f, 0.06f}, {P::IDLE_0, 0.08f, 0.08f}}, 4, false, 0.182f, 39, 40, 9, 13},
    /* LOW */ {{{P::CROUCH, 0.1f, 0.07f}, {P::LOW_B, 0.2f, 0.05f}, {P::CROUCH, 0.12f, 0.08f}}, 3, false, 0.152f, 33, 5, 6, 10},
    /* UPPER */ {{{P::UP_A, 0.16f, 0.1f}, {P::UP_B, 0.26f, 0.05f}, {P::CROUCH, 0.1f, 0.1f}}, 3, false, 0.212f, 27, 48, 11, 16, 0.2f, 0.46f, 7},
    /* LEAP */ {{{P::JUMP_0, 0.08f, 0.04f}, {P::JUMP_1, 0.09f, 0.05f}, {P::KICK_B, 0.17f, 0.03f}, {P::JUMP_0, 0.13f, 0.06f}, {P::CROUCH, 0.09f, 0.04f}}, 5, false, 0.202f, 30, 52, 11, 15, 0.03f, 0.47f, 20},
    /* THROW */ {{{P::THR_A, 0.34f, 0.16f}, {P::THR_B, 0.36f, 0.05f}, {P::IDLE_0, 0.12f, 0.12f}}, 3, false, 0.38f, 0, 35, 9, 12},
    /* SPECIAL_0 */ {{{P::THR_A, kCast, 0.2f}, {P::CALL, kFly + 0.35f, 0.06f}, {P::IDLE_0, 0.14f, 0.14f}}, 3, false, kCast, 0, 30, 15, 20},
    /* SPECIAL_1 */ {{{P::CALL, kCast, 0.2f}, {P::SLAM, kFly + 0.35f, 0.06f}, {P::IDLE_0, 0.14f, 0.14f}}, 3, false, kCast, 0, 30, 15, 20},
    /* SPECIAL_2 */ {{{P::SWING_A, kCast, 0.2f}, {P::SWING_B, kFly + 0.35f, 0.06f}, {P::IDLE_0, 0.14f, 0.14f}}, 3, false, kCast, 0, 30, 15, 20},
    /* SPECIAL_3 */ {{{P::CROUCH, kCast, 0.2f}, {P::SLAM, kFly + 0.35f, 0.06f}, {P::IDLE_0, 0.14f, 0.14f}}, 3, false, kCast, 0, 30, 15, 20},
    /* SPECIAL_4 */ {{{P::WHISTLE, kCast, 0.2f}, {P::SWING_B, kFly + 0.35f, 0.06f}, {P::IDLE_0, 0.14f, 0.14f}}, 3, false, kCast, 0, 30, 15, 20},
    /* SPECIAL_5 */ {{{P::GUARD, kCast, 0.2f}, {P::CALL, kFly + 0.35f, 0.06f}, {P::IDLE_0, 0.14f, 0.14f}}, 3, false, kCast, 0, 30, 15, 20},
    /* HURT */ {{{P::HURT_0, 0.18f, 0.03f}, {P::HURT_1, kLong, 0.12f}}, 2, false},
    /* FLOAT */ {{{P::HURT_0, 0.06f, 0.03f}, {P::AIR_0, kLong, 0.1f}}, 2, false, 0, 0, 0, 0, 0, 0, 0.66f, 27},
    /* KNOCK */ {{{P::HURT_0, 0.05f, 0.02f}, {P::AIR_0, 0.13f, 0.06f}, {P::AIR_1, 0.22f, 0.1f}, {P::DOWN, 0.24f, 0.05f}, {P::CROUCH, kLong, 0.12f}}, 5, false, 0, 0, 0, 0, 0, 0.03f, 0.4f, 12},
    /* DROP */ {{{P::AIR_0, 0.1f, 0.03f}, {P::AIR_1, 0.22f, 0.09f}, {P::DOWN, 0.24f, 0.05f}, {P::CROUCH, kLong, 0.12f}}, 4, false},
    /* FALL */ {{{P::HURT_0, 0.1f, 0.03f}, {P::AIR_0, 0.16f, 0.1f}, {P::AIR_1, 0.3f, 0.14f}, {P::DOWN, kLong, 0.06f}}, 4, false, 0, 0, 0, 0, 0, 0.05f, 0.56f, 13},
    /* WIN */ {{{P::WIN_0, 0.5f, 0.2f}, {P::WIN_1, 0.3f, 0.1f}, {P::WIN_2, 0.3f, 0.2f}, {P::WIN_1, 0.3f, 0.2f}, {P::WIN_2, kLong, 0.2f}}, 5, false},
};
const Animation &animation(Move move) { return kAnimations[int(move)]; }

// How each one fights. block, dodge: of 100 openings; push: keeps the initiative; force: of the blows, in 100ths.
struct Temper {
  int8_t block, dodge, push;
  uint8_t force;
};
constexpr Temper kTempers[kFighters] = {
    {14, 32, 0, 94}, {40, 6, -8, 120}, {38, 8, -8, 116}, {18, 12, 20, 93}, {14, 14, 24, 88}, {14, 34, 0, 91}};

// Each blow cuts the one before short. LEAP follows a launcher: the other side is still in the air.
struct Combo {
  uint8_t count;
  Move moves[6];
};
constexpr Combo kCombos[] = {
    {3, {Move::JAB, Move::JAB, Move::KICK}},
    {4, {Move::JAB, Move::LOW, Move::UPPER, Move::LEAP}},
    {4, {Move::LOW, Move::JAB, Move::JAB, Move::KICK}},
    {2, {Move::JAB, Move::KICK}},
    {4, {Move::KICK, Move::JAB, Move::UPPER, Move::LEAP}},
    {6, {Move::JAB, Move::JAB, Move::LOW, Move::JAB, Move::UPPER, Move::LEAP}},
    {2, {Move::LOW, Move::KICK}},
    {3, {Move::JAB, Move::JAB, Move::UPPER}},
};
constexpr int kComboCount = int(sizeof(kCombos) / sizeof(kCombos[0]));
constexpr float kCut = 0.09f, kSkip = 0.05f;  // from a contact to the next blow; what a chained one leaves out
constexpr float kLow = 16.0f, kHigh = kWorld - 16.0f;

float bound(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

Pose last_pose(const Segment &s) {
  const Animation &a = animation(s.move);
  float u = s.to - s.from + s.skip;
  if (a.loop)
    u = fx::wrapf(u, a.lasts());
  for (int i = 0; i < a.count; i++) {
    if (u <= a.keys[i].lasts)
      return a.keys[i].pose;
    u -= a.keys[i].lasts;
  }
  return a.keys[a.count - 1].pose;
}

}  // namespace

bool attacks(Move move) { return move == Move::DASH || (move >= Move::JAB && move <= Move::SPECIAL_5); }

// A new movement cuts the one before; a hole is a rest.
void Match::put_(int side, Move move, float at, float lasts, float to, float skip, float height) {
  if (lasts <= 0.001f)
    return;
  std::vector<Segment> &track = moves[side];
  float from = x_[side];
  while (!track.empty() && track.back().from >= at - 1e-4f) {
    from = track.back().x0;
    track.pop_back();
  }
  if (!track.empty()) {
    const float end = track.back().to;
    if (end > at)
      track.back().to = at;
    else if (end < at - 1e-4f)
      track.push_back({Move::IDLE, end, at, from, from, 0, 0});
  }
  track.push_back({move, at, at + lasts, from, to, skip, height});
  x_[side] = to;
}

void Match::rest_(int side, float until) { stay_(side, Move::IDLE, filled_(side), until - filled_(side)); }

float Match::go_(int side, float at, float to, float speed) {
  const float way = std::fabs(to - x_[side]);
  float lasts = fx::divide(way, speed * kScale);
  if (lasts < 0.08f)
    lasts = 0.08f;
  const bool forward = (to > x_[side]) == (side == 0);
  put_(side, way < 2 ? Move::IDLE : speed > 170 ? (forward ? Move::DASH : Move::HOP) : forward ? Move::WALK : Move::BACK, at, lasts, to);
  return lasts;
}

// False when it was the last one.
bool Match::strike_(int side, float at, int force, float x, float high, float stop) {
  const int other = 1 - side;
  force = fx::max(1, force * kTempers[who[side]].force / 100 * power_ / 100);
  int left = fx::max(0, left_[other] - force);
  if (side == winner && at > late_)
    left = at > late_ + 1.5f ? 0 : fx::max(0, left - 20);
  else if ((side != winner || at < early_) && left < 8)  // not yet, or not this one: it hangs on
    left = left_[other] > 8 ? 8 : fx::max(1, left_[other] - 1);
  left_[other] = left;
  health[other].push_back({at, int16_t(left)});
  sparks.push_back({at, x, high, left ? stop : 0.0f, left ? Hit::BLOW : Hit::KNOCK_OUT, int8_t(side ? -1 : 1), false});
  Chain &chain = chains.back();
  if (chain.count < 7)
    chain.hits[chain.count++] = at;
  if (!left)
    over = at;
  return left > 0;
}

void Match::finish_(int side, float height) {
  const int other = 1 - side;
  put_(other, Move::FALL, over, kLong, bound(x_[other] + float(side ? -1 : 1) * 24 * kScale, kLow + 8, kHigh - 8), 0, height);
  rest_(side, filled_(side) > over + 1 ? filled_(side) : over + 1);
  stay_(side, Move::WIN, filled_(side), kLong);
}

Card card_of(uint32_t seed, uint32_t match, int left, int right) {
  Card card;
  Rng deal = fx::rng_of(seed, match / 3, 9);
  uint8_t deck[kFighters];
  for (int i = 0; i < kFighters; i++)
    deck[i] = uint8_t(i);
  for (int i = kFighters - 1; i > 0; i--) {
    const int k = int(deal.below(uint32_t(i + 1)));
    const uint8_t kept = deck[i];
    deck[i] = deck[k], deck[k] = kept;
  }
  const uint8_t *pair = deck + match % 3 * 2;
  if (left >= 0 && right == left)
    right = -1;
  card.who[0] = uint8_t(left >= 0 ? left : right >= 0 && pair[0] == right ? pair[1] : pair[0]);
  card.who[1] = uint8_t(right >= 0 ? right : pair[1] != card.who[0] ? pair[1] : pair[0]);
  Rng rng = fx::rng_of(seed, match, 5);
  const uint8_t champion = uint8_t(rng.below(2)), other = uint8_t(1 - champion);
  card.rounds = rng.below(100) < 45 ? 3 : 2;
  const bool first = rng.below(2);  // in three rounds, the one who loses the match takes the first or the second
  card.winners[0] = card.rounds == 3 && first ? other : champion;
  card.winners[1] = card.rounds == 3 && !first ? other : champion;
  card.winners[2] = champion;
  return card;
}

void Match::plan(uint32_t seed, uint32_t match, int round, const Card &card) {
  Rng rng = fx::rng_of(seed, match, 11, uint32_t(round));
  const auto draw = [&rng](int n) { return int(rng.below(uint32_t(n))); };
  for (int side = 0; side < 2; side++) {
    moves[side].clear();
    health[side].clear();
    health[side].push_back({0, 100});
    left_[side] = 100;
  }
  sparks.clear(), shots.clear(), specials.clear(), chains.clear();
  over = kNever, winner = card.winners[round];
  who[0] = card.who[0], who[1] = card.who[1];
  early_ = card.rounds == 2 ? 18.5f : 9.5f, late_ = card.rounds == 2 ? 21.5f : 12.5f, power_ = card.rounds == 2 ? 100 : 150;
  x_[0] = 50, x_[1] = 270;
  bool spent[2] = {false, false}, sure = false;  // sure: the answer to a blow that missed, it lands
  const float open = 40 * kScale + 6;
  go_(0, 0, 160 - open, 100);
  go_(1, 0, 160 + open, 100);
  float t = 2.4f;
  rest_(0, t), rest_(1, t);
  int a = draw(2);

  for (int turns = 0; turns < 90 && over == kNever; turns++) {
    if (t > late_)
      a = winner;
    const int d = 1 - a;
    const Temper &guard = kTempers[who[d]];
    const int turn = 62 - kTempers[who[a]].push + guard.push;
    const float way = a ? -1.0f : 1.0f, gap = x_[1] - x_[0];
    const bool late = t > late_, answer = sure;
    sure = false;
    chains.push_back({uint8_t(a), 0, {}});
    const int dare = draw(100), far = draw(100);
    const int luck = answer || late ? 0 : draw(100);
    const int pace = draw(100);
    const auto toward = [&](float steps) { return bound(x_[d] + way * steps * kScale, kLow, kHigh); };

    const bool special = !spent[a] && !answer && !late && t > (power_ > 100 ? 4.5f : 7.0f) && dare < (left_[a] < 55 ? 70 : 28);
    if (special || (gap > 64 * kScale && far < 32 && !answer)) {  // from afar
      const Move move = !special ? Move::THROW : Move(int(Move::SPECIAL_0) + who[a]);
      const Animation &anim = animation(move);
      if (special) {
        spent[a] = true;
        if (gap < 62 * kScale) {
          t += go_(a, t, bound(x_[a] - way * (74 * kScale - gap), kLow, kHigh), 210);
          rest_(d, t);
        }
      }
      float hit = t + anim.at;
      const int force = anim.weak + draw(anim.strong - anim.weak + 1) - 2;
      if (special) {
        specials.push_back({hit, hit + kFly, x_[a], x_[d], uint8_t(a), int8_t(way)});
        hit += kFly;
      } else {
        const float from = x_[a] + way * 27 * kScale, to = x_[d] - way * 8 * kScale;
        float fly = fx::divide(std::fabs(to - from), 150.0f);
        if (fly < 0.12f)
          fly = 0.12f;
        shots.push_back({hit, hit + fly, from, to, uint8_t(a), int8_t(way)});
        hit += fly;
      }
      const float all = anim.lasts() - 0.1f;
      stay_(a, move, t, hit - t > all ? hit - t : all);
      const float px = x_[d] - way * 7 * kScale, high = anim.high * kScale;
      if (luck < (special ? 82 - guard.block / 2 : 94 - guard.block - guard.dodge)) {
        rest_(d, hit);
        if (!strike_(a, hit, force, px, high, special ? 0.16f : 0.08f)) {
          finish_(a, 0);
          break;
        }
        if (special) {
          put_(d, Move::KNOCK, hit, 0.8f, toward(16));
          t = hit + 0.62f;
        } else {
          put_(d, Move::HURT, hit, 0.3f, toward(8));
          sure = draw(100) < 45;
          if (sure) {
            t = hit + 0.1f;
            rest_(a, t);
            continue;
          }
          t = hit + 0.3f;
        }
      } else if (special || luck < 102 - guard.dodge) {
        rest_(d, hit - 0.1f);
        if (special) {  // it wears the guard, but is never the last blow
          left_[d] = fx::max(1, left_[d] - 4);
          health[d].push_back({hit, int16_t(left_[d])});
        }
        put_(d, move == Move::SPECIAL_1 || move == Move::SPECIAL_3 ? Move::GUARD_LOW : Move::GUARD, filled_(d), hit + 0.26f - filled_(d), toward(5));
        sparks.push_back({hit, px - way * 6 * kScale, high, 0.05f, Hit::BLOCK, int8_t(way), false});
        t = hit + 0.26f;
      } else {  // over it, and straight at the one who threw
        Shot &shot = shots.back();
        float up = hit - 0.26f;
        if (up < filled_(d))
          up = filled_(d);
        shot.x1 = shot.x0 + way * 230;
        shot.to = shot.from + 230.0f / 150.0f;
        rest_(d, up);
        const float near = x_[a] + way * 42 * kScale;
        put_(d, Move::JUMP, up, 0.6f, way > 0 ? (near < x_[d] ? near : x_[d]) : near > x_[d] ? near : x_[d]);
        t = up + 0.6f;
        rest_(a, t);
        a = d;
        sure = true;
        continue;
      }
      rest_(a, t), rest_(d, t);
      if (draw(100) < turn)
        a = d;
      continue;
    }

    const Combo &combo = kCombos[draw(kComboCount)];
    const Animation &first = animation(combo.moves[0]);
    {  // within reach: a rush from afar, a step from near; the other side may come too
      const float meet = draw(100) < 30 ? 9 * kScale : 0, xd = bound(x_[d] - way * meet, kLow, kHigh);
      const float to = bound(xd - way * first.reach * kScale, kLow, kHigh);
      const float lasts = go_(a, t, to, std::fabs(to - x_[a]) > 26 * kScale || answer ? 260 : 130);
      if (meet > 0) {
        const float speed = fx::divide(meet, kScale * lasts);
        go_(d, t, xd, speed < 20 ? 20 : speed);
      }
      t += lasts;
      rest_(d, t > filled_(d) ? t : filled_(d));
      if (filled_(d) > t)
        t = filled_(d);
      rest_(a, t);
    }
    if (!answer && !late && pace < 9) {  // both at once: the blows meet
      const float hit = t + first.at;
      for (int side = 0; side < 2; side++) {
        stay_(side, combo.moves[0], t, first.at + 0.1f);
        put_(side, Move::HOP, hit + 0.1f, 0.2f, bound(x_[side] + (side ? 15.0f : -15.0f) * kScale, kLow, kHigh));
      }
      sparks.push_back({hit, (x_[0] + x_[1]) / 2, first.high * kScale, 0.13f, Hit::BLOCK, int8_t(way), true});
      t = hit + 0.32f;
      a = draw(2);
      continue;
    }
    if (luck >= 100 - guard.block - guard.dodge) {
      const float hit = t + first.at, px = x_[d] - way * 7 * kScale;
      if (luck < 100 - guard.dodge) {  // behind the guard: one to three blows for nothing, then the answer
        constexpr Move kNext[3] = {Move::JAB, Move::LOW, Move::JAB};
        const int count = 1 + draw(3);
        float at = hit, from = t;
        rest_(d, hit - 0.07f);
        for (int i = 0; i < count; i++) {
          const Move move = i ? kNext[i] : combo.moves[0];
          const float skip = i ? kSkip : 0;
          if (i) {
            from = at + kCut;
            at = from + animation(move).at - skip;
          }
          put_(a, move, from, at + (i < count - 1 ? kCut : 0.16f) - from, x_[a] + way * (i ? 3 * kScale : 0), skip);
          put_(d, move == Move::LOW ? Move::GUARD_LOW : Move::GUARD, filled_(d), at + 0.14f - filled_(d), toward(3));
          sparks.push_back({at, px + way * float(i * 2), animation(move).high * kScale, 0.04f, Hit::BLOCK, int8_t(way), false});
        }
        t = filled_(a) > filled_(d) ? filled_(a) : filled_(d);
        rest_(a, t), rest_(d, t);
        if (draw(100) < 65) {
          a = d;
          sure = true;
        }
        continue;
      }
      const bool low = combo.moves[0] == Move::LOW, high = combo.moves[0] == Move::KICK;  // it misses
      rest_(d, hit - 0.16f);
      put_(d, low ? Move::JUMP : high ? Move::DUCK : Move::HOP, filled_(d), low ? 0.5f : 0.24f, low || high ? x_[d] : toward(17));
      stay_(a, combo.moves[0], t, first.lasts());
      t = filled_(d) > filled_(a) - 0.12f ? filled_(d) : filled_(a) - 0.12f;
      if (filled_(a) > t)
        moves[a].back().to = t;
      rest_(a, t), rest_(d, t);
      a = d;
      sure = true;
      continue;
    }

    float from = t, height = 0;  // it lands, and the rest of the chain with it
    const int count = answer && draw(3) == 0 ? 2 : combo.count;
    for (int i = 0; i < count; i++) {
      const Move move = combo.moves[i];
      const Animation &anim = animation(move);
      const bool last = i == count - 1;
      const float skip = i ? kSkip : 0, at = from + anim.at - skip, step = bound(x_[d] - way * anim.reach * kScale, kLow, kHigh);
      const int force = fx::max(2, ((anim.weak + draw(anim.strong - anim.weak + 1)) * (last ? 72 : 50) + 50) / 100);
      put_(a, move, from, anim.at - skip + (last ? anim.lasts() - anim.at : kCut), i && (step - x_[a]) * way > 0 ? step : x_[a], skip);
      if (move == Move::LEAP)
        height = animation(Move::FLOAT).air;
      rest_(d, at);
      if (filled_(d) > at)
        moves[d].back().to = at;
      if (!strike_(a, at, force, x_[d] - way * 6 * kScale, (anim.high + (move == Move::LEAP ? 8 : 0)) * kScale, last ? 0.12f : 0.055f)) {
        finish_(a, height);
        break;
      }
      if (move == Move::LEAP)
        put_(d, Move::DROP, at, 0.72f, toward(26), 0, height);
      else if (move == Move::UPPER && !last)
        put_(d, Move::FLOAT, at, 0.66f, toward(7));
      else if (last && (move == Move::UPPER || move == Move::KICK))
        put_(d, Move::KNOCK, at, 0.8f, toward(move == Move::KICK ? 26 : 14));
      else
        put_(d, Move::HURT, at, 0.3f, toward(last ? 10 : 4));
      from = at + kCut;
    }
    if (over != kNever)
      break;
    t = filled_(a) > filled_(d) ? filled_(a) : filled_(d);
    rest_(a, t), rest_(d, t);
    if (draw(100) < 34) {
      const int side = draw(2), steps = 18 + draw(34);
      t += go_(side, t, bound(x_[side] + float(side ? steps : -steps) * kScale, kLow, kHigh), 230);
    } else {
      t += float(draw(12)) * 0.01f;
    }
    rest_(0, t), rest_(1, t);
    if (draw(100) < turn)
      a = d;
  }
}

Seen Match::seen(int side, float t) const {
  const std::vector<Segment> &track = moves[side];
  size_t i = 0;
  while (i + 1 < track.size() && t >= track[i].to)
    i++;
  while (i > 0 && track[i].move == Move::IDLE && track[i - 1].move == Move::IDLE)
    i--;  // several rests are one
  const Segment &s = track[i];
  const Animation &a = animation(s.move);
  const float u = t > s.from ? t - s.from + s.skip : s.skip;
  const bool even = s.move == Move::WALK || s.move == Move::BACK || s.move == Move::DASH || s.move == Move::HOP || s.move == Move::JUMP;
  float way = fx::clamp01(fx::divide(u, even ? s.to - s.from : s.move == Move::KNOCK || s.move == Move::DROP ? 0.42f : 0.16f));
  if (!even)
    way = 1 - (1 - way) * (1 - way);
  float v = u;
  bool again = false;
  if (a.loop) {
    const float lasts = a.lasts();
    v = fx::wrapf(u, lasts);
    again = u >= lasts;
  }
  int n = 0;
  while (n < a.count - 1 && v >= a.keys[n].lasts)
    v -= a.keys[n++].lasts;
  Seen out;
  out.pose = a.keys[n].pose;
  out.before = n ? a.keys[n - 1].pose : again ? a.keys[a.count - 1].pose : i ? last_pose(track[i - 1]) : a.keys[0].pose;
  out.between = v < a.keys[n].blend && out.before != out.pose;
  out.move = s.move;
  out.x = s.x0 + (s.x1 - s.x0) * way;
  out.since = u;
  out.height = 0;
  if (s.height > 0) {
    const float fallen = u / 0.34f;
    out.height = fallen < 1 ? s.height * (1 - fallen * fallen) : 0;
  } else if (a.air > 0 && u > a.air_from && u < a.air_to) {
    out.height = a.air * fx::wave(fx::divide(u - a.air_from, a.air_to - a.air_from) * 128);
  }
  return out;
}

float Match::held(float t) const {
  float u = t;
  for (const Spark &s : sparks) {
    if (u <= s.at)
      break;
    if (s.hit == Hit::KNOCK_OUT)
      u = u < s.at + 0.3f ? s.at : u < s.at + 1.1f ? s.at + (u - s.at - 0.3f) * 0.6f : u - 0.62f;
    else
      u = u - s.stop > s.at ? u - s.stop : s.at;
  }
  return u;
}

}  // namespace fighters
}  // namespace megazillo
