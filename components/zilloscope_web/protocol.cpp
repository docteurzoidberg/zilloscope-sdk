#include "protocol.h"

#include <algorithm>
#include <cstdio>

namespace zilloscope {

bool WebApi::add_feature(const std::string &name, uint8_t first_type, uint8_t last_type, Handler handler,
                         Leaver left) {
  if (name.empty() || name.size() > 255 || first_type < kFirstFeatureType || last_type < first_type || !handler)
    return false;
  for (const auto &feature : this->features_) {
    if (feature.name == name || (first_type <= feature.last && feature.first <= last_type))
      return false;
  }
  this->features_.push_back({name, first_type, last_type, std::move(handler), std::move(left)});
  return true;
}

void WebApi::closed(WebClient client) {
  this->clients_.erase(std::remove(this->clients_.begin(), this->clients_.end(), client), this->clients_.end());
  for (const auto &feature : this->features_)
    if (feature.left)
      feature.left(client);
}

std::vector<std::string> WebApi::features() const {
  std::vector<std::string> names;
  for (const auto &feature : this->features_)
    names.push_back(feature.name);
  return names;
}

std::vector<uint8_t> WebApi::message(uint8_t type, const uint8_t *payload, size_t length) {
  std::vector<uint8_t> out;
  out.reserve(2 + length);
  out.push_back(kWebProtocolVersion);
  out.push_back(type);
  if (payload != nullptr)
    out.insert(out.end(), payload, payload + length);
  return out;
}

std::vector<uint8_t> WebApi::message(MessageType type, const uint8_t *payload, size_t length) {
  return message(uint8_t(type), payload, length);
}

void WebApi::send(WebClient client, const std::vector<uint8_t> &message) const {
  if (this->sender_)
    this->sender_(client, kBroadcast, message.data(), message.size());
}

void WebApi::broadcast(const std::vector<uint8_t> &message, WebClient except) const {
  if (this->sender_)
    this->sender_(kBroadcast, except, message.data(), message.size());
}

std::vector<uint8_t> WebApi::hello() const {
  std::vector<uint8_t> payload = {uint8_t(this->width_), uint8_t(this->width_ >> 8), uint8_t(this->height_),
                                  uint8_t(this->height_ >> 8), uint8_t(this->features_.size())};
  for (const auto &feature : this->features_) {
    payload.push_back(uint8_t(feature.name.size()));
    payload.insert(payload.end(), feature.name.begin(), feature.name.end());
    payload.push_back(feature.first);
    payload.push_back(feature.last);
  }
  return message(MessageType::HELLO, payload.data(), payload.size());
}

void WebApi::greet(WebClient client) const { this->send(client, this->hello()); }

void WebApi::error_(WebClient client, ErrorCode code, uint8_t type) const {
  const uint8_t payload[] = {uint8_t(code), type};
  this->send(client, message(MessageType::ERROR, payload, sizeof(payload)));
}

void WebApi::handle(WebClient client, const uint8_t *data, size_t length) {
  if (client >= 0 && std::find(this->clients_.begin(), this->clients_.end(), client) == this->clients_.end())
    this->clients_.push_back(client);
  if (length < 2) {
    this->error_(client, ErrorCode::TRUNCATED, 0);
    return;
  }
  const uint8_t type = data[1];
  if (data[0] != kWebProtocolVersion) {
    this->error_(client, ErrorCode::VERSION, type);
    return;
  }
  if (length > kWebMaxMessage) {
    this->error_(client, ErrorCode::TOO_LONG, type);
    return;
  }
  const uint8_t *payload = data + 2;
  const size_t payload_length = length - 2;
  switch (MessageType(type)) {
    case MessageType::HELLO_REQUEST:
      this->greet(client);
      return;
    case MessageType::PING:
      if (payload_length != 4) {
        this->error_(client, ErrorCode::TRUNCATED, type);
        return;
      }
      this->send(client, message(MessageType::PONG, payload, 4));
      return;
    default:
      break;
  }
  for (const auto &feature : this->features_) {
    if (type >= feature.first && type <= feature.last) {
      if (!feature.handler(client, type, payload, payload_length))
        this->error_(client, ErrorCode::REFUSED, type);
      return;
    }
  }
  this->error_(client, ErrorCode::UNKNOWN_TYPE, type);
}

// A JSON string: quotes, backslashes and control characters escaped; other bytes as they are (UTF-8).
std::string web_json_string(const std::string &text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      char escaped[8];
      std::snprintf(escaped, sizeof(escaped), "\\u%04x", c);
      out += escaped;
    } else {
      out += c;
    }
  }
  return out + "\"";
}

}  // namespace zilloscope
