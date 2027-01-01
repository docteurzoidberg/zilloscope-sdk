// Native and WebAssembly tests of the packs of assets kept in files (components/zilloscope/asset_files.h): a pack read
// whole, a piece at a time; no file, a shorter or longer one, a damaged one, another version or another pack under its
// name, no memory; the card out, taken out while a pack is read, then back in; several packs, in order, each once.
// No file is left open nor any byte held, whatever the end.
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../components/zilloscope/asset_files.h"
#include "../components/zilloscope/hash.h"

using namespace zilloscope;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

using Bytes = std::vector<uint8_t>;

void put32(Bytes &out, size_t at, uint32_t value) {
  for (int i = 0; i < 4; i++)
    out[at + i] = uint8_t(value >> (8 * i));
}

// A pack of one section of `length` bytes (the format: assets.h).
Bytes make_pack(const std::string &name, size_t length, uint8_t seed) {
  const size_t table = 16 + kAssetNameSize, start = table + kAssetNameSize + 8;
  Bytes out(start + length);
  std::memcpy(out.data(), "ZSP1", 4);
  put32(out, 4, uint32_t(out.size()));
  out[12] = 1;
  std::memcpy(out.data() + 16, name.data(), name.size());
  std::memcpy(out.data() + table, "data", 4);
  put32(out, table + kAssetNameSize, uint32_t(start));
  put32(out, table + kAssetNameSize + 4, uint32_t(length));
  for (size_t i = 0; i < length; i++)
    out[start + i] = uint8_t(i * 7 + (i >> 8) + seed);
  put32(out, 8, fnv1a(kFnvOffset, out.data() + 12, out.size() - 12));
  return out;
}

AssetRequest request_of(const std::string &name, const Bytes &pack) {
  AssetPack view;
  check(view.open(pack.data(), pack.size()) == AssetResult::OK && view.check() == AssetResult::OK, name + ": a pack");
  return {name, view.digest(), pack.size()};
}

void write_file(const std::string &path, const Bytes &bytes) {
  FILE *file = std::fopen(path.c_str(), "wb");
  check(file != nullptr && std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size(), path + ": written");
  if (file != nullptr)
    std::fclose(file);
}

bool g_memory = true;
uint8_t *allocate(size_t size) { return g_memory ? static_cast<uint8_t *>(std::malloc(size)) : nullptr; }

int next_descriptor() {
  const int file = ::open("/dev/null", O_RDONLY);
  ::close(file);
  return file;
}

// Steps until a pack is done; their number in `steps`.
AssetRead finish(AssetFiles &files, int *steps = nullptr) {
  AssetRead read;
  int count = 1;
  while (!files.step(read) && count < 1000)
    count++;
  check(count < 1000, "a pack never done");
  if (steps != nullptr)
    *steps = count;
  return read;
}

void expect(const std::string &what, const AssetRead &read, AssetFileState state,
            AssetResult refusal = AssetResult::OK) {
  check(read.state == state && read.refusal == refusal,
        what + ": " + asset_file_state_name(read.state) + ", " + asset_result_name(read.refusal));
  check((state == AssetFileState::READY) == bool(read.bytes), what + ": its bytes");
}

