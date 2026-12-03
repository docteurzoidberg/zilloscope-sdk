#include "api_server.h"

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>

#include "frame.h"
#include "noise.h"
#include "proto.h"

namespace zsapi {

namespace {

// Message types: the (id) option of ESPHome's api.proto, commit 3ebcb88 (2026-11-06).
namespace msg {
constexpr uint32_t HelloRequest = 1;
constexpr uint32_t HelloResponse = 2;
constexpr uint32_t DisconnectRequest = 5;
constexpr uint32_t DisconnectResponse = 6;
constexpr uint32_t PingRequest = 7;
constexpr uint32_t PingResponse = 8;
constexpr uint32_t DeviceInfoRequest = 9;
constexpr uint32_t DeviceInfoResponse = 10;
constexpr uint32_t ListEntitiesRequest = 11;
constexpr uint32_t ListEntitiesLightResponse = 15;
constexpr uint32_t ListEntitiesSwitchResponse = 17;
constexpr uint32_t ListEntitiesTextSensorResponse = 18;
constexpr uint32_t ListEntitiesDoneResponse = 19;
constexpr uint32_t SubscribeStatesRequest = 20;
constexpr uint32_t LightStateResponse = 24;
constexpr uint32_t SwitchStateResponse = 26;
constexpr uint32_t TextSensorStateResponse = 27;
constexpr uint32_t LightCommandRequest = 32;
constexpr uint32_t SwitchCommandRequest = 33;
constexpr uint32_t GetTimeRequest = 36;
constexpr uint32_t GetTimeResponse = 37;
constexpr uint32_t SubscribeHomeAssistantStatesRequest = 38;
constexpr uint32_t SubscribeHomeAssistantStateResponse = 39;
constexpr uint32_t HomeAssistantStateResponse = 40;
constexpr uint32_t ListEntitiesServicesResponse = 41;
constexpr uint32_t ExecuteServiceRequest = 42;
constexpr uint32_t ListEntitiesSelectResponse = 52;
constexpr uint32_t SelectStateResponse = 53;
constexpr uint32_t SelectCommandRequest = 54;
constexpr uint32_t ListEntitiesButtonResponse = 61;
constexpr uint32_t ButtonCommandRequest = 62;
constexpr uint32_t ListEntitiesTextResponse = 97;
constexpr uint32_t TextStateResponse = 98;
constexpr uint32_t TextCommandRequest = 99;
constexpr uint32_t ListEntitiesNumberResponse = 49;
constexpr uint32_t NumberStateResponse = 50;
constexpr uint32_t NumberCommandRequest = 51;
constexpr uint32_t NoiseEncryptionSetKeyRequest = 124;
constexpr uint32_t NoiseEncryptionSetKeyResponse = 125;
constexpr uint32_t DeviceCapabilitiesRequest = 149;
constexpr uint32_t DeviceCapabilitiesResponse = 150;
}  // namespace msg

constexpr uint32_t kApiVersionMajor = 1;
constexpr uint32_t kApiVersionMinor = 20;
constexpr const char *kEsphomeVersion = "2026.12.0-dev";
constexpr int kMaxConnections = 4;
constexpr uint32_t kTimeRequestPeriodMs = 15 * 60 * 1000;
constexpr uint32_t kKeyChangeDelayMs = 100;
constexpr const char *kNoiseProtocol = "Noise_NNpsk0_25519_ChaChaPoly_SHA256";

enum class Transport : uint8_t { UNKNOWN, PLAIN, NOISE_HELLO, NOISE_HANDSHAKE, NOISE_SESSION };

struct Connection {
  bool used{false};
  bool hello{false};
  bool states{false};
  bool finished{false};
  char client[64]{};
  Transport transport{Transport::UNKNOWN};
  FrameReader reader;
  NoiseResponder handshake;
  NoiseCipher receive;
  NoiseCipher send;
  std::vector<uint8_t> out;
};

Identity g_identity;
std::vector<TextSensor> g_sensors;
std::vector<Subscription> g_subscriptions;
Callbacks g_callbacks;
Connection g_connections[kMaxConnections];
std::map<std::string, std::string> g_text_states;
bool g_has_light = false;
Light g_light;
LightState g_light_state;
constexpr uint32_t kColorModeRgb = 35;
bool g_has_number = false;
Number g_number;
float g_number_state = 0;
bool g_has_switch = false;
Switch g_switch;
bool g_switch_state = false;
constexpr uint32_t kNumberModeSlider = 2;
bool g_has_notification = false;
Notification g_notification;
std::string g_notification_text_state, g_notification_type_state;
std::vector<Button> g_buttons;
constexpr uint32_t kTextMaxLength = 255;
uint8_t g_message[1024];
uint32_t g_last_time_request_ms = 0;
bool g_time_wanted = true;
uint32_t g_now_ms = 0;
// The key set by Home Assistant. Without one: clients in clear, or encrypted with the key of zeros (provisioning).
bool g_has_key = false;
uint8_t g_key[kNoiseKeySize] = {};
bool g_key_changing = false;
uint32_t g_key_changed_ms = 0;
std::string g_pending_key;

void log(const char *format, ...) __attribute__((format(printf, 1, 2)));
void log(const char *format, ...) {
  if (!g_callbacks.log)
    return;
  char line[256];
  va_list args;
  va_start(args, format);
  std::vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  g_callbacks.log(line);
}

// ESPHome's fnv1_hash: entity and service keys.
uint32_t fnv1(const std::string &text) {
  uint32_t hash = 2166136261u;
  for (unsigned char c : text) {
    hash *= 16777619u;
    hash ^= c;
  }
  return hash;
}

Connection *find(int id) {
  if (id < 0 || id >= kMaxConnections || !g_connections[id].used)
    return nullptr;
  return &g_connections[id];
}

int id_of(const Connection &c) { return int(&c - g_connections); }

void write_be16(uint8_t *out, size_t value) {
  out[0] = uint8_t(value >> 8);
  out[1] = uint8_t(value);
}

// A frame of the handshake, in clear.
void send_noise_frame(Connection &c, const uint8_t *body, size_t length) {
  const size_t start = c.out.size();
  c.out.resize(start + kNoiseFrameHeader + length);
  c.out[start] = 0x01;
  write_be16(&c.out[start + 1], length);
  std::memcpy(&c.out[start + kNoiseFrameHeader], body, length);
}

// Status byte 1 then the reason, which the client shows ("Handshake MAC failure": wrong key).
void send_noise_reject(Connection &c, const char *reason) {
  uint8_t body[48];
  const size_t length = strnlen(reason, sizeof(body) - 1);
  body[0] = 0x01;
  std::memcpy(body + 1, reason, length);
  send_noise_frame(c, body, 1 + length);
}

void send(Connection &c, uint32_t type, const ProtoWriter &message) {
  if (!message.ok())
    return;
  const size_t length = message.length();
  if (c.transport == Transport::NOISE_SESSION) {
    const size_t start = c.out.size();
    const size_t body = kNoiseMessageHeader + length + kNoiseTagSize;
    c.out.resize(start + kNoiseFrameHeader + body);
    uint8_t *out = &c.out[start];
    out[0] = 0x01;
    write_be16(out + 1, body);
    write_be16(out + kNoiseFrameHeader, type);
    write_be16(out + kNoiseFrameHeader + 2, length);
    if (length > 0)
      std::memcpy(out + kNoiseFrameHeader + kNoiseMessageHeader, message.data(), length);
    c.send.seal(out + kNoiseFrameHeader, kNoiseMessageHeader + length);
    return;
  }
  uint8_t header[11];
  const size_t header_length = frameHeader(header, type, message.length());
  c.out.insert(c.out.end(), header, header + header_length);
  c.out.insert(c.out.end(), message.data(), message.data() + message.length());
}

void send_empty(Connection &c, uint32_t type) {
  ProtoWriter empty(g_message, sizeof(g_message));
  send(c, type, empty);
}

void send_text_state(Connection &c, const std::string &object_id) {
  auto it = g_text_states.find(object_id);
  ProtoWriter m(g_message, sizeof(g_message));
  m.fixed32Field(1, fnv1(object_id));
  if (it != g_text_states.end())
    m.stringField(2, it->second.c_str());
  else
    m.boolField(3, true);  // missing_state
  send(c, msg::TextSensorStateResponse, m);
}

void send_light_state(Connection &c) {
  ProtoWriter m(g_message, sizeof(g_message));
  m.fixed32Field(1, fnv1(g_light.object_id));
  m.boolField(2, g_light_state.on);
  m.floatField(3, g_light_state.brightness);
  m.floatField(4, g_light_state.red);
  m.floatField(5, g_light_state.green);
  m.floatField(6, g_light_state.blue);
  m.stringField(9, g_light_state.effect.c_str());
  m.floatField(10, 1.0f);  // color_brightness
  m.uint32Field(11, kColorModeRgb);
  send(c, msg::LightStateResponse, m);
}

void on_light_command(const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  LightCommand command;
  uint32_t key = 0;
  char effect[64] = "";
  while (reader.next()) {
    switch (reader.field()) {
      case 1: key = reader.uint32(); break;
      case 2: command.has_state = reader.boolean(); break;
      case 3: command.state = reader.boolean(); break;
      case 4: command.has_brightness = reader.boolean(); break;
      case 5: command.brightness = reader.float32(); break;
      case 6: command.has_rgb = reader.boolean(); break;
      case 7: command.red = reader.float32(); break;
      case 8: command.green = reader.float32(); break;
      case 9: command.blue = reader.float32(); break;
      case 18: command.has_effect = reader.boolean(); break;
      case 19: reader.copyString(effect, sizeof(effect)); break;
      default: break;
    }
  }
  if (!g_has_light || key != fnv1(g_light.object_id))
    return;
  command.effect = effect;
  log("api: light %s%s%s", command.has_state ? (command.state ? "on" : "off") : "",
      command.has_effect ? " effect " : "", command.has_effect ? effect : "");
  if (g_callbacks.light_command)
    g_callbacks.light_command(command);
}

void send_number_state(Connection &c) {
  ProtoWriter m(g_message, sizeof(g_message));
  m.fixed32Field(1, fnv1(g_number.object_id));
  m.floatField(2, g_number_state);
  send(c, msg::NumberStateResponse, m);
}

void send_switch_state(Connection &c) {
  ProtoWriter m(g_message, sizeof(g_message));
  m.fixed32Field(1, fnv1(g_switch.object_id));
  m.boolField(2, g_switch_state);
  send(c, msg::SwitchStateResponse, m);
}

void on_number_command(const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  uint32_t key = 0;
  float value = 0;
  while (reader.next()) {
    if (reader.field() == 1)
      key = reader.uint32();
    else if (reader.field() == 2)
      value = reader.float32();
  }
  if (!g_has_number || key != fnv1(g_number.object_id))
    return;
  log("api: %s %g", g_number.name.c_str(), double(value));
  if (g_callbacks.number_command)
    g_callbacks.number_command(value);
}

void on_switch_command(const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  uint32_t key = 0;
  bool state = false;
  while (reader.next()) {
    if (reader.field() == 1)
      key = reader.uint32();
    else if (reader.field() == 2)
      state = reader.boolean();
  }
  if (!g_has_switch || key != fnv1(g_switch.object_id))
    return;
  log("api: %s %s", g_switch.name.c_str(), state ? "on" : "off");
  if (g_callbacks.switch_command)
    g_callbacks.switch_command(state);
}

void send_notification_states(Connection &c) {
  {
    ProtoWriter m(g_message, sizeof(g_message));
    m.fixed32Field(1, fnv1(g_notification.text_object_id));
    m.stringField(2, g_notification_text_state.c_str());
    send(c, msg::TextStateResponse, m);
  }
  ProtoWriter m(g_message, sizeof(g_message));
  m.fixed32Field(1, fnv1(g_notification.type_object_id));
  m.stringField(2, g_notification_type_state.c_str());
  send(c, msg::SelectStateResponse, m);
}

// Text and select commands: key (1), state (2). The button: key (1) only.
void on_notification_command(uint32_t type, const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  uint32_t key = 0;
  char state[kTextMaxLength + 1] = "";
  while (reader.next()) {
    if (reader.field() == 1)
      key = reader.uint32();
    else if (reader.field() == 2)
      reader.copyString(state, sizeof(state));
  }
  if (type == msg::ButtonCommandRequest) {
    for (const auto &button : g_buttons) {
      if (key != fnv1(button.object_id))
        continue;
      log("api: %s", button.name.c_str());
      if (g_callbacks.call)
        g_callbacks.call(button.service, {});
      return;
    }
  }
  if (!g_has_notification)
    return;
  if (type == msg::TextCommandRequest && key == fnv1(g_notification.text_object_id)) {
    log("api: %s \"%s\"", g_notification.text_name.c_str(), state);
    if (g_callbacks.notification_text)
      g_callbacks.notification_text(state);
  } else if (type == msg::SelectCommandRequest && key == fnv1(g_notification.type_object_id)) {
    log("api: %s %s", g_notification.type_name.c_str(), state);
    if (g_callbacks.notification_type)
      g_callbacks.notification_type(state);
  } else if (type == msg::ButtonCommandRequest && key == fnv1(g_notification.button_object_id)) {
    log("api: %s", g_notification.button_name.c_str());
    if (g_callbacks.notification_send)
      g_callbacks.notification_send();
  }
}

void on_hello(Connection &c, const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  uint32_t major = 0, minor = 0;
  while (reader.next()) {
    if (reader.field() == 1)
      reader.copyString(c.client, sizeof(c.client));
    else if (reader.field() == 2)
      major = reader.uint32();
    else if (reader.field() == 3)
      minor = reader.uint32();
  }
  ProtoWriter reply(g_message, sizeof(g_message));
  reply.uint32Field(1, kApiVersionMajor);
  reply.uint32Field(2, kApiVersionMinor);
  const std::string server_info = g_identity.name + " (esphome v" + kEsphomeVersion + ")";
  reply.stringField(3, server_info.c_str());
  reply.stringField(4, g_identity.name.c_str());
  send(c, msg::HelloResponse, reply);
  c.hello = true;
  log("api: %s connected, API %u.%u", c.client[0] ? c.client : "client", unsigned(major), unsigned(minor));
}

void on_device_info(Connection &c) {
  ProtoWriter m(g_message, sizeof(g_message));
  m.stringField(2, g_identity.name.c_str());
  m.stringField(3, g_identity.mac.c_str());
  m.stringField(4, kEsphomeVersion);
  m.stringField(5, g_identity.compilation_time.c_str());
  m.stringField(6, g_identity.model.c_str());
  m.stringField(8, g_identity.project_name.c_str());
  m.stringField(9, g_identity.project_version.c_str());
  m.stringField(12, g_identity.manufacturer.c_str());
  m.stringField(13, g_identity.friendly_name.c_str());
  m.boolField(19, true);         // api_encryption_supported
  m.boolField(26, !g_has_key);   // api_encryption_provisionable: Home Assistant may set a key
  send(c, msg::DeviceInfoResponse, m);
}

void on_list_entities(Connection &c) {
  if (g_has_light) {
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, g_light.object_id.c_str());
    m.fixed32Field(2, fnv1(g_light.object_id));
    m.stringField(3, g_light.name.c_str());
    for (const auto &effect : g_light.effects)
      m.stringField(11, effect.c_str());
    m.uint32Field(12, kColorModeRgb);
    m.stringField(14, g_light.icon.c_str());
    send(c, msg::ListEntitiesLightResponse, m);
  }
  if (g_has_number) {
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, g_number.object_id.c_str());
    m.fixed32Field(2, fnv1(g_number.object_id));
    m.stringField(3, g_number.name.c_str());
    m.stringField(5, g_number.icon.c_str());
    m.floatField(6, g_number.min);
    m.floatField(7, g_number.max);
    m.floatField(8, g_number.step);
    m.uint32Field(10, g_number.category);
    m.stringField(11, g_number.unit.c_str());
    m.uint32Field(12, kNumberModeSlider);
    send(c, msg::ListEntitiesNumberResponse, m);
  }
  if (g_has_switch) {
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, g_switch.object_id.c_str());
    m.fixed32Field(2, fnv1(g_switch.object_id));
    m.stringField(3, g_switch.name.c_str());
    m.stringField(5, g_switch.icon.c_str());
    m.uint32Field(8, g_switch.category);
    send(c, msg::ListEntitiesSwitchResponse, m);
  }
  if (g_has_notification) {
    {
      ProtoWriter m(g_message, sizeof(g_message));
      m.stringField(1, g_notification.text_object_id.c_str());
      m.fixed32Field(2, fnv1(g_notification.text_object_id));
      m.stringField(3, g_notification.text_name.c_str());
      m.stringField(5, g_notification.text_icon.c_str());
      m.uint32Field(7, g_notification.text_category);
      m.uint32Field(9, kTextMaxLength);
      send(c, msg::ListEntitiesTextResponse, m);
    }
    {
      ProtoWriter m(g_message, sizeof(g_message));
      m.stringField(1, g_notification.type_object_id.c_str());
      m.fixed32Field(2, fnv1(g_notification.type_object_id));
      m.stringField(3, g_notification.type_name.c_str());
      m.stringField(5, g_notification.type_icon.c_str());
      for (const auto &type : g_notification.types)
        m.stringField(6, type.c_str());
      m.uint32Field(8, g_notification.type_category);
      send(c, msg::ListEntitiesSelectResponse, m);
    }
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, g_notification.button_object_id.c_str());
    m.fixed32Field(2, fnv1(g_notification.button_object_id));
    m.stringField(3, g_notification.button_name.c_str());
    m.stringField(5, g_notification.button_icon.c_str());
    m.uint32Field(7, g_notification.button_category);
    send(c, msg::ListEntitiesButtonResponse, m);
  }
  for (const auto &button : g_buttons) {
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, button.object_id.c_str());
    m.fixed32Field(2, fnv1(button.object_id));
    m.stringField(3, button.name.c_str());
    m.stringField(5, button.icon.c_str());
    m.uint32Field(7, button.category);
    send(c, msg::ListEntitiesButtonResponse, m);
  }
  for (const auto &sensor : g_sensors) {
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, sensor.object_id.c_str());
    m.fixed32Field(2, fnv1(sensor.object_id));
    m.stringField(3, sensor.name.c_str());
    m.stringField(5, sensor.icon.c_str());
    m.uint32Field(7, sensor.category);
    send(c, msg::ListEntitiesTextSensorResponse, m);
  }
  for (const auto &service : zilloscope::services()) {
    uint8_t args_buffer[512];
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, service.name);
    m.fixed32Field(2, fnv1(service.name));
    for (const auto &arg : service.args) {
      ProtoWriter a(args_buffer, sizeof(args_buffer));
      a.stringField(1, arg.name);
      a.uint32Field(2, uint32_t(arg.type));
      m.messageField(3, a);
    }
    send(c, msg::ListEntitiesServicesResponse, m);
  }
  send_empty(c, msg::ListEntitiesDoneResponse);
}

