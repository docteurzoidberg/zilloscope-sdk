// The Zillominee's mirror_ball (../mirror_ball.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../mirror_ball.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("mirror_ball", 35 * 25, [] { return zillominee::MirrorBallEffect({}); });
  stateless("mirror_ball, slower", 35 * 25, [] { return zillominee::MirrorBallEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
