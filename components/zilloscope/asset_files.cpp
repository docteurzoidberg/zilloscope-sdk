#include "asset_files.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>

namespace zilloscope {

const char *asset_file_state_name(AssetFileState state) {
  switch (state) {
    case AssetFileState::READY: return "ready";
    case AssetFileState::NO_CARD: return "no_card";
    case AssetFileState::ABSENT: return "absent";
    case AssetFileState::UNREADABLE: return "unreadable";
    case AssetFileState::REFUSED: return "refused";
    case AssetFileState::NO_MEMORY: return "no_memory";
  }
  return "?";
}

std::string asset_file(const AssetRequest &request) { return asset_file_name(request.name, request.digest) + ".zsp"; }

void AssetFiles::open(const std::string &folder) {
  this->stop_();
  this->folder_ = folder;
}

void AssetFiles::close() {
  this->stop_();
  this->folder_.clear();
}

void AssetFiles::ask(const AssetRequest &request) {
  for (const AssetRequest &asked : this->asked_)
    if (asked.name == request.name && asked.digest == request.digest)
      return;
  this->asked_.push_back(request);
}

bool AssetFiles::step(AssetRead &out) {
  if (this->asked_.empty())
    return false;
  if (this->folder_.empty())
    return this->finish_(out, AssetFileState::NO_CARD);
  const AssetRequest &request = this->asked_.front();

  if (this->file_ < 0) {
    errno = 0;
    this->file_ = ::open((this->folder_ + "/" + asset_file(request)).c_str(), O_RDONLY);
    if (this->file_ < 0)
      return this->finish_(out, errno == ENOENT ? AssetFileState::ABSENT : AssetFileState::UNREADABLE);
    struct stat info;
    if (::fstat(this->file_, &info) != 0)
      return this->finish_(out, AssetFileState::UNREADABLE);
    const size_t size = size_t(info.st_size);
    if (size != request.size)
      return this->finish_(out, AssetFileState::REFUSED,
                           size < request.size ? AssetResult::TRUNCATED : AssetResult::UNEXPECTED);
    this->bytes_.reset(this->allocate_(request.size));
    if (!this->bytes_)
      return this->finish_(out, AssetFileState::NO_MEMORY);
    return false;
  }

  if (this->read_ < request.size) {
    const size_t piece = std::min(kAssetPiece, request.size - this->read_);
    const ssize_t got = ::read(this->file_, this->bytes_.get() + this->read_, piece);
    if (got <= 0)
      return this->finish_(out, AssetFileState::UNREADABLE);
    this->read_ += size_t(got);
    return false;
  }

  AssetPack pack;
  AssetResult result = pack.open(this->bytes_.get(), request.size);
  if (result == AssetResult::OK && (pack.digest() != request.digest || request.name != pack.name()))
    result = AssetResult::UNEXPECTED;
  if (result == AssetResult::OK)
    result = pack.check();
  return this->finish_(out, result == AssetResult::OK ? AssetFileState::READY : AssetFileState::REFUSED, result);
}

bool AssetFiles::finish_(AssetRead &out, AssetFileState state, AssetResult refusal) {
  out.request = this->asked_.front();
  out.state = state;
  out.refusal = refusal;
  out.bytes.reset();
  if (state == AssetFileState::READY)
    out.bytes = std::move(this->bytes_);
  this->stop_();
  this->asked_.pop_front();
  return true;
}

void AssetFiles::stop_() {
  if (this->file_ >= 0)
    ::close(this->file_);
  this->file_ = -1;
  this->bytes_.reset();
  this->read_ = 0;
}

}  // namespace zilloscope