void on_subscribe_states(Connection &c) {
  c.states = true;
  for (const auto &sensor : g_sensors)
    send_text_state(c, sensor.object_id);
  if (g_has_light)
    send_light_state(c);
  if (g_has_number)
    send_number_state(c);
  if (g_has_switch)
    send_switch_state(c);
  if (g_has_notification)
    send_notification_states(c);
  g_time_wanted = true;
}

void on_subscribe_ha_states(Connection &c) {
  for (const auto &sub : g_subscriptions) {
    ProtoWriter m(g_message, sizeof(g_message));
    m.stringField(1, sub.entity_id.c_str());
    m.stringField(2, sub.attribute.c_str());
    send(c, msg::SubscribeHomeAssistantStateResponse, m);
  }
}

void on_ha_state(const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  char entity[128] = "", state[256] = "", attribute[64] = "";
  while (reader.next()) {
    if (reader.field() == 1)
      reader.copyString(entity, sizeof(entity));
    else if (reader.field() == 2)
      reader.copyString(state, sizeof(state));
    else if (reader.field() == 3)
      reader.copyString(attribute, sizeof(attribute));
  }
  for (const auto &sub : g_subscriptions)
    if (sub.entity_id == entity && sub.attribute == attribute && g_callbacks.input)
      g_callbacks.input(sub.input_key, state);
}

