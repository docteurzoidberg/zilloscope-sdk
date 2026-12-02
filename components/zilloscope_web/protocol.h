#pragma once
// The web channel of a display (PLAN-WEB): the messages its page exchanges with it, over the WebSocket, or over
// HTTP as a fallback. No platform dependency: the ESPHome binding (zilloscope_web_esphome.*) and the simulator only
// carry the bytes; this decodes them, answers, and hands each message to the feature that owns its type.
//
// A message, binary, little endian:
//   byte 0  protocol version (kWebProtocolVersion)
//   byte 1  type (MessageType; the features own the types from kFirstFeatureType)
//   then    the payload of the type
//
// Built-in types:
//   HELLO_REQUEST  client -> device, the client's first message (ESP-IDF calls no handler when a WebSocket opens).
//   HELLO  device -> client, the answer: width u16, height u16, feature count u8, then for each feature its name
//          (length u8, then the bytes) and its first and last types (u8, u8).
//   PING   client -> device: a token u32; answered by PONG with the same token, once the device's loop handled it
//          (what the bench of PLAN-WEB step W2 measured).
//   ERROR  device -> client: a code (ErrorCode) u8, then the type it answers u8.
//
// Messages are handled in the device's loop, one at a time: a feature may change the controller from its handler.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace zilloscope {

constexpr uint8_t kWebProtocolVersion = 1;
// A message read from a client is at most this long (a WebSocket frame, a POST body); longer ones are refused.
constexpr size_t kWebMaxMessage = 1024;

enum class MessageType : uint8_t {
  HELLO = 1,
  HELLO_REQUEST = 2,
  PING = 3,
  PONG = 4,
  ERROR = 5,
};
constexpr uint8_t kFirstFeatureType = 16;

enum class ErrorCode : uint8_t {
  TRUNCATED = 1,     // shorter than a header, or than its type's payload
  VERSION = 2,       // another protocol version
  UNKNOWN_TYPE = 3,  // no built-in type nor feature owns it
  TOO_LONG = 4,      // over kWebMaxMessage
  REFUSED = 5,       // a feature refused it (invalid payload, wrong mode...)
};

// Who a message comes from or goes to. The platform numbers its clients as it likes (the socket of a WebSocket
// client); kBroadcast is every connected client.
using WebClient = int;
constexpr WebClient kBroadcast = -1;

class WebApi {
 public:
  // How the platform sends a message to a client, or to every client but `except` (client kBroadcast; except
  // kBroadcast too: to every client).
  using Sender = std::function<void(WebClient client, WebClient except, const uint8_t *data, size_t length)>;
  // A feature's handler: the type and its payload. False refuses the message (an ERROR REFUSED is sent back).
  using Handler = std::function<bool(WebClient client, uint8_t type, const uint8_t *payload, size_t length)>;
  // What a feature does when a client leaves (what it kept for that client: an upload in progress).
  using Leaver = std::function<void(WebClient client)>;

  WebApi(uint16_t width = 0, uint16_t height = 0) : width_(width), height_(height) {}
  void set_size(uint16_t width, uint16_t height) {
    this->width_ = width;
    this->height_ = height;
  }
  uint16_t width() const { return this->width_; }
  uint16_t height() const { return this->height_; }

  void set_sender(Sender sender) { this->sender_ = std::move(sender); }
  // A feature owns the types first..last (from kFirstFeatureType, not overlapping another feature's). False if the
  // name or the types are taken, or the types not a feature's. `left`, optional: called by closed().
  bool add_feature(const std::string &name, uint8_t first_type, uint8_t last_type, Handler handler,
                   Leaver left = nullptr);
  std::vector<std::string> features() const;

  // A message from a client, in the device's loop: answers or dispatches it.
  void handle(WebClient client, const uint8_t *data, size_t length);
  // A client has left (its WebSocket closed), in the device's loop: each feature forgets it. The platform numbers
  // its clients by socket, which a later client may get again.
  void closed(WebClient client);
  // A connected client (a WebSocket) has sent a message and not left since: someone to send broadcasts to. The HTTP
  // fallback's clients (negative numbers) are not connected.
  bool has_clients() const { return !this->clients_.empty(); }
  // Sends HELLO to a client (the answer to HELLO_REQUEST).
  void greet(WebClient client) const;

  // Encoding, for the features and the tests.
  static std::vector<uint8_t> message(MessageType type, const uint8_t *payload = nullptr, size_t length = 0);
  static std::vector<uint8_t> message(uint8_t type, const uint8_t *payload = nullptr, size_t length = 0);
  void send(WebClient client, const std::vector<uint8_t> &message) const;
  // To every client but `except` (what one client drew, for the others: the same state in every browser).
  void broadcast(const std::vector<uint8_t> &message, WebClient except = kBroadcast) const;
  std::vector<uint8_t> hello() const;

 private:
  void error_(WebClient client, ErrorCode code, uint8_t type) const;

  struct Feature {
    std::string name;
    uint8_t first, last;
    Handler handler;
    Leaver left;
  };
  uint16_t width_, height_;
  std::vector<Feature> features_;
  Sender sender_;
  std::vector<WebClient> clients_;  // a few at most (the platform's limit)
};

// A JSON string, for the features' JSON payloads: quotes, backslashes and control characters escaped.
std::string web_json_string(const std::string &text);

}  // namespace zilloscope
