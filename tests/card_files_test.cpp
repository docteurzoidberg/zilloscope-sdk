// Native and WebAssembly tests of the memory card's files (components/zilloscope_sd/card_files.h): lists in pages,
// accents, what FAT refuses and paths that would leave the card, the display's own folder hidden or read and removed
// only, its packs of assets received when they are expected and read back first, slices read, files received whole, cut and gone on with, cancelled, replaced, out of order or too large, folders
// counted and removed step by step, a file in use, the card taken out at any time. No file is left open.
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../components/zilloscope/asset_files.h"
#include "../components/zilloscope/hash.h"
#include "../components/zilloscope_sd/card_files.h"
#include "../components/zilloscope_web/file_image_store.h"

using namespace zilloscope;

namespace {

int g_failures = 0;
std::string g_root;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

void expect(const std::string &what, CardResult got, CardResult wanted) {
  check(got == wanted, what + ": " + card_result_name(got) + ", not " + card_result_name(wanted));
}

using Bytes = std::vector<uint8_t>;

Bytes sample(size_t length, uint8_t seed = 0) {
  Bytes out(length);
  for (size_t i = 0; i < length; i++)
    out[i] = uint8_t(i * 7 + (i >> 8) + seed);
  return out;
}

void put(const std::string &path, const Bytes &bytes) {
  FILE *file = std::fopen((g_root + path).c_str(), "wb");
  check(file != nullptr && std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size(), "written: " + path);
  if (file != nullptr)
    std::fclose(file);
}

Bytes get(const std::string &path) {
  Bytes out;
  FILE *file = std::fopen((g_root + path).c_str(), "rb");
  if (file == nullptr)
    return out;
  for (int c; (c = std::fgetc(file)) != EOF;)
    out.push_back(uint8_t(c));
  std::fclose(file);
  return out;
}

bool there(const std::string &path) {
  struct stat info;
  return ::stat((g_root + path).c_str(), &info) == 0;
}

// The next descriptor the system gives: the same before and after means no file left open.
int next_descriptor() {
  const int file = ::open(g_root.c_str(), O_RDONLY);
  ::close(file);
  return file;
}

// The names of a folder, sorted, folders with a "/", read in pages of `page`.
std::string names(CardFiles &files, const std::string &path, size_t page = 100) {
  std::vector<std::string> all;
  bool more = true;
  while (more) {
    std::vector<CardEntry> entries;
    const CardResult result = files.list(path, all.size(), page, entries, more);
    if (result != CardResult::OK)
      return card_result_name(result);
    check(entries.size() <= page && (!more || entries.size() == page), "a page: its size");
    for (const CardEntry &entry : entries)
      all.push_back(entry.name + (entry.folder ? "/" : ""));
  }
  std::sort(all.begin(), all.end());
  std::string text;
  for (const std::string &name : all)
    text += (text.empty() ? "" : " ") + name;
  return text;
}

const CardJob &finish(CardFiles &files) {
  for (int i = 0; i < 1000 && files.job().running; i++)
    files.step();
  check(!files.job().running, "a job ends");
  return files.job();
}

CardResult remove(CardFiles &files, const std::string &path) {
  const CardResult started = files.start(CardJob::REMOVE, path);
  return started != CardResult::OK ? started : finish(files).result;
}

void test_paths(CardFiles &files) {
  const std::string long_name(256, 'a');
  std::string deep;
  while (deep.size() <= kMaxCardPath)
    deep += "/folder";
  for (const std::string &path : std::vector<std::string>{
           "", "photos", "//", "/photos/", "/a//b", "/..", "/../secret", "/a/../../b", "/.", "/a/.", "/a.", "/a ",
           "/a\\b", "/a:b", "/a*", "/a?", "/a\"", "/a<", "/a>", "/a|", "/a\n", std::string("/a\0b", 4), "/\xC3",
           "/\xE9t\xE9", "/\xC0\xAF", "/" + long_name, deep}) {
    expect("refused, made: " + path, files.make_folder(path), CardResult::BAD_NAME);
    expect("refused, moved to: " + path, files.move("/a", path), CardResult::BAD_NAME);
    Bytes bytes;
    expect("refused, read: " + path, files.read(path, 0, 10, bytes), CardResult::BAD_NAME);
    expect("refused, removed: " + path, remove(files, path), CardResult::BAD_NAME);
    uint64_t offset;
    expect("refused, received: " + path, files.upload_begin({path, 1, 10, false}, offset), CardResult::BAD_NAME);
  }
  expect("the root, removed", remove(files, "/"), CardResult::PROTECTED);
  expect("the root, moved", files.move("/", "/a"), CardResult::PROTECTED);
  expect("the root, made", files.make_folder("/"), CardResult::PROTECTED);
}

void test_folders(CardFiles &files) {
  expect("a folder", files.make_folder("/Été à la mer"), CardResult::OK);
  expect("a folder, again", files.make_folder("/Été à la mer"), CardResult::EXISTS);
  expect("a folder nowhere", files.make_folder("/none/a"), CardResult::NOT_FOUND);
  put("/Été à la mer/plage n°1 😀.txt", sample(5));
  check(names(files, "/Été à la mer") == "plage n°1 😀.txt", "accents: listed");
  CardEntry entry;
  expect("accents: a file", files.info("/Été à la mer/plage n°1 😀.txt", entry), CardResult::OK);
  check(entry.name == "plage n°1 😀.txt" && !entry.folder && entry.size == 5 && entry.modified > 1600000000,
        "accents: what it is");
  const uint32_t told = entry.modified;
  files.epoch_of = [](uint32_t time) { return time - 3600; };
  expect("a local time", files.info("/Été à la mer/plage n°1 😀.txt", entry), CardResult::OK);
  std::vector<CardEntry> listed;
  bool more;
  expect("local times", files.list("/Été à la mer", 0, 5, listed, more), CardResult::OK);
  check(entry.modified == told - 3600 && listed.size() == 1 && listed[0].modified == told - 3600, "local times: converted");
  files.epoch_of = nullptr;
  expect("the root", files.info("/", entry), CardResult::OK);
  check(entry.folder, "the root: a folder");
  expect("a list, of a file", [&] {
    std::vector<CardEntry> out;
    bool more;
    return files.list("/Été à la mer/plage n°1 😀.txt", 0, 5, out, more);
  }(), CardResult::NOT_FOLDER);
  check(names(files, "/none") == "not_found", "a list, of nothing");

  expect("renamed", files.move("/Été à la mer/plage n°1 😀.txt", "/Été à la mer/où.txt"), CardResult::OK);
  expect("moved", files.move("/Été à la mer/où.txt", "/où.txt"), CardResult::OK);
  check(names(files, "/") == "où.txt Été à la mer/" && get("/où.txt") == sample(5), "renamed, then moved");
  put("/b.txt", sample(3));
  expect("never over another", files.move("/où.txt", "/b.txt"), CardResult::EXISTS);
  expect("nor itself", files.move("/b.txt", "/b.txt"), CardResult::EXISTS);
  expect("other capitals", files.move("/b.txt", "/B.txt"), CardResult::OK);
  check(there("/B.txt"), "other capitals: renamed");
  expect("nothing, moved", files.move("/none", "/c"), CardResult::NOT_FOUND);
  expect("moved nowhere", files.move("/B.txt", "/none/c"), CardResult::NOT_FOUND);
  expect("moved into a file", files.move("/B.txt", "/où.txt/c"), CardResult::NOT_FOLDER);
  expect("a folder in it", files.make_folder("/Été à la mer/in"), CardResult::OK);
  expect("into itself", files.move("/Été à la mer", "/Été à la mer/in/x"), CardResult::BAD_NAME);
  expect("a name that begins alike", files.make_folder("/Été"), CardResult::OK);
  expect("into that one", files.move("/Été à la mer/in", "/Été/in"), CardResult::OK);
  check(names(files, "/Été") == "in/", "into that one: there");
  for (const char *path : {"/Été à la mer", "/Été", "/où.txt", "/B.txt"})
    expect(std::string("removed: ") + path, remove(files, path), CardResult::OK);
  check(names(files, "/").empty(), "all removed");
}

void test_read(CardFiles &files) {
  const Bytes bytes = sample(10000);
  put("/a.bin", bytes);
  Bytes got;
  for (size_t at = 0; at < bytes.size(); at += 4096)
    expect("read", files.read("/a.bin", at, 4096, got), CardResult::OK);
  check(got == bytes, "read by slices");
  got.clear();
  expect("read elsewhere", files.read("/a.bin", 9990, 100, got), CardResult::OK);
  check(got == Bytes(bytes.end() - 10, bytes.end()), "read elsewhere: its end");
  got.clear();
  expect("read back", files.read("/a.bin", 1, 3, got), CardResult::OK);
  check(got == Bytes(bytes.begin() + 1, bytes.begin() + 4), "read back: these bytes");
  got.clear();
  expect("read after the end", files.read("/a.bin", 20000, 3, got), CardResult::OK);
  check(got.empty(), "read after the end: nothing");
  expect("read too far", files.read("/a.bin", kMaxCardFile + 1, 3, got), CardResult::TOO_LARGE);
  expect("read, a folder", files.read("/", 0, 3, got), CardResult::NOT_FILE);
  expect("read, nothing", files.read("/none", 0, 3, got), CardResult::NOT_FOUND);
  files.read("/a.bin", 0, 3, got);
  expect("removed while open", remove(files, "/a.bin"), CardResult::OK);
  expect("read once removed", files.read("/a.bin", 3, 3, got), CardResult::NOT_FOUND);
}

void test_upload(CardFiles &files) {
  const Bytes bytes = sample(9000);
  CardUpload upload{"/reçu.bin", 0xABC, bytes.size(), false};
  uint64_t offset = 1;
  expect("write, not begun", files.upload_write(upload, 0, bytes.data(), 10), CardResult::NOT_FOUND);
  expect("begin", files.upload_begin(upload, offset), CardResult::OK);
  check(offset == 0, "begin: from the start");
  expect("write", files.upload_write(upload, 0, bytes.data(), 4000), CardResult::OK);
  expect("write, out of order", files.upload_write(upload, 5000, bytes.data(), 10), CardResult::BAD_OFFSET);
  expect("write, twice", files.upload_write(upload, 0, bytes.data(), 4000), CardResult::BAD_OFFSET);
  expect("end, too early", files.upload_end(upload), CardResult::BAD_OFFSET);
  check(!there("/reçu.bin") && names(files, "/") == "reçu.bin.00000abc.zspart", "only its partial file");

  // Cut: the card goes, comes back, and the same file goes on
  files.close();
  expect("the card out", files.upload_write(upload, 4000, bytes.data() + 4000, 10), CardResult::NO_CARD);
  files.open(g_root);
  expect("begin again", files.upload_begin(upload, offset), CardResult::OK);
  check(offset == 4000, "begin again: from where it was cut");
  expect("the rest", files.upload_write(upload, 4000, bytes.data() + 4000, 5000), CardResult::OK);
  expect("more than its size", files.upload_write(upload, 9000, bytes.data(), 1), CardResult::BAD_OFFSET);
  expect("end", files.upload_end(upload), CardResult::OK);
  check(get("/reçu.bin") == bytes && names(files, "/") == "reçu.bin", "received whole");

  // Another version of it
  const Bytes other = sample(20, 9);
  CardUpload again{"/reçu.bin", 0xDEF, other.size(), false};
  expect("there already", files.upload_begin(again, offset), CardResult::EXISTS);
  again.replace = true;
  expect("replaced", files.upload_begin(again, offset), CardResult::OK);
  expect("replaced: written", files.upload_write(again, 0, other.data(), other.size()), CardResult::OK);
  check(get("/reçu.bin") == bytes, "the old one until the end");
  expect("replaced: ended", files.upload_end(again), CardResult::OK);
  check(get("/reçu.bin") == other, "then the new one");
  expect("cancelled: begun", files.upload_begin(again, offset), CardResult::OK);
  expect("cancelled", files.upload_cancel(again), CardResult::OK);
  expect("cancelled twice", files.upload_cancel(again), CardResult::NOT_FOUND);
  check(names(files, "/") == "reçu.bin", "cancelled: nothing left");

  // One that came meanwhile under the same name is not lost
  CardUpload race{"/race", 1, 0, false};
  expect("an empty file", files.upload_begin(race, offset), CardResult::OK);
  put("/race", other);
  expect("come meanwhile", files.upload_end(race), CardResult::EXISTS);
  expect("come meanwhile: cancelled", files.upload_cancel(race), CardResult::OK);
  check(get("/race") == other, "come meanwhile: kept");
  remove(files, "/race");
  expect("an empty file, again", files.upload_begin(race, offset), CardResult::OK);
  expect("an empty file, ended", files.upload_end(race), CardResult::OK);
  check(there("/race"), "an empty file: there");
  remove(files, "/race");

  files.make_folder("/folder");
  expect("over a folder", files.upload_begin({"/folder", 1, 5, true}, offset), CardResult::NOT_FILE);
  expect("nowhere", files.upload_begin({"/none/a", 1, 5, true}, offset), CardResult::NOT_FOUND);
  expect("too large", files.upload_begin({"/a", 1, kMaxCardFile + 1, true}, offset), CardResult::TOO_LARGE);
  expect("no room", files.upload_begin({"/a", 1, 2000000, true}, offset), CardResult::NO_ROOM);
  check(names(files, "/") == "folder/ reçu.bin", "refused: nothing left");
  remove(files, "/folder");
  remove(files, "/reçu.bin");
}

void test_jobs(CardFiles &files) {
  files.make_folder("/big");
  files.make_folder("/big/empty");
  files.make_folder("/big/é");
  files.make_folder("/big/é/deep");
  for (int i = 0; i < 150; i++)
    put("/big/" + std::to_string(i), sample(10));
  for (int i = 0; i < 70; i++)
    put("/big/é/deep/" + std::to_string(i), sample(1));
  const std::string all = names(files, "/big");
  check(names(files, "/big", 7) == all && names(files, "/big", 152) == all, "pages: the same as at once");

  expect("count", files.start(CardJob::COUNT, "/big"), CardResult::OK);
  expect("one job at a time", files.start(CardJob::REMOVE, "/big"), CardResult::BUSY);
  expect("no move meanwhile", files.move("/big", "/b"), CardResult::BUSY);
  const CardJob counted = finish(files);
  check(counted.result == CardResult::OK && counted.files == 220 && counted.folders == 4 && counted.bytes == 1570,
        "count: what it has");

  expect("remove", files.start(CardJob::REMOVE, "/big"), CardResult::OK);
  for (int i = 0; i < 5; i++)
    files.step();
  check(files.job().running && there("/big"), "remove: a step at a time");
  files.cancel();
  check(!files.job().running && there("/big"), "remove: cancelled, the rest stays");
  expect("remove, the card out", files.start(CardJob::REMOVE, "/big"), CardResult::OK);
  files.close();
  check(!files.job().running && files.job().result == CardResult::NO_CARD, "remove: ended by the card");
  files.open(g_root);
  const uint32_t before = files.start(CardJob::COUNT, "/big") == CardResult::OK ? finish(files).files : 0;
  expect("remove the rest", remove(files, "/big"), CardResult::OK);
  check(!there("/big") && files.job().files == before && files.job().folders == 4, "remove: all, and counted");
  put("/one", sample(4));
  expect("count, a file", files.start(CardJob::COUNT, "/one"), CardResult::OK);
  check(!files.job().running && files.job().files == 1 && files.job().bytes == 4, "count, a file: at once");
  expect("remove, a file", remove(files, "/one"), CardResult::OK);
  expect("remove, nothing", remove(files, "/one"), CardResult::NOT_FOUND);
}

void test_own(CardFiles &files) {
  mkdir((g_root + "/zilloscope").c_str(), 0775);
  mkdir((g_root + "/zilloscope/assets").c_str(), 0775);
  FileImageStore store(g_root + "/zilloscope", 1000000);
  check(store.open(), "the images' store");
  StoredImageInfo info;
  info.id = "0000abcd";
  info.name = "drawing";
  const Bytes pixels = sample(30);
  check(store.begin(info, pixels.size()) && store.append(pixels.data(), pixels.size()) && store.commit(), "an image");
  const AssetRequest request{"sample", 0x12345678, 50};
  const std::string pack = "/zilloscope/assets/" + asset_file(request);
  put(pack, sample(50));
  AssetFiles packs([](size_t size) { return static_cast<uint8_t *>(std::malloc(size)); });
  packs.open(g_root + "/zilloscope/assets");
  std::string gone;
  share_card(files, packs, [&] { return &store; }, [&](const std::string &id) { gone += id; });

  Bytes none_bytes;
  check(names(files, "/").empty(), "hidden");
  for (const char *path : {"/zilloscope", "/ZilloScope", "/ZILLOS~1", "/zilloscope/0000abcd.zsi"}) {
    Bytes bytes;
    expect(std::string("hidden, read: ") + path, files.read(path, 0, 5, bytes), CardResult::NOT_FOUND);
    expect(std::string("hidden, removed: ") + path, remove(files, path), CardResult::NOT_FOUND);
    expect(std::string("hidden, moved: ") + path, files.move(path, "/a"), CardResult::PROTECTED);
    expect(std::string("hidden, made: ") + path, files.make_folder(path), CardResult::PROTECTED);
  }
  // Nothing of the card, but the packs received
  files.show(CardShown::NONE);
  std::vector<CardEntry> none;
  bool more;
  expect("none, listed", files.list("/", 0, 10, none, more), CardResult::PROTECTED);
  expect("none, a folder made", files.make_folder("/a"), CardResult::PROTECTED);
  uint64_t begun;
  expect("none, received", files.upload_begin({"/a", 1, 5, false}, begun), CardResult::PROTECTED);
  expect("none, its own", files.read("/zilloscope/0000abcd.zsi", 0, 1, none_bytes), CardResult::NOT_FOUND);
  files.expect_packs({request});
  const CardUpload upload{pack, 1, 50, true};
  expect("none, a pack", files.upload_begin(upload, begun), CardResult::OK);
  expect("none, a pack left", files.upload_cancel(upload), CardResult::OK);
  files.expect_packs({});
  check(card_shown("none") == CardShown::NONE && card_shown("all") == CardShown::ALL && card_shown("") == CardShown::OWN,
        "what is shown, by its name");

  files.show(CardShown::ALL);
  check(names(files, "/") == "zilloscope/" && names(files, "/zilloscope") == "0000abcd.zsi assets/", "shown");
  Bytes bytes;
  expect("own, read", files.read("/zilloscope/0000abcd.zsi", 0, 4, bytes), CardResult::OK);
  check(std::memcmp(bytes.data(), "ZSI1", 4) == 0, "own, read: an image");
  uint64_t offset;
  put("/mine", sample(1));
  expect("own, received", files.upload_begin({"/zilloscope/a", 1, 5, false}, offset), CardResult::PROTECTED);
  expect("own, moved into", files.move("/mine", "/zilloscope/mine"), CardResult::PROTECTED);
  expect("own, moved out", files.move("/zilloscope/0000abcd.zsi", "/a"), CardResult::PROTECTED);
  expect("own, a folder made", files.make_folder("/zilloscope/a"), CardResult::PROTECTED);
  expect("own, the folder", remove(files, "/zilloscope"), CardResult::PROTECTED);
  expect("own, a folder in it", remove(files, "/zilloscope/assets"), CardResult::PROTECTED);
  remove(files, "/mine");

  // In use: a pack being read, an image being written
  packs.ask(request);
  AssetRead read;
  check(!packs.step(read) && packs.reading() == asset_file(request), "a pack open");
  expect("a pack being read", remove(files, pack), CardResult::IN_USE);
  while (!packs.step(read)) {
  }
  expect("a pack no longer read", remove(files, pack), CardResult::OK);
  check(store.begin(info, 5), "an image being written");
  expect("its partial file", remove(files, "/zilloscope/.part"), CardResult::IN_USE);
  store.abort();
  check(gone.empty() && store.exists("0000abcd"), "the image is still there");
  expect("an image", remove(files, "/zilloscope/0000abcd.zsi"), CardResult::OK);
  check(gone == "0000abcd" && !store.exists("0000abcd") && store.used() == 0, "an image: out of its store, told");
  rmdir((g_root + "/zilloscope/assets").c_str());
  rmdir((g_root + "/zilloscope").c_str());
}

// A pack of one section (the format: assets.h), and what the display expects of it.
Bytes make_pack(const std::string &name, size_t length, uint8_t seed, AssetRequest &request) {
  const size_t table = 16 + kAssetNameSize, start = table + kAssetNameSize + 8;
  Bytes out(start + length);
  const auto put32 = [&out](size_t at, uint32_t value) {
    for (int i = 0; i < 4; i++)
      out[at + i] = uint8_t(value >> (8 * i));
  };
  std::memcpy(out.data(), "ZSP1", 4);
  put32(4, uint32_t(out.size()));
  out[12] = 1;
  std::memcpy(out.data() + 16, name.data(), name.size());
  std::memcpy(out.data() + table, "data", 4);
  put32(table + kAssetNameSize, uint32_t(start));
  put32(table + kAssetNameSize + 4, uint32_t(length));
  const Bytes data = sample(length, seed);
  std::copy(data.begin(), data.end(), out.begin() + long(start));
  const uint32_t digest = fnv1a(kFnvOffset, out.data() + 12, out.size() - 12);
  put32(8, digest);
  request = {name, digest, out.size()};
  return out;
}

// What the packs' folder has, as the display tells it: "+" for a pack there, "-" for one missing, then the others.
std::string packs_of(CardFiles &files) {
  std::vector<CardPack> expected;
  std::vector<CardEntry> others;
  if (files.packs(expected, others) != CardResult::OK)
    return "no_card";
  std::string text;
  for (const CardPack &pack : expected)
    text += (pack.there ? "+" : "-") + pack.name + " ";
  std::vector<std::string> names;
  for (const CardEntry &other : others)
    names.push_back(other.name);
  std::sort(names.begin(), names.end());
  for (const std::string &name : names)
    text += name + " ";
  return text;
}

CardResult send_pack(CardFiles &files, const CardUpload &upload, const Bytes &bytes) {
  uint64_t offset = 0;
  CardResult result = files.upload_begin(upload, offset);
  if (result == CardResult::OK)
    result = files.upload_write(upload, offset, bytes.data() + offset, bytes.size() - size_t(offset));
  if (result == CardResult::OK)
    result = files.upload_end(upload);
  return result != CardResult::OK ? result : finish(files).result;
}

void test_packs() {
  CardFiles files;
  files.open(g_root);
  mkdir((g_root + "/zilloscope").c_str(), 0775);
  AssetRequest one, two, old;
  const Bytes first = make_pack("one", 50000, 1, one), second = make_pack("two", 10, 2, two),
              former = make_pack("one", 50000, 3, old);
  AssetFiles packs([](size_t size) { return static_cast<uint8_t *>(std::malloc(size)); });
  packs.open(g_root + "/zilloscope/assets");
  int received = 0;
  share_card(files, packs, [] { return nullptr; }, [](const std::string &) {});
  files.pack_received = [&received] { received++; };
  std::string told;  // the transfer's phases, each once, and the last progress
  Transfer last;
  files.transfer = [&](const Transfer &transfer) {
    const char phase = "rcdf"[size_t(transfer.phase)];
    if (told.empty() || told.back() != phase)
      told += phase;
    last = transfer;
  };
  const std::string folder = "/zilloscope/assets/";
  CardUpload upload{folder + asset_file(one), one.digest, one.size, true};
  uint64_t offset;
  expect("a pack, none expected", files.upload_begin(upload, offset), CardResult::UNEXPECTED);
  files.expect_packs({one, two});
  check(packs_of(files) == "-one -two ", "packs: none there");

  // Received by pieces, cut, read back a step at a time, then in its place
  expect("a pack", files.upload_begin(upload, offset), CardResult::OK);
  expect("a pack, a slice", files.upload_write(upload, 0, first.data(), 20000), CardResult::OK);
  files.settle();
  check(packs_of(files) == "-one -two ", "a pack half there: its part is of use");
  expect("a pack, again", files.upload_begin(upload, offset), CardResult::OK);
  check(offset == 20000, "a pack gone on with");
  check(told == "r" && last.name == "one" && last.done == 20000 && last.size == first.size(), "a pack: how far it is, told");
  expect("a pack, the rest", files.upload_write(upload, 20000, first.data() + 20000, first.size() - 20000), CardResult::OK);
  expect("a pack, ended", files.upload_end(upload), CardResult::OK);
  check(files.job().running && files.job().kind == CardJob::CHECK && !there(upload.path), "read back first");
  expect("meanwhile, its part", files.upload_cancel(upload), CardResult::BUSY);
  Bytes other;
  files.step();
  files.step();
  put("/other", sample(3));
  expect("meanwhile, another file", files.read("/other", 0, 3, other), CardResult::OK);
  expect("a pack, read back", finish(files).result, CardResult::OK);
  check(get(upload.path) == first && received == 1 && files.job().bytes == first.size(), "a pack in its place, told");
  check(packs_of(files) == "+one -two ", "one there");
  check(told == "rcd" && last.done == last.size, "a pack: received, read back, there (" + told + ")");
  expect("checked", files.start(CardJob::CHECK, upload.path), CardResult::OK);
  expect("checked: good", finish(files).result, CardResult::OK);
  check(told == "rcd", "checked: nothing received, nothing told");

  // Another content: never in its place
  Bytes bad = first;
  bad[30000] ^= 1;
  expect("altered", send_pack(files, upload, bad), CardResult::DAMAGED);
  check(told == "rcdrcf", "altered: told (" + told + ")");
  expect("another version", send_pack(files, upload, former), CardResult::DAMAGED);
  expect("not a pack", send_pack(files, upload, sample(first.size())), CardResult::DAMAGED);
  check(get(upload.path) == first && received == 1 && packs_of(files) == "+one -two ", "the good one stays, nothing left");
  upload.size--;
  expect("another size", files.upload_begin(upload, offset), CardResult::UNEXPECTED);
  upload.size++;
  for (const char *path : {"/zilloscope/assets/one.zsp", "/zilloscope/assets/one-00000000.zsp", "/zilloscope/Assets/a"})
    check(files.upload_begin({path, 1, one.size, true}, offset) != CardResult::OK, std::string("no other file: ") + path);

  // The card's is damaged: told by a check, replaced once the display no longer reads it
  put(upload.path, bad);
  files.start(CardJob::CHECK, upload.path);
  expect("damaged on the card", finish(files).result, CardResult::DAMAGED);
  check(there(upload.path), "damaged on the card: left there");
  packs.ask(one);
  AssetRead read;
  packs.step(read);
  expect("replaced: begun", files.upload_begin(upload, offset), CardResult::OK);
  files.upload_write(upload, 0, first.data(), first.size());
  expect("replaced: ended", files.upload_end(upload), CardResult::OK);
  for (int i = 0; i < 20; i++)
    files.step();
  check(files.job().running && get(upload.path) == bad, "replaced: not while it is read");
  while (!packs.step(read)) {
  }
  expect("replaced", finish(files).result, CardResult::OK);
  check(get(upload.path) == first, "replaced: the good one");

  // What is of no more use: listed, removed, without the display's folder shown; the rest is not
  expect("the second", send_pack(files, {folder + asset_file(two), 1, two.size, false}, second), CardResult::OK);
  put(folder + asset_file(old), former);
  put(folder + "gone-00000001.zsp.00000001.zspart", sample(3));
  put(folder + "notes.txt", sample(3));
  check(packs_of(files) == "+one +two gone-00000001.zsp.00000001.zspart " + asset_file(old) + " ", "others listed");
  expect("another version removed", remove(files, folder + asset_file(old)), CardResult::OK);
  expect("a part removed", remove(files, folder + "gone-00000001.zsp.00000001.zspart"), CardResult::OK);
  expect("an expected one: not so", remove(files, upload.path), CardResult::NOT_FOUND);
  expect("another file: not so", remove(files, folder + "notes.txt"), CardResult::NOT_FOUND);
  check(packs_of(files) == "+one +two ", "others gone");

  // The card taken out while a pack is read back
  files.start(CardJob::CHECK, upload.path);
  files.step();
  files.close();
  check(files.job().result == CardResult::NO_CARD && packs_of(files) == "no_card", "taken out meanwhile");
  for (const std::string &path : {upload.path, folder + asset_file(two), folder + "notes.txt", std::string("/other")})
    std::remove((g_root + path).c_str());
  rmdir((g_root + "/zilloscope/assets").c_str());
  rmdir((g_root + "/zilloscope").c_str());
}

}  // namespace

int main() {
  char pattern[] = "/tmp/zs_card_files_XXXXXX";
  const char *folder = mkdtemp(pattern);
  if (folder == nullptr) {
    std::printf("FAIL no temporary folder\n");
    return 1;
  }
  g_root = folder;
  const int descriptor = next_descriptor();
  {
    CardFiles files;
    Bytes bytes;
    expect("no card", files.read("/a", 0, 1, bytes), CardResult::NO_CARD);
    expect("no card: a job", files.start(CardJob::COUNT, "/"), CardResult::NO_CARD);
    check(names(files, "/") == "no_card", "no card: a list");
    files.room = [] { return uint64_t(1000000); };
    files.open(g_root);
    test_paths(files);
    test_folders(files);
    test_read(files);
    test_upload(files);
    test_jobs(files);
    test_own(files);
    test_packs();
    check(names(files, "/").empty(), "nothing left");
    put("/last", sample(5));
    files.read("/last", 0, 1, bytes);
  }
  check(next_descriptor() == descriptor, "no file left open");
  std::remove((g_root + "/last").c_str());
  check(rmdir(folder) == 0, "the folder is empty");
  std::printf("card files: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