void on_time(const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  while (reader.next())
    if (reader.field() == 1 && g_callbacks.time)
      g_callbacks.time(reader.uint32());
}

// One ExecuteServiceArgument, as text for the controller.
std::string argument_text(const uint8_t *payload, size_t length, zilloscope::ArgType type) {
  ProtoReader reader(payload, length);
  char text[256] = "";
  bool b = false;
  int32_t i = 0;
  float f = 0;
  while (reader.next()) {
    switch (reader.field()) {
      case 1: b = reader.boolean(); break;
      case 2: i = int32_t(reader.uint32()); break;  // legacy_int
      case 3: f = reader.float32(); break;
      case 4: reader.copyString(text, sizeof(text)); break;
      case 5: {  // sint32, zigzag
        const uint32_t raw = reader.uint32();
        i = int32_t((raw >> 1) ^ -(raw & 1));
        break;
      }
      default: break;
    }
  }
  char buffer[32];
  switch (type) {
    case zilloscope::ArgType::BOOL: return b ? "true" : "false";
    case zilloscope::ArgType::INT: std::snprintf(buffer, sizeof(buffer), "%d", int(i)); return buffer;
    case zilloscope::ArgType::FLOAT: std::snprintf(buffer, sizeof(buffer), "%g", double(f)); return buffer;
    case zilloscope::ArgType::STRING: return text;
  }
  return "";
}

