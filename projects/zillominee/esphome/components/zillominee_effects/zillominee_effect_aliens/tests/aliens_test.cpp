// The Zillominee's aliens (../aliens.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it. Sped up too: its time times `speed` passes 2^32 ms within the 30 days.
#include "../aliens.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("aliens", 35 * 25, [] { return zillominee::AliensEffect({}); });
  stateless("aliens speed 4", 35 * 25, [] { return zillominee::AliensEffect({{"speed", "4"}}); });
  return stateless.failures() ? 1 : 0;
}
