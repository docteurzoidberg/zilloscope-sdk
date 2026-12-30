// The Zillominee's fireworks (../fireworks.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../fireworks.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("fireworks", 35 * 25, [] { return zillominee::FireworksEffect({}); });
  stateless("fireworks, slower", 35 * 25, [] { return zillominee::FireworksEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
