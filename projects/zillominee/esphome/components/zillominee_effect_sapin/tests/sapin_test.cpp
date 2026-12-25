// The Zillominee's Christmas tree (../sapin.h): a frame drawn alone, at any time, is the one drawn after all the
// frames before it.
#include "../sapin.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("sapin", 35 * 25, [] { return zillominee::SapinEffect({}); });
  return stateless.failures() ? 1 : 0;
}
