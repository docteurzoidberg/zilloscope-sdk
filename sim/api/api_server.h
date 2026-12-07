// ESPHome native API of the simulator, so that Home Assistant takes it for the real device: the same services
// (zilloscope/services.h), the same published text sensors, the same Home Assistant subscriptions. Transport
// only through bytes: the Node server owns the sockets and the mDNS announcement. In clear until Home Assistant
// sets a key (through the key of zeros, as with a real ESPHome device), then Noise only (noise.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../../components/zilloscope/services.h"

namespace zsapi {

struct Identity {
  std::string name;              // host name, e.g. zillominee-sim
  std::string friendly_name;     // e.g. Zillominee Simulator
  std::string mac;               // AA:BB:CC:DD:EE:FF
  std::string model;
  std::string manufacturer;
  std::string project_name;
  std::string project_version;
  std::string compilation_time;
};

// A Home Assistant state the device subscribes to; attribute empty for the entity state.
struct Subscription {
  std::string entity_id;
  std::string attribute;
  std::string input_key;  // key given to the controller's inputs
};

// The category of an entity (ESPHome's EntityCategory): 0 none, 1 config, 2 diagnostic.
uint32_t entity_category(const std::string &name);

// A text sensor published by the device.
struct TextSensor {
  std::string object_id;
  std::string name;
  std::string icon;
  uint32_t category{0};
};

// An RGB light (the matrix light of the stream mode), as ESPHome announces an addressable light.
struct Light {
  std::string object_id;
  std::string name;
  std::string icon;
  std::vector<std::string> effects;  // effect names, "None" excluded as with ESPHome
};

struct LightState {
  bool on{false};
  float brightness{1.0f};
  float red{1.0f}, green{1.0f}, blue{1.0f};
  std::string effect{"None"};
};

// A command from Home Assistant: only the fields it sets.
struct LightCommand {
  bool has_state{false}, state{false};
  bool has_brightness{false};
  float brightness{1.0f};
  bool has_rgb{false};
  float red{1.0f}, green{1.0f}, blue{1.0f};
  bool has_effect{false};
  std::string effect;
};

// A number entity (the brightness, 0..100 %), shown as a slider.
struct Number {
  std::string object_id;
  std::string name;
  std::string icon;
  std::string unit;
  float min{0}, max{100}, step{1};
  uint32_t category{0};
};

// A switch entity (the display power).
struct Switch {
  std::string object_id;
  std::string name;
  std::string icon;
  uint32_t category{0};
};

// A button that calls one of the core's services without arguments (mode_next_button...), through Callbacks::call.
struct Button {
  std::string object_id;
  std::string name;
  std::string icon;
  uint32_t category{0};
  std::string service;
};

// The notification entities: its text, its type (a select) and the button that sends it.
struct Notification {
  std::string text_object_id, text_name, text_icon;
  std::string type_object_id, type_name, type_icon;
  std::vector<std::string> types;
  std::string button_object_id, button_name, button_icon;
  uint32_t text_category{0}, type_category{0}, button_category{0};
};

// The platforms of the extensions' entities (components/zilloscope/extension.h): announced, published and commanded
// generically, by object id.
enum class Platform : uint8_t { BINARY_SENSOR, SENSOR, TEXT_SENSOR, NUMBER, SWITCH, SELECT, TEXT, BUTTON, EVENT };

struct Entity {
  Platform platform{Platform::TEXT_SENSOR};
  std::string object_id, name, icon;
  std::string unit;          // sensor, number: unit_of_measurement
  std::string device_class;  // binary_sensor, sensor, number, switch, button, event (as ESPHome sends it)
  uint32_t category{0};      // as entity_category()
  float min{0}, max{100}, step{1};   // number
  int accuracy_decimals{0};          // sensor
  std::vector<std::string> options;  // select: its options; event: its event types
  uint32_t max_length{255};          // text (min_length 0, mode text)
};

struct Callbacks {
  std::function<bool(const std::string &service, const zilloscope::ServiceArgs &args)> call;
  std::function<void(const std::string &input_key, const std::string &value)> input;
  std::function<void(uint32_t epoch_seconds)> time;
  std::function<void(const std::string &line)> log;
  // Home Assistant set (base64) or cleared (empty) the encryption key: the server keeps it.
  std::function<void(const std::string &key_base64)> key_changed;
  std::function<void(const LightCommand &command)> light_command;
  std::function<void(float value)> number_command;
  std::function<void(bool state)> switch_command;
  std::function<void(const std::string &text)> notification_text;
  std::function<void(const std::string &type)> notification_type;
  std::function<void()> notification_send;
  // Home Assistant commanded one of the entities of set_entities: number its value, switch "true"/"false", select
  // its option, text its text, button "press".
  std::function<void(const std::string &object_id, const std::string &value)> entity_command;
};

// key_base64: the key kept from a previous run, empty for none.
void init(const Identity &identity, const std::vector<TextSensor> &sensors,
          const std::vector<Subscription> &subscriptions, const Callbacks &callbacks,
          const std::string &key_base64);

// Connections, by id. open() returns -1 when every slot is taken.
int open();
void receive(int id, const uint8_t *bytes, size_t length);
// Bytes waiting to be sent on a connection, then how many were sent.
size_t output(int id, const uint8_t **bytes);
void sent(int id, size_t length);
// The device ended the connection: close the socket once the output is sent.
bool finished(int id);
void closed(int id);

void publish_text(const std::string &object_id, const std::string &value);
// The light announced to Home Assistant (before init), and its state.
void set_light(const Light &light);
void publish_light(const LightState &state);
// The number and the switch announced to Home Assistant (before init), and their states.
void set_number(const Number &number);
void publish_number(float value);
void set_switch(const Switch &entity);
void publish_switch(bool state);
// The notification entities (before init), and the states of the text and the type.
void set_notification(const Notification &notification);
// The service buttons (before init).
void set_buttons(const std::vector<Button> &buttons);
void publish_notification(const std::string &text, const std::string &type);
// The extensions' entities, announced after the core's (call before any connection, after init()).
void set_entities(const std::vector<Entity> &entities);
// A state, as text: binary_sensor and switch "true"/"false"; sensor and number a decimal number ("nan" or empty:
// missing state); text_sensor, select and text the text; event: the event type fired now (sent once, not kept as a
// state). Kept and sent to every subscribed connection, and to new ones on subscribe (except event).
void publish_entity(const std::string &object_id, const std::string &value);
// The extensions' services, announced after the core's (services.h); a call goes through Callbacks::call like the
// core's (the service's name and its arguments as text).
void set_services(const std::vector<zilloscope::ServiceInfo> &extra);
// Periodic work: asks Home Assistant for the time.
void tick(uint32_t now_ms);
// mDNS TXT records of _esphomelib._tcp, "key=value" lines.
std::string mdns_txt();
int connected_clients();

}  // namespace zsapi