void test_files(const std::string &folder) {
  const Bytes pack = make_pack("sample", 3 * kAssetPiece + 100, 0), small = make_pack("small", 40, 3);
  const AssetRequest request = request_of("sample", pack), other = request_of("small", small);
  const std::string path = folder + "/" + asset_file(request);
  const int descriptor = next_descriptor();
  AssetFiles files(allocate);
  AssetRead read;
  check(!files.busy() && !files.step(read), "nothing asked for");

  files.ask(request);
  expect("no card", finish(files), AssetFileState::NO_CARD);
  files.open(folder + "/none");
  files.ask(request);
  expect("no folder", finish(files), AssetFileState::ABSENT);
  files.open(folder);
  files.ask(request);
  expect("no file", finish(files), AssetFileState::ABSENT);

  write_file(path, pack);
  int steps = 0;
  files.ask(request);
  files.ask(request);
  read = finish(files, &steps);
  expect("whole", read, AssetFileState::READY);
  check(read.request.name == "sample" && read.bytes && std::memcmp(read.bytes.get(), pack.data(), pack.size()) == 0,
        "whole: the file's bytes");
  check(steps == 1 + 4 + 1, "whole: " + std::to_string(steps) + " steps");  // opened, four pieces, checked
  check(!files.busy(), "asked for twice, read once");

  Bytes changed(pack.begin(), pack.end() - 1);
  write_file(path, changed);
  files.ask(request);
  expect("truncated", finish(files, &steps), AssetFileState::REFUSED, AssetResult::TRUNCATED);
  check(steps == 1, "truncated: nothing read");
  changed = pack;
  changed.push_back(0);
  write_file(path, changed);
  files.ask(request);
  expect("longer", finish(files), AssetFileState::REFUSED, AssetResult::UNEXPECTED);
  changed = pack;
  changed[2 * kAssetPiece] ^= 1;
  write_file(path, changed);
  files.ask(request);
  expect("damaged", finish(files), AssetFileState::REFUSED, AssetResult::ALTERED);
  write_file(path, Bytes(pack.size(), 0));
  files.ask(request);
  expect("zeros", finish(files), AssetFileState::REFUSED, AssetResult::NOT_A_PACK);
  write_file(path, make_pack("sample", 3 * kAssetPiece + 100, 1));
  files.ask(request);
  expect("another version", finish(files), AssetFileState::REFUSED, AssetResult::UNEXPECTED);
  write_file(path, make_pack("simple", 3 * kAssetPiece + 100, 0));
  files.ask(request);
  expect("another pack", finish(files), AssetFileState::REFUSED, AssetResult::UNEXPECTED);

  // A file that gets shorter while it is read
  write_file(path, pack);
  files.ask(request);
  files.step(read);
  files.step(read);
  check(::truncate(path.c_str(), off_t(kAssetPiece)) == 0, "shortened");
  expect("shortened", finish(files), AssetFileState::UNREADABLE);

  write_file(path, pack);
  g_memory = false;
  files.ask(request);
  expect("no memory", finish(files), AssetFileState::NO_MEMORY);
  g_memory = true;

  // Two packs, the second one's file missing then there: in order, the failure of one does not stop the other
  files.ask(other);
  files.ask(request);
  expect("the first, absent", finish(files), AssetFileState::ABSENT);
  expect("the second", finish(files), AssetFileState::READY);

  // The card taken out while the first of two is read
  write_file(folder + "/" + asset_file(other), small);
  files.ask(request);
  files.ask(other);
  check(!files.step(read) && !files.step(read) && next_descriptor() > descriptor, "being read");
  files.close();
  check(next_descriptor() == descriptor, "taken out: the file closed at once");
  read = finish(files);
  expect("taken out, the first", read, AssetFileState::NO_CARD);
  check(read.request.name == "sample", "taken out: in order");
  expect("taken out, the second", finish(files), AssetFileState::NO_CARD);
  check(!files.busy(), "taken out: nothing left");

  // Out and back in before it is told: read again from its start
  files.open(folder);
  files.ask(request);
  files.step(read);
  files.step(read);
  files.close();
  files.open(folder);
  expect("back in", finish(files), AssetFileState::READY);

  {
    AssetFiles dropped(allocate);
    dropped.open(folder);
    dropped.ask(request);
    dropped.step(read);
  }
  check(next_descriptor() == descriptor, "no file left open");
  std::remove(path.c_str());
  std::remove((folder + "/" + asset_file(other)).c_str());
}

}  // namespace

int main() {
  char pattern[] = "/tmp/zs_asset_files_XXXXXX";
  const char *folder = mkdtemp(pattern);
  if (folder == nullptr) {
    std::printf("FAIL no temporary folder\n");
    return 1;
  }
  test_files(folder);
  rmdir(folder);
  std::printf("asset files: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
