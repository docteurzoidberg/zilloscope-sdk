// Native tests of the shared E1.31 code: packet checks, placement, and the arbitration scenarios shared with the
// relay (tests/e131-arbitration/*.txt, format in its README.md). Usage: e131_test <scenario directory>.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../components/zilloscope/e131.h"
#include "../components/zilloscope/e131_arbiter.h"
#include "e131_packets.h"

using zilloscope::E131Arbiter;
using zilloscope::E131Data;
using zilloscope::E131Decision;
using zilloscope_test::build_packet;
using zilloscope_test::PacketSpec;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

void test_parse() {
  PacketSpec s;
  s.universe = 7;
  s.values = {1, 2, 3, 4, 5, 6};
  s.cid[15] = 0x2a;
  s.priority = 150;
  s.sequence = 9;
  s.options = zilloscope::kE131OptionStreamTerminated;
  auto p = build_packet(s);
  E131Data d;
  check(zilloscope::parse_e131(p.data(), p.size(), d), "parse: a valid packet");
  check(d.universe == 7 && d.count == 6 && d.values[0] == 1 && d.values[5] == 6, "parse: universe and values");
  check(d.cid[15] == 0x2a && d.priority == 150 && d.sequence == 9 &&
            d.options == zilloscope::kE131OptionStreamTerminated,
        "parse: framing layer");
  check(std::strncmp(reinterpret_cast<const char *>(d.source_name), "test", 5) == 0, "parse: source name");

  PacketSpec beyond = s;
  beyond.count_override = 100;  // announces more values than the datagram carries
  p = build_packet(beyond);
  check(!zilloscope::parse_e131(p.data(), p.size(), d), "parse: count beyond the datagram is rejected");
  PacketSpec none = s;
  none.count_override = 0;
  p = build_packet(none);
  check(!zilloscope::parse_e131(p.data(), p.size(), d), "parse: no property value is rejected");
  PacketSpec too_many = s;
  too_many.values.assign(600, 1);
  p = build_packet(too_many);
  check(!zilloscope::parse_e131(p.data(), p.size(), d), "parse: more than 513 values is rejected");
  PacketSpec dd = s;
  dd.start_code = 0xdd;  // per-address priority, out of scope
  p = build_packet(dd);
  check(!zilloscope::parse_e131(p.data(), p.size(), d), "parse: start code 0xDD is rejected");
  p = build_packet(s);
  p[40 + 3] = 3;  // not a data packet (universe discovery or synchronization)
  check(!zilloscope::parse_e131(p.data(), p.size(), d), "parse: another framing vector is rejected");
  p = build_packet(s);
  check(!zilloscope::parse_e131(p.data(), 126, d), "parse: a datagram cut before the values is rejected");
}

void test_apply() {
  const int lights = 192 * 64;
  std::vector<uint8_t> rgb(size_t(lights) * 3, 0x55);
  PacketSpec s;
  s.universe = 2;
  s.values = {10, 20, 30, 40, 50, 60, 70};  // 2 lights and a stray value
  auto p = build_packet(s);
  E131Data d;
  zilloscope::parse_e131(p.data(), p.size(), d);
  check(zilloscope::apply_e131_rgb(d, 1, rgb.data(), lights), "apply: our universe");
  check(rgb[170 * 3] == 10 && rgb[171 * 3 + 2] == 60 && rgb[172 * 3] == 0x55, "apply: 2 lights, the rest kept");
  check(zilloscope::apply_e131_rgb(d, 1, rgb.data(), lights, true), "apply: blank_rest");
  check(rgb[172 * 3] == 0 && rgb[339 * 3 + 2] == 0 && rgb[340 * 3] == 0x55 && rgb[169 * 3] == 0x55,
        "apply: blank_rest blanks the rest of the universe only");
  s.universe = 74;  // 73 universes for 12 288 lights
  p = build_packet(s);
  zilloscope::parse_e131(p.data(), p.size(), d);
  check(!zilloscope::apply_e131_rgb(d, 1, rgb.data(), lights), "apply: universe 74 is not ours");
  s.universe = 73;  // the last universe carries 48 lights
  s.values.assign(510, 7);
  p = build_packet(s);
  zilloscope::parse_e131(p.data(), p.size(), d);
  std::fill(rgb.begin(), rgb.end(), 0x55);
  check(zilloscope::apply_e131_rgb(d, 1, rgb.data(), lights, true), "apply: the last universe");
  check(rgb[size_t(lights) * 3 - 1] == 7 && rgb[size_t(72 * 170) * 3 - 1] == 0x55, "apply: last universe, 48 lights");
}