void on_execute_service(const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  uint32_t key = 0;
  std::vector<std::pair<const uint8_t *, size_t>> args;
  while (reader.next()) {
    if (reader.field() == 1)
      key = reader.uint32();
    else if (reader.field() == 2)
      args.emplace_back(reader.bytes(), reader.bytesLength());
  }
  for (const auto &service : zilloscope::services()) {
    if (fnv1(service.name) != key)
      continue;
    zilloscope::ServiceArgs values;
    for (size_t i = 0; i < service.args.size() && i < args.size(); i++)
      values[service.args[i].name] = argument_text(args[i].first, args[i].second, service.args[i].type);
    const bool ok = g_callbacks.call && g_callbacks.call(service.name, values);
    log("api: service %s%s", service.name, ok ? "" : " refused");
    return;
  }
  log("api: unknown service key %08x", unsigned(key));
}

void on_set_key(Connection &c, const uint8_t *payload, size_t length) {
  ProtoReader reader(payload, length);
  const uint8_t *text = nullptr;
  size_t text_length = 0;
  while (reader.next())
    if (reader.field() == 1) {
      text = reader.bytes();
      text_length = reader.bytesLength();
    }
  bool success = false;
  uint8_t key[kNoiseKeySize];
  if (text_length == 0) {
    success = true;
    g_pending_key.clear();
    g_key_changing = g_has_key;
    log("api: encryption key cleared");
  } else if (!noiseDecodeKey(text, text_length, key)) {
    log("api: encryption key refused, not 32 bytes in base64");
  } else if (std::all_of(key, key + sizeof(key), [](uint8_t b) { return b == 0; })) {
    log("api: encryption key of zeros refused");
  } else {
    success = true;
    g_pending_key.assign(reinterpret_cast<const char *>(text), text_length);
    g_key_changing = !g_has_key || std::memcmp(key, g_key, sizeof(key)) != 0;
    log("api: encryption key set");
  }
  std::memset(key, 0, sizeof(key));
  if (g_key_changing)
    g_key_changed_ms = g_now_ms;
  uint8_t buffer[4];
  ProtoWriter reply(buffer, sizeof(buffer));
  reply.boolField(1, success);
  send(c, msg::NoiseEncryptionSetKeyResponse, reply);
}

