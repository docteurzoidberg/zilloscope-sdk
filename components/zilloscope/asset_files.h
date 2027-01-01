#pragma once
// The packs of assets kept in files, on a memory card: a folder with one file per pack, <name>-<digest>.zsp
// (asset_file_name), another content another file. The device's card (zilloscope_sd, from its task) and the simulator's
// folder read them with this same code, plain POSIX files: one piece is one read of the card, straight to its place.
//
// A pack is read whole into memory of its own (the device's PSRAM), one piece at a time: who owns the card serves its
// other users between two pieces. Its size is checked before anything is read, its bytes once they are all there: what
// comes out is the pack asked for, or the reason why not.
#include <cstdint>
#include <deque>
#include <string>

#include "asset_loader.h"

namespace zilloscope {

constexpr const char *kAssetFolder = "assets";  // in the folder the display has on the card
constexpr size_t kAssetPiece = 16384;           // whole sectors of a card

// What became of a pack asked for.
struct AssetRead {
  AssetRequest request;
  AssetFileState state{AssetFileState::NO_CARD};
  AssetResult refusal{AssetResult::OK};
  AssetBytes bytes;  // READY: request.size bytes
};

// The file of a pack, in that folder.
std::string asset_file(const AssetRequest &request);

class AssetFiles {
 public:
  using Allocate = uint8_t *(*) (size_t size);  // freed by free(): malloc, heap_caps_malloc

  explicit AssetFiles(Allocate allocate) : allocate_(allocate) {}
  ~AssetFiles() { this->stop_(); }
  AssetFiles(const AssetFiles &) = delete;
  AssetFiles &operator=(const AssetFiles &) = delete;

  // The card is in: its packs are in `folder`, which may not exist.
  void open(const std::string &folder);
  // The card goes: the file being read is closed at once; the next steps end every pack asked for as NO_CARD, or read
  // it from its start if the card is back in.
  void close();

  // Asks for a pack, read after those asked for before; one already asked for is not asked twice.
  void ask(const AssetRequest &request);
  bool busy() const { return !this->asked_.empty(); }
  // The file open now, "" for none: not to be removed meanwhile.
  std::string reading() const { return this->file_ < 0 ? std::string() : asset_file(this->asked_.front()); }
  // One piece of work: a file opened, kAssetPiece bytes at most read, or a whole pack checked. True when a pack is
  // done: `out` has it, or why not.
  bool step(AssetRead &out);

 private:
  bool finish_(AssetRead &out, AssetFileState state, AssetResult refusal = AssetResult::OK);
  void stop_();

  Allocate allocate_;
  std::string folder_;  // empty: no card
  std::deque<AssetRequest> asked_;
  // The first one asked for, once its file is open
  int file_{-1};
  AssetBytes bytes_;
  size_t read_{0};
};

}  // namespace zilloscope
