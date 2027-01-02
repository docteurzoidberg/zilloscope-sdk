#pragma once
// The files of the memory card, for a file explorer and for what sends files to the display: folders listed, files read
// and received by slices, renamed, moved, removed. The device's card (sd_esphome.h, from its task) and the simulator's
// folder share this code, plain POSIX files.
//
// A path is the card's, from its root, in UTF-8: "/photos/été.png"; "/" is the root. What FAT does not take is refused,
// and ".." with it: a path never leaves the card.
//
// The display has its own folder on it, kOwnFolder. Its files are only read and removed here: their names are what they
// are. Hidden altogether unless CardShown::ALL. Its packs of assets are apart, shown or not: those it expects are received,
// read back before they are in their place, and those it no longer expects are removed.
//
// Every call is one short piece of work, so that the card's other users are served in between: a slice, a page of a
// list. What may take long (a folder removed with all it has) is a job, a step at a time. A file received goes to a
// partial file beside its place, <name>.<token>.zspart, renamed once whole: cut, it goes on from where it was, the token
// telling that it is the same file (the sender makes it from the file's name, size and date).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "../zilloscope/transfer.h"

namespace zilloscope {

class AssetFiles;      // zilloscope/asset_files.h
struct AssetRequest;   // zilloscope/asset_loader.h
class FileImageStore;  // zilloscope_web/file_image_store.h

constexpr const char *kOwnFolder = "zilloscope";
constexpr const char *kPartialSuffix = ".zspart";
constexpr size_t kMaxCardPath = 512;              // bytes
constexpr uint64_t kMaxCardFile = 0x7FFFFFFF;     // 2 GB: a position in a file is a signed 32-bit number on the ESP32

enum class CardResult : uint8_t {
  OK,
  NO_CARD,
  BAD_NAME,    // not a path FAT takes, or a folder into itself
  NOT_FOUND,
  EXISTS,
  NOT_FOLDER,
  NOT_FILE,
  PROTECTED,   // the display's own folder, or the root
  IN_USE,      // read or written by the display just now
  NO_ROOM,
  TOO_LARGE,   // beyond kMaxCardFile
  UNEXPECTED,  // not a pack of assets the display expects
  DAMAGED,     // a pack that is not what its name says
  BAD_OFFSET,  // not where the partial file ends
  BUSY,        // a job is running
  FAILED,      // the card
};
const char *card_result_name(CardResult result);  // "ok", "no_card"...

// What of the card is shown, listed, read and changed (the option files: of the sd capability). Whatever it is, the packs
// of assets are received.
enum class CardShown : uint8_t {
  NONE,
  OWN,  // the user's files: all but the display's own folder
  ALL,
};
CardShown card_shown(const std::string &files);  // "none", "all"; "own" otherwise

struct CardEntry {
  std::string name;
  bool folder{false};
  uint64_t size{0};      // a file's
  uint32_t modified{0};  // seconds since 1970
};

// A file being received.
struct CardUpload {
  std::string path;
  uint32_t token{0};
  uint64_t size{0};
  bool replace{false};  // the file already there, if any; else EXISTS
};

struct CardJob {
  enum Kind : uint8_t { COUNT, REMOVE, CHECK } kind{COUNT};
  std::string path;
  bool running{false};
  CardResult result{CardResult::OK};  // once it is over
  uint32_t files{0}, folders{0};      // counted or removed so far, `path` included
  uint64_t bytes{0};                  // COUNT: the files'; CHECK: read so far
};

// A pack of assets the display expects on the card, and what the card has.
struct CardPack {
  std::string name, file;  // the file's name, in the folder of the packs
  uint32_t digest{0};
  uint64_t size{0};
  bool there{false};  // a file of its name and size: CHECK reads it
};

class CardFiles {
 public:
  ~CardFiles() { this->close(); }

  // The card is in: its root is the folder `root`.
  void open(const std::string &root);
  // The card goes: nothing stays open, the job ends.
  void close();
  void show(CardShown shown) { this->shown_ = shown; }
  // The packs of assets the display expects on the card.
  void expect_packs(const std::vector<AssetRequest> &packs);

