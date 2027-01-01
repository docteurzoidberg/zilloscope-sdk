#pragma once
// A pack of assets: the heavy data of a type (an effect's pictures, its sceneries, its tables) in one block of bytes,
// written by assets.py and read in place, without a copy, wherever it is: the firmware's flash, or memory it was
// loaded into (a mirror that asked the display for it). Checked by tests/assets/vectors.txt (tests/contracts_test.cpp),
// natively and in WebAssembly.
//
// The bytes, numbers in little-endian order:
//   "ZSP1"
//   u32 size       the whole pack's bytes
//   u32 digest     FNV-1a of all that follows it: the pack's identity (two versions never share one) and its check
//   u16 count      its sections, 1 to kMaxAssetSections
//   u16 0
//   name           kAssetNameSize bytes, [a-z0-9_], filled with zeros, the last one always zero
//   count times:   a section's name (as above), u32 offset from the pack's start, u32 length;
//                  in rising order of their names, and of their offsets
//   the sections' bytes, each from a multiple of kAssetAlignment (zeros between them)
//
// No pointer in it: a section refers to another by offsets or indices of its own. Its numbers are read in place
// (AssetSection::array): every platform of the core is little-endian.
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <type_traits>

namespace zilloscope {

constexpr size_t kAssetAlignment = 4;  // of the pack itself, and of its sections within it
constexpr size_t kAssetNameSize = 24;
constexpr size_t kMaxAssetSections = 256;

enum class AssetResult : uint8_t {
  OK,
  NOT_A_PACK,  // another file, or another version of the format
  TRUNCATED,   // the data ends too soon
  CORRUPT,     // a size, a name or an offset that does not hold
  ALTERED,     // its digest is not its bytes'
  UNALIGNED,   // not at a multiple of kAssetAlignment in memory
  UNEXPECTED,  // a whole pack, but not the one the display's configuration names (AssetTable)
};
const char *asset_result_name(AssetResult result);  // "ok", "not_a_pack", "truncated"...

// A section's bytes, in the pack; none (data nullptr) for one the pack does not have.
struct AssetSection {
  const uint8_t *data{nullptr};
  size_t size{0};

  explicit operator bool() const { return data != nullptr; }
  // Its bytes as values of T, in place; nullptr when they are not a whole number of them.
  template<typename T> const T *array() const {
    static_assert(std::is_trivially_copyable<T>::value, "read in place");
    static_assert(alignof(T) <= kAssetAlignment, "the sections are aligned to kAssetAlignment");
    return data != nullptr && size % sizeof(T) == 0 ? reinterpret_cast<const T *>(data) : nullptr;
  }
  template<typename T> size_t count() const { return size / sizeof(T); }
};

// A view of a pack: the bytes stay its owner's, and must outlive it.
class AssetPack {
 public:
  // Reads the header and the table, not the sections: as quick for a large pack as for a small one. Not OK: the view is
  // empty.
  AssetResult open(const uint8_t *data, size_t size);
  // Reads every byte: OK when they are those assets.py wrote. For a pack that travelled (a download, a file); an
  // empty view is NOT_A_PACK.
  AssetResult check() const;

  bool empty() const { return data_ == nullptr; }
  const char *name() const;  // "" when empty
  uint32_t digest() const;   // 0 when empty
  const uint8_t *data() const { return data_; }
  size_t size() const { return size_; }

  size_t section_count() const { return count_; }
  const char *section_name(size_t index) const;  // index < section_count()
  AssetSection section(size_t index) const;
  AssetSection section(const char *name) const;

 private:
  const uint8_t *entry_(size_t index) const;
  const uint8_t *data_{nullptr};
  size_t size_{0}, count_{0};
};

// The packs the types of a display read, by name: an effect's has the name of its type (registry.register_effect,
// assets=). What a pack is (its digest, its size) is known from the configuration, apart from its bytes, which may be
// in the firmware or not be there yet: only the first is in the display's fingerprint.
class AssetTable {
 public:
  struct Entry {
    uint32_t digest;
    size_t size;
    AssetPack pack;  // empty until its bytes are given
  };

  // False if a pack of that name is already expected: the first one stays.
  bool expect(const std::string &name, uint32_t digest, size_t size);
  // The bytes of an expected pack, which must outlive the table. Refused, the entry stays as it was: what open() says,
  // or UNEXPECTED for another name, digest or size. Only the header is read: check() those that travelled.
  AssetResult give(const std::string &name, const uint8_t *data, size_t size);
  // Expected still, its bytes gone: their owner drops them.
  void take_back(const std::string &name);
  // nullptr if no pack of that name is expected.
  const Entry *find(const std::string &name) const;
  // An expected pack's view, empty when its bytes are not there: a type reads it when it is made, at its start.
  const AssetPack &pack(const std::string &name) const;
  const std::map<std::string, Entry> &entries() const { return entries_; }

 private:
  std::map<std::string, Entry> entries_;
};

}  // namespace zilloscope
