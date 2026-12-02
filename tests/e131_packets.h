#pragma once
// E1.31 data packets for the native tests (ANSI E1.31-2025, 4.1).
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../components/zilloscope/e131.h"

namespace zilloscope_test {

struct PacketSpec {
  uint16_t universe{1};
  std::vector<uint8_t> values;  // DMX values, start code excluded
  uint8_t cid[zilloscope::kE131CidSize]{};
  uint8_t priority{100};
  uint8_t sequence{0};
  uint8_t options{0};
  int count_override{-1};  // property value count written in the packet, start code included
  uint8_t start_code{0};
  std::string name{"test"};  // the source name: at most 63 bytes are written, cut on a character's boundary
};

inline void put16(std::vector<uint8_t> &p, size_t at, uint16_t v) {
  p[at] = uint8_t(v >> 8);
  p[at + 1] = uint8_t(v);
}
inline void put32(std::vector<uint8_t> &p, size_t at, uint32_t v) {
  for (int i = 0; i < 4; i++)
    p[at + i] = uint8_t(v >> (24 - 8 * i));
}

// An E1.31 data packet (ANSI E1.31-2025, 4.1).
inline std::vector<uint8_t> build_packet(const PacketSpec &s) {
  const size_t count = s.values.size() + 1;
  std::vector<uint8_t> p(125 + count, 0);
  put16(p, 0, 0x0010);  // preamble size
  static const char kAcn[12] = {'A', 'S', 'C', '-', 'E', '1', '.', '1', '7', 0, 0, 0};
  std::memcpy(&p[4], kAcn, sizeof(kAcn));
  put16(p, 16, uint16_t(0x7000 | (p.size() - 16)));
  put32(p, 18, 4);  // VECTOR_ROOT_E131_DATA
  std::memcpy(&p[22], s.cid, sizeof(s.cid));
  put16(p, 38, uint16_t(0x7000 | (p.size() - 38)));
  put32(p, 40, 2);  // VECTOR_E131_DATA_PACKET
  size_t name = std::min<size_t>(s.name.size(), zilloscope::kE131SourceNameSize - 1);
  while (name > 0 && name < s.name.size() && (uint8_t(s.name[name]) & 0xC0) == 0x80)
    name--;  // not inside a character
  std::memcpy(&p[44], s.name.data(), name);
  p[108] = s.priority;
  p[111] = s.sequence;
  p[112] = s.options;
  put16(p, 113, s.universe);
  put16(p, 115, uint16_t(0x7000 | (p.size() - 115)));
  p[117] = 2;     // VECTOR_DMP_SET_PROPERTY
  p[118] = 0xa1;  // address and data type
  put16(p, 121, 1);  // address increment
  put16(p, 123, uint16_t(s.count_override >= 0 ? s.count_override : int(count)));
  p[125] = s.start_code;
  std::copy(s.values.begin(), s.values.end(), p.begin() + 126);
  return p;
}

}  // namespace zilloscope_test