  // What the owner of the card tells: its free bytes; whether the display uses a file now; and is told: a file of the
  // display's own folder removed. Paths as above.
  std::function<uint64_t()> room;
  std::function<bool(const std::string &path)> in_use;
  std::function<void(const std::string &path)> removed_own;
  // A file's time as stat() gives it -> seconds since 1970, where the two differ (FAT keeps the local time).
  std::function<uint32_t(uint32_t time)> epoch_of;
  // A pack received, whole, in its place.
  std::function<void()> pack_received;
  // How far the file being received is: at its start, at each slice, as a pack is read back, at its end. A sender that
  // goes away says nothing.
  std::function<void(const Transfer &)> transfer;

  // Entries of a folder, `most` at most after the `from` first ones, as the card has them; `more`: others follow.
  CardResult list(const std::string &path, size_t from, size_t most, std::vector<CardEntry> &out, bool &more);
  CardResult info(const std::string &path, CardEntry &out);
  // Bytes of a file added to `out`; fewer than `length` at its end.
  CardResult read(const std::string &path, uint64_t offset, size_t length, std::vector<uint8_t> &out);
  CardResult make_folder(const std::string &path);
  // Renames or moves a file or a folder; never over another one.
  CardResult move(const std::string &from, const std::string &to);

  // Receives a file: begin says from which byte (0, or where it was cut), write in order, end puts it in its place.
  CardResult upload_begin(const CardUpload &upload, uint64_t &offset);
  CardResult upload_write(const CardUpload &upload, uint64_t offset, const uint8_t *data, size_t length);
  // For a pack of assets, end starts a job, CHECK: read back, and dropped if it is not the one expected.
  CardResult upload_end(const CardUpload &upload);
  CardResult upload_cancel(const CardUpload &upload);
  // Closes the file the last slice left open: at the end of a series of them. What was written is then on the card.
  void settle();
  // What was written is on the card, the file left open for the next slice: found again, a long file's end is far.
  CardResult sync();

  // The packs expected, and the other files among them, of no more use: another version's, a part never finished.
  CardResult packs(std::vector<CardPack> &expected, std::vector<CardEntry> &others);

  // Counts what a file or a folder has, removes it with all it has, or checks a pack: one job at a time, by steps.
  CardResult start(CardJob::Kind kind, const std::string &path);
  void step();
  void cancel();
  const CardJob &job() const { return this->job_; }

 private:
  enum class Use : uint8_t { READ, REMOVE, CHANGE, RECEIVE };
  CardResult check_(const std::string &path, Use use) const;
  void set_time_(CardEntry &entry) const {
    if (entry.modified != 0 && this->epoch_of)
      entry.modified = this->epoch_of(entry.modified);
  }
  std::string real_(const std::string &path) const { return this->root_ + (path == "/" ? "" : path); }
  CardResult stat_(const std::string &path, CardEntry &out) const;
  bool exact_(const std::string &path) const;
  CardResult upload_check_(const CardUpload &upload, std::string &partial) const;
  CardResult remove_file_(const std::string &path);
  void end_job_(CardResult result);
  void step_count_();
  void step_remove_();
  void step_check_();
  const CardPack *pack_(const std::string &path) const;  // the expected one of that path
  void tell_(const std::string &path, uint64_t size, uint64_t done, TransferPhase phase) const;
  void tell_check_() const;  // of the pack received, read back
  CardResult place_(const std::string &partial, const std::string &path);

  std::string root_;  // empty: no card
  CardShown shown_{CardShown::OWN};
  // The file left open by the last slice
  int file_{-1};
  bool writing_{false};
  std::string file_path_;
  uint64_t position_{0};

  CardJob job_;
  std::vector<std::string> folders_;  // COUNT: still to look into; REMOVE: from the path down to where it is
  size_t from_{0};                    // COUNT: in the last of them
  std::vector<CardEntry> batch_;      // REMOVE: entries of the last one, still to remove
  int checked_file_{-1};              // CHECK: its own, other calls come between its steps
  std::string checked_partial_;       // to be put in its place, empty for a pack that is there
  uint32_t checked_hash_{0};
  bool checked_head_{false};          // its header says what is expected

  std::vector<CardPack> packs_;
};

// Between the card's files and the display's own users of the card: a pack being read, an image being written are in use;
// an image whose file is removed leaves its store, and `gone` is told its id. `images`: the store now, nullptr for none.
void share_card(CardFiles &files, const AssetFiles &packs, std::function<FileImageStore *()> images,
                std::function<void(const std::string &id)> gone);

}  // namespace zilloscope
