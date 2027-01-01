#pragma once
// The packs of assets a display expects without having their bytes (assets.h, AssetTable): a mirror asks the display
// for them, a display its memory card (asset_files.h). As for the downloaded icons (remote_icons.h), no platform here: a type that is about to start wants its
// pack, the platform takes the requests (each given once), brings the bytes its own way and hands them back; they are
// checked whole, then the table has them. One that could not be brought is asked again after kRetrySteps.
//
// Who asks says which of the packs brought are kept (keep_only): a mirror, that of the type that runs; a display, those
// loaded ahead too (controller_assets.cpp).
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "assets.h"

namespace zilloscope {

// The bytes of a pack brought, from malloc (or heap_caps_malloc: aligned, freed the same way).
struct FreeAssetBytes {
  void operator()(uint8_t *bytes) const { std::free(bytes); }
};
using AssetBytes = std::unique_ptr<uint8_t[], FreeAssetBytes>;

struct AssetRequest {
  std::string name;
  uint32_t digest;
  size_t size;
};

// Requests as text, one a line: "name\tdigest\tsize", the digest in 8 hexadecimal digits (a module gives them so to its
// JavaScript).
std::string asset_requests_text(const std::vector<AssetRequest> &requests);

// A pack as a display's web server sends it to a mirror: its bytes stay there while this is held, even if the effect
// that reads them leaves. False when there is none.
struct ServedAsset {
  const uint8_t *data{nullptr};
  size_t size{0};
  std::shared_ptr<const uint8_t[]> held;  // empty for a pack of the firmware's flash
  explicit operator bool() const { return data != nullptr; }
};
// What a pack is called there, and in the files made beside a mirror module: "<name>-<digest>", another content another
// name, so that a reader may keep it for ever.
std::string asset_file_name(const std::string &name, uint32_t digest);

// A pack kept in a file (asset_files.h): there, or why it is not. In the display state by its number: one is added at the
// end.
enum class AssetFileState : uint8_t {
  READY,       // read and checked
  NO_CARD,     // no card, or taken out meanwhile
  ABSENT,      // no such file
  UNREADABLE,  // the file is there, reading it failed
  REFUSED,     // read, but not the pack asked for: AssetRead::refusal says why
  NO_MEMORY,
};
const char *asset_file_state_name(AssetFileState state);  // "ready", "no_card"...

class AssetLoader {
 public:
  enum class Want : uint8_t {
    READY,    // its bytes are there, or it has no pack
    WAITING,  // asked for
    FAILED,   // could not be brought: asked again later
  };
  static constexpr uint32_t kRetrySteps = 300;  // ~10 s

  explicit AssetLoader(AssetTable &table) : table_(table) {}

  // A type wants its pack at a step: asked for if its bytes are not there.
  Want want(const std::string &name, uint32_t step);
  // The requests not given yet, each once.
  std::vector<AssetRequest> requests();
  // Whether a pack asked for has neither come nor failed yet.
  bool busy() const;
  // Whether want() would say FAILED, without asking for it.
  bool failing(const std::string &name, uint32_t step) const;
  // The failures forgotten: what could not be brought is asked for again when next wanted.
  void retry();
  // The bytes of a pack asked for. Not OK: they are dropped, and the request has failed. `checked`: their digest has
  // been already (asset_files.h, in the card's task); reading them all again would hold the display's loop.
  AssetResult deliver(const std::string &name, AssetBytes bytes, size_t size, uint32_t step, bool checked = false);
  void failed(const std::string &name, uint32_t step, AssetFileState why = AssetFileState::UNREADABLE);
  // Why it could not be brought the last time; READY when it never failed, or came since.
  AssetFileState failure(const std::string &name) const;
  // Whether a pack's bytes are to be brought, or were: not those of the firmware's flash.
  bool brought(const std::string &name) const;
  // Drops the bytes brought for the other packs: no type may still read them.
  void keep_only(const std::vector<std::string> &names);
  // The pack of that file name (asset_file_name), if it is expected and its bytes are there. From any task.
  ServedAsset serve(const std::string &file) const;

 private:
  struct Wanted {
    bool given{false}, failed{false};
    uint32_t failed_step{0};
  };
  AssetTable &table_;
  std::map<std::string, Wanted> wanted_;
  std::map<std::string, AssetFileState> failures_;
  std::map<std::string, std::shared_ptr<uint8_t[]>> held_;
  mutable std::mutex mutex_;  // what serve() reads, changed by the others
};

}  // namespace zilloscope
