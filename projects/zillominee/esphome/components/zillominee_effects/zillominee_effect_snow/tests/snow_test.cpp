// The Zillominee's snow (../snow.h): a frame drawn alone, at any time, is the one drawn after all the frames before
// it.
#include "../snow.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("snow", 35 * 25, [] { return zillominee::SnowEffect({}); });
  return stateless.failures() ? 1 : 0;
}
