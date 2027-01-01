#include "asset_loader.h"

#include <cstdio>

namespace zilloscope {

std::string asset_requests_text(const std::vector<AssetRequest> &requests) {
  std::string text;
  for (const AssetRequest &request : requests) {
    char rest[32];
    std::snprintf(rest, sizeof rest, "\t%08x\t%u\n", unsigned(request.digest), unsigned(request.size));
    text += request.name + rest;
  }
  return text;
}

std::string asset_file_name(const std::string &name, uint32_t digest) {
  char rest[12];
  std::snprintf(rest, sizeof rest, "-%08x", unsigned(digest));
  return name + rest;
}

AssetLoader::Want AssetLoader::want(const std::string &name, uint32_t step) {
  const AssetTable::Entry *entry = table_.find(name);
  if (entry == nullptr || !entry->pack.empty())
    return Want::READY;
  Wanted &wanted = wanted_[name];
  if (wanted.failed) {
    if (step - wanted.failed_step < kRetrySteps)
      return Want::FAILED;
    wanted = Wanted();
  }
  return Want::WAITING;
}

std::vector<AssetRequest> AssetLoader::requests() {
  std::vector<AssetRequest> out;
  for (auto &wanted : wanted_) {
    if (wanted.second.given || wanted.second.failed)
      continue;
    wanted.second.given = true;
    const AssetTable::Entry *entry = table_.find(wanted.first);
    out.push_back({wanted.first, entry->digest, entry->size});
  }
  return out;
}

AssetResult AssetLoader::deliver(const std::string &name, AssetBytes bytes, size_t size, uint32_t step) {
  auto it = wanted_.find(name);
  if (it == wanted_.end())
    return AssetResult::UNEXPECTED;  // not asked for, or there already
  AssetPack pack;
  AssetResult result = pack.open(bytes.get(), size);
  if (result == AssetResult::OK)
    result = pack.check();
  if (result == AssetResult::OK) {
    std::lock_guard<std::mutex> lock(mutex_);
    result = table_.give(name, bytes.get(), size);
    if (result == AssetResult::OK)
      held_[name] = std::move(bytes);
  }
  if (result != AssetResult::OK) {
    failed(name, step);
    return result;
  }
  wanted_.erase(it);
  return AssetResult::OK;
}

void AssetLoader::failed(const std::string &name, uint32_t step) {
  auto it = wanted_.find(name);
  if (it == wanted_.end())
    return;
  it->second.failed = true;
  it->second.failed_step = step;
}

ServedAsset AssetLoader::serve(const std::string &file) const {
  ServedAsset served;
  const std::string name = file.substr(0, file.rfind('-'));
  std::lock_guard<std::mutex> lock(mutex_);
  const AssetTable::Entry *entry = table_.find(name);
  if (entry == nullptr || entry->pack.empty() || asset_file_name(name, entry->digest) != file)
    return served;
  served.data = entry->pack.data();
  served.size = entry->pack.size();
  auto held = held_.find(name);
  if (held != held_.end())
    served.held = held->second;
  return served;
}

void AssetLoader::keep_only(const std::string &name) {
  std::lock_guard<std::mutex> lock(mutex_);
  for (auto it = held_.begin(); it != held_.end();) {
    if (it->first == name) {
      ++it;
      continue;
    }
    table_.take_back(it->first);
    it = held_.erase(it);
  }
}

}  // namespace zilloscope
