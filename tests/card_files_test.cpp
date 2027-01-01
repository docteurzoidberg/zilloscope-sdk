// Native and WebAssembly tests of the memory card's files (components/zilloscope_sd/card_files.h): lists in pages,
// accents, what FAT refuses and paths that would leave the card, the display's own folder hidden or read and removed
// only, slices read, files received whole, cut and gone on with, cancelled, replaced, out of order or too large, folders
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

  check(names(files, "/").empty(), "hidden");
  for (const char *path : {"/zilloscope", "/ZilloScope", "/ZILLOS~1", "/zilloscope/0000abcd.zsi"}) {
    Bytes bytes;
    expect(std::string("hidden, read: ") + path, files.read(path, 0, 5, bytes), CardResult::NOT_FOUND);
    expect(std::string("hidden, removed: ") + path, remove(files, path), CardResult::NOT_FOUND);
    expect(std::string("hidden, moved: ") + path, files.move(path, "/a"), CardResult::PROTECTED);
    expect(std::string("hidden, made: ") + path, files.make_folder(path), CardResult::PROTECTED);
  }
  files.show_own(true);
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
