// The Zillominee's conga (../conga.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../conga.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("conga", 35 * 25, [] { return zillominee::CongaEffect({}); });
  stateless("conga, slower", 35 * 25, [] { return zillominee::CongaEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
