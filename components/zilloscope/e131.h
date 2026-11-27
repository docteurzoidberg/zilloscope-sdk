#pragma once
// E1.31 (sACN) for the stream mode: packets checked as by ESPHome's e131 component (e131_packet.cpp, with the
// stricter length checks of esphome/esphome#23329) and placed as by its e131 light effect
// (e131_addressable_light_effect.cpp, RGB): 170 lights per universe from the first universe, in light index order
// (index = y * width + x). Used by the device, whose binding receives E1.31 itself, and by the simulator
// (docs/history/PLAN-SIM.md, "Flux E1.31"). Source arbitration: e131_arbiter.h.
#include <cstddef>
#include <cstdint>

namespace zilloscope {

constexpr uint16_t kE131Port = 5568;
constexpr int kE131LightsPerUniverse = 170;  // 512 values / 3 channels
constexpr size_t kE131CidSize = 16;
constexpr size_t kE131SourceNameSize = 64;
// Framing layer options (ANSI E1.31-2025, 6.2.6).
constexpr uint8_t kE131OptionPreviewData = 0x80;
constexpr uint8_t kE131OptionStreamTerminated = 0x40;

struct E131Data {
  uint16_t universe{0};
  const uint8_t *values{nullptr};       // DMX values, start code excluded
  uint16_t count{0};                    // number of values
  const uint8_t *cid{nullptr};          // kE131CidSize bytes: the sender's identity
  const uint8_t *source_name{nullptr};  // kE131SourceNameSize bytes, UTF-8, NUL-terminated or not
  uint8_t priority{0};
  uint8_t sequence{0};
  uint8_t options{0};
};

// Checks a UDP payload; false if it is not an E1.31 data packet, or if it announces no value or more values than
// it carries. The pointers of `out` point into `packet`.
bool parse_e131(const uint8_t *packet, size_t length, E131Data &out);
// Universes needed by `lights` RGB lights.
int e131_universe_count(int lights);
// Copies the lights of `data` into `rgb` (`lights` lights, 3 bytes each). With `blank_rest`, the lights of the
// universe that `data` does not carry are set to black (a source taking over must not leave the previous source's
// colours). False if the universe is not ours.
bool apply_e131_rgb(const E131Data &data, uint16_t first_universe, uint8_t *rgb, int lights,
                    bool blank_rest = false);

}  // namespace zilloscope