void load_key(const std::string &base64) {
  g_has_key = !base64.empty() &&
              noiseDecodeKey(reinterpret_cast<const uint8_t *>(base64.data()), base64.size(), g_key);
  if (!g_has_key)
    std::memset(g_key, 0, sizeof(g_key));
}

void handle(Connection &c, uint32_t type, const uint8_t *payload, size_t length) {
  if (!c.hello && type != msg::HelloRequest) {
    c.finished = true;  // as ESPHome: nothing before Hello
    return;
  }
  switch (type) {
    case msg::HelloRequest: on_hello(c, payload, length); break;
    case msg::DisconnectRequest:
      send_empty(c, msg::DisconnectResponse);
      c.finished = true;
      break;
    case msg::PingRequest: send_empty(c, msg::PingResponse); break;
    case msg::DeviceInfoRequest: on_device_info(c); break;
    case msg::ListEntitiesRequest: on_list_entities(c); break;
    case msg::SubscribeStatesRequest: on_subscribe_states(c); break;
    case msg::SubscribeHomeAssistantStatesRequest: on_subscribe_ha_states(c); break;
    case msg::HomeAssistantStateResponse: on_ha_state(payload, length); break;
    case msg::GetTimeResponse: on_time(payload, length); break;
    case msg::ExecuteServiceRequest: on_execute_service(payload, length); break;
    case msg::LightCommandRequest: on_light_command(payload, length); break;
    case msg::NumberCommandRequest: on_number_command(payload, length); break;
    case msg::SwitchCommandRequest: on_switch_command(payload, length); break;
    case msg::TextCommandRequest:
    case msg::SelectCommandRequest:
    case msg::ButtonCommandRequest: on_notification_command(type, payload, length); break;
    case msg::DeviceCapabilitiesRequest: send_empty(c, msg::DeviceCapabilitiesResponse); break;
    case msg::NoiseEncryptionSetKeyRequest: on_set_key(c, payload, length); break;
    default: break;  // logs, services of Home Assistant, unknown: ignored
  }
}

