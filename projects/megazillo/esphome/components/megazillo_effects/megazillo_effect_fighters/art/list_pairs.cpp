// Lists the poses that follow each other, fighter by fighter, over many rounds: the pictures half way that
// generate.mjs bakes (pairs.txt). Built by hand, when the moves change:
//   g++ -std=c++17 -O2 -I. -I../../../../../../components/zilloscope art/list_pairs.cpp fighters_match.cpp <the core> -o list_pairs
// Prints "fighter from>to", by the number of the poses' enum when given no names.
#include <cstdio>
#include <map>
#include <tuple>

#include "../fighters_match.h"

using namespace megazillo::fighters;

int main(int argc, char **argv) {  // arguments: the names of the poses, in the order of Pose
  std::map<std::tuple<int, int, int>, int> seen;
  Match match;
  for (uint32_t n = 0; n < 3000; n++) {
    const Card card = card_of(n / 50 * 7919 + 1, n);
    for (int round = 0; round < card.rounds; round++) {
      match.plan(n / 50 * 7919 + 1, n, round, card);
      const float lasts = float(card.round_ms()) / 1000;
      for (float t = 0; t < lasts; t += 0.033f)
        for (int side = 0; side < 2; side++) {
          const Seen s = match.seen(side, match.held(t));
          if (s.between)
            seen[{match.who[side], int(s.before), int(s.pose)}]++;
        }
    }
  }
  for (const auto &entry : seen) {
    const auto [who, from, to] = entry.first;
    if (entry.second >= 6 && argc > kPoses)  // less often, nobody misses it
      std::printf("%d %s>%s\n", who, argv[1 + from], argv[1 + to]);
  }
}
