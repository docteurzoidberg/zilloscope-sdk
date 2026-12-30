// The Zillominee's dj (../dj.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../dj.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("dj", 35 * 25, [] { return zillominee::DjEffect({}); });
  stateless("dj, slower", 35 * 25, [] { return zillominee::DjEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