void choose_transport(Connection &c, uint8_t first) {
  if (first == 0x00 && !g_has_key) {
    c.transport = Transport::PLAIN;
    c.reader.reset();
  } else if (first == 0x00) {
    send_noise_reject(c, "Bad indicator byte");  // as ESPHome with a key
    c.finished = true;
    log("api: client in clear refused, encryption required");
  } else if (first == 0x01) {
    c.transport = Transport::NOISE_HELLO;
    c.reader.startHandshake();
  } else {
    c.finished = true;
  }
}

std::string mac_plain() {
  std::string out;
  for (char ch : g_identity.mac)
    if (ch != ':')
      out += char(std::tolower(ch));
  return out;
}

void on_noise_hello(Connection &c) {
  c.handshake.begin(c.reader.payload(), c.reader.payloadLength(), g_key);
  // Protocol 1, then the name and the MAC address, each ending with a NUL.
  std::string body(1, '\x01');
  body += g_identity.name.substr(0, 31);
  body += '\0';
  body += mac_plain();
  body += '\0';
  send_noise_frame(c, reinterpret_cast<const uint8_t *>(body.data()), body.size());
  c.transport = Transport::NOISE_HANDSHAKE;
}

void on_noise_handshake(Connection &c) {
  const uint8_t *body = c.reader.payload();
  const size_t length = c.reader.payloadLength();
  if (length == 0 || body[0] != 0x00 || length - 1 < kNoiseHandshakeMessage) {
    send_noise_reject(c, "Handshake error");
    c.finished = true;
    return;
  }
  if (!c.handshake.read(id_of(c), body + 1, length - 1)) {
    send_noise_reject(c, "Handshake MAC failure");
    c.finished = true;
    log("api: %s", g_has_key ? "wrong encryption key" : "a key the simulator does not have");
    return;
  }
  uint8_t reply[1 + kNoiseHandshakeMessage];
  reply[0] = 0x00;
  if (!c.handshake.write(reply + 1, &c.receive, &c.send)) {
    send_noise_reject(c, "Handshake error");
    c.finished = true;
    return;
  }
  send_noise_frame(c, reply, sizeof(reply));
  c.transport = Transport::NOISE_SESSION;
  c.reader.startSession(&c.receive, id_of(c));
  log("api: encrypted connection%s", g_has_key ? "" : ", with the key of zeros");
}

}  // namespace

