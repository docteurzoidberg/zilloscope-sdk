// The Zillominee's cork (../cork.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../cork.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("cork", 35 * 25, [] { return zillominee::CorkEffect({}); });
  stateless("cork, slower", 35 * 25, [] { return zillominee::CorkEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
