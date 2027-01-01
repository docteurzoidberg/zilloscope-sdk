#include "image_store.h"

#include <algorithm>

namespace zilloscope {

std::vector<StoredImageInfo> MemoryImageStore::list() {
  std::vector<StoredImageInfo> out;
  for (const auto &entry : this->images_) {
    out.push_back(entry.second.info);
    out.back().length = entry.second.pixels.size();
  }
  std::stable_sort(out.begin(), out.end(), [](const StoredImageInfo &a, const StoredImageInfo &b) {
    return a.saved != b.saved ? a.saved > b.saved : a.id > b.id;
  });
  return out;
}

uint64_t MemoryImageStore::used() {
  size_t used = 0;
  for (const auto &entry : this->images_)
    used += entry.second.pixels.size();
  return used;
}

bool MemoryImageStore::begin(const StoredImageInfo &info, size_t length) {
  this->abort();
  if (this->used() + length > this->capacity_)
    return false;
  this->pending_ = Image{info, {}};
  this->pending_.pixels.reserve(length);
  this->expected_ = length;
  this->writing_ = true;
  return true;
}

bool MemoryImageStore::append(const uint8_t *data, size_t length) {
  if (!this->writing_ || this->pending_.pixels.size() + length > this->expected_)
    return false;
  this->pending_.pixels.insert(this->pending_.pixels.end(), data, data + length);
  return true;
}

bool MemoryImageStore::commit() {
  if (!this->writing_ || this->pending_.pixels.size() != this->expected_)
    return false;
  this->writing_ = false;
  const std::string id = this->pending_.info.id;
  this->images_[id] = std::move(this->pending_);
  return true;
}

void MemoryImageStore::abort() {
  this->writing_ = false;
  this->pending_ = Image{};
}

bool MemoryImageStore::read(const std::string &id, size_t length, std::vector<uint8_t> &out) {
  auto found = this->images_.find(id);
  if (found == this->images_.end() || found->second.pixels.size() != length)
    return false;
  out.insert(out.end(), found->second.pixels.begin(), found->second.pixels.end());
  return true;
}

}  // namespace zilloscope
