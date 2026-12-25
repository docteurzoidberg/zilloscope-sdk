// Megazillo's sweep (../sweep.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
// Sped up too: its time times `speed` passes 2^32 ms within the 30 days.
#include "../sweep.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(192, 64);
  stateless("sweep", 64 * 3, [] { return megazillo::SweepEffect({}); });
  stateless("sweep speed 4", 64 * 3, [] { return megazillo::SweepEffect({{"speed", "4"}}); });
  return stateless.failures() ? 1 : 0;
}
