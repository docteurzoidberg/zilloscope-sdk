#include "../zilloscope_fx/hot.h"

#include "fighters.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/fx.h"
#include "fighters_moves.h"

namespace megazillo {

using namespace zilloscope;
using namespace fighters;
using fx::pen::round;

namespace {

constexpr Rgb kWhite{255, 255, 255}, kDark{16, 6, 28};

// A word in the 5 x 7 font with an edge; z: pixels a dot.
void word(Pen &pen, const char *str, int x, int y, Rgb c, int z) {
  const auto at = [&](int dx, int dy, Rgb ink) {
    fx::text_pixels(float(x + dx), float(y + dy), str, z, z, [&](int px, int py) { pen.put(px, py, ink); });
  };
  for (int j = -1; j <= z; j++)
    for (int i = -1; i <= z; i++)
      if ((i || j) && (i >= 0 || j == 0) && (j >= 0 || i == 0))
        at(i, j, kDark);
  at(0, 0, c);
}

// The scene goes dim under a special move, a little less in blue.
void dim(Canvas &canvas, float k) {
  const int warm = 256 - int(148 * k), cold = 256 - int(108 * k);
  uint8_t *q = canvas.data();
  for (int i = 0; i < Pen::kWidth * Pen::kHeight; i++, q += 3) {
    q[0] = uint8_t(q[0] * warm >> 8);
    q[1] = uint8_t(q[1] * warm >> 8);
    q[2] = uint8_t(q[2] * cold >> 8);
  }
}

// Dust where a body lands. a: seconds since.
void dust(Pen &pen, float x, float a, float k) {
  if (a < 0 || a > 0.4f)
    return;
  const int part = fx::part256(0.5f * (1 - a / 0.4f));
  for (int i = 0; i < 5; i++)
    Pen::rows_of_disc(x + float(i - 2) * (3 + a * 16) * k, float(kGround - 1) - a * (i & 1 ? 9.0f : 4.5f), 1.6f * (1 - a * 2), [&](int y, int left, int right) {
      for (int px = left; px <= right; px++)
        pen.mix(px, y, {214, 190, 184}, part);
    });
}

// By the option's name, the one on the display in lower case; -1 for any other word.
int fighter_named(const std::string &wanted) {
  for (int i = 0; i < kFighters; i++) {
    std::string name = kCharacters[i].name;
    for (char &c : name)
      c = char(c | 32);
    if (wanted == name)
      return i;
  }
  return -1;
}

}  // namespace

FightersEffect::FightersEffect(const Params &params, const AssetPack &pack)
    : pictures_(pack),
      bars_(param_bool(params, "bars", true)),
      combos_(param_bool(params, "combos", true)),
      place_(-1),
      left_(fighter_named(param_text(params, "left"))),
      right_(fighter_named(param_text(params, "right"))) {
  const std::string wanted = param_text(params, "place");
  for (int i = 0; i < kPlaces; i++)
    if (wanted == kPlacesInTurn[i].name)
      place_ = i;
}

void FightersEffect::start(Canvas &canvas, Rng &rng) {
  seed_ = rng.next();
  number_ = UINT32_MAX;
}

// white: 256ths of a flash.
void FightersEffect::body_(Pen &pen, int side, const Seen &seen, int x, int white) const {
  const Figure &figure = pictures_.figure(match_.who[side]);
  int number = int(seen.pose);
  if (seen.between) {
    const uint16_t wanted = uint16_t(int(seen.before) * 256 + int(seen.pose));
    const Between *end = figure.betweens + figure.between_count;
    const Between *found = std::lower_bound(figure.betweens, end, wanted, [](const Between &b, uint16_t k) { return b.poses < k; });
    if (found != end && found->poses == wanted)
      number = found->sprite;
  }
  const Sprite &sprite = figure.sprites[number];
  const uint8_t *run = figure.runs + sprite.run;
  const int top = kGround + 1 - round(seen.height * kScale) + sprite.top, step = side ? -1 : 1;
  const int first = side ? x - sprite.left : x + sprite.left;
  for (int j = 0; j < sprite.h; j++) {
    const int y = top + j;
    const bool shown = y >= 0 && y < Pen::kHeight - 1;
    for (int i = 0; i < sprite.w;) {
      const uint8_t byte = *run++;
      const int count = byte >> 6 ? byte >> 6 : *run++, color = byte & 63;
      if (color && shown) {
        uint32_t c = figure.colors[color];
        if (white)
          c = fx::between(c, 0xffffff, white);
        int px = first + i * step;
        for (int n = 0; n < count; n++, px += step)
          if (px >= 0 && px < Pen::kWidth)
            fx::write(pen.row(y) + px * 3, c);
      }
      i += count;
    }
  }
}

void FightersEffect::health_(Pen &pen, float u) const {
  constexpr int kLong = 78;
  for (int side = 0; side < 2; side++) {
    int left = 100, was = 100;
    float when = -9;
    for (const Health &h : match_.health[side])
      if (u >= h.at)
        was = left, left = h.left, when = h.at;
    const int x = side ? 109 : 5;
    const auto bar = [&](float part, Rgb light, Rgb c) {
      const int wide = round(part * kLong / 100);
      pen.rect(side ? x : x + kLong - wide, 3, wide, 1, light);
      pen.rect(side ? x : x + kLong - wide, 4, wide, 1, c);
    };
    pen.rect(x - 2, 1, kLong + 4, 6, {12, 6, 22});
    pen.rect(x - 1, 2, kLong + 2, 4, {230, 224, 236});
    pen.rect(x, 3, kLong, 2, {92, 18, 38});
    bar(float(was) + float(left - was) * fx::ease((u - when - 0.3f) / 0.35f), {255, 170, 110}, {255, 120, 60});
    bar(float(left), left > 30 ? Rgb(255, 240, 130) : Rgb(255, 150, 110), left > 30 ? Rgb(250, 190, 30) : Rgb(236, 70, 40));
    const Character &figure = kCharacters[match_.who[side]];
    pen.outlined(figure.name, side ? 187 - Pen::text_width(figure.name) : 5, 9, figure.hue, {12, 6, 22});
    int won = u > match_.over + 2.2f && match_.winner == side;  // a mark for each round won, two to win the match
    for (int i = 0; i < round_; i++)
      won += card_.winners[i] == side;
    const int after = Pen::text_width(figure.name) + 4;
    for (int i = 0; i < 2; i++) {
      const int at = side ? 184 - after - i * 6 : 5 + after + i * 6;
      pen.rect(at - 1, 9, 5, 5, {12, 6, 22});
      pen.rect(at, 10, 3, 3, i < won ? Rgb(255, 214, 70) : Rgb(84, 62, 96));
    }
  }
}

void FightersEffect::words_(Pen &pen, float t, float u, int winner_x) const {
  const auto big = [&](const char *str, float since, Rgb c) {
    const int z = since < 0.1f && fx::text_width(str, 3) < 180 ? 3 : 2;
    word(pen, str, 96 - fx::text_width(str, z) / 2, 27 - z * 7 / 2, c, z);
  };
  if (combos_)
    for (const Chain &chain : match_.chains) {
      int count = 0;
      while (count < chain.count && chain.hits[count] <= u)
        count++;
      if (count < 2 || u > chain.hits[count - 1] + (count == chain.count ? 0.95f : 9.0f))
        continue;
      char str[12];
      std::snprintf(str, sizeof(str), "%d HITS", count);
      const float fresh = u - chain.hits[count - 1];
      const int late = round(9 * fx::clamp01(1 - (u - chain.hits[1]) / 0.12f));
      word(pen, str, chain.side ? 187 - fx::text_width(str) + late : 5 - late, fresh < 0.05f ? 17 : 18,
           fresh < 0.06f ? kWhite : count > 4 ? Rgb(255, 90, 60) : count > 2 ? Rgb(255, 190, 50) : kWhite, 1);
      break;
    }
  const float after = u - match_.over;
  if (t > 1 && t < 1.8f) {
    big(round_ == 2 ? "LAST ROUND" : round_ ? "ROUND 2" : "ROUND 1", t - 1, kWhite);
  } else if (t >= 1.85f && t < 2.5f) {
    big("BRAWL!", t - 1.85f, {255, 206, 50});
  } else if (after > 0.75f && after < 2) {
    big("K.O.", after - 0.75f, {255, 90, 50});
  } else if (after > 2.2f) {  // on the side the winner leaves free
    const Character &figure = kCharacters[match_.who[match_.winner]];
    char str[20];
    std::snprintf(str, sizeof(str), "%s WINS", figure.name);
    word(pen, str, (winner_x < 96 ? 146 : 46) - fx::text_width(str) / 2, 22, figure.hue, 1);
  }
}

void FightersEffect::render(Canvas &canvas, uint64_t now_ms, uint32_t, Rng &) {
  if (!pictures_) {
    canvas.clear();
    return;
  }
  const uint32_t number = uint32_t(now_ms / kMatchMs), into = uint32_t(now_ms % kMatchMs);
  const Card card = number == number_ ? card_ : card_of(seed_, number, left_, right_);
  const int round_now = fx::min(int(into / card.round_ms()), card.rounds - 1);
  if (number != number_ || round_now != round_) {
    match_.plan(seed_, number, round_now, card);
    number_ = number, round_ = round_now, card_ = card;
  }
  const float t = float(into - uint32_t(round_now) * card.round_ms()) / 1000.0f, lasts = float(card.round_ms()) / 1000.0f;
  const int where = place_ >= 0 ? place_ : int((number % kPlaces + seed_ % kPlaces) % kPlaces);
  const Place &place = kPlacesInTurn[where];
  Pen pen(canvas.data());
  const float u = match_.held(t);

  float middle = 0;  // the camera follows both, a little late
  for (int i = 0; i < 8; i++)
    middle += match_.seen(0, u - float(i) * 0.07f).x + match_.seen(1, u - float(i) * 0.07f).x;
  const Spark *last = nullptr;
  for (const Spark &s : match_.sparks)
    if (s.at <= u && s.hit != Hit::BLOCK)
      last = &s;
  const float since = last ? u - last->at : 99.0f;
  const int quick = int(now_ms / 33 & 1);
  const int shake = since < 0.14f ? (quick ? 1 : -1) * (last->hit == Hit::KNOCK_OUT ? 2 : 1) : 0;
  const int cam = fx::min(kRoam, fx::max(0, round(middle / 16 - 96) + shake));
  const auto on = [cam](float x) { return x - float(cam); };

  const View view{pen, canvas, now_ms, cam, pictures_.planes(where), since < 0.8f || u > match_.over};
  place.draw(view);
  for (const Shot &s : match_.specials) {
    const float v = u - s.from, in = fx::ease((v + kCast) / 0.2f), out = fx::ease((kFly + kStay - v) / 0.3f);
    if (v > -kCast && out > 0)
      dim(canvas, in < out ? in : out);
  }

  const Seen sides[2] = {match_.seen(0, u), match_.seen(1, u)};
  for (const Seen &s : sides) {
    const float wide = (s.pose == Pose::DOWN ? 19.0f : 12.0f) - s.height * 0.25f;
    for (int j = -1; j <= 1; j++) {
      const int r = round(wide * (j ? 0.72f : 1.0f));
      pen.veil(round(on(s.x)) - r, kGround + j, 2 * r, 1, place.shade, 154);
    }
  }
  for (int side = 0; side < 2; side++) {
    const Seen &s = sides[side];
    const float x = on(s.x);
    switch (s.move) {
      case Move::JUMP: dust(pen, x, s.since - 0.57f, 1); break;
      case Move::FALL: dust(pen, x, s.since - 0.56f, 1.8f); break;
      case Move::KNOCK: dust(pen, x, s.since - 0.4f, 1.6f); break;
      case Move::DROP: dust(pen, x, s.since - 0.33f, 1.6f); break;
      case Move::DASH: dust(pen, x - 6, s.since, 0.8f); break;
      default: break;
    }
    if (s.move == Move::DASH || s.move == Move::LEAP)  // the air behind a rush
      for (int i = 0; i < 9; i++) {
        const int y = kGround - 4 - i * 4 - round(s.height * kScale), back = side ? 1 : -1;
        const int length = 9 + int(fx::hash_xy(uint32_t(i), uint32_t(now_ms / 50)) % 15);
        for (int j = 0; j < length; j++)
          pen.mix(round(x) + back * (7 + j), y, kWhite, 128 * (length - j) / length);
      }
  }

  const int front = attacks(sides[0].move) && !attacks(sides[1].move) ? 0 : 1;  // who strikes is over the other
  for (int turn = 0; turn < 2; turn++) {
    const int side = turn ? front : 1 - front;
    const Seen &s = sides[side];
    const bool struck = last && (last->way > 0) == (side == 1);
    const int x = round(on(s.x)) + (struck && since < 0.02f ? (quick ? 1 : -1) : 0);
    body_(pen, side, s, x, struck && since < 0.05f ? 192 : 0);
    if (s.move == Move::GUARD || s.move == Move::GUARD_LOW) {
      float fresh = 9;
      for (const Spark &k : match_.sparks)
        if (k.hit == Hit::BLOCK && k.at <= u && (k.way > 0) == (side == 1))
          fresh = u - k.at;
      draw_guard(pen, canvas, match_.who[side], x, s.move == Move::GUARD_LOW, side ? -1 : 1, fx::clamp01(s.since / 0.07f), fx::clamp01(1 - fresh / 0.22f), now_ms);
    }
  }

  for (const Shot &s : match_.specials) {
    const float v = u - s.from;
    if (v >= -kCast && v <= kFly + kStay)
      draw_special(pen, canvas, match_.who[s.side], v, on(s.x0), on(s.x1), s.way, now_ms);
  }
  for (const Shot &s : match_.shots)
    if (u >= s.from && u < s.to)
      draw_thrown(pen, canvas, match_.who[s.side], on(s.x0 + (s.x1 - s.x0) * fx::divide(u - s.from, s.to - s.from)), float(kGround) - 33 * kScale, s.way, now_ms);
  for (const Spark &s : match_.sparks) {
    const float age = (u - s.at) / (s.hit == Hit::KNOCK_OUT ? 0.5f : 0.26f);
    if (age < 0 || age >= 1)
      continue;
    const bool block = s.hit == Hit::BLOCK;
    const float r = s.hit == Hit::KNOCK_OUT ? 13.0f : !block ? (s.stop > 0.1f ? 10.5f : 7.5f) : s.big ? 9.0f : 4.5f;
    draw_burst(pen, on(s.x), float(kGround) - s.high, age > 0 ? age : 0.15f, r, block ? Rgb(90, 180, 255) : Rgb(255, 176, 40), block ? 6 : 9);
  }
  if (place.front != nullptr)
    place.front(view);

  if (bars_)
    health_(pen, u);
  words_(pen, t, u, round(on(sides[match_.winner].x)));
  const float shut = t < 0.4f ? 1 - t / 0.4f : (t - lasts + 0.4f) / 0.4f;  // a shutter between two rounds
  if (shut > 0) {
    const int h = round(32 * shut);
    pen.rect(0, 0, Pen::kWidth, h, {10, 6, 20});
    pen.rect(0, Pen::kHeight - h, Pen::kWidth, h, {10, 6, 20});
  }
}

void register_fighters(Registry &registry) {
  registry.effects().add("fighters", [](const Params &params, Registry &types) {
    return std::unique_ptr<Effect>(new FightersEffect(params, types.assets().pack("fighters")));
  });
}

}  // namespace megazillo
