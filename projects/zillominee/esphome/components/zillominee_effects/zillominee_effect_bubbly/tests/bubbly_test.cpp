// The Zillominee's bubbly (../bubbly.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../bubbly.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("bubbly", 35 * 25, [] { return zillominee::BubblyEffect({}); });
  stateless("bubbly, slower", 35 * 25, [] { return zillominee::BubblyEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
