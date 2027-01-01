#include "card_files.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>

#include "../zilloscope/asset_files.h"
#include "../zilloscope_web/file_image_store.h"

namespace zilloscope {

namespace {

constexpr size_t kBatch = 64;          // entries read at once by a job
constexpr size_t kRemovedAStep = 8;
constexpr uint64_t kSpare = 64 * 1024;  // left free: FAT's clusters, a folder that grows

CardResult result_of(int error) {
  switch (error) {
    case ENOENT: return CardResult::NOT_FOUND;
    case EEXIST: return CardResult::EXISTS;
    case ENOTDIR: return CardResult::NOT_FOLDER;
    case ENOSPC: return CardResult::NO_ROOM;
    default: return CardResult::FAILED;
  }
}

// ASCII only: the names it is asked about are the display's.
std::string lower(std::string text) {
  for (char &c : text)
    if (c >= 'A' && c <= 'Z')
      c = char(c + 32);
  return text;
}

bool valid_utf8(const std::string &text) {
  for (size_t i = 0; i < text.size();) {
    const uint8_t c = uint8_t(text[i]);
    const size_t length = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
    if (length == 0 || i + length > text.size())
      return false;
    for (size_t j = 1; j < length; j++)
      if ((uint8_t(text[i + j]) & 0xC0) != 0x80)
        return false;
    i += length;
  }
  return true;
}

// A name FAT takes, and gives back as it is (it drops the spaces and dots at the end).
bool valid_name(const std::string &name) {
  if (name.empty() || name.size() > 255 || name.back() == '.' || name.back() == ' ')
    return false;
  for (char c : name)
    if (uint8_t(c) < 32 || c == 127 || std::strchr("\\:*?\"<>|", c) != nullptr)
      return false;
  return valid_utf8(name);
}

bool valid_path(const std::string &path) {
  if (path == "/")
    return true;
  if (path.empty() || path[0] != '/' || path.size() > kMaxCardPath)
    return false;
  for (size_t at = 1; at <= path.size();) {
    const size_t end = std::min(path.find('/', at), path.size());
    if (!valid_name(path.substr(at, end - at)))
      return false;
    at = end + 1;
  }
  return true;
}

std::string parent_of(const std::string &path) {
  const size_t slash = path.rfind('/');
  return slash == 0 ? "/" : path.substr(0, slash);
}
std::string name_of(const std::string &path) { return path.substr(path.rfind('/') + 1); }
std::string child_of(const std::string &path, const std::string &name) {
  return (path == "/" ? path : path + "/") + name;
}

// In the display's folder, or the folder itself: FAT does not tell capitals apart, and also knows a long name by a short
// one ("ZILLOS~1").
bool is_own(const std::string &path) {
  const std::string first = lower(path.substr(1, path.find('/', 1) - 1));
  return first == kOwnFolder || first.compare(0, 7, std::string(kOwnFolder).substr(0, 6) + "~") == 0;
}

// What stat() says; the sizes over 2 GB are negative where off_t has 32 bits.
CardEntry entry_of(const std::string &name, const struct stat &info) {
  CardEntry entry;
  entry.name = name;
  entry.folder = S_ISDIR(info.st_mode);
  if (!entry.folder)
    entry.size = sizeof(info.st_size) == 4 ? uint64_t(uint32_t(info.st_size)) : uint64_t(info.st_size);
  entry.modified = info.st_mtime > 0 ? uint32_t(info.st_mtime) : 0;
  return entry;
}

}  // namespace

const char *card_result_name(CardResult result) {
  switch (result) {
    case CardResult::OK: return "ok";
    case CardResult::NO_CARD: return "no_card";
    case CardResult::BAD_NAME: return "bad_name";
    case CardResult::NOT_FOUND: return "not_found";
    case CardResult::EXISTS: return "exists";
    case CardResult::NOT_FOLDER: return "not_folder";
    case CardResult::NOT_FILE: return "not_file";
    case CardResult::PROTECTED: return "protected";
    case CardResult::IN_USE: return "in_use";
    case CardResult::NO_ROOM: return "no_room";
    case CardResult::TOO_LARGE: return "too_large";
    case CardResult::BAD_OFFSET: return "bad_offset";
    case CardResult::BUSY: return "busy";
    case CardResult::FAILED: return "failed";
  }
  return "?";
}

void CardFiles::open(const std::string &root) {
  this->close();
  this->root_ = root;
}

void CardFiles::close() {
  this->settle();
  this->root_.clear();
  if (this->job_.running)
    this->end_job_(CardResult::NO_CARD);
}

void CardFiles::settle() {
  if (this->file_ >= 0)
    ::close(this->file_);
  this->file_ = -1;
  this->file_path_.clear();
}

CardResult CardFiles::sync() {
  if (this->root_.empty())
    return CardResult::NO_CARD;
  if (this->file_ < 0 || !this->writing_ || ::fsync(this->file_) == 0)
    return CardResult::OK;
  this->settle();
  return CardResult::FAILED;
}

CardResult CardFiles::check_(const std::string &path, Use use) const {
  if (this->root_.empty())
    return CardResult::NO_CARD;
  if (!valid_path(path))
    return CardResult::BAD_NAME;
  if (path == "/")
    return use == Use::READ ? CardResult::OK : CardResult::PROTECTED;
  if (!is_own(path))
    return CardResult::OK;
  if (!this->show_own_)
    return use == Use::CHANGE ? CardResult::PROTECTED : CardResult::NOT_FOUND;
  if (use == Use::CHANGE)
    return CardResult::PROTECTED;
  // Its folders stay: the folder itself, and those in it
  CardEntry entry;
  if (use != Use::REMOVE)
    return CardResult::OK;
  const CardResult there = this->stat_(path, entry);
  if (there == CardResult::OK && entry.folder)
    return CardResult::PROTECTED;
  // By its very name, never by FAT's short one: in_use() must know it
  return there != CardResult::OK || this->exact_(path) ? there : CardResult::NOT_FOUND;
}

CardResult CardFiles::stat_(const std::string &path, CardEntry &out) const {
  if (path == "/") {  // FAT has no entry for it
    out = CardEntry();
    out.folder = true;
    return CardResult::OK;
  }
  struct stat info;
  if (::stat(this->real_(path).c_str(), &info) != 0)
    return result_of(errno);
  out = entry_of(name_of(path), info);
  return CardResult::OK;
}

// Whether each name of the path is written as the card has it: FAT finds "/É" by "/é", and by its short name. Two paths
// written so are the same folder only when they are the same text.
bool CardFiles::exact_(const std::string &path) const {
  for (std::string at = path; at != "/"; at = parent_of(at)) {
    DIR *dir = opendir(this->real_(parent_of(at)).c_str());
    if (dir == nullptr)
      return false;
    const std::string name = name_of(at);
    bool found = false;
    while (struct dirent *entry = readdir(dir))
      if (name == entry->d_name) {
        found = true;
        break;
      }
    closedir(dir);
    if (!found)
      return false;
  }
  return true;
}

CardResult CardFiles::list(const std::string &path, size_t from, size_t most, std::vector<CardEntry> &out, bool &more) {
  more = false;
  const CardResult allowed = this->check_(path, Use::READ);
  if (allowed != CardResult::OK)
    return allowed;
  CardEntry folder;
  const CardResult there = this->stat_(path, folder);
  if (there != CardResult::OK)
    return there;
  if (!folder.folder)
    return CardResult::NOT_FOLDER;
  DIR *dir = opendir(this->real_(path).c_str());
  if (dir == nullptr)
    return CardResult::FAILED;
  size_t index = 0;
  while (struct dirent *entry = readdir(dir)) {
    const std::string name = entry->d_name;
    if (name == "." || name == ".." || (path == "/" && !this->show_own_ && is_own("/" + name)))
      continue;
    if (index++ < from)
      continue;
    if (out.size() == most) {
      more = true;
      break;
    }
    // ESP-IDF's FAT keeps what it has just read of this very path: no other look at the card
    struct stat info;
    if (::stat(this->real_(child_of(path, name)).c_str(), &info) == 0) {
      out.push_back(entry_of(name, info));
    } else {  // told all the same, or the pages would not follow each other
      out.emplace_back();
      out.back().name = name;
    }
  }
  closedir(dir);
  return CardResult::OK;
}

CardResult CardFiles::info(const std::string &path, CardEntry &out) {
  const CardResult allowed = this->check_(path, Use::READ);
  return allowed != CardResult::OK ? allowed : this->stat_(path, out);
}

CardResult CardFiles::read(const std::string &path, uint64_t offset, size_t length, std::vector<uint8_t> &out) {
  const CardResult allowed = this->check_(path, Use::READ);
  if (allowed != CardResult::OK)
    return allowed;
  if (offset > kMaxCardFile)
    return CardResult::TOO_LARGE;
  if (this->file_ < 0 || this->writing_ || this->file_path_ != path) {
    this->settle();
    CardEntry entry;
    const CardResult there = this->stat_(path, entry);
    if (there != CardResult::OK)
      return there;
    if (entry.folder)
      return CardResult::NOT_FILE;
    this->file_ = ::open(this->real_(path).c_str(), O_RDONLY);
    if (this->file_ < 0)
      return result_of(errno);
    this->writing_ = false;
    this->file_path_ = path;
    this->position_ = 0;
  }
  if (offset != this->position_ && ::lseek(this->file_, off_t(offset), SEEK_SET) < 0) {
    this->settle();
    return CardResult::FAILED;
  }
  this->position_ = offset;
  const size_t start = out.size();
  out.resize(start + length);
  size_t got = 0;
  while (got < length) {
    const ssize_t count = ::read(this->file_, out.data() + start + got, length - got);
    if (count < 0) {
      out.resize(start);
      this->settle();
      return CardResult::FAILED;
    }
    if (count == 0)
      break;
    got += size_t(count);
  }
  out.resize(start + got);
  this->position_ += got;
  return CardResult::OK;
}

CardResult CardFiles::make_folder(const std::string &path) {
  const CardResult allowed = this->check_(path, Use::CHANGE);
  if (allowed != CardResult::OK)
    return allowed;
  return ::mkdir(this->real_(path).c_str(), 0775) == 0 ? CardResult::OK : result_of(errno);
}

CardResult CardFiles::move(const std::string &from, const std::string &to) {
  for (const std::string *path : {&from, &to}) {
    const CardResult allowed = this->check_(*path, Use::CHANGE);
    if (allowed != CardResult::OK)
      return allowed;
  }
  if (this->job_.running)
    return CardResult::BUSY;  // it may be removing them
  CardEntry entry, other;
  const CardResult there = this->stat_(from, entry);
  if (there != CardResult::OK)
    return there;
  // The same name in other capitals is the same file on FAT: not another one in the way
  const bool capitals = from != to && lower(from) == lower(to);
  if (this->stat_(to, other) == CardResult::OK && (!capitals || this->exact_(to)))
    return CardResult::EXISTS;
  if (this->stat_(parent_of(to), other) != CardResult::OK)
    return CardResult::NOT_FOUND;
  if (!other.folder)
    return CardResult::NOT_FOLDER;
  // FAT would let a folder go into itself, and lose it
  if (entry.folder && parent_of(from) != parent_of(to)) {
    if (!this->exact_(from) || !this->exact_(parent_of(to)))
      return CardResult::NOT_FOUND;
    if ((parent_of(to) + "/").compare(0, from.size() + 1, from + "/") == 0)
      return CardResult::BAD_NAME;
  }
  this->settle();
  return ::rename(this->real_(from).c_str(), this->real_(to).c_str()) == 0 ? CardResult::OK : result_of(errno);
}

// ---- a file received

CardResult CardFiles::upload_check_(const CardUpload &upload, std::string &partial) const {
  const CardResult allowed = this->check_(upload.path, Use::CHANGE);
  if (allowed != CardResult::OK)
    return allowed;
  if (upload.size > kMaxCardFile)
    return CardResult::TOO_LARGE;
  char end[20];
  std::snprintf(end, sizeof end, ".%08x%s", unsigned(upload.token), kPartialSuffix);
  partial = upload.path + end;
  return valid_path(partial) ? CardResult::OK : CardResult::BAD_NAME;  // too long a name
}

CardResult CardFiles::upload_begin(const CardUpload &upload, uint64_t &offset) {
  offset = 0;
  std::string partial;
  const CardResult allowed = this->upload_check_(upload, partial);
  if (allowed != CardResult::OK)
    return allowed;
  CardEntry entry;
  if (this->stat_(parent_of(upload.path), entry) != CardResult::OK)
    return CardResult::NOT_FOUND;
  if (!entry.folder)
    return CardResult::NOT_FOLDER;
  if (this->stat_(upload.path, entry) == CardResult::OK) {
    if (entry.folder)
      return CardResult::NOT_FILE;
    if (!upload.replace)
      return CardResult::EXISTS;
  }
  this->settle();
  if (this->stat_(partial, entry) == CardResult::OK) {
    if (entry.size <= upload.size)
      offset = entry.size;
    else
      ::unlink(this->real_(partial).c_str());
  }
  if (this->room && this->room() < upload.size - offset + kSpare)
    return CardResult::NO_ROOM;
  const int file = ::open(this->real_(partial).c_str(), O_WRONLY | O_CREAT, 0664);
  if (file < 0)
    return result_of(errno);
  return ::close(file) == 0 ? CardResult::OK : CardResult::FAILED;
}

CardResult CardFiles::upload_write(const CardUpload &upload, uint64_t offset, const uint8_t *data, size_t length) {
  std::string partial;
  const CardResult allowed = this->upload_check_(upload, partial);
  if (allowed != CardResult::OK)
    return allowed;
  if (this->file_ < 0 || !this->writing_ || this->file_path_ != partial) {
    this->settle();
    this->file_ = ::open(this->real_(partial).c_str(), O_WRONLY);
    if (this->file_ < 0)
      return result_of(errno);  // not begun, or cancelled
    this->writing_ = true;
    this->file_path_ = partial;
    const off_t end = ::lseek(this->file_, 0, SEEK_END);
    if (end < 0) {
      this->settle();
      return CardResult::FAILED;
    }
    this->position_ = uint64_t(end);
  }
  if (offset != this->position_ || offset + length > upload.size)
    return CardResult::BAD_OFFSET;
  size_t put = 0;
  while (put < length) {
    errno = 0;
    const ssize_t count = ::write(this->file_, data + put, length - put);
    if (count <= 0) {
      const int error = errno;
      this->settle();  // the next slice sees where the file really ends
      return count == 0 || error == ENOSPC ? CardResult::NO_ROOM : CardResult::FAILED;
    }
    put += size_t(count);
  }
  this->position_ += length;
  return CardResult::OK;
}

CardResult CardFiles::upload_end(const CardUpload &upload) {
  std::string partial;
  const CardResult allowed = this->upload_check_(upload, partial);
  if (allowed != CardResult::OK)
    return allowed;
  this->settle();
  CardEntry entry;
  const CardResult there = this->stat_(partial, entry);
  if (there != CardResult::OK)
    return there;
  if (entry.size != upload.size)
    return CardResult::BAD_OFFSET;
  if (this->stat_(upload.path, entry) == CardResult::OK) {
    if (entry.folder)
      return CardResult::NOT_FILE;
    if (!upload.replace)
      return CardResult::EXISTS;
    if (::unlink(this->real_(upload.path).c_str()) != 0)  // FAT does not rename over a file
      return CardResult::FAILED;
  }
  return ::rename(this->real_(partial).c_str(), this->real_(upload.path).c_str()) == 0 ? CardResult::OK
                                                                                       : result_of(errno);
}

CardResult CardFiles::upload_cancel(const CardUpload &upload) {
  std::string partial;
  const CardResult allowed = this->upload_check_(upload, partial);
  if (allowed != CardResult::OK)
    return allowed;
  this->settle();
  return ::unlink(this->real_(partial).c_str()) == 0 ? CardResult::OK : result_of(errno);
}

// ---- the jobs

CardResult CardFiles::start(CardJob::Kind kind, const std::string &path) {
  if (this->job_.running)
    return CardResult::BUSY;
  const CardResult allowed = this->check_(path, kind == CardJob::REMOVE ? Use::REMOVE : Use::READ);
  if (allowed != CardResult::OK)
    return allowed;
  CardEntry entry;
  const CardResult there = this->stat_(path, entry);
  if (there != CardResult::OK)
    return there;
  this->settle();
  this->job_ = CardJob();
  this->job_.kind = kind;
  this->job_.path = path;
  this->folders_.clear();
  this->batch_.clear();
  this->from_ = 0;
  if (entry.folder) {
    this->job_.running = true;
    this->job_.folders = kind == CardJob::COUNT ? 1 : 0;
    this->folders_.push_back(path);
    return CardResult::OK;
  }
  if (kind == CardJob::REMOVE) {
    this->job_.result = this->remove_file_(path);
    return this->job_.result;
  }
  this->job_.files = 1;
  this->job_.bytes = entry.size;
  return CardResult::OK;
}

void CardFiles::step() {
  if (!this->job_.running)
    return;
  if (this->job_.kind == CardJob::COUNT)
    this->step_count_();
  else
    this->step_remove_();
}

void CardFiles::cancel() {
  if (this->job_.running)
    this->end_job_(CardResult::OK);
}

void CardFiles::end_job_(CardResult result) {
  this->job_.running = false;
  this->job_.result = result;
  this->folders_.clear();
  this->batch_.clear();
}

CardResult CardFiles::remove_file_(const std::string &path) {
  if (this->in_use && this->in_use(path))
    return CardResult::IN_USE;
  this->settle();  // FAT does not protect a file that is open: this one may be it, under other capitals
  if (::unlink(this->real_(path).c_str()) != 0)
    return result_of(errno);
  this->job_.files++;
  if (is_own(path) && this->removed_own)
    this->removed_own(path);
  return CardResult::OK;
}

void CardFiles::step_count_() {
  const std::string folder = this->folders_.back();
  std::vector<CardEntry> entries;
  bool more = false;
  const CardResult listed = this->list(folder, this->from_, kBatch, entries, more);
  if (listed != CardResult::OK)
    return this->end_job_(listed);
  if (more) {
    this->from_ += entries.size();
  } else {
    this->folders_.pop_back();
    this->from_ = 0;
  }
  std::vector<std::string> inside;
  for (const CardEntry &entry : entries) {
    if (entry.folder) {
      this->job_.folders++;
      inside.push_back(child_of(folder, entry.name));
    } else {
      this->job_.files++;
      this->job_.bytes += entry.size;
    }
  }
  // Under the folder being read, which goes on first
  this->folders_.insert(this->folders_.end() - (more ? 1 : 0), inside.begin(), inside.end());
  if (this->folders_.empty())
    this->end_job_(CardResult::OK);
}

void CardFiles::step_remove_() {
  const std::string folder = this->folders_.back();
  if (this->batch_.empty()) {
    bool more = false;
    const CardResult listed = this->list(folder, 0, kBatch, this->batch_, more);
    if (listed != CardResult::OK)
      return this->end_job_(listed);
    if (!this->batch_.empty())
      return;
    if (::rmdir(this->real_(folder).c_str()) != 0)
      return this->end_job_(result_of(errno));
    this->job_.folders++;
    this->folders_.pop_back();
    if (this->folders_.empty())
      this->end_job_(CardResult::OK);
    return;
  }
  for (size_t i = 0; i < kRemovedAStep && !this->batch_.empty(); i++) {
    const CardEntry entry = this->batch_.back();
    this->batch_.pop_back();
    const std::string path = child_of(folder, entry.name);
    if (entry.folder) {  // it first; what is left here is listed again after it
      this->batch_.clear();
      this->folders_.push_back(path);
      return;
    }
    const CardResult removed = this->remove_file_(path);
    if (removed != CardResult::OK)
      return this->end_job_(removed);
  }
}

void share_card(CardFiles &files, const AssetFiles &packs, std::function<FileImageStore *()> images,
                std::function<void(const std::string &id)> gone) {
  const std::string own = std::string("/") + kOwnFolder + "/";
  files.in_use = [&packs, images, own](const std::string &path) {
    const std::string asked = lower(path), pack = packs.reading();
    const FileImageStore *store = images();
    return (!pack.empty() && asked == lower(own + kAssetFolder + "/" + pack)) ||
           (store != nullptr && store->writing() && asked == own + ".part");
  };
  files.removed_own = [images, gone, own](const std::string &path) {
    const std::string name = name_of(path);
    FileImageStore *store = images();
    if (store == nullptr || name.size() < 5 || name.compare(name.size() - 4, 4, ".zsi") != 0 ||
        lower(path) != lower(own + name))
      return;
    const std::string id = name.substr(0, name.size() - 4);
    if (store->forget(id))
      gone(id);
  };
}

}  // namespace zilloscope
