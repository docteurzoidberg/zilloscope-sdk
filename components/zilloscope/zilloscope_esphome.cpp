#include "zilloscope_esphome.h"

#include <cerrno>
#include <cstdio>
#include <cstring>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/components/api/api_server.h"
#include "esphome/core/log.h"

namespace esphome::zilloscope_esphome {

static const char *const TAG = "zilloscope";

// The screens, modes and effects of the YAML, refused one by one if the registry does not know them (the schema
// checks them first: a refusal here means a component's Python and C++ registrations differ).
bool ZilloscopeComponent::configure_() {
  bool ok = true;
  for (const auto &screen : this->screens_)
    if (!this->controller_->set_screen(screen.name, screen.type, screen.params)) {
      ESP_LOGE(TAG, "Screen %s: type %s refused", screen.name.c_str(), screen.type.c_str());
      ok = false;
    }
  for (const auto &mode : this->modes_)
    if (!this->controller_->add_mode(mode.name, mode.type, mode.params)) {
      ESP_LOGE(TAG, "Mode %s: type %s refused", mode.name.c_str(), mode.type.c_str());
      ok = false;
    }
  for (const auto &effect : this->effects_)
    if (!this->controller_->add_effect(effect.name, effect.type, effect.params)) {
      ESP_LOGE(TAG, "Effect %s: type %s refused", effect.name.c_str(), effect.type.c_str());
      ok = false;
    }
  if (!this->controller_->ready()) {
    ESP_LOGE(TAG, "A screen slot has no screen, or there is no mode");
    ok = false;
  }
  this->screens_.clear();
  this->modes_.clear();
  this->effects_.clear();
  return ok;
}

// The Home Assistant values the modes read, each stored under its key (mode.h, InputSpec).
void ZilloscopeComponent::subscribe_inputs_() {
  for (const auto &spec : this->controller_->inputs()) {
    const std::string key = spec.key;
    api::global_api_server->subscribe_home_assistant_state(
        spec.entity, optional<std::string>(spec.attribute),
        std::function<void(StringRef)>([this, key](StringRef state) { this->controller_->set_input(key, state.str()); }));
  }
}

void ZilloscopeComponent::setup() {
  if (this->display_->get_width() != this->config_.width || this->display_->get_height() != this->config_.height)
    ESP_LOGW(TAG, "The display is %dx%d, the screens are drawn for %ux%u", this->display_->get_width(),
             this->display_->get_height(), (unsigned) this->config_.width, (unsigned) this->config_.height);
  this->controller_ = std::make_unique<::zilloscope::Controller>(this->config_, this->registry_);
  if (!this->configure_()) {
    this->mark_failed();
    return;
  }
  this->controller_->set_state_listener([this](const char *key, const std::string &value) {
    if (std::strcmp(key, "mode") == 0 && this->mode_sensor_ != nullptr)
      this->mode_sensor_->publish_state(value);
    else if (std::strcmp(key, "effect") == 0 && this->effect_sensor_ != nullptr)
      this->effect_sensor_->publish_state(value);
    else if (std::strcmp(key, "display") == 0 && this->display_state_sensor_ != nullptr)
      this->display_state_sensor_->publish_state(value);
    else if (std::strcmp(key, "notification") == 0 && this->display_notification_sensor_ != nullptr)
      this->display_notification_sensor_->publish_state(value);
  });

  // Stream mode: E1.31 received here, decided by the controller.
  this->setup_e131_();

  // The frames are pushed by loop(): the display must not redraw on its own.
  this->display_->set_writer([this](display::Display &it) {
    const auto &canvas = this->controller_->frame();
    it.draw_pixels_at(0, 0, canvas.width(), canvas.height(), canvas.data(), display::COLOR_BITNESS_888, false);
  });

  register_service(&ZilloscopeComponent::on_mode, "mode", {"name"});
  register_service(&ZilloscopeComponent::on_mode_next, "mode_next");
  register_service(&ZilloscopeComponent::on_mode_prev, "mode_prev");
  register_service(&ZilloscopeComponent::on_start_effect, "start_effect", {"name"});
  register_service(&ZilloscopeComponent::on_stop_effect, "stop_effect");
  register_service(&ZilloscopeComponent::on_next_effect, "next_effect");
  register_service(&ZilloscopeComponent::on_previous_effect, "previous_effect");
  register_service(&ZilloscopeComponent::on_notify, "notify", {"type", "content"});
  register_service(&ZilloscopeComponent::on_notify_timed, "notify_timed", {"type", "content", "timeout"});
  register_service(&ZilloscopeComponent::on_start_stream, "start_stream");
  register_service(&ZilloscopeComponent::on_stop_stream, "stop_stream");

  this->subscribe_inputs_();

  // Brightness and display power, as kept before the reboot.
  float percent = 100.0f;
  if (this->brightness_number_ != nullptr) {
    this->brightness_pref_ = this->brightness_number_->make_entity_preference<float>();
    float saved;
    if (this->brightness_pref_.load(&saved) && saved >= 0.0f && saved <= 100.0f)
      percent = saved;
    this->brightness_number_->publish_state(percent);
  }
  this->controller_->set_brightness_percent(percent);
  bool on = true;
  if (this->display_switch_ != nullptr) {
    on = this->display_switch_->get_initial_state_with_restore_mode().value_or(true);
    this->display_switch_->publish_state(on);
  }
  this->controller_->set_display_on(on);
  this->apply_brightness_();
  if (this->notification_text_ != nullptr)
    this->notification_text_->publish_state("");
  if (this->notification_type_ != nullptr)
    this->notification_type_->publish_state(size_t(0));

  this->controller_->setup();
}

void ZilloscopeComponent::on_brightness(float percent) {
  this->controller_->set_brightness_percent(percent);
  percent = this->controller_->brightness_percent();
  this->brightness_pref_.save(&percent);
  if (this->brightness_number_ != nullptr)
    this->brightness_number_->publish_state(percent);
  this->apply_brightness_();
}

void ZilloscopeComponent::on_display(bool on) {
  this->controller_->set_display_on(on);
  if (this->display_switch_ != nullptr)
    this->display_switch_->publish_state(on);
  this->apply_brightness_();
}

void ZilloscopeComponent::apply_brightness_() {
  if (this->brightness_writer_)
    this->brightness_writer_(this->controller_->brightness());
}

void ZilloscopeComponent::send_notification() {
  if (this->notification_text_ == nullptr || this->notification_text_->state.empty()) {
    ESP_LOGW(TAG, "No notification text to send");
    return;
  }
  size_t index = 0;
  if (this->notification_type_ != nullptr)
    index = this->notification_type_->active_index().value_or(0);
  if (index >= ::zilloscope::kNotificationTypeCount)
    index = 0;
  this->call_("notify", {{"type", std::to_string(::zilloscope::kNotificationTypeValues[index])},
                         {"content", this->notification_text_->state}});
}

void BrightnessNumber::control(float value) { this->parent_->on_brightness(value); }
void NotificationButton::press_action() { this->parent_->send_notification(); }
void ServiceButton::press_action() { this->parent_->call_service(this->service_); }
void DisplaySwitch::write_state(bool state) { this->parent_->on_display(state); }

void ZilloscopeComponent::loop() {
  this->read_e131_();
  const uint32_t step = this->current_step_();
  if (step == this->last_step_)
    return;
  this->last_step_ = step;
  this->update_time_();
  this->controller_->tick(step);
  this->display_->update();  // runs the writer above, then flips the buffers of hub75
}

uint32_t ZilloscopeComponent::current_step_() {
  const uint32_t now = millis();
#ifdef USE_TIME
  if (this->time_ != nullptr) {
    const ESPTime t = this->time_->now();
    if (t.is_valid()) {
      // The second ticks over between two loops: the anchor seen right at the change is the most accurate one,
      // later ones are late by up to a loop. Keep the latest anchor unless the clock moved (sync, drift).
      const int64_t base = int64_t(t.timestamp) * 1000 - int64_t(now);
      if (!this->epoch_valid_ || base > this->epoch_base_ms_ || this->epoch_base_ms_ - base > 500) {
        this->epoch_base_ms_ = base;
        this->epoch_valid_ = true;
      }
    }
  }
#endif
  this->epoch_ms_ = this->epoch_valid_ ? uint64_t(this->epoch_base_ms_ + now) : uint64_t(now);
  return ::zilloscope::step_of_epoch_ms(this->epoch_ms_);
}

void ZilloscopeComponent::setup_e131_() {
  this->e131_socket_ = socket::socket_ip_udp(IPPROTO_IP);
  if (!this->e131_socket_) {
    ESP_LOGW(TAG, "E1.31: could not create the socket (errno %d)", errno);
    return;
  }
  int enable = 1;
  this->e131_socket_->setsockopt(SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
  struct sockaddr_storage address;
  const socklen_t length =
      socket::set_sockaddr_any(reinterpret_cast<struct sockaddr *>(&address), sizeof(address), ::zilloscope::kE131Port);
  if (this->e131_socket_->setblocking(false) != 0 || length == 0 ||
      this->e131_socket_->bind(reinterpret_cast<struct sockaddr *>(&address), length) != 0) {
    ESP_LOGW(TAG, "E1.31: could not listen on UDP %u (errno %d)", (unsigned) ::zilloscope::kE131Port, errno);
    this->e131_socket_.reset();
  }
}

// Every queued datagram, at each loop: a frame is one packet per 170 lights (73 for 192 x 64), and the network stack
// keeps only a few.
void ZilloscopeComponent::read_e131_() {
  if (!this->e131_socket_)
    return;
  ssize_t length;
  while ((length = this->e131_socket_->read(this->e131_buffer_, sizeof(this->e131_buffer_))) > 0) {
    this->e131_datagrams_++;
    this->controller_->e131(this->e131_buffer_, size_t(length));
  }
  this->report_e131_();
}

// Every 10 s while datagrams come in, what the link delivered over that time: datagrams read, packets shown, and
// the sequence counters of the shown sources. At 30 fps, 73 universes (192 x 64) give about 2 190 packets/s.
void ZilloscopeComponent::report_e131_() {
  const uint32_t now = millis();
  if (now - this->e131_report_.ms < 10000)
    return;
  const uint32_t datagrams = this->e131_datagrams_;
  const uint32_t packets = this->controller_->e131_packets();
  const ::zilloscope::E131Counts counts = this->controller_->e131_counts();
  E131Report &last = this->e131_report_;
  if (datagrams != last.datagrams) {
    const float seconds = float(now - last.ms) / 1000.0f;
    const uint32_t shown = packets - last.packets;
    const uint32_t missing = counts.missing - last.missing;
    const uint32_t late = counts.late - last.late;
    const uint32_t lost = missing > late ? missing - late : 0;
    const uint32_t expected = shown + lost;
    ESP_LOGI(TAG, "E1.31: %.0f datagrams/s, %.0f shown/s, lost %u (%.2f %%), late %u, over %.0f s",
             (datagrams - last.datagrams) / seconds, shown / seconds, (unsigned) lost,
             expected > 0 ? 100.0f * float(lost) / float(expected) : 0.0f, (unsigned) late, seconds);
  }
  last = E131Report{now, datagrams, packets, counts.missing, counts.late};
}

void ZilloscopeComponent::update_time_() {
#ifdef USE_TIME
  if (this->time_ == nullptr)
    return;
  // The time at the start of the step (types.h, step_start_ms), as the mirrors show it for the same step.
  const ESPTime t = this->epoch_valid_ && this->time_->now().is_valid()
                        ? ESPTime::from_epoch_local(time_t(::zilloscope::step_start_ms(this->epoch_ms_) / 1000))
                        : ESPTime{};
  ::zilloscope::WallClock clock;
  clock.valid = t.is_valid();
  if (clock.valid) {
    clock.year = t.year;
    clock.month = t.month;
    clock.day = t.day_of_month;
    clock.weekday = t.day_of_week - 1;  // ESPTime: 1 = Sunday; controller: 0 = Sunday
    clock.hour = t.hour;
    clock.minute = t.minute;
    clock.second = t.second;
  }
  this->controller_->set_time(clock);
#endif
}

void ZilloscopeComponent::on_shutdown() {
  if (this->controller_) {
    this->controller_->on_shutdown();
    this->controller_->tick(this->current_step_() + 1);
    this->display_->update();
  }
}

void ZilloscopeComponent::dump_config() {
  if (!this->controller_) {
    ESP_LOGCONFIG(TAG, "Zilloscope: not configured (see the errors above)");
    return;
  }
  std::string modes, effects;
  for (const auto &name : this->controller_->modes())
    modes += (modes.empty() ? "" : ", ") + name;
  for (const auto &name : this->controller_->effects())
    effects += (effects.empty() ? "" : ", ") + name;
  ESP_LOGCONFIG(TAG,
                "Zilloscope:\n"
                "  Size: %dx%d\n"
                "  Modes: %s (default: %s)\n"
                "  Effects: %s\n"
                "  Splash: %s\n"
                "  Seed: 0x%08X\n"
                "  Max brightness: %u/255%s\n"
                "  E1.31: UDP %u, universes %u-%u%s",
                this->config_.width, this->config_.height, modes.c_str(),
                this->config_.default_mode.empty() ? "the first" : this->config_.default_mode.c_str(),
                effects.empty() ? "none" : effects.c_str(), YESNO(this->config_.splash), (unsigned) this->config_.seed,
                (unsigned) this->config_.max_brightness,
                this->brightness_writer_ ? "" : " (not applied: the display has no brightness control)",
                (unsigned) ::zilloscope::kE131Port, (unsigned) this->controller_->e131_first_universe(),
                (unsigned) (this->controller_->e131_first_universe() + this->controller_->e131_universe_count() - 1),
                this->e131_socket_ ? "" : " (not listening)");
  LOG_TEXT_SENSOR("  ", "Mode", this->mode_sensor_);
  LOG_TEXT_SENSOR("  ", "Effect", this->effect_sensor_);
  LOG_TEXT_SENSOR("  ", "Display state", this->display_state_sensor_);
  LOG_TEXT_SENSOR("  ", "Display notification", this->display_notification_sensor_);
  LOG_NUMBER("  ", "Brightness", this->brightness_number_);
  LOG_SWITCH("  ", "Display", this->display_switch_);
}

void ZilloscopeComponent::call_(const char *service, const ::zilloscope::ServiceArgs &args) {
  if (!this->controller_->call(service, args))
    ESP_LOGW(TAG, "Service %s refused", service);
}

void ZilloscopeComponent::on_mode(std::string name) { this->call_("mode", {{"name", name}}); }
void ZilloscopeComponent::on_mode_next() { this->call_("mode_next"); }
void ZilloscopeComponent::on_mode_prev() { this->call_("mode_prev"); }
void ZilloscopeComponent::on_start_effect(std::string name) { this->call_("start_effect", {{"name", name}}); }
void ZilloscopeComponent::on_stop_effect() { this->call_("stop_effect"); }
void ZilloscopeComponent::on_next_effect() { this->call_("next_effect"); }
void ZilloscopeComponent::on_previous_effect() { this->call_("previous_effect"); }
void ZilloscopeComponent::on_start_stream() { this->call_("start_stream"); }
void ZilloscopeComponent::on_stop_stream() { this->call_("stop_stream"); }

void ZilloscopeComponent::on_notify(int32_t type, std::string content) {
  this->call_("notify", {{"type", std::to_string(type)}, {"content", content}});
}

void ZilloscopeComponent::on_notify_timed(int32_t type, std::string content, int32_t timeout) {
  this->call_("notify_timed",
              {{"type", std::to_string(type)}, {"content", content}, {"timeout", std::to_string(timeout)}});
}


}  // namespace esphome::zilloscope_esphome
