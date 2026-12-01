// Native tests of the web channel's protocol (components/zilloscope_web/protocol.h): HELLO, PING, errors, and the
// dispatch to the features.
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "../components/zilloscope_web/protocol.h"

using zilloscope::ErrorCode;
using zilloscope::kWebProtocolVersion;
using zilloscope::MessageType;
using zilloscope::WebApi;
using zilloscope::WebClient;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

using Bytes = std::vector<uint8_t>;

// An API whose sent messages are kept, with their client.
struct Bench {
  WebApi api{35, 25};
  std::vector<std::pair<WebClient, Bytes>> sent;
  std::vector<WebClient> excepts;
  Bench() {
    api.set_sender([this](WebClient client, WebClient except, const uint8_t *data, size_t length) {
      sent.push_back({client, Bytes(data, data + length)});
      excepts.push_back(except);
    });
  }
  void handle(WebClient client, const Bytes &message) {
    sent.clear();
    api.handle(client, message.data(), message.size());
  }
  bool error_is(ErrorCode code, uint8_t type) const {
    return sent.size() == 1 && sent[0].second == Bytes{kWebProtocolVersion, uint8_t(MessageType::ERROR),
                                                       uint8_t(code), type};
  }
};

void test_hello() {
  Bench b;
  b.api.add_feature("paint", 16, 19, [](WebClient, uint8_t, const uint8_t *, size_t) { return true; });
  b.api.greet(7);
  const Bytes expected = {kWebProtocolVersion, uint8_t(MessageType::HELLO), 35, 0, 25, 0, 1,
                          5, 'p', 'a', 'i', 'n', 't', 16, 19};
  check(b.sent.size() == 1 && b.sent[0].first == 7 && b.sent[0].second == expected, "hello: size and features");
  b.handle(3, {kWebProtocolVersion, uint8_t(MessageType::HELLO_REQUEST)});
  check(b.sent.size() == 1 && b.sent[0].first == 3 && b.sent[0].second == expected, "hello: on request");
}

void test_ping() {
  Bench b;
  b.handle(4, {kWebProtocolVersion, uint8_t(MessageType::PING), 1, 2, 3, 4});
  check(b.sent.size() == 1 && b.sent[0].first == 4 &&
            b.sent[0].second == Bytes{kWebProtocolVersion, uint8_t(MessageType::PONG), 1, 2, 3, 4},
        "ping: pong with the token, to the sender");
  b.handle(4, {kWebProtocolVersion, uint8_t(MessageType::PING), 1, 2});
  check(b.error_is(ErrorCode::TRUNCATED, uint8_t(MessageType::PING)), "ping: short token refused");
}

void test_errors() {
  Bench b;
  b.handle(1, {kWebProtocolVersion});
  check(b.error_is(ErrorCode::TRUNCATED, 0), "error: shorter than a header");
  b.handle(1, {uint8_t(kWebProtocolVersion + 1), uint8_t(MessageType::PING), 0, 0, 0, 0});
  check(b.error_is(ErrorCode::VERSION, uint8_t(MessageType::PING)), "error: other version");
  b.handle(1, {kWebProtocolVersion, 99});
  check(b.error_is(ErrorCode::UNKNOWN_TYPE, 99), "error: unknown type");
  Bytes long_message(zilloscope::kWebMaxMessage + 1, 0);
  long_message[0] = kWebProtocolVersion;
  long_message[1] = 16;
  b.handle(1, long_message);
  check(b.error_is(ErrorCode::TOO_LONG, 16), "error: too long");
}

void test_broadcast() {
  Bench b;
  const Bytes message = WebApi::message(uint8_t(20));
  b.api.broadcast(message, 5);
  check(b.sent.size() == 1 && b.sent[0].first == zilloscope::kBroadcast && b.excepts[0] == 5 &&
            b.sent[0].second == message,
        "broadcast: to every client but the sender");
}

void test_features() {
  Bench b;
  std::vector<std::pair<uint8_t, Bytes>> received;
  auto handler = [&received](WebClient, uint8_t type, const uint8_t *payload, size_t length) {
    received.push_back({type, Bytes(payload, payload + length)});
    return type != 18;  // 18: refused
  };
  check(b.api.add_feature("paint", 16, 18, handler), "feature: added");
  check(!b.api.add_feature("paint", 30, 31, handler), "feature: name taken");
  check(!b.api.add_feature("text", 18, 20, handler), "feature: overlapping types");
  check(!b.api.add_feature("low", 10, 12, handler), "feature: below the features' types");
  check(!b.api.add_feature("empty", 40, 41, nullptr), "feature: without handler");
  check(b.api.add_feature("text", 19, 20, handler), "feature: next types");
  check(b.api.features() == std::vector<std::string>{"paint", "text"}, "feature: names in order");

  b.handle(2, {kWebProtocolVersion, 17, 9, 8});
  check(received.size() == 1 && received[0].first == 17 && received[0].second == Bytes{9, 8} && b.sent.empty(),
        "feature: payload handed over, nothing sent back");
  b.handle(2, {kWebProtocolVersion, 18});
  check(b.error_is(ErrorCode::REFUSED, 18), "feature: refused message answered");
  b.handle(2, {kWebProtocolVersion, 20});
  check(received.size() == 3 && received[2].first == 20, "feature: second feature's last type");
  b.handle(2, {kWebProtocolVersion, 21});
  check(b.error_is(ErrorCode::UNKNOWN_TYPE, 21), "feature: past every feature");
}

}  // namespace

int main() {
  test_hello();
  test_ping();
  test_errors();
  test_features();
  test_broadcast();
  std::printf("web protocol: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
