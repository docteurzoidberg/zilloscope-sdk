#include "storage_feature.h"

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

bool StorageFeature::attach(WebApi &api, ImageStore *store, std::function<uint32_t()> clock) {
  this->api_ = &api;
  this->store_ = store;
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

std::string StorageFeature::items() const {
  const size_t size = this->image_size_();
  std::string json = "{\"images\":[";
  bool first = true;
  for (const auto &image : this->store_->list()) {
    json += std::string(first ? "" : ",") + "{\"id\":" + web_json_string(image.id) +
            ",\"name\":" + web_json_string(image.name) + ",\"saved\":" + std::to_string(image.saved) +
            (image.length != size ? ",\"other_size\":true}" : "}");
    first = false;
  }
  return json + "],\"used\":" + std::to_string(this->store_->used()) +
         ",\"total\":" + std::to_string(this->store_->total()) + "}";
}

void StorageFeature::send_next_(const WebRequest &request, uint32_t offset) const {
  auto message = WebApi::begin_message(kNext, 4);
  ByteWriter(message).u32(offset);
  this->api_->reply(request, std::move(message));
}

void StorageFeature::end_upload_() {
  if (this->uploading_)
    this->store_->abort();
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
  for (char suffix = 'a'; this->store_->exists(id) && suffix <= 'z'; suffix++)
    id = std::string(text) + suffix;
  if (this->store_->exists(id) || !this->store_->begin(StoredImageInfo{id, name, saved}, this->image_size_()))
    return ErrorCode::REFUSED;
  this->uploading_ = true;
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
  if (!in.ok() || offset != this->received_ || this->received_ + count > image_size ||
      !this->store_->append(in.rest(), count)) {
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
  if (!this->store_->commit()) {
    this->store_->abort();
    return ErrorCode::REFUSED;
  }
  this->send_next_(request, this->received_);
  this->api_->broadcast(WebApi::message(kItems, this->items()));
  return ErrorCode::NONE;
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
      if (!in.done() || !valid_id(id))
        return ErrorCode::REFUSED;
      // Built in place: the pixels read from the store straight after the id
      const size_t size = this->image_size_();
      auto message = WebApi::begin_message(kImage, 1 + id.size() + size);
      ByteWriter(message).text(id);
      if (!this->store_->read(id, size, message))
        return ErrorCode::REFUSED;
      this->api_->reply(request, std::move(message));
      return ErrorCode::NONE;
    }
    case kDelete: {
      const std::string id = in.text();
      if (!in.done() || !valid_id(id) || !this->store_->remove(id))
        return ErrorCode::REFUSED;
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
