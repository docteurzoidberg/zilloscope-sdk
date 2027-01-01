#pragma once
// The memory card's files over HTTP (card_files.h), for the page's file explorer and the tools: one address,
// POST /zilloscope/files, Content-Type application/octet-stream. The device (sd_esphome.cpp) and the simulator
// (sim/port/sim.cpp, web/simulator/server/web.ts) share this code; the client is web/common/card-files.ts.
//
// The body of a call, little endian (a text: its length u16, then its UTF-8 bytes; all the fields, whatever the call):
//   op u8 (web_protocol::files, from protocol.json), flags u8 (1: replace), token u32, size u32, offset u32, length u32,
//   path text, to text; then, for WRITE, the slice's bytes (kMaxSlice at most).
//
//   INFO    path                          -> "folder", "size", "modified", "free"
//   LIST    path, offset, length          -> "entries":[{"name","folder"|"size","modified"}], "more": a page from the
//                                            `offset`th entry, `length` at most (kMaxPage)
//   READ    path, offset, length          -> the bytes (application/octet-stream); fewer than asked at the file's end
//   FOLDER  path                          (a folder made)
//   MOVE    path, to
//   BEGIN   path, token, size, replace    -> "offset": where to go on from
//   WRITE   path, token, size, replace, offset, bytes   -> "offset": the next one
//   END     path, token, size, replace    (the file in its place)
//   CANCEL  path, token
//   COUNT, REMOVE, CHECK  path            -> "job"; JOB: how it goes; STOP: ends it. CHECK: a pack of assets read
//   PACKS                                 -> "packs":[{"name","digest","size","path","there"}], those the display expects on
//                                            its card; "others":[{"path","size"}], the files of the packs' folder of no
//                                            more use. END of a pack answers a "job" too, CHECK: it is read back first.
//
// Answered by JSON with "result" (card_result_name): status 200 when it is "ok", 409 otherwise; READ by the bytes. 400: not a
// call; 500: the card's task does not answer. Requests of other sites' pages are refused before they come here (403).
//
// A transfer goes by slices, each a request with its position: progress, cancel, and a cut that costs one slice. A call
// that is not WRITE does nothing until its body is whole.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../zilloscope_web/protocol_types.h"
#include "card_files.h"

namespace zilloscope {

constexpr const char *kCardFilesUrl = "/zilloscope/files";

struct CardCall {
  uint8_t op{0};
  bool replace{false};
  uint32_t token{0}, size{0}, offset{0}, length{0};
  std::string path, to;
};

struct CardAnswer {
  int status{200};
  bool bytes{false};  // READ: the bytes follow, by read()
  std::string json;
};

class CardExchange {
 public:
  static constexpr size_t kMaxPage = 50;
  static constexpr size_t kPiece = 8192;  // read or written at once: the card's other users wait for no more
  static constexpr size_t kFields = 18;   // the numbers, before the texts
  static constexpr size_t kMaxHead = kFields + 2 * (2 + kMaxCardPath);

  // Does some work on the card's files, where they are (the card's task), and returns once it is done; false: it was not,
  // and will not be.
  using Run = std::function<bool(const std::function<void(CardFiles &)> &work)>;
  explicit CardExchange(Run run) : run_(std::move(run)) {}

  // A request: begin with its body's length, its bytes as they come, then finish. One at a time; a begin forgets a
  // request that was cut.
  void begin(size_t total);
  void receive(const uint8_t *data, size_t length);
  CardAnswer finish();
  // After an answer with bytes: the next ones, none at the end. False: the card failed meanwhile, the answer cannot
  // be whole.
  bool read(std::vector<uint8_t> &piece);

 private:
  bool parse_();
  void write_(const uint8_t *data, size_t length);
  CardAnswer answer_(CardResult result, const std::string &more = "") const;

  Run run_;
  size_t total_{0}, received_{0};
  bool parsed_{false}, refused_{false}, lost_{false};
  CardCall call_;
  std::vector<uint8_t> held_;  // the head until it is whole, then a piece to write
  uint32_t left_{0};           // READ: bytes still to give
  std::vector<uint8_t> first_;
  CardResult result_{CardResult::OK};
};

}  // namespace zilloscope
