// The matches of the fighters effect: each ends in time, its movements follow each other without a hole, nobody leaves the
// quay or goes through the other, every blow lands on its full pose, both sides win as often, and a frame drawn alone is
// the one played.
#include <cmath>
#include <cstdio>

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
  constexpr int kMatches = 1000;
  int wins[2] = {0, 0}, sides[2] = {0, 0}, chains[8] = {}, blows = 0;
  float first = 99, last = 0, latest = 0;
  Match match;
  for (int n = 0; n < kMatches; n++) {
    match.plan(0x1234567u + uint32_t(n) * 7919u, uint32_t(n));
    check(match.over < 33, "no knock-out in time", n);
    check(match.who[0] != match.who[1], "the same fighter on both sides", n);
    check(match.health[1 - match.winner].back().left == 0, "the loser still stands", n);
    first = std::fmin(first, match.over), last = std::fmax(last, match.over);
    wins[match.who[match.winner]]++, sides[match.winner]++;
    for (const auto &track : match.moves)
      for (size_t i = 0; i < track.size(); i++) {
        check(track[i].x1 > 10 && track[i].x1 < 310, "off the quay", n);
        check(i == 0 || std::fabs(track[i].from - track[i - 1].to) < 1e-3f, "a hole between two movements", n);
      }
    for (const Chain &chain : match.chains) {
      chains[chain.count]++, blows += chain.count;
      for (int i = 0; i < chain.count; i++) {
        const Seen s = match.seen(chain.side, chain.hits[i]);
        if (s.move >= Move::JAB && s.move <= Move::LEAP)
          check(!s.between && (s.pose == Pose::JAB_B || s.pose == Pose::KICK_B || s.pose == Pose::LOW_B || s.pose == Pose::UP_B), "a blow that is not out", n);
      }
    }
    float t = 0;
    while (match.held(t) < match.over + 2.5f)
      t += 0.033f;
    latest = std::fmax(latest, t);
    for (t = 2.5f; t < match.over; t += 0.1f)
      check(match.seen(1, t).x - match.seen(0, t).x > 9, "one goes through the other", n);
  }
  check(latest < 35, "the end of a match is cut", -1);
  check(wins[0] > kMatches * 42 / 100 && wins[1] > kMatches * 42 / 100, "one fighter wins too often", -1);
  check(sides[0] > kMatches * 42 / 100 && sides[1] > kMatches * 42 / 100, "one side wins too often", -1);
  std::printf("knock-outs from %.1f to %.1f s, the name of the winner shown by %.1f; wins %d / %d, sides %d / %d, blows %.1f a match\n",
              first, last, latest, wins[0], wins[1], sides[0], sides[1], double(blows) / kMatches);
  std::printf("chains of 1 to 6:");
  for (int i = 1; i < 7; i++)
    std::printf(" %d", chains[i]);
  std::printf("\n");

  zilloscope_test::StatelessCheck alone(192, 64);
  alone("fighters", 1000, [] { return FightersEffect(zilloscope::Params{}); });
  return failures + alone.failures() ? 1 : 0;
}
