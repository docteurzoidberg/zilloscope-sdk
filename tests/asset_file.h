#pragma once
// A pack of assets read from its file, for the tests of the type that reads it:
//   zilloscope_test::AssetFile file(ZS_COMPONENT_DIR "/<type>.zsp");
//   MyEffect effect(params, file.pack());
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../components/zilloscope/assets.h"

namespace zilloscope_test {

class AssetFile {
 public:
  explicit AssetFile(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    words_.resize((bytes.size() + 3) / 4);  // whole words: aligned as the packs are
    if (!bytes.empty())
      std::memcpy(words_.data(), bytes.data(), bytes.size());
    zilloscope::AssetResult result = pack_.open(reinterpret_cast<const uint8_t *>(words_.data()), bytes.size());
    if (result == zilloscope::AssetResult::OK)
      result = pack_.check();
    if (result != zilloscope::AssetResult::OK) {
      std::printf("FAIL %s: %s\n", path.c_str(), asset_result_name(result));
      std::exit(1);
    }
  }
  AssetFile(const AssetFile &) = delete;
  AssetFile &operator=(const AssetFile &) = delete;
  const zilloscope::AssetPack &pack() const { return pack_; }

 private:
  std::vector<uint32_t> words_;
  zilloscope::AssetPack pack_;
};

}  // namespace zilloscope_test
