// The Zillominee's sunset (../sunset.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it, with each of its options.
#include "../sunset.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("sunset", 35 * 25, [] { return zillominee::SunsetEffect({}); });
  stateless("sunset cycle city sea", 35 * 25, [] {
    return zillominee::SunsetEffect({{"cycle", "true"}, {"background", "city"}, {"foreground", "sea"}});
  });
  return stateless.failures() ? 1 : 0;
}
