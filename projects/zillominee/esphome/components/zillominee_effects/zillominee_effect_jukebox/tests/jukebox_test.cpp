// The Zillominee's jukebox (../jukebox.h): a frame drawn alone, at any time, is the one drawn after all the frames before it.
#include "../jukebox.h"
#include "stateless_effect.h"

int main() {
  zilloscope_test::StatelessCheck stateless(35, 25);
  stateless("jukebox", 35 * 25, [] { return zillominee::JukeboxEffect({}); });
  stateless("jukebox, slower", 35 * 25, [] { return zillominee::JukeboxEffect({{"speed", "0.5"}}); });
  return stateless.failures() ? 1 : 0;
}
