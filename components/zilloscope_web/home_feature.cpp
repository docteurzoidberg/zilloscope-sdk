#include "home_feature.h"

#include <cmath>
#include <cstdio>
#include <utility>

#include "../zilloscope/services.h"
#include "../zilloscope/types.h"

namespace zilloscope {

namespace {


std::string json_list(const std::vector<std::string> &items) {
  std::string out = "[";
  for (size_t i = 0; i < items.size(); i++)
    out += (i ? "," : "") + web_json_string(items[i]);
  return out + "]";
}

// A text read from a CALL: its length (u8 or u16), then its bytes. False past the end.
bool read_text(const uint8_t *&at, const uint8_t *end, bool long_length, std::string &out) {
  const size_t header = long_length ? 2 : 1;
  if (size_t(end - at) < header)
    return false;
  const size_t length = long_length ? size_t(at[0] | (at[1] << 8)) : at[0];
  at += header;
  if (size_t(end - at) < length)
    return false;
  out.assign(reinterpret_cast<const char *>(at), length);
  at += length;
  return true;
}

}  // namespace

bool HomeFeature::attach(WebApi &api, std::function<Controller *()> controller, Hooks hooks) {
  this->api_ = &api;
  this->controller_ = std::move(controller);
  this->hooks_ = std::move(hooks);
  return api.add_feature("home", kRequest, kBrightness,
                         [this](WebClient client, uint8_t type, const uint8_t *payload, size_t length) {
                           return this->handle_(client, type, payload, length);
                         });
}

std::string HomeFeature::info() const {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  std::string modes = "[";
  if (c != nullptr) {
    bool first = true;
    for (const auto &name : c->modes()) {
      modes += std::string(first ? "" : ",") + "{\"name\":" + web_json_string(name) +
               ",\"type\":" + web_json_string(c->mode_type(name)) + "}";
      first = false;
    }
  }
  modes += "]";
  std::string types = "[";
  for (size_t i = 0; i < kNotificationTypeCount; i++)
    types += std::string(i ? "," : "") + "{\"name\":" + web_json_string(kNotificationTypeNames[i]) +
             ",\"value\":" + std::to_string(kNotificationTypeValues[i]) + "}";
  types += "]";
  return "{\"project\":" + web_json_string(this->hooks_.project) + ",\"modes\":" + modes +
         ",\"effects\":" + json_list(c != nullptr ? c->effects() : std::vector<std::string>{}) +
         ",\"notification_types\":" + types + ",\"mirror\":" + (this->hooks_.mirror ? "true" : "false") + "}";
}

std::string HomeFeature::state() const {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  if (c == nullptr)
    return "{}";
  const float percent = this->hooks_.brightness ? this->hooks_.brightness() : c->brightness_percent();
  std::string inputs = "{";
  bool first = true;
  for (const auto &spec : c->inputs()) {
    inputs += std::string(first ? "" : ",") + web_json_string(spec.key) + ":" +
              web_json_string(c->input_values().text(spec.key));
    first = false;
  }
  inputs += "}";
  return "{\"display\":" + web_json_string(c->display_state()) + ",\"text\":" + web_json_string(c->notification_text()) +
         ",\"on\":" + (c->display_on() ? "true" : "false") +
         ",\"brightness\":" + std::to_string(int(std::lround(percent))) + ",\"mode\":" + web_json_string(c->mode()) +
         ",\"effect\":" + web_json_string(c->effect()) + ",\"inputs\":" + inputs + "}";
}

void HomeFeature::send_state_(WebClient client) {
  const std::string json = this->state();
  this->api_->send(client, WebApi::message(kState, reinterpret_cast<const uint8_t *>(json.data()), json.size()));
}

void HomeFeature::update() {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  if (c == nullptr || this->api_ == nullptr || !this->api_->has_clients())
    return;  // nobody to tell: a page that connects asks for STATE itself (REQUEST)
  if (this->checked_ && c->step() == this->checked_step_)
    return;
  this->checked_ = true;
  this->checked_step_ = c->step();
  // The brightness may be a light's (hooks), changed outside the controller: compared as STATE shows it.
  const float percent = this->hooks_.brightness ? this->hooks_.brightness() : c->brightness_percent();
  const int brightness = int(std::lround(percent));
  if (this->built_ && c->revision() == this->built_revision_ && brightness == this->built_brightness_ &&
      c->display_on() == this->built_on_)
    return;
  this->built_ = true;
  this->built_revision_ = c->revision();
  this->built_brightness_ = brightness;
  this->built_on_ = c->display_on();
  std::string json = this->state();
  if (json == this->last_state_)
    return;
  this->last_state_ = std::move(json);
  this->api_->broadcast(WebApi::message(kState, reinterpret_cast<const uint8_t *>(this->last_state_.data()),
                                        this->last_state_.size()));
}

bool HomeFeature::handle_(WebClient client, uint8_t type, const uint8_t *payload, size_t length) {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  if (c == nullptr)
    return false;
  if (type == kRequest) {
    const std::string json = this->info();
    this->api_->send(client, WebApi::message(kInfo, reinterpret_cast<const uint8_t *>(json.data()), json.size()));
    this->send_state_(client);
    return true;
  }
  if (type == kCall) {
    const uint8_t *at = payload, *end = payload + length;
    std::string service;
    if (!read_text(at, end, false, service) || at == end)
      return false;
    const size_t count = *at++;
    ServiceArgs args;
    for (size_t i = 0; i < count; i++) {
      std::string name, value;
      if (!read_text(at, end, false, name) || !read_text(at, end, true, value))
        return false;
      args[name] = value;
    }
    if (at != end || !c->call(service, args))
      return false;
  } else if (type == kPower) {
    if (length != 1 || payload[0] > 1)
      return false;
    if (this->hooks_.set_power)
      this->hooks_.set_power(payload[0] == 1);
    else
      c->set_display_on(payload[0] == 1);
  } else if (type == kBrightness) {
    if (length != 1 || payload[0] > 100)
      return false;
    if (this->hooks_.set_brightness)
      this->hooks_.set_brightness(payload[0]);
    else
      c->set_brightness_percent(payload[0]);
  } else {
    return false;  // INFO and STATE are the device's
  }
  this->send_state_(client);
  return true;
}

}  // namespace zilloscope
