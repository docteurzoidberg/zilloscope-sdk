// The Zillominee's bricks (../bricks.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it, in each of its styles. Sped up too: its time times `speed` passes 2^32 ms within the 30 days.
#include "../bricks.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("bricks", 35, [] { return zillominee::BricksEffect({}); });
  stateless("bricks duel", 35, [] { return zillominee::BricksEffect({{"style", "duel"}}); });
  stateless("bricks pictures", 35, [] { return zillominee::BricksEffect({{"style", "pictures"}}); });
  stateless("bricks pictures speed 4", 35, [] {
    return zillominee::BricksEffect({{"style", "pictures"}, {"speed", "4"}});
  });
  return stateless.failures() ? 1 : 0;
}
