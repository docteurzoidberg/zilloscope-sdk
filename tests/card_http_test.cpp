// Native and WebAssembly tests of the memory card's files over HTTP (components/zilloscope_sd/card_http.h): a call read
// whole or byte by byte, the same as the client writes it (tests/card-files/call.txt), what is not a call refused
// without touching the card, a file sent by slices, cut in the middle of one and gone on with, read back by pieces, a
// request cut whose end never comes, a card that no longer answers.
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "../components/zilloscope/asset_files.h"
#include "../components/zilloscope/bytes.h"
#include "../components/zilloscope_sd/card_http.h"

using namespace zilloscope;
namespace op = web_protocol::files;

namespace {

int g_failures = 0;
CardFiles g_files;
bool g_answers = true;  // the card's task
int g_runs = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

using Bytes = std::vector<uint8_t>;

CardExchange exchange_of() {
  return CardExchange([](const std::function<void(CardFiles &)> &work) {
    g_runs++;
    if (g_answers)
      work(g_files);
    return g_answers;
  });
}
CardExchange g_exchange = exchange_of();

Bytes encode(const CardCall &call, const Bytes &data = {}) {
  Bytes out;
  ByteWriter writer(out);
  writer.u8(call.op).u8(call.replace ? 1 : 0).u32(call.token).u32(call.size).u32(call.offset).u32(call.length);
  writer.long_text(call.path).long_text(call.to).bytes(data.data(), data.size());
  return out;
}

// A request, its body by pieces of `step` bytes, as a network gives it.
CardAnswer send(const Bytes &body, size_t step = 1460) {
  g_exchange.begin(body.size());
  for (size_t at = 0; at < body.size(); at += step)
    g_exchange.receive(body.data() + at, std::min(step, body.size() - at));
  return g_exchange.finish();
}

void expect(const std::string &what, const CardAnswer &answer, int status, const std::string &json) {
  check(answer.status == status && answer.json == json,
        what + ": " + std::to_string(answer.status) + " " + answer.json + ", not " + std::to_string(status) + " " + json);
}
void expect_has(const std::string &what, const CardAnswer &answer, const std::string &part) {
  check(answer.status == 200 && answer.json.find(part) != std::string::npos,
        what + ": " + std::to_string(answer.status) + " " + answer.json + ", without " + part);
}

CardCall call_of(uint8_t number, const std::string &path) {
  CardCall call;
  call.op = number;
  call.path = path;
  return call;
}

Bytes sample(size_t length) {
  Bytes out(length);
  for (size_t i = 0; i < length; i++)
    out[i] = uint8_t(i * 7 + (i >> 8) + (i >> 16));
  return out;
}

// The client's bytes: the same call read, whatever the pieces; the card refuses it, its folder not being there.
void test_shared_call(const char *path) {
  std::ifstream file(path);
  std::string line;
  Bytes bytes;
  while (std::getline(file, line))
    if (!line.empty() && line[0] != '#')
      for (size_t i = 0; i + 1 < line.size(); i += 2)
        bytes.push_back(uint8_t(std::stoi(line.substr(i, 2), nullptr, 16)));
  CardCall call = call_of(op::kWrite, "/été/a.bin");
  call.replace = true;
  call.token = 0x89ABCDEF;
  call.size = 300000;
  call.offset = 262144;
  call.length = 5;
  call.to = "/b";
  check(!bytes.empty() && bytes == encode(call, {1, 2, 255}), "the client's call is the one read here");
  for (size_t step : {size_t(1), size_t(7), size_t(5000)})
    expect("the client's call", send(bytes, step), 409, "{\"result\":\"not_found\"}");
}

void test_refused() {
  const int runs = g_runs;
  const std::string no = "{\"result\":\"not_a_call\"}";
  expect("nothing", send({}), 400, no);
  expect("too short", send(Bytes(10, 1)), 400, no);
  expect("no such call", send(encode(call_of(0, "/"))), 400, no);
  expect("no such call, after the last", send(encode(call_of(op::kLast + 1, "/"))), 400, no);
  expect("bytes after a call without any", send(encode(call_of(op::kInfo, "/"), {1})), 400, no);
  expect("too long a path", send(encode(call_of(op::kInfo, "/" + std::string(kMaxCardPath, 'a')))), 400, no);
  expect("too long a slice", send(encode(call_of(op::kWrite, "/a"), Bytes(op::kMaxSlice + 1))), 400, no);
  Bytes cut = encode(call_of(op::kFolder, "/cut"));
  g_exchange.begin(cut.size());
  g_exchange.receive(cut.data(), cut.size() - 1);
  expect("cut", g_exchange.finish(), 400, no);
  expect("answered twice", g_exchange.finish(), 400, no);
  check(g_runs == runs, "refused: the card untouched");

  // A whole call whose request is cut before it is answered, then a request without a body: not done for it
  cut = encode(call_of(op::kFolder, "/cut"));
  g_exchange.begin(cut.size());
  g_exchange.receive(cut.data(), cut.size());
  g_exchange.begin(0);
  expect("after a request that was cut", g_exchange.finish(), 400, no);
  check(g_runs == runs, "after a request that was cut: not done");
}

void test_transfer() {
  const Bytes bytes = sample(op::kMaxSlice + 50000);
  CardCall begin = call_of(op::kBegin, "/données.bin");
  begin.token = 5;
  begin.size = uint32_t(bytes.size());
  expect("begin", send(encode(begin)), 200, "{\"result\":\"ok\",\"offset\":0}");
  CardCall write = begin;
  write.op = op::kWrite;
  const Bytes slice(bytes.begin(), bytes.begin() + op::kMaxSlice);

  // Cut in the middle of a slice: what the card has of it counts
  const Bytes body = encode(write, slice);
  g_exchange.begin(body.size());
  for (size_t at = 0; at < 100000; at += 1000)
    g_exchange.receive(body.data() + at, 1000);
  const CardAnswer again = send(encode(begin));
  expect("begin again", again, 200, "{\"result\":\"ok\",\"offset\":98304}");  // 12 whole pieces
  expect("out of order", send(body), 409, "{\"result\":\"bad_offset\"}");
  write.offset = 98304;
  const Bytes rest(bytes.begin() + 98304, bytes.end());
  expect("the slice after", send(encode(write, rest)), 200, "{\"result\":\"ok\",\"offset\":312144}");
  Bytes got;
  check(g_files.read("/données.bin.00000005.zspart", 0, bytes.size() + 1, got) == CardResult::OK && got == bytes,
        "what was cut, then gone on with: the same file");
}

void test_whole() {
  const Bytes bytes = sample(op::kMaxSlice + 50000);
  CardCall call = call_of(op::kBegin, "/whole.bin");
  call.token = 6;
  call.size = uint32_t(bytes.size());
  send(encode(call));
  for (size_t at = 0; at < bytes.size(); at += op::kMaxSlice) {
    call.op = op::kWrite;
    call.offset = uint32_t(at);
    const size_t end = std::min(bytes.size(), at + op::kMaxSlice);
    expect("a slice", send(encode(call, Bytes(bytes.begin() + at, bytes.begin() + end))), 200,
           "{\"result\":\"ok\",\"offset\":" + std::to_string(end) + "}");
  }
  call.op = op::kEnd;
  expect("end", send(encode(call)), 200, "{\"result\":\"ok\"}");

  CardCall read = call_of(op::kRead, "/whole.bin");
  Bytes got, piece;
  for (size_t at = 0; at < bytes.size(); at += op::kMaxSlice) {
    read.offset = uint32_t(at);
    read.length = op::kMaxSlice;
    const CardAnswer answer = send(encode(read));
    check(answer.status == 200 && answer.bytes, "read: bytes");
    do {
      check(g_exchange.read(piece) && piece.size() <= CardExchange::kPiece, "read: a piece");
      got.insert(got.end(), piece.begin(), piece.end());
    } while (!piece.empty());
  }
  check(got == bytes, "read: what was sent");
  read.offset = uint32_t(bytes.size());
  check(send(encode(read)).bytes && g_exchange.read(piece) && piece.empty(), "read: nothing after the end");
  expect("read, nothing there", send(encode(call_of(op::kRead, "/none"))), 409, "{\"result\":\"not_found\"}");

  // The card's task no longer answers, in the middle of a file
  read.offset = 0;
  check(send(encode(read)).bytes && g_exchange.read(piece) && piece.size() == CardExchange::kPiece, "read: begun");
  g_answers = false;
  check(!g_exchange.read(piece), "read: cut, and told");
  expect("no answer", send(encode(call_of(op::kInfo, "/"))), 500, "{\"result\":\"no_answer\"}");
  call.op = op::kWrite;
  expect("no answer to a slice", send(encode(call, Bytes(20000))), 500, "{\"result\":\"no_answer\"}");
  g_answers = true;
}

// What the display expects, told to who would send it.
void files_expect_a_pack() {
  g_files.expect_packs({{"fighters", 0x0000abcd, 952188}});
  expect("packs", send(encode(call_of(op::kPacks, ""))), 200,
         "{\"result\":\"ok\",\"packs\":[{\"name\":\"fighters\",\"digest\":\"0000abcd\",\"size\":952188,"
         "\"path\":\"/zilloscope/assets/fighters-0000abcd.zsp\",\"there\":false}],\"others\":[]}");
  expect("check, not there", send(encode(call_of(op::kCheck, "/zilloscope/assets/fighters-0000abcd.zsp"))), 409,
         "{\"result\":\"not_found\"}");
}

void test_calls() {
  expect("a folder", send(encode(call_of(op::kFolder, "/a \"b\""))), 409, "{\"result\":\"bad_name\"}");
  expect("a folder", send(encode(call_of(op::kFolder, "/été"))), 200, "{\"result\":\"ok\"}");
  expect_has("info, a folder", send(encode(call_of(op::kInfo, "/été"))), "\"folder\":true,\"modified\":");
  expect_has("info, a file", send(encode(call_of(op::kInfo, "/whole.bin"))), "\"size\":312144,\"modified\":");
  expect_has("info, the free room", send(encode(call_of(op::kInfo, "/"))), "\"free\":1000000000}");
  CardCall move = call_of(op::kMove, "/whole.bin");
  move.to = "/été/whole.bin";
  expect("moved", send(encode(move)), 200, "{\"result\":\"ok\"}");
  CardCall list = call_of(op::kList, "/");
  const CardAnswer all = send(encode(list));
  expect_has("list", all, "\"entries\":[{\"name\":\"");
  expect_has("list, a folder", all, "{\"name\":\"été\",\"folder\":true,\"modified\":");
  expect_has("list, its end", all, "\"more\":false}");
  list.length = 1;
  expect_has("list, a page", send(encode(list)), "\"more\":true}");
  expect_has("count", send(encode(call_of(op::kCount, "/"))), "\"job\":{\"kind\":\"count\",\"path\":\"/\",\"running\":true");
  expect("one job at a time", send(encode(call_of(op::kRemove, "/été"))), 409, "{\"result\":\"busy\"}");
  while (g_files.job().running)
    g_files.step();
  expect_has("counted", send(encode(call_of(op::kJob, ""))), "\"running\":false,\"result\":\"ok\",\"files\":2,\"folders\":2,");
  expect_has("remove", send(encode(call_of(op::kRemove, "/été"))), "\"kind\":\"remove\"");
  expect_has("stopped", send(encode(call_of(op::kStop, ""))), "\"running\":false");
  for (const char *path : {"/été", "/données.bin.00000005.zspart"}) {
    send(encode(call_of(op::kRemove, path)));
    while (g_files.job().running)
      g_files.step();
  }
  files_expect_a_pack();
  expect("all removed", send(encode(call_of(op::kList, "/"))), 200, "{\"result\":\"ok\",\"entries\":[],\"more\":false}");
}

}  // namespace

int main(int argc, char **argv) {
  char pattern[] = "/tmp/zs_card_http_XXXXXX";
  const char *folder = mkdtemp(pattern);
  if (folder == nullptr || argc < 2) {
    std::printf("FAIL no temporary folder, or no call.txt given\n");
    return 1;
  }
  g_files.room = [] { return uint64_t(1000000000); };
  g_files.open(folder);
  test_shared_call(argv[1]);
  test_refused();
  test_transfer();
  test_whole();
  test_calls();
  g_files.close();
  expect("no card", send(encode(call_of(op::kInfo, "/"))), 409, "{\"result\":\"no_card\"}");
  check(rmdir(folder) == 0, "the folder is empty");
  std::printf("card http: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
