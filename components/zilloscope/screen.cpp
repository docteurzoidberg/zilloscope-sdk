#include "screen.h"

namespace zilloscope {

namespace {
const char *const kSlotNames[] = {"splash", "waiting", "ota", "stream_waiting", "stream_remote",
                                  "offline", "transfer", "unavailable"};
static_assert(sizeof(kSlotNames) / sizeof(kSlotNames[0]) == size_t(Slot::COUNT), "one name per slot");
}  // namespace

const char *slot_name(Slot slot) { return slot < Slot::COUNT ? kSlotNames[size_t(slot)] : "unknown"; }

bool slot_from_name(const std::string &name, Slot &slot) {
  for (size_t i = 0; i < size_t(Slot::COUNT); i++)
    if (name == kSlotNames[i]) {
      slot = Slot(i);
      return true;
    }
  return false;
}

}  // namespace zilloscope