void init(const Identity &identity, const std::vector<TextSensor> &sensors,
          const std::vector<Subscription> &subscriptions, const Callbacks &callbacks,
          const std::string &key_base64) {
  load_key(key_base64);
  g_identity = identity;
  g_sensors = sensors;
  g_subscriptions = subscriptions;
  g_callbacks = callbacks;
  for (auto &c : g_connections)
    c = Connection();
}

int open() {
  for (int id = 0; id < kMaxConnections; id++) {
    if (!g_connections[id].used) {
      g_connections[id] = Connection();
      g_connections[id].used = true;
      return id;
    }
  }
  return -1;
}

void receive(int id, const uint8_t *bytes, size_t length) {
  Connection *c = find(id);
  if (c == nullptr || c->finished)
    return;
  if (c->transport == Transport::UNKNOWN && length > 0)
    choose_transport(*c, bytes[0]);
  while (length > 0 && !c->finished) {
    FrameReader::Status status;
    const size_t used = c->reader.feed(bytes, length, &status);
    bytes += used;
    length -= used;
    if (status == FrameReader::Status::Failed) {
      if (c->transport == Transport::NOISE_HELLO || c->transport == Transport::NOISE_HANDSHAKE)
        send_noise_reject(*c, "Bad indicator byte");
      log("api: malformed frame, closing");
      c->finished = true;
      return;
    }
    if (status == FrameReader::Status::Frame) {
      if (c->transport == Transport::NOISE_HELLO)
        on_noise_hello(*c);
      else if (c->transport == Transport::NOISE_HANDSHAKE)
        on_noise_handshake(*c);
      else if (!c->reader.truncated())
        handle(*c, c->reader.type(), c->reader.payload(), c->reader.keptLength());
    }
    if (status == FrameReader::Status::NeedMore || c->finished)
      return;
  }
}

