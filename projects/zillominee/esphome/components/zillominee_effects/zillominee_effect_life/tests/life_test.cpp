// The Zillominee's life (../life.h): a frame drawn alone, at any time, is the one drawn after all the frames before
// it, in each of its styles. Sped up too: its time times `speed` passes 2^32 ms within the 30 days.
#include "../life.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("life", 35, [] { return zillominee::LifeEffect({}); });
  stateless("life mandala", 35, [] { return zillominee::LifeEffect({{"style", "mandala"}}); });
  stateless("life machines", 35, [] { return zillominee::LifeEffect({{"style", "machines"}}); });
  stateless("life speed 4", 35, [] { return zillominee::LifeEffect({{"speed", "4"}}); });
  return stateless.failures() ? 1 : 0;
}
