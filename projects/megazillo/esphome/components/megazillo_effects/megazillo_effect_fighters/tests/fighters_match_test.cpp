// The matches of the fighters effect: each round ends in time and its winner is not left standing for long, its movements
// follow each other without a hole, nobody leaves the ground or goes through the other, every blow lands on its full pose,
// never the same fighter on both sides, each fighter and each side win as often, and a frame drawn alone is the one
// played, in every place.
#include <cmath>
#include <cstdio>

#include "asset_file.h"
#include "stateless_effect.h"
#include "../fighters.h"

using namespace megazillo;
using namespace megazillo::fighters;

namespace {
int failures = 0;
void check(bool ok, const char *what, int match) {
  if (ok)
    return;
  failures++;
  std::printf("FAIL match %d: %s\n", match, what);
}
}  // namespace

int main() {
  constexpr int kMatches = 1800;
  int played[kFighters] = {}, wins[kFighters] = {}, sides[2] = {0, 0}, blocks = 0, blows = 0, rounds = 0, threes = 0;
  float least = 99, most = 0;
  Match match;
  for (int n = 0; n < kMatches; n++) {
    const uint32_t seed = 0x1234567u + uint32_t(n / 60) * 7919u;
    const Card card = card_of(seed, uint32_t(n));
    check(card.who[0] != card.who[1], "the same fighter on both sides", n);
    int taken[2] = {0, 0};
    for (int i = 0; i < card.rounds; i++) {
      taken[card.winners[i]]++;
      check(i == card.rounds - 1 || (taken[0] < 2 && taken[1] < 2), "a round too many", n);
    }
    check(taken[0] == 2 || taken[1] == 2, "nobody wins two rounds", n);
    const int champion = taken[0] == 2 ? 0 : 1;
    played[card.who[0]]++, played[card.who[1]]++, wins[card.who[champion]]++, sides[champion]++;
    threes += card.rounds == 3;
    for (int round = 0; round < card.rounds; round++, rounds++) {
      match.plan(seed, uint32_t(n), round, card);
      const float lasts = float(card.round_ms()) / 1000;
      check(match.over < lasts, "no knock-out in time", n);
      if (match.over >= lasts)
        continue;
      check(match.winner == card.winners[round] && match.health[1 - match.winner].back().left == 0, "the wrong one falls", n);
      check(match.health[match.winner].back().left > 0, "the winner has fallen", n);
      for (const auto &track : match.moves)
        for (size_t i = 0; i < track.size(); i++) {
          check(track[i].x1 > 10 && track[i].x1 < 310, "off the ground", n);
          check(i == 0 || std::fabs(track[i].from - track[i - 1].to) < 1e-3f, "a hole between two movements", n);
        }
      for (const Spark &spark : match.sparks)
        blocks += spark.hit == Hit::BLOCK;
      for (const Chain &chain : match.chains) {
        blows += chain.count;
        for (int i = 0; i < chain.count; i++) {
          const Seen s = match.seen(chain.side, chain.hits[i]);
          if (s.move >= Move::JAB && s.move <= Move::LEAP)
            check(!s.between && (s.pose == Pose::JAB_B || s.pose == Pose::KICK_B || s.pose == Pose::LOW_B || s.pose == Pose::UP_B), "a blow that is not out", n);
        }
      }
      float t = 0;
      while (match.held(t) < match.over + 2.2f)
        t += 0.033f;
      least = std::fmin(least, lasts - t), most = std::fmax(most, lasts - t);
      for (t = 2.5f; t < match.over; t += 0.1f)
        check(match.seen(1, t).x - match.seen(0, t).x > 9, "one goes through the other", n);
    }
  }
  check(least > 1.5f, "the name of the winner is not shown long enough", -1);
  check(most < 11, "the winner stands for too long", -1);
  for (int i = 0; i < kFighters; i++) {
    std::printf("%s %d of %d  ", kCharacters[i].name, wins[i], played[i]);
    check(played[i] == kMatches / 3, "a fighter plays more than another", -1);
    check(wins[i] > played[i] * 42 / 100 && wins[i] < played[i] * 58 / 100, "a fighter wins too often, or too rarely", -1);
  }
  std::printf("\nsides %d / %d, %d matches of three rounds in %d; %.1f blows and %.1f guards a round; the winner's name shown %.1f to %.1f s\n",
              sides[0], sides[1], threes, kMatches, double(blows) / rounds, double(blocks) / rounds, least, most);
  check(sides[0] > kMatches * 42 / 100 && sides[1] > kMatches * 42 / 100, "one side wins too often", -1);

  for (int i = 0; i < kFighters; i++)
    for (int j = 0; j < kFighters; j++)
      if (i != j) {
        const Card card = card_of(5, uint32_t(i * 7 + j), i, j), left = card_of(5, uint32_t(i * 7 + j), i), right = card_of(5, uint32_t(i * 7 + j), -1, j);
        check(card.who[0] == i && card.who[1] == j, "not the fighters asked for", -1);
        check(left.who[0] == i && left.who[1] != i && right.who[1] == j && right.who[0] != j, "not the fighter asked for", -1);
      }

  const zilloscope_test::AssetFile file(ZS_COMPONENT_DIR "/fighters.zsp");
  check(bool(Pictures(file.pack())), "the pack has not every picture", -1);
  check(!Pictures(zilloscope::AssetPack()), "pictures without a pack", -1);
  zilloscope_test::StatelessCheck alone(192, 64);
  for (const Place &place : kPlacesInTurn)
    alone(std::string("fighters, ") + place.name, 1000, [&] { return FightersEffect(zilloscope::Params{{"place", place.name}}, file.pack()); });
  return failures + alone.failures() ? 1 : 0;
}
