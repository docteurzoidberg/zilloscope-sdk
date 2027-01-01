#include "assets.h"

#include <cstring>

#include "bytes.h"
#include "hash.h"

namespace zilloscope {

namespace {

constexpr size_t kDigestAt = 8, kDigestedFrom = 12, kCountAt = 12, kReservedAt = 14, kNameAt = 16;
constexpr size_t kTableAt = kNameAt + kAssetNameSize;
constexpr size_t kEntrySize = kAssetNameSize + 8;  // a section's name, offset and length

// A name's field: one character at least, then zeros to its end.
bool name_holds(const uint8_t *field) {
  size_t length = 0;
  while (length < kAssetNameSize && field[length] != 0) {
    const uint8_t c = field[length++];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
      return false;
  }
  if (length == 0 || length == kAssetNameSize)
    return false;
  for (size_t i = length; i < kAssetNameSize; i++)
    if (field[i] != 0)
      return false;
  return true;
}

}  // namespace

const char *asset_result_name(AssetResult result) {
  switch (result) {
    case AssetResult::OK: return "ok";
    case AssetResult::NOT_A_PACK: return "not_a_pack";
    case AssetResult::TRUNCATED: return "truncated";
    case AssetResult::CORRUPT: return "corrupt";
    case AssetResult::ALTERED: return "altered";
    case AssetResult::UNALIGNED: return "unaligned";
    case AssetResult::UNEXPECTED: return "unexpected";
  }
  return "";
}

AssetResult AssetPack::open(const uint8_t *data, size_t size) {
  *this = AssetPack();
  if (data == nullptr || size < 4)
    return AssetResult::TRUNCATED;
  if (std::memcmp(data, "ZSP1", 4) != 0)
    return AssetResult::NOT_A_PACK;
  if (reinterpret_cast<uintptr_t>(data) % kAssetAlignment != 0)
    return AssetResult::UNALIGNED;
  if (size < kTableAt || size < load_le32(data + 4))
    return AssetResult::TRUNCATED;
  const size_t count = load_le16(data + kCountAt);
  if (size != load_le32(data + 4) || count == 0 || count > kMaxAssetSections || load_le16(data + kReservedAt) != 0 ||
      !name_holds(data + kNameAt) || size - kTableAt < count * kEntrySize)
    return AssetResult::CORRUPT;
  size_t end = kTableAt + count * kEntrySize;  // of what comes before the next section
  for (size_t i = 0; i < count; i++) {
    const uint8_t *entry = data + kTableAt + i * kEntrySize;
    const size_t offset = load_le32(entry + kAssetNameSize), length = load_le32(entry + kAssetNameSize + 4);
    if (!name_holds(entry) || (i > 0 && std::memcmp(entry - kEntrySize, entry, kAssetNameSize) >= 0) ||
        offset % kAssetAlignment != 0 || offset < end || offset > size || length > size - offset)
      return AssetResult::CORRUPT;
    end = offset + length;
  }
  data_ = data;
  size_ = size;
  count_ = count;
  return AssetResult::OK;
}

AssetResult AssetPack::check() const {
  if (empty())
    return AssetResult::NOT_A_PACK;
  return fnv1a(kFnvOffset, data_ + kDigestedFrom, size_ - kDigestedFrom) == digest() ? AssetResult::OK
                                                                                     : AssetResult::ALTERED;
}

const char *AssetPack::name() const { return empty() ? "" : reinterpret_cast<const char *>(data_ + kNameAt); }
uint32_t AssetPack::digest() const { return empty() ? 0 : load_le32(data_ + kDigestAt); }

const uint8_t *AssetPack::entry_(size_t index) const { return data_ + kTableAt + index * kEntrySize; }
const char *AssetPack::section_name(size_t index) const { return reinterpret_cast<const char *>(entry_(index)); }

AssetSection AssetPack::section(size_t index) const {
  const uint8_t *entry = entry_(index);
  return {data_ + load_le32(entry + kAssetNameSize), load_le32(entry + kAssetNameSize + 4)};
}

AssetSection AssetPack::section(const char *name) const {
  size_t low = 0, high = count_;
  while (low < high) {
    const size_t middle = (low + high) / 2;
    const int order = std::strcmp(section_name(middle), name);
    if (order == 0)
      return section(middle);
    if (order < 0)
      low = middle + 1;
    else
      high = middle;
  }
  return {};
}

bool AssetTable::expect(const std::string &name, uint32_t digest, size_t size) {
  return entries_.emplace(name, Entry{digest, size, AssetPack()}).second;
}

AssetResult AssetTable::give(const std::string &name, const uint8_t *data, size_t size) {
  AssetPack pack;
  const AssetResult result = pack.open(data, size);
  if (result != AssetResult::OK)
    return result;
  auto it = entries_.find(name);
  if (it == entries_.end() || name != pack.name() || it->second.digest != pack.digest() ||
      it->second.size != pack.size())
    return AssetResult::UNEXPECTED;
  it->second.pack = pack;
  return AssetResult::OK;
}

void AssetTable::take_back(const std::string &name) {
  auto it = entries_.find(name);
  if (it != entries_.end())
    it->second.pack = AssetPack();
}

const AssetTable::Entry *AssetTable::find(const std::string &name) const {
  auto it = entries_.find(name);
  return it == entries_.end() ? nullptr : &it->second;
}

const AssetPack &AssetTable::pack(const std::string &name) const {
  static const AssetPack kNone;
  const Entry *entry = find(name);
  return entry == nullptr ? kNone : entry->pack;
}

}  // namespace zilloscope
