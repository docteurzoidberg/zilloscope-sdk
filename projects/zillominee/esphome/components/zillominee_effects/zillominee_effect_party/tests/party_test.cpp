// The Zillominee's party (../party.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../party.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("party", 35 * 25, [] { return zillominee::PartyEffect({}); });
  stateless("party, slower", 35 * 25, [] { return zillominee::PartyEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
