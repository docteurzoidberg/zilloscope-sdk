// The Zillominee's warp (../warp.h): a frame drawn alone, at any time, is the one drawn after all the frames before
// it, with each of its options.
#include "../warp.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("warp", 35, [] { return zillominee::WarpEffect({}); });
  stateless("warp tunnel colors", 35, [] {
    return zillominee::WarpEffect({{"hud", "false"}, {"tunnel", "true"}, {"colors", "true"}});
  });
  return stateless.failures() ? 1 : 0;
}
