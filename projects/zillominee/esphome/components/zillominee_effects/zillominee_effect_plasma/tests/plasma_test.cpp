// The Zillominee's plasma (../plasma.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it, in each of its styles.
#include "../plasma.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("plasma megazillo", 35 * 25, [] { return zillominee::PlasmaEffect({}); });
  stateless("plasma rainbow", 35 * 25, [] { return zillominee::PlasmaEffect({{"style", "rainbow"}}); });
  stateless("plasma lava", 35 * 25, [] { return zillominee::PlasmaEffect({{"style", "lava"}}); });
  stateless("plasma neon", 35 * 3, [] { return zillominee::PlasmaEffect({{"style", "neon"}}); });
  return stateless.failures() ? 1 : 0;
}