// Sequence counters: jumps count missing packets, older packets count late, terminated and other sources neither.
void test_counts() {
  E131Arbiter arbiter;
  arbiter.configure(1, 2);
  auto decide = [&](uint16_t universe, uint8_t sequence, uint8_t cid_byte, uint32_t now_ms, uint8_t options = 0) {
    PacketSpec s;
    s.universe = universe;
    s.values = {1, 2, 3};
    s.cid[15] = cid_byte;
    s.sequence = sequence;
    s.options = options;
    const auto p = build_packet(s);
    E131Data d;
    zilloscope::parse_e131(p.data(), p.size(), d);
    return arbiter.decide(d, now_ms);
  };
  decide(1, 10, 1, 0);  // takeover
  decide(1, 11, 1, 10);
  decide(1, 14, 1, 20);  // 12 and 13 missing
  check(arbiter.counts().missing == 2 && arbiter.counts().late == 0, "counts: a jump of 3 counts 2 missing");
  check(decide(1, 13, 1, 30) == E131Decision::kIgnore && arbiter.counts().late == 1, "counts: an older packet is late");
  decide(2, 250, 1, 40);
  decide(2, 2, 1, 50);  // 251 to 1 missing, across the wrap
  check(arbiter.counts().missing == 2 + 7, "counts: per universe, across the wrap");
  decide(1, 40, 2, 60);  // another source, kept out (same priority, higher CID): not counted
  decide(1, 15, 1, 70, zilloscope::kE131OptionStreamTerminated);
  check(arbiter.counts().missing == 9 && arbiter.counts().late == 1, "counts: other sources and the end not counted");
  arbiter.reset();
  check(arbiter.counts().missing == 9, "counts: kept by reset()");
  arbiter.configure(1, 2);
  check(arbiter.counts().missing == 0 && arbiter.counts().late == 0, "counts: cleared by configure()");
}

bool parse_cid(const std::string &hex, uint8_t *cid) {
  if (hex.size() != 2 * zilloscope::kE131CidSize)
    return false;
  for (size_t i = 0; i < zilloscope::kE131CidSize; i++)
    cid[i] = uint8_t(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
  return true;
}

const char *decision_name(E131Decision d) {
  switch (d) {
    case E131Decision::kApply:
      return "apply";
    case E131Decision::kTakeOver:
      return "take_over";
    default:
      return "ignore";
  }
}

void run_scenario(const std::filesystem::path &path) {
  std::ifstream in(path);
  E131Arbiter arbiter;
  std::map<std::string, std::vector<uint8_t>> sources;
  std::string line;
  int number = 0;
  const std::string name = path.filename().string();
  while (std::getline(in, line)) {
    number++;
    if (auto hash = line.find('#'); hash != std::string::npos)
      line.erase(hash);
    std::istringstream words(line);
    std::string op;
    if (!(words >> op))
      continue;
    const std::string where = name + ":" + std::to_string(number);
    if (op == "universes") {
      int first = 0, count = 0;
      words >> first >> count;
      arbiter.configure(uint16_t(first), count);
    } else if (op == "shows") {
      // shows <t_ms> <universe> <name|none>
      uint32_t t = 0;
      int universe = 0;
      std::string expected;
      words >> t >> universe >> expected;
      const uint8_t *cid = arbiter.source(uint16_t(universe), t);
      std::string actual = "none";
      for (const auto &[source_name, source_cid] : sources) {
        if (cid != nullptr && std::memcmp(cid, source_cid.data(), source_cid.size()) == 0)
          actual = source_name;
      }
      check(actual == expected, where + ": universe " + std::to_string(universe) + " shows " + actual +
                                    ", expected " + expected);
    } else if (op == "source") {
      std::string source_name, hex;
      words >> source_name >> hex;
      std::vector<uint8_t> cid(zilloscope::kE131CidSize);
      check(parse_cid(hex, cid.data()), where + ": CID");
      sources[source_name] = cid;
    } else if (op == "packet") {
      uint32_t t = 0;
      std::string source_name;
      int priority = 0, universe = 0, sequence = 0;
      words >> t >> source_name >> priority >> universe >> sequence;
      PacketSpec s;
      s.universe = uint16_t(universe);
      s.priority = uint8_t(priority);
      s.sequence = uint8_t(sequence);
      s.values.assign(510, 1);
      std::string word, expected;
      while (words >> word) {
        if (word == "terminated")
          s.options |= zilloscope::kE131OptionStreamTerminated;
        else if (word == "preview")
          s.options |= zilloscope::kE131OptionPreviewData;
        else if (word == "->")
          words >> expected;
      }
      auto it = sources.find(source_name);
      check(it != sources.end(), where + ": unknown source " + source_name);
      if (it == sources.end())
        continue;
      std::memcpy(s.cid, it->second.data(), sizeof(s.cid));
      auto p = build_packet(s);
      E131Data d;
      check(zilloscope::parse_e131(p.data(), p.size(), d), where + ": packet parses");
      const char *actual = decision_name(arbiter.decide(d, t));
      check(expected == actual, where + ": " + actual + ", expected " + expected);
    } else if (op == "live") {
      uint32_t t = 0;
      std::string expected;
      words >> t >> expected;
      arbiter.expire(t);  // as each step does
      const std::string actual = arbiter.live(t) ? "yes" : "no";
      check(actual == expected, where + ": live " + actual + ", expected " + expected);
    } else {
      check(false, where + ": unknown instruction " + op);
    }
  }
}

}  // namespace

