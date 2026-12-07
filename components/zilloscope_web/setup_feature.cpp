#include "setup_feature.h"

#include <cstdio>
#include <utility>

namespace zilloscope {

namespace {

std::string json_number(float value) {
  char text[24];
  std::snprintf(text, sizeof(text), "%g", double(value));
  return text;
}

std::string json_object(const SetupValues &values) {
  std::string out = "{";
  for (const auto &value : values)
    out += std::string(out.size() > 1 ? "," : "") + web_json_string(value.first) + ":" + web_json_string(value.second);
  return out + "}";
}

}  // namespace

bool SetupFeature::attach(WebApi &api, std::function<Controller *()> controller) {
  this->api_ = &api;
  this->controller_ = std::move(controller);
  return api.add_feature("setup", web_protocol::setup::kFirst, web_protocol::setup::kLast,
                         [this](const WebRequest &request, const uint8_t *payload, size_t length) {
                           return this->handle_(request, payload, length);
                         });
}

std::string SetupFeature::procedure(const std::string &extension, const SetupInfo &info) {
  std::string steps = "[";
  for (size_t i = 0; i < info.steps.size(); i++) {
    const SetupStepInfo &step = info.steps[i];
    std::string values = "[";
    for (size_t j = 0; j < step.values.size(); j++)
      values += std::string(j ? "," : "") + "{\"key\":" + web_json_string(step.values[j].key) +
                ",\"label\":" + web_json_string(step.values[j].label) +
                ",\"unit\":" + web_json_string(step.values[j].unit) + "}";
    std::string controls = "[";
    for (size_t j = 0; j < step.controls.size(); j++) {
      const SetupControl &control = step.controls[j];
      const bool slider = control.kind == SetupControl::Kind::SLIDER;
      controls += std::string(j ? "," : "") + "{\"kind\":\"" + (slider ? "slider" : "button") +
                  "\",\"key\":" + web_json_string(control.key) + ",\"label\":" + web_json_string(control.label);
      if (slider)
        controls += ",\"min\":" + json_number(control.min) + ",\"max\":" + json_number(control.max) +
                    ",\"step\":" + json_number(control.step);
      controls += "}";
    }
    steps += std::string(i ? "," : "") + "{\"instruction\":" + web_json_string(step.instruction) +
             ",\"values\":" + values + "],\"controls\":" + controls + "]}";
  }
  std::string results = "[";
  for (size_t i = 0; i < info.results.size(); i++)
    results += std::string(i ? "," : "") + web_json_string(info.results[i]);
  return "{\"extension\":" + web_json_string(extension) + ",\"title\":" + web_json_string(info.title) +
         ",\"version\":" + std::to_string(info.version) + ",\"results\":" + results + "],\"steps\":" + steps + "]}";
}

std::string SetupFeature::state() const { return this->state_(true); }

std::string SetupFeature::state_(bool live) const {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  if (c == nullptr)
    return "{}";
  std::string states = "{", defaults = "{";
  for (const std::string &name : c->setup_procedures()) {
    states += std::string(states.size() > 1 ? "," : "") + web_json_string(name) + ":" +
              web_json_string(c->setup_state(name));
    defaults += std::string(defaults.size() > 1 ? "," : "") + web_json_string(name) + ":" +
                json_object(c->setup_values(name));
  }
  return "{\"extension\":" + web_json_string(c->setup_extension()) + ",\"step\":" + std::to_string(c->setup_step()) +
         ",\"ready\":" + (c->setup_ready() ? "true" : "false") + ",\"live\":" + (live ? json_object(c->setup_live()) : "{}") +
         ",\"states\":" + states + "},\"defaults\":" + defaults + "}}";
}

void SetupFeature::update() {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  if (c == nullptr || this->api_ == nullptr || !this->api_->has_clients())
    return;  // nobody to tell: a page that connects asks for STATE itself (REQUEST)
  if (this->checked_ && c->step() == this->checked_step_)
    return;
  this->checked_ = true;
  this->checked_step_ = c->step();
  std::string json = this->state();
  if (json == this->last_state_)
    return;
  std::string head = this->state_(false);
  if (head == this->last_head_ && c->step() - this->sent_step_ < kLiveEvery)
    return;  // only the live values changed, and lately sent: later
  this->last_head_ = std::move(head);
  this->last_state_ = std::move(json);
  this->sent_step_ = c->step();
  this->api_->broadcast(WebApi::message(kState, this->last_state_));
}

ErrorCode SetupFeature::handle_(const WebRequest &request, const uint8_t *payload, size_t length) {
  Controller *c = this->controller_ ? this->controller_() : nullptr;
  if (c == nullptr)
    return ErrorCode::REFUSED;
  const uint8_t type = request.type;
  if (type == kRequest) {
    for (const std::string &name : c->setup_procedures())
      if (const SetupInfo *info = c->setup_info(name))
        this->api_->reply(request, WebApi::message(kProcedure, procedure(name, *info)));
  } else {
    ByteReader in(payload, length);
    bool taken = false;
    if (type == kBegin) {
      const std::string extension = in.text();
      taken = in.done() && c->setup_begin(extension);
    } else if (type == kCommand) {
      const std::string key = in.text();
      const std::string value = in.long_text();
      taken = in.done() && c->setup_command(key, value);
    } else if (type == kNext) {
      taken = length == 0 && c->setup_next();
    } else if (type == kCancel) {
      taken = length == 0 && c->setup_cancel();
    } else if (type == kReset) {
      const std::string extension = in.text();
      taken = in.done() && c->setup_reset(extension);
    }
    if (!taken)
      return ErrorCode::REFUSED;  // PROCEDURE and STATE are the device's
  }
  this->api_->reply(request, WebApi::message(kState, this->state()));
  return ErrorCode::NONE;
}

}  // namespace zilloscope
