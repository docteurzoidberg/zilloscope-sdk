// The Zillominee's dancefloor (../dancefloor.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../dancefloor.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("dancefloor", 35 * 25, [] { return zillominee::DancefloorEffect({}); });
  stateless("dancefloor, slower", 35 * 25, [] { return zillominee::DancefloorEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
