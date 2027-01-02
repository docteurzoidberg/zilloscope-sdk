#include "display_state.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace zilloscope {

namespace {

// The fields, in their order (display_state.h; web/common/display-state.ts names the same).
enum Field : size_t {
  VERSION,
  PROJECT,
  WIDTH,
  HEIGHT,
  FINGERPRINT,
  AT,
  STATE,
  SINCE,
  MODE,
  EFFECT,
  EFFECT_SINCE,
  NOTIFICATION_TYPE,
  NOTIFICATION_SINCE,
  NOTIFICATION_TIMEOUT,
  BRIGHTNESS,
  SEED,
  LIVE,   // optional from here
  CLOCK,
  SHIFT,
  UTC_OFFSET,
  CAPABILITIES,
  SETUP,
  ITEM,
  ASSET,
  TRANSFER,
  COUNT,
};
constexpr char kVersion[] = "2";

std::vector<std::string> split(const std::string &text, char separator) {
  std::vector<std::string> parts;
  size_t start = 0;
  for (;;) {
    const size_t end = text.find(separator, start);
    parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
    if (end == std::string::npos)
      return parts;
    start = end + 1;
  }
}

uint32_t number(const std::string &text, int base = 10) { return uint32_t(std::strtoul(text.c_str(), nullptr, base)); }

}  // namespace

bool valid_item_name(const std::string &name) {
  if (name.empty() || name.size() > kMaxItemName || name == kStreamMode || name == kNoEffect)
    return false;
  for (char c : name)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
      return false;
  return true;
}

std::string encode_display_state(const DisplayState &s) {
  char seed[9];
  static const char kHex[] = "0123456789abcdef";
  for (int i = 0; i < 8; i++)
    seed[i] = kHex[(s.seed >> (28 - 4 * i)) & 0xF];
  seed[8] = '\0';
  std::string out;
  out.reserve(kMaxDisplayState);
  auto field = [&out](const std::string &value) {
    out += ';';
    out += value;
  };
  out = kVersion;
  field(s.project);
  field(std::to_string(s.width));
  field(std::to_string(s.height));
  field(s.fingerprint);
  field(std::to_string(s.at));
  field(s.state);
  field(std::to_string(s.since));
  field(s.mode);
  field(s.effect);
  field(std::to_string(s.effect_since));
  field(std::to_string(s.notification_type));
  field(std::to_string(s.notification_since));
  field(std::to_string(s.notification_timeout_ms));
  field(std::to_string(s.brightness));
  field(seed);
  field(s.live ? "1" : "0");
  field(s.clock ? "1" : "0");
  field(std::to_string(s.shift));
  field(std::to_string(s.utc_offset));
  char capabilities[9];
  std::snprintf(capabilities, sizeof(capabilities), "%x", unsigned(s.capabilities));
  field(capabilities);
  field(s.setup_extension.empty() ? std::string() : s.setup_extension + ":" + std::to_string(s.setup_step));
  // Hexadecimal: the longest display state stays within kMaxDisplayState
  const ItemChoice none;
  if (s.item == none) {
    field("");
  } else {
    char item[40], from[12] = "";
    if (s.item.from >= 0)
      std::snprintf(from, sizeof(from), "%x", unsigned(s.item.from));
    std::snprintf(item, sizeof(item), "%x:%s:%x:%c", unsigned(s.item.item < 0 ? 0 : s.item.item), from,
                  unsigned(s.item.since_step), s.item.rotate ? '1' : '0');
    field(item);
  }
  field(s.asset != 0 ? std::to_string(s.asset) : std::string());
  if (s.transfer.shown) {  // no field without one: the longest state has no room for its separator
    char transfer[32];
    std::snprintf(transfer, sizeof(transfer), "%x:%x:%x:%x:", unsigned(s.transfer.since), unsigned(s.transfer.phase),
                  unsigned(s.transfer.percent), unsigned(s.transfer.kilobytes));
    field(transfer + s.transfer.name);
  }
  return out;
}

bool decode_display_state(const std::string &text, DisplayState &s) {
  const std::vector<std::string> f = split(text, ';');
  if (f.size() < LIVE || f[VERSION] != kVersion)
    return false;
  s.project = f[PROJECT];
  s.width = uint16_t(number(f[WIDTH]));
  s.height = uint16_t(number(f[HEIGHT]));
  s.fingerprint = f[FINGERPRINT];
  s.at = number(f[AT]);
  s.state = f[STATE];
  s.since = number(f[SINCE]);
  s.mode = f[MODE];
  s.effect = f[EFFECT];
  s.effect_since = number(f[EFFECT_SINCE]);
  s.notification_type = std::atoi(f[NOTIFICATION_TYPE].c_str());
  s.notification_since = number(f[NOTIFICATION_SINCE]);
  s.notification_timeout_ms = number(f[NOTIFICATION_TIMEOUT]);
  s.brightness = uint8_t(number(f[BRIGHTNESS]));
  s.seed = number(f[SEED], 16);
  s.live = f.size() <= LIVE || f[LIVE] == "1";
  s.clock = f.size() <= CLOCK || f[CLOCK] == "1";
  s.shift = f.size() > SHIFT ? number(f[SHIFT]) : 0;
  s.utc_offset_known = f.size() > UTC_OFFSET && !f[UTC_OFFSET].empty();
  s.utc_offset = s.utc_offset_known ? int16_t(std::atoi(f[UTC_OFFSET].c_str())) : 0;
  s.capabilities = f.size() > CAPABILITIES ? number(f[CAPABILITIES], 16) : 0;
  s.setup_extension.clear();
  s.setup_step = 0;
  if (f.size() > SETUP) {
    const size_t colon = f[SETUP].find(':');
    if (colon != std::string::npos && colon > 0) {
      s.setup_extension = f[SETUP].substr(0, colon);
      s.setup_step = number(f[SETUP].substr(colon + 1));
    }
  }
  s.item = ItemChoice();
  if (f.size() > ITEM) {
    const std::vector<std::string> parts = split(f[ITEM], ':');
    if (parts.size() == 4) {
      s.item.item = int(number(parts[0], 16));
      s.item.from = parts[1].empty() ? -1 : int(number(parts[1], 16));
      s.item.since_step = number(parts[2], 16);
      s.item.rotate = parts[3] != "0";
    }
  }
  s.asset = f.size() > ASSET ? uint8_t(number(f[ASSET])) : 0;
  s.transfer = ShownTransfer();
  if (f.size() > TRANSFER) {
    const std::vector<std::string> parts = split(f[TRANSFER], ':');
    if (parts.size() == 5) {
      s.transfer.shown = true;
      s.transfer.since = number(parts[0], 16);
      s.transfer.phase = TransferPhase(std::min(number(parts[1], 16), uint32_t(TransferPhase::FAILED)));
      s.transfer.percent = uint8_t(std::min(number(parts[2], 16), uint32_t(100)));
      s.transfer.kilobytes = number(parts[3], 16);
      s.transfer.name = parts[4];
    }
  }
  return true;
}

}  // namespace zilloscope
