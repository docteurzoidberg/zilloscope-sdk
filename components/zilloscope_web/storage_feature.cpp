#include "storage_feature.h"

#include <algorithm>
#include <cstdio>

namespace zilloscope {

namespace {

bool valid_id(const std::string &id) {
  if (id.empty() || id.size() > 16)
    return false;
  for (char c : id)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')))
      return false;
  return true;
}

}  // namespace

bool StorageFeature::attach(WebApi &api, ImageStore *flash, std::function<uint32_t()> clock) {
  this->api_ = &api;
  if (flash != nullptr)
    this->volumes_.insert(this->volumes_.begin(), Volume{"flash", flash, false});
  this->revision_++;
  this->clock_ = std::move(clock);
  return api.add_feature(
      "storage", web_protocol::storage::kFirst, web_protocol::storage::kLast,
      [this](const WebRequest &request, const uint8_t *payload, size_t length) {
        return this->handle_(request, payload, length);
      },
      [this](WebClient client) {
        if (this->uploading_ && client == this->uploader_)  // its page closed during the upload: the file is dropped
          this->end_upload_();
      });
}

void StorageFeature::add_volume(const std::string &name, ImageStore *store, bool removable) {
  this->volumes_.push_back(Volume{name, store, removable});
  this->revision_++;
}

int StorageFeature::default_volume_() const {
  int first = -1;
  for (size_t i = 0; i < this->volumes_.size(); i++) {
    if (!this->volumes_[i].store->available())
      continue;
    if (this->volumes_[i].removable)
      return int(i);
    if (first < 0)
      first = int(i);
  }
  return first;
}

int StorageFeature::find_(const std::string &id, const std::string &volume) const {
  for (size_t i = 0; i < this->volumes_.size(); i++) {
    const Volume &v = this->volumes_[i];
    if ((volume.empty() || v.name == volume) && v.store->available() && v.store->exists(id))
      return int(i);
  }
  return -1;
}

bool StorageFeature::taken_(const std::string &id) const { return this->find_(id, "") >= 0; }

void StorageFeature::volumes_changed() {
  this->revision_++;
  if (this->uploading_ && !this->volumes_[this->upload_volume_].store->available())
    this->end_upload_();
  if (this->api_ != nullptr)
    this->api_->broadcast(WebApi::message(kItems, this->items()));
}

std::string StorageFeature::items() const {
  const size_t size = this->image_size_();
  struct Entry {
    StoredImageInfo info;
    const std::string *volume;
  };
  std::vector<Entry> images;
  for (const Volume &v : this->volumes_)
    if (v.store->available())
      for (auto &image : v.store->list())
        images.push_back(Entry{std::move(image), &v.name});
  std::stable_sort(images.begin(), images.end(), [](const Entry &a, const Entry &b) {
    return a.info.saved != b.info.saved ? a.info.saved > b.info.saved : a.info.id > b.info.id;
  });
  std::string json = "{\"images\":[";
  bool first = true;
  for (const Entry &image : images) {
    json += std::string(first ? "" : ",") + "{\"id\":" + web_json_string(image.info.id) +
            ",\"name\":" + web_json_string(image.info.name) + ",\"saved\":" + std::to_string(image.info.saved) +
            ",\"volume\":" + web_json_string(*image.volume) +
            (image.info.length != size ? ",\"other_size\":true}" : "}");
    first = false;
  }
  const int chosen = this->default_volume_();
  ImageStore *store = chosen < 0 ? nullptr : this->volumes_[chosen].store;
  json += "],\"used\":" + std::to_string(store ? store->used() : 0) +
          ",\"total\":" + std::to_string(store ? store->total() : 0) + ",\"volumes\":[";
  first = true;
  for (size_t i = 0; i < this->volumes_.size(); i++) {
    const Volume &v = this->volumes_[i];
    if (!v.store->available())
      continue;
    json += std::string(first ? "" : ",") + "{\"name\":" + web_json_string(v.name) +
            ",\"used\":" + std::to_string(v.store->used()) + ",\"total\":" + std::to_string(v.store->total()) +
            ",\"default\":" + (int(i) == chosen ? "true}" : "false}");
    first = false;
  }
  return json + "]}";
}

void StorageFeature::send_next_(const WebRequest &request, uint32_t offset) const {
  auto message = WebApi::begin_message(kNext, 4);
  ByteWriter(message).u32(offset);
  this->api_->reply(request, std::move(message));
}

void StorageFeature::end_upload_() {
  if (this->uploading_)
    this->volumes_[this->upload_volume_].store->abort();
  this->uploading_ = false;
}

ErrorCode StorageFeature::save_(const WebRequest &request, ByteReader &in) {
  const uint32_t saved = in.u32();
  const std::string name = in.text();
  if (!in.done() || name.size() > kMaxName)
    return ErrorCode::REFUSED;
  // Another page is sending its image. The HTTP fallback's clients all have one number (kWebHttpClient): one of them
  // may be another page, so its SAVE waits too, as another client's would.
  const bool other = request.client != this->uploader_ || request.client == kWebHttpClient;
  if (this->uploading_ && other && (!this->clock_ || this->now_() - this->last_data_ms_ < kStaleMs))
    return ErrorCode::BUSY;
  this->end_upload_();      // this client's own, or one left without data: dropped
  // The id: the time, in hexadecimal, then a letter while it is taken
  char text[16];
  std::snprintf(text, sizeof(text), "%lx", static_cast<unsigned long>(saved));
  std::string id = text;
  for (char suffix = 'a'; this->taken_(id) && suffix <= 'z'; suffix++)
    id = std::string(text) + suffix;
  const int volume = this->default_volume_();
  if (volume < 0 || this->taken_(id) ||
      !this->volumes_[volume].store->begin(StoredImageInfo{id, name, saved}, this->image_size_()))
    return ErrorCode::REFUSED;
  this->uploading_ = true;
  this->upload_volume_ = volume;
  this->uploader_ = request.client;
  this->received_ = 0;
  this->last_data_ms_ = this->now_();
  this->send_next_(request, 0);
  return ErrorCode::NONE;
}

ErrorCode StorageFeature::data_(const WebRequest &request, ByteReader &in) {
  if (!this->uploading_ || request.client != this->uploader_)
    return ErrorCode::REFUSED;
  const uint32_t offset = in.u32();
  const size_t count = in.left();
  const size_t image_size = this->image_size_();
  ImageStore *store = this->volumes_[this->upload_volume_].store;
  if (!in.ok() || offset != this->received_ || this->received_ + count > image_size || !store->append(in.rest(), count)) {
    this->end_upload_();
    return ErrorCode::REFUSED;
  }
  this->received_ += uint32_t(count);
  this->last_data_ms_ = this->now_();
  if (this->received_ < image_size) {
    this->send_next_(request, this->received_);
    return ErrorCode::NONE;
  }
  this->uploading_ = false;
  if (!store->commit()) {
    store->abort();
    return ErrorCode::REFUSED;
  }
  this->revision_++;
  this->send_next_(request, this->received_);
  this->api_->broadcast(WebApi::message(kItems, this->items()));
  return ErrorCode::NONE;
}

size_t StorageFeature::image_count() const {
  size_t count = 0;
  for (const Volume &v : this->volumes_)
    if (v.store->available())
      count += v.store->list().size();
  return count;
}

bool StorageFeature::read_named(const std::string &name, std::function<void(const uint8_t *pixels)> done) {
  if (this->api_ == nullptr)
    return false;
  const size_t size = this->image_size_();
  ImageStore *store = nullptr;
  StoredImageInfo newest;
  for (const Volume &v : this->volumes_) {
    if (!v.store->available())
      continue;
    for (const StoredImageInfo &info : v.store->list())
      if (info.name == name && info.length == size && (store == nullptr || info.saved > newest.saved)) {
        store = v.store;
        newest = info;
      }
  }
  if (store == nullptr)
    return false;
  if (store->reads_later())
    return store->read_later(newest.id, size, std::move(done));
  std::vector<uint8_t> pixels;
  done(store->read(newest.id, size, pixels) ? pixels.data() : nullptr);
  return true;
}

ErrorCode StorageFeature::handle_(const WebRequest &request, const uint8_t *payload, size_t length) {
  ByteReader in(payload, length);
  switch (request.type) {
    case kList:
      this->api_->reply(request, WebApi::message(kItems, this->items()));
      return ErrorCode::NONE;
    case kSave:
      return this->save_(request, in);
    case kData:
      return this->data_(request, in);
    case kGet: {
      const std::string id = in.text();
      const std::string volume = in.done() ? std::string() : in.text();
      const int found = in.done() && valid_id(id) ? this->find_(id, volume) : -1;
      if (found < 0)
        return ErrorCode::REFUSED;
      // Built in place: the pixels read from the store straight after the id
      const size_t size = this->image_size_();
      ImageStore *store = this->volumes_[found].store;
      // A store read in a task of its own: answered once read (not over HTTP, whose answer is due on return)
      if (store->reads_later() && request.client != kWebHttpClient) {
        WebApi *api = this->api_;
        const bool asked = store->read_later(id, size, [api, request, id, size](const uint8_t *pixels) {
          if (pixels == nullptr) {
            api->refuse(request, ErrorCode::REFUSED);
            return;
          }
          auto message = WebApi::begin_message(kImage, 1 + id.size() + size);
          ByteWriter(message).text(id);
          message.insert(message.end(), pixels, pixels + size);
          api->reply(request, std::move(message));
        });
        return asked ? ErrorCode::NONE : ErrorCode::REFUSED;
      }
      auto message = WebApi::begin_message(kImage, 1 + id.size() + size);
      ByteWriter(message).text(id);
      if (!store->read(id, size, message))
        return ErrorCode::REFUSED;
      this->api_->reply(request, std::move(message));
      return ErrorCode::NONE;
    }
    case kDelete: {
      const std::string id = in.text();
      const std::string volume = in.done() ? std::string() : in.text();
      const int found = in.done() && valid_id(id) ? this->find_(id, volume) : -1;
      if (found < 0 || !this->volumes_[found].store->remove(id))
        return ErrorCode::REFUSED;
      this->revision_++;
      const std::string json = this->items();
      this->api_->reply(request, WebApi::message(kItems, json));
      this->api_->broadcast(WebApi::message(kItems, json), request.client);
      return ErrorCode::NONE;
    }
    default:
      return ErrorCode::REFUSED;  // ITEMS, NEXT, IMAGE: the device's own
  }
}

}  // namespace zilloscope
