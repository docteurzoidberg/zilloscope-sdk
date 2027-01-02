#include "card_http.h"

#include <algorithm>
#include <cstdio>

#include "../zilloscope/asset_files.h"
#include "../zilloscope/bytes.h"
#include "../zilloscope_web/protocol.h"

namespace zilloscope {

namespace op = web_protocol::files;

namespace {

std::string number(const char *name, uint64_t value) {
  return std::string(",\"") + name + "\":" + std::to_string(value);
}

std::string entry_fields(const CardEntry &entry) {
  return (entry.folder ? std::string(",\"folder\":true") : number("size", entry.size)) +
         number("modified", entry.modified);
}

std::string job_json(const CardJob &job) {
  return std::string(",\"job\":{\"kind\":\"") + (job.kind == CardJob::COUNT ? "count" : job.kind == CardJob::REMOVE ? "remove" : "check") +
         "\",\"path\":" + web_json_string(job.path) + ",\"running\":" + (job.running ? "true" : "false") +
         ",\"result\":\"" + card_result_name(job.result) + "\"" + number("files", job.files) +
         number("folders", job.folders) + number("bytes", job.bytes) + "}";
}

}  // namespace

void CardExchange::begin(size_t total) {
  this->total_ = total;
  this->received_ = 0;
  this->parsed_ = this->lost_ = false;
  this->refused_ = total > kMaxHead + op::kMaxSlice;
  this->call_ = CardCall();
  this->held_.clear();
  this->first_.clear();
  this->left_ = 0;
  this->result_ = CardResult::OK;
}

// The call's fields, once they are all there: false until then, or if it is refused. What follows them stays held.
bool CardExchange::parse_() {
  ByteReader in(this->held_.data(), this->held_.size());
  CardCall call;
  call.op = in.u8();
  call.replace = (in.u8() & 1) != 0;
  call.token = in.u32();
  call.size = in.u32();
  call.offset = in.u32();
  call.length = in.u32();
  for (std::string *text : {&call.path, &call.to}) {
    if (in.ok() && in.left() >= 2 && load_le16(in.rest()) > kMaxCardPath) {
      this->refused_ = true;
      return false;
    }
    *text = in.long_text();
  }
  if (!in.ok())
    return false;
  const size_t body = this->total_ - (this->held_.size() - in.left());
  if (call.op < op::kInfo || call.op > op::kLast || (call.op == op::kWrite ? body > op::kMaxSlice : body != 0)) {
    this->refused_ = true;
    return false;
  }
  this->held_.erase(this->held_.begin(), this->held_.end() - in.left());
  this->call_ = std::move(call);
  this->parsed_ = true;
  return true;
}

void CardExchange::receive(const uint8_t *data, size_t length) {
  this->received_ += length;
  if (this->refused_)
    return;
  if (this->received_ > this->total_) {
    this->refused_ = true;
    return;
  }
  if (!this->parsed_) {
    this->held_.insert(this->held_.end(), data, data + length);
    if (!this->parse_())
      return;
    std::vector<uint8_t> rest;
    rest.swap(this->held_);
    this->write_(rest.data(), rest.size());
    return;
  }
  this->write_(data, length);
}

void CardExchange::write_(const uint8_t *data, size_t length) {
  while (length > 0 && this->result_ == CardResult::OK && !this->lost_) {
    const size_t taken = std::min(length, kPiece - this->held_.size());
    this->held_.reserve(kPiece);
    this->held_.insert(this->held_.end(), data, data + taken);
    data += taken;
    length -= taken;
    if (this->held_.size() < kPiece)
      return;
    this->lost_ = !this->run_([this](CardFiles &files) {
      this->result_ = files.upload_write({this->call_.path, this->call_.token, this->call_.size, this->call_.replace},
                                         this->call_.offset, this->held_.data(), this->held_.size());
    });
    if (this->result_ == CardResult::OK)
      this->call_.offset += uint32_t(this->held_.size());
    this->held_.clear();
  }
}

WebAnswer CardExchange::answer_(CardResult result, const std::string &more) const {
  WebAnswer answer;
  answer.status = result == CardResult::OK ? 200 : 409;
  answer.body = std::string("{\"result\":\"") + card_result_name(result) + "\"" + more + "}";
  return answer;
}

WebAnswer CardExchange::finish() {
  const CardCall &call = this->call_;
  WebAnswer answer;
  if (this->refused_ || !this->parsed_ || this->received_ != this->total_) {
    answer.status = 400;
    answer.body = "{\"result\":\"not_a_call\"}";
    this->begin(0);
    return answer;
  }
  this->parsed_ = false;  // answered once
  bool done = !this->lost_;
  if (done && this->result_ == CardResult::OK)
    done = this->run_([this, &call, &answer](CardFiles &files) {
      const CardUpload upload{call.path, call.token, call.size, call.replace};
      CardResult result = CardResult::OK;
      std::string more;
      switch (call.op) {
        case op::kInfo: {
          CardEntry entry;
          result = files.info(call.path, entry);
          if (result == CardResult::OK)
            more = entry_fields(entry) + number("free", files.room ? files.room() : 0);
          break;
        }
        case op::kList: {
          std::vector<CardEntry> entries;
          bool follow = false;
          const size_t most = std::min(size_t(call.length), kMaxPage);
          result = files.list(call.path, call.offset, most == 0 ? kMaxPage : most, entries, follow);
          if (result != CardResult::OK)
            break;
          more = ",\"entries\":[";
          for (size_t i = 0; i < entries.size(); i++)
            more += std::string(i ? "," : "") + "{\"name\":" + web_json_string(entries[i].name) +
                    entry_fields(entries[i]) + "}";
          more += std::string("],\"more\":") + (follow ? "true" : "false");
          break;
        }
        case op::kRead:
          this->left_ = std::min(call.length, uint32_t(op::kMaxSlice));
          result = files.read(call.path, call.offset, std::min(size_t(this->left_), kPiece), this->first_);
          answer.pieces = result == CardResult::OK;
          break;
        case op::kFolder:
          result = files.make_folder(call.path);
          break;
        case op::kMove:
          result = files.move(call.path, call.to);
          break;
        case op::kBegin: {
          uint64_t offset = 0;
          result = files.upload_begin(upload, offset);
          more = number("offset", offset);
          break;
        }
        case op::kWrite:
          result = files.upload_write(upload, call.offset, this->held_.data(), this->held_.size());
          if (result != CardResult::OK)
            break;
          result = files.sync();
          more = number("offset", call.offset + this->held_.size());
          break;
        case op::kEnd:
          result = files.upload_end(upload);
          if (result == CardResult::OK && files.job().running && files.job().kind == CardJob::CHECK &&
              files.job().path == call.path)
            more = job_json(files.job());
          break;
        case op::kPacks: {
          std::vector<CardPack> expected;
          std::vector<CardEntry> others;
          result = files.packs(expected, others);
          const std::string folder = std::string("/") + kOwnFolder + "/" + kAssetFolder + "/";
          more = ",\"packs\":[";
          for (size_t i = 0; i < expected.size(); i++) {
            char digest[9];
            std::snprintf(digest, sizeof digest, "%08x", unsigned(expected[i].digest));
            more += std::string(i ? "," : "") + "{\"name\":" + web_json_string(expected[i].name) + ",\"digest\":\"" + digest +
                    "\"" + number("size", expected[i].size) + ",\"path\":" + web_json_string(folder + expected[i].file) +
                    ",\"there\":" + (expected[i].there ? "true" : "false") + "}";
          }
          more += "],\"others\":[";
          for (size_t i = 0; i < others.size(); i++)
            more += std::string(i ? "," : "") + "{\"path\":" + web_json_string(folder + others[i].name) +
                    number("size", others[i].size) + "}";
          more += "]";
          if (result != CardResult::OK)
            more.clear();
          break;
        }
        case op::kCancel:
          result = files.upload_cancel(upload);
          break;
        case op::kCount:
        case op::kRemove:
        case op::kCheck:
          result = files.start(call.op == op::kCount    ? CardJob::COUNT
                               : call.op == op::kRemove ? CardJob::REMOVE
                                                        : CardJob::CHECK,
                               call.path);
          if (result == CardResult::OK)
            more = job_json(files.job());
          break;
        case op::kStop:
          files.cancel();
          more = job_json(files.job());
          break;
        default:  // kJob
          more = job_json(files.job());
          break;
      }
      const bool pieces = answer.pieces;
      answer = this->answer_(result, more);
      if (pieces) {
        answer.pieces = true;
        answer.type = "application/octet-stream";
      }
    });
  else if (done)
    answer = this->answer_(this->result_);  // a piece of the slice was refused
  if (!done) {
    answer = WebAnswer();
    answer.status = 500;
    answer.body = "{\"result\":\"no_answer\"}";
  }
  std::vector<uint8_t>().swap(this->held_);
  return answer;
}

bool CardExchange::read(std::vector<uint8_t> &piece) {
  piece.clear();
  if (!this->first_.empty()) {
    piece.swap(this->first_);
  } else if (this->left_ > 0) {
    const size_t asked = std::min(size_t(this->left_), kPiece);
    CardResult result = CardResult::FAILED;
    if (!this->run_([&](CardFiles &files) { result = files.read(this->call_.path, this->call_.offset, asked, piece); }) ||
        result != CardResult::OK)
      return false;
  }
  const size_t asked = std::min(size_t(this->left_), kPiece);
  this->call_.offset += uint32_t(piece.size());
  this->left_ = piece.size() < asked ? 0 : this->left_ - uint32_t(piece.size());  // short: the file's end
  return true;
}

}  // namespace zilloscope