// tests/e131-packets/packets.txt, shared with the cast, the simulator and the relay: the test packets are those bytes,
// and parse_e131 gives back what they carry.
std::vector<uint8_t> from_hex(const std::string &hex) {
  std::vector<uint8_t> bytes;
  for (size_t i = 0; i + 1 < hex.size(); i += 2)
    bytes.push_back(uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16)));
  return bytes;
}

void test_shared_packets(const char *path) {
  std::ifstream file(path);
  int packets = 0;
  for (std::string line; std::getline(file, line);) {
    if (line.empty() || line[0] == '#')
      continue;
    std::istringstream f(line);
    std::string name, options, cid, source, sent, bytes;
    unsigned universe = 0, sequence = 0, priority = 0, count = 0;
    f >> name >> universe >> sequence >> options >> priority >> cid >> source >> sent >> count >> bytes;
    PacketSpec s;
    s.universe = uint16_t(universe);
    s.sequence = uint8_t(sequence);
    s.options = uint8_t(std::stoul(options, nullptr, 16));
    s.priority = uint8_t(priority);
    const auto cid_bytes = from_hex(cid);
    std::copy(cid_bytes.begin(), cid_bytes.end(), s.cid);
    const auto source_bytes = from_hex(source);
    s.name.assign(source_bytes.begin(), source_bytes.end());
    for (unsigned i = 0; i < count; i++)
      s.values.push_back(uint8_t(i));
    const auto packet = from_hex(bytes);
    check(build_packet(s) == packet, "shared packets: " + name + ": written");
    E131Data d;
    check(zilloscope::parse_e131(packet.data(), packet.size(), d), "shared packets: " + name + ": read");
    const auto sent_bytes = from_hex(sent);
    check(d.universe == universe && d.sequence == sequence && d.options == s.options && d.priority == priority &&
              d.count == count && std::equal(s.values.begin(), s.values.end(), d.values) &&
              std::memcmp(d.cid, s.cid, sizeof(s.cid)) == 0,
          "shared packets: " + name + ": fields");
    check(std::strlen(reinterpret_cast<const char *>(d.source_name)) == sent_bytes.size() &&
              std::memcmp(d.source_name, sent_bytes.data(), sent_bytes.size()) == 0,
          "shared packets: " + name + ": the name sent");
    packets++;
  }
  check(packets == 4, "shared packets: 4 in " + std::string(path));
}

int main(int argc, char **argv) {
  if (argc != 3) {
    std::printf("usage: %s <scenario directory> <tests/e131-packets/packets.txt>\n", argv[0]);
    return 2;
  }
  test_parse();
  test_shared_packets(argv[2]);
  test_apply();
  test_counts();
  std::vector<std::filesystem::path> files;
  for (const auto &entry : std::filesystem::directory_iterator(argv[1])) {
    if (entry.path().extension() == ".txt")
      files.push_back(entry.path());
  }
  std::sort(files.begin(), files.end());
  for (const auto &file : files)
    run_scenario(file);
  std::printf("%zu scenarios, %d failure(s)\n", files.size(), g_failures);
  return g_failures == 0 ? 0 : 1;
}