size_t output(int id, const uint8_t **bytes) {
  Connection *c = find(id);
  if (c == nullptr || c->out.empty()) {
    *bytes = nullptr;
    return 0;
  }
  *bytes = c->out.data();
  return c->out.size();
}

void sent(int id, size_t length) {
  Connection *c = find(id);
  if (c != nullptr)
    c->out.erase(c->out.begin(), c->out.begin() + std::min(length, c->out.size()));
}

bool finished(int id) {
  Connection *c = find(id);
  return c == nullptr || (c->finished && c->out.empty());
}

void closed(int id) {
  Connection *c = find(id);
  if (c != nullptr) {
    log("api: %s disconnected", c->client[0] ? c->client : "client");
    *c = Connection();
  }
}

void publish_text(const std::string &object_id, const std::string &value) {
  g_text_states[object_id] = value;
  for (auto &c : g_connections)
    if (c.used && c.states)
      send_text_state(c, object_id);
}

void set_light(const Light &light) {
  g_light = light;
  g_has_light = true;
}

void publish_light(const LightState &state) {
  g_light_state = state;
  for (auto &c : g_connections)
    if (c.used && c.states)
      send_light_state(c);
}

void set_number(const Number &number) {
  g_number = number;
  g_has_number = true;
}

void publish_number(float value) {
  g_number_state = value;
  for (auto &c : g_connections)
    if (c.used && c.states)
      send_number_state(c);
}

void set_switch(const Switch &entity) {
  g_switch = entity;
  g_has_switch = true;
}

void publish_switch(bool state) {
  g_switch_state = state;
  for (auto &c : g_connections)
    if (c.used && c.states)
      send_switch_state(c);
}

void set_buttons(const std::vector<Button> &buttons) { g_buttons = buttons; }

uint32_t entity_category(const std::string &name) {
  return name == "config" ? 1 : name == "diagnostic" ? 2 : 0;
}

void set_notification(const Notification &notification) {
  g_notification = notification;
  g_has_notification = true;
}

void publish_notification(const std::string &text, const std::string &type) {
  g_notification_text_state = text;
  g_notification_type_state = type;
  for (auto &c : g_connections)
    if (c.used && c.states)
      send_notification_states(c);
}

void tick(uint32_t now_ms) {
  g_now_ms = now_ms;
  // A new key, or none, takes effect: the clients come back with it, as with ESPHome.
  if (g_key_changing && now_ms - g_key_changed_ms >= kKeyChangeDelayMs) {
    g_key_changing = false;
    load_key(g_pending_key);
    if (g_callbacks.key_changed)
      g_callbacks.key_changed(g_pending_key);
    for (auto &c : g_connections)
      if (c.used && !c.finished) {
        if (c.hello)
          send_empty(c, msg::DisconnectRequest);
        c.finished = true;
      }
    return;
  }
  if (!g_time_wanted && now_ms - g_last_time_request_ms < kTimeRequestPeriodMs)
    return;
  for (auto &c : g_connections) {
    if (c.used && c.hello && c.states && !c.finished) {
      send_empty(c, msg::GetTimeRequest);
      g_time_wanted = false;
      g_last_time_request_ms = now_ms;
      return;
    }
  }
}

std::string mdns_txt() {
  std::string txt = "friendly_name=" + g_identity.friendly_name + "\nversion=" + kEsphomeVersion + "\nmac=" +
                    mac_plain() + "\nplatform=ESP32\nboard=" + g_identity.model + "\nnetwork=wifi\nproject_name=" +
                    g_identity.project_name + "\nproject_version=" + g_identity.project_version + "\n";
  if (g_has_key)
    txt += std::string("api_encryption=") + kNoiseProtocol + "\n";
  else
    txt += std::string("api_encryption_supported=") + kNoiseProtocol + "\napi_provisioning=zero-psk\n";
  return txt;
}

int connected_clients() {
  int count = 0;
  for (const auto &c : g_connections)
    count += c.used && c.hello ? 1 : 0;
  return count;
}

}  // namespace zsapi
