// The Zillominee's aquarium (../aquarium.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it. Sped up too: its time times `speed` passes 2^32 ms within the 30 days.
#include "../aquarium.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("aquarium", 35 * 25, [] { return zillominee::AquariumEffect({}); });
  stateless("aquarium speed 1.5", 35 * 25, [] { return zillominee::AquariumEffect({{"speed", "1.5"}}); });
  return stateless.failures() ? 1 : 0;
}
