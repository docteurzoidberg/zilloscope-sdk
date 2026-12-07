#include "sd_setup.h"

#include <cstdio>
#include <vector>

#include "../zilloscope/extension.h"

namespace zilloscope {

namespace {
constexpr size_t kChunk = 4096;
const char *const kWitnessFile = "zs-witness.bin";

uint8_t witness_byte(size_t i) { return uint8_t((i * 131u + (i >> 9) * 7u) & 0xFF); }

float kbps(size_t bytes, double ms) { return ms > 0 ? float(double(bytes) / 1024.0 / (ms / 1000.0)) : 0.0f; }

std::string speed(float kbps) {
  char text[24];
  if (kbps >= 1024)
    std::snprintf(text, sizeof(text), "%.1f MB/s", double(kbps / 1024));
  else
    std::snprintf(text, sizeof(text), "%.0f kB/s", double(kbps));
  return text;
}
}  // namespace

SdWitness sd_witness_test(const std::string &folder, size_t bytes, const std::function<double()> &now_ms) {
  SdWitness out;
  const std::string path = folder + "/" + kWitnessFile;
  std::vector<uint8_t> chunk(kChunk);
  double start = now_ms();
  FILE *file = std::fopen(path.c_str(), "wb");
  if (file == nullptr) {
    out.error = "cannot create the witness file";
    return out;
  }
  bool ok = true;
  for (size_t done = 0; ok && done < bytes; done += kChunk) {
    const size_t n = bytes - done < kChunk ? bytes - done : kChunk;
    for (size_t i = 0; i < n; i++)
      chunk[i] = witness_byte(done + i);
    ok = std::fwrite(chunk.data(), 1, n, file) == n;
  }
  ok = std::fclose(file) == 0 && ok;
  out.write_kbps = kbps(bytes, now_ms() - start);
  if (!ok) {
    std::remove(path.c_str());
    out.error = "writing failed (the card full, or locked?)";
    return out;
  }
  start = now_ms();
  file = std::fopen(path.c_str(), "rb");
  for (size_t done = 0; ok && file != nullptr && done < bytes; done += kChunk) {
    const size_t n = bytes - done < kChunk ? bytes - done : kChunk;
    ok = std::fread(chunk.data(), 1, n, file) == n;
    for (size_t i = 0; ok && i < n; i++)
      ok = chunk[i] == witness_byte(done + i);
  }
  if (file == nullptr)
    ok = false;
  else
    std::fclose(file);
  out.read_kbps = kbps(bytes, now_ms() - start);
  std::remove(path.c_str());
  out.ok = ok;
  if (!ok)
    out.error = "read back different";
  return out;
}

std::string sd_size_text(uint64_t bytes) {
  char text[24];
  if (bytes >= (uint64_t(1) << 30))
    std::snprintf(text, sizeof(text), "%.1f GB", double(bytes) / double(uint64_t(1) << 30));
  else if (bytes >= (uint64_t(1) << 20))
    std::snprintf(text, sizeof(text), "%.0f MB", double(bytes) / double(uint64_t(1) << 20));
  else
    std::snprintf(text, sizeof(text), "%.0f kB", double(bytes) / 1024.0);
  return text;
}

SdProcedure::SdProcedure() {
  info_.title = "SD";
  info_.version = 1;  // a check: no result kept
  SetupStepInfo check;
  check.instruction = "MEMORY CARD CHECK";
  check.values = {{"card", "Card", ""},          {"file_system", "File system", ""}, {"size", "Size", ""},
                  {"free", "Free", ""},          {"test", "Witness file", ""},       {"last", "Last", ""}};
  SetupControl test;
  test.key = "test";
  test.label = "Write and read a witness file";
  SetupControl eject;
  eject.key = "eject";
  eject.label = "Eject";
  check.controls = {test, eject};
  info_.steps = {check};
}

void SdProcedure::begin(const StepContext &) {
  request_ = SdRequest::NONE;
  test_ = "-";
  last_ = "-";
}

SdRequest SdProcedure::take_request() {
  const SdRequest request = request_;
  request_ = SdRequest::NONE;
  return request;
}

void SdProcedure::report_test(const SdWitness &witness) {
  test_ = witness.ok ? "write " + speed(witness.write_kbps) + ", read " + speed(witness.read_kbps) : witness.error;
  last_ = witness.ok ? "tested" : "test failed";
}

void SdProcedure::report_eject(bool ok) { last_ = ok ? "ejected: take it out" : "not ejected"; }

void SdProcedure::on_command(size_t, const std::string &key, const std::string &) {
  const bool mounted = card_.state == SdCard::MOUNTED;
  if (key == "test") {
    request_ = mounted ? SdRequest::TEST : SdRequest::NONE;
    last_ = mounted ? "testing" : "refused: no card mounted";
  } else if (key == "eject") {
    request_ = mounted ? SdRequest::EJECT : SdRequest::NONE;
    last_ = mounted ? "ejecting" : "refused: no card mounted";
  }
}

void SdProcedure::on_step(size_t, const StepContext &, SetupValues &live) {
  const bool mounted = card_.state == SdCard::MOUNTED;
  live["card"] = mounted                                  ? "mounted"
                 : card_.state == SdCard::UNREADABLE      ? "in, but unreadable (FAT32 only)"
                 : card_.state == SdCard::EJECTED         ? "ejected"
                                                          : "none";
  live["file_system"] = mounted && !card_.file_system.empty() ? card_.file_system : "-";
  live["size"] = mounted ? sd_size_text(card_.total) : "-";
  live["free"] = mounted ? sd_size_text(card_.free) : "-";
  live["test"] = test_;
  live["last"] = last_;
}

}  // namespace zilloscope
