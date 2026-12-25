// The Zillominee's aurora (../aurora.h): a frame drawn alone, at any time, is the one drawn after all the frames
// before it.
#include "../aurora.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("aurora", 35 * 25, [] { return zillominee::AuroraEffect({}); });
  return stateless.failures() ? 1 : 0;
}
