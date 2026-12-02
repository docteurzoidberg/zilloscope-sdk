#include "storage_feature.h"

#include <cstdio>

namespace zilloscope {

namespace {

uint32_t read_u32(const uint8_t *at) {
  return uint32_t(at[0]) | uint32_t(at[1]) << 8 | uint32_t(at[2]) << 16 | uint32_t(at[3]) << 24;
}

// A text: its length u8, then its bytes.
bool read_text(const uint8_t *&at, const uint8_t *end, std::string &out) {
  if (at >= end || size_t(end - at) < size_t(1 + *at))
    return false;
  out.assign(reinterpret_cast<const char *>(at + 1), *at);
  at += 1 + *at;
  return true;
}

bool valid_id(const std::string &id) {
  if (id.empty() || id.size() > 16)
    return false;
  for (char c : id)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')))
      return false;
  return true;
}

}  // namespace

bool StorageFeature::attach(WebApi &api, ImageStore *store) {
  this->api_ = &api;
  this->store_ = store;
  return api.add_feature(
      "storage", kList, kDelete,
      [this](WebClient client, uint8_t type, const uint8_t *payload, size_t length) {
        return this->handle_(client, type, payload, length);
      },
      [this](WebClient client) {
        if (this->uploading_ && client == this->uploader_)  // its page closed during the upload: the file is dropped
          this->end_upload_();
      });
}

std::string StorageFeature::items() const {
  std::string json = "{\"images\":[";
  bool first = true;
  for (const auto &image : this->store_->list()) {
    json += std::string(first ? "" : ",") + "{\"id\":" + web_json_string(image.id) +
            ",\"name\":" + web_json_string(image.name) + ",\"saved\":" + std::to_string(image.saved) + "}";
    first = false;
  }
  return json + "],\"used\":" + std::to_string(this->store_->used()) +
         ",\"total\":" + std::to_string(this->store_->total()) + "}";
}

void StorageFeature::send_next_(WebClient client, uint32_t offset) const {
  const uint8_t payload[4] = {uint8_t(offset), uint8_t(offset >> 8), uint8_t(offset >> 16), uint8_t(offset >> 24)};
  this->api_->send(client, WebApi::message(kNext, payload, sizeof(payload)));
}

void StorageFeature::end_upload_() {
  if (this->uploading_)
    this->store_->abort();
  this->uploading_ = false;
}

bool StorageFeature::handle_(WebClient client, uint8_t type, const uint8_t *payload, size_t length) {
  const uint8_t *at = payload, *end = payload + length;
  const size_t image_size = size_t(this->api_->width()) * this->api_->height() * 3;
  auto send_items = [this](WebClient to) {
    const std::string json = this->items();
    const auto message = WebApi::message(kItems, reinterpret_cast<const uint8_t *>(json.data()), json.size());
    if (to == kBroadcast)
      this->api_->broadcast(message);
    else
      this->api_->send(to, message);
  };
  switch (type) {
    case kList:
      send_items(client);
      return true;
    case kSave: {
      std::string name;
      if (length < 4)
        return false;
      const uint32_t saved = read_u32(at);
      at += 4;
      if (!read_text(at, end, name) || name.size() > kMaxName)
        return false;
      this->end_upload_();
      // The id: the time, in hexadecimal, then a letter while it is taken
      char text[16];
      std::snprintf(text, sizeof(text), "%lx", static_cast<unsigned long>(saved));
      std::string id = text;
      for (char suffix = 'a'; this->store_->exists(id) && suffix <= 'z'; suffix++)
        id = std::string(text) + suffix;
      if (this->store_->exists(id) || !this->store_->begin(StoredImageInfo{id, name, saved}, image_size))
        return false;
      this->uploading_ = true;
      this->uploader_ = client;
      this->received_ = 0;
      this->send_next_(client, 0);
      return true;
    }
    case kData: {
      if (!this->uploading_ || client != this->uploader_)
        return false;
      if (length < 4 || read_u32(at) != this->received_) {
        this->end_upload_();
        return false;
      }
      const size_t count = length - 4;
      if (this->received_ + count > image_size || !this->store_->append(at + 4, count)) {
        this->end_upload_();
        return false;
      }
      this->received_ += uint32_t(count);
      if (this->received_ < image_size) {
        this->send_next_(client, this->received_);
        return true;
      }
      this->uploading_ = false;
      if (!this->store_->commit()) {
        this->store_->abort();
        return false;
      }
      this->send_next_(client, this->received_);
      send_items(kBroadcast);
      return true;
    }
    case kGet: {
      std::string id;
      std::vector<uint8_t> pixels;
      if (!read_text(at, end, id) || !valid_id(id) || !this->store_->read(id, pixels))
        return false;
      std::vector<uint8_t> body;
      body.reserve(1 + id.size() + pixels.size());
      body.push_back(uint8_t(id.size()));
      body.insert(body.end(), id.begin(), id.end());
      body.insert(body.end(), pixels.begin(), pixels.end());
      this->api_->send(client, WebApi::message(kImage, body.data(), body.size()));
      return true;
    }
    case kDelete: {
      std::string id;
      if (!read_text(at, end, id) || !valid_id(id) || !this->store_->remove(id))
        return false;
      send_items(kBroadcast);
      return true;
    }
    default:
      return false;  // ITEMS, NEXT, IMAGE: the device's own
  }
}

}  // namespace zilloscope
