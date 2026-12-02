#include "controller.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace zilloscope {

namespace {
constexpr uint32_t kMaxQueue = 16;
constexpr uint32_t kMaxStepsPerTick = 30;  // a device late by more than ~1 s shifts its scenes instead

const State kStates[] = {State::SPLASH, State::WAITING, State::MAIN, State::NOTIFY, State::OTA, State::SHUTDOWN};

uint32_t fnv1a(uint32_t hash, const void *data, size_t length) {
  const uint8_t *p = static_cast<const uint8_t *>(data);
  for (size_t i = 0; i < length; i++) {
    hash ^= p[i];
    hash *= 16777619u;
  }
  return hash;
}

std::vector<std::string> split(const std::string &text, char separator) {
  std::vector<std::string> parts;
  size_t start = 0;
  for (;;) {
    const size_t end = text.find(separator, start);
    parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
    if (end == std::string::npos)
      return parts;
    start = end + 1;
  }
}
}  // namespace

const char *state_name(State state) {
  switch (state) {
    case State::WAITING: return "waiting";
    case State::SPLASH: return "splash";
    case State::MAIN: return "main";
    case State::NOTIFY: return "notify";
    case State::OTA: return "ota";
    case State::SHUTDOWN: return "shutdown";
  }
  return "unknown";
}

Controller::Controller(const ControllerConfig &config, Registry &registry)
    : config_(config),
      registry_(registry),
      canvas_(config.width, config.height),
      effect_canvas_(config.width, config.height),
      offline_canvas_(config.width, config.height) {
  brightness_ = config.max_brightness;
  stream_rgb_.assign(size_t(config.width) * config.height * 3, 0);
  arbiter_.configure(config.e131_universe, e131_universe_count());
}

// ---- configuration

bool Controller::set_screen(const std::string &slot_name_text, const std::string &type, const Params &params) {
  if (slot_name_text == kNotificationSlot) {
    notification_screen_ = registry_.notifications().make(type, params, registry_);
    return notification_screen_ != nullptr;
  }
  Slot slot;
  if (!slot_from_name(slot_name_text, slot) || !registry_.screens().has(type))
    return false;
  screen_types_[size_t(slot)] = {slot_name_text, type, params};
  // Splash and waiting are created at each start (start_screen_); the others once, here.
  if (slot != Slot::WAITING && slot != Slot::SPLASH)
    screens_[size_t(slot)] = registry_.screens().make(type, params, registry_);
  return true;
}

bool Controller::add_mode(const std::string &name, const std::string &type, const Params &params) {
  if (name.empty() || name == "stream" || name == "none" || mode_index_(name) >= 0)
    return false;
  std::unique_ptr<Mode> mode = registry_.modes().make(type, params, registry_);
  if (!mode)
    return false;
  mode->set_name(name);
  modes_.push_back({name, std::move(mode)});
  return true;
}

bool Controller::add_effect(const std::string &name, const std::string &type, const Params &params) {
  if (name.empty() || name == "none" || !registry_.effects().has(type))
    return false;
  for (const auto &effect : effects_)
    if (effect.name == name)
      return false;
  effects_.push_back({name, type, params});
  return true;
}

bool Controller::redefine_effect(const std::string &name, const std::string &type, const Params &params) {
  if (name.empty() || name == "none" || !registry_.effects().has(type))
    return false;
  for (size_t i = 0; i < effects_.size(); i++) {
    if (effects_[i].name != name)
      continue;
    effects_[i].type = type;
    effects_[i].params = params;
    if (!mirror_ && effect_ && effect_index_ == int(i))
      start_effect_(int(i));
    return true;
  }
  effects_.push_back({name, type, params});
  return true;
}

bool Controller::redefine_mode(const std::string &name, const std::string &type, const Params &params) {
  const int index = mode_index_(name);
  if (index < 0)
    return add_mode(name, type, params);
  std::unique_ptr<Mode> mode = registry_.modes().make(type, params, registry_);
  if (!mode)
    return false;
  mode->set_name(name);
  modes_[size_t(index)].mode = std::move(mode);
  changed_();
  return true;
}

bool Controller::ready() const {
  if (modes_.empty() || !notification_screen_)
    return false;
  for (size_t i = 0; i < size_t(Slot::COUNT); i++) {
    const bool stateful = Slot(i) == Slot::SPLASH || Slot(i) == Slot::WAITING;
    if (screen_types_[i].type.empty() || (!stateful && !screens_[i]))
      return false;
  }
  return true;
}

std::vector<InputSpec> Controller::inputs() const {
  std::vector<InputSpec> all;
  for (const auto &entry : modes_)
    for (auto &spec : entry.mode->inputs())
      all.push_back(spec);
  return all;
}

std::vector<std::string> Controller::modes() const {
  std::vector<std::string> names;
  for (const auto &entry : modes_)
    names.push_back(entry.name);
  return names;
}

const char *Controller::mode_type(const std::string &name) const {
  const int index = mode_index_(name);
  return index < 0 ? "" : modes_[index].mode->type();
}

std::vector<std::string> Controller::effects() const {
  std::vector<std::string> names;
  for (const auto &effect : effects_)
    names.push_back(effect.name);
  return names;
}

int Controller::mode_index_(const std::string &name) const {
  for (size_t i = 0; i < modes_.size(); i++)
    if (modes_[i].name == name)
      return int(i);
  return -1;
}

Mode *Controller::current_mode_() const {
  const int index = mode_index_(mode_);
  return index < 0 ? nullptr : modes_[index].mode.get();
}

bool Controller::frame_known() const { return !mirror_ || mirrorable(); }

bool Controller::mirrorable() const {
  if (offline_ || state_ != State::MAIN)
    return true;
  const Mode *mode = current_mode_();
  return mode == nullptr || mode->mirrored();
}

Mode *Controller::find_mode_of_type(const std::string &type) const {
  for (const auto &entry : modes_)
    if (type == entry.mode->type())
      return entry.mode.get();
  return nullptr;
}

bool Controller::effects_mode_() const {
  const Mode *mode = current_mode_();
  return mode != nullptr && std::strcmp(mode->type(), "effects") == 0;
}

std::string Controller::default_mode_() const {
  if (!config_.default_mode.empty() && mode_index_(config_.default_mode) >= 0)
    return config_.default_mode;
  return modes_.empty() ? std::string() : modes_[0].name;
}

void Controller::set_offline(bool offline, const std::string &since) {
  offline_ = offline;
  offline_since_ = since;
}

void Controller::set_brightness_percent(float percent) {
  brightness_percent_ = std::min(100.0f, std::max(0.0f, percent));
  update_brightness_();
}

void Controller::set_display_on(bool on) {
  display_on_ = on;
  update_brightness_();
}

void Controller::update_brightness_() {
  uint8_t brightness = 0;
  if (display_on_ && brightness_percent_ > 0)  // 1 at least: a low percentage must not look like "off"
    brightness = uint8_t(std::max(1L, std::lround(config_.max_brightness * brightness_percent_ / 100.0f)));
  if (brightness == brightness_)
    return;
  brightness_ = brightness;
  changed_();
}

void Controller::setup() {
  started_ = false;
  state_ = State::SPLASH;
}

Rng Controller::scene_rng_(const char *scene, uint32_t since) const {
  uint32_t h = fnv1a(2166136261u, &config_.seed, sizeof(config_.seed));
  h = fnv1a(h, scene, std::char_traits<char>::length(scene));
  const uint32_t origin = since - seed_shift_;  // unchanged by a time jump (seed_shift_)
  h = fnv1a(h, &origin, sizeof(origin));
  return Rng(h ? h : 1);
}

void Controller::publish_(const char *key, const std::string &value) {
  if (listener_)
    listener_(key, value);
}

std::string Controller::effect() const {
  return effect_ && effect_index_ >= 0 ? effects_[effect_index_].name : std::string("none");
}

// ---- lifecycle

void Controller::set_state_(State state) {
  if (state == state_ && started_)
    return;
  state_ = state;
  state_since_ = change_step_();
  changed_();
  start_screen_();
  publish_("state", state_name(state));
}

void Controller::start_screen_() {
  stateful_screen_.reset();
  canvas_.clear();  // a screen starts from black, whatever was shown before
  if (state_ != State::SPLASH && state_ != State::WAITING)
    return;
  const Slot slot = state_ == State::WAITING ? Slot::WAITING : Slot::SPLASH;
  const Configured &configured = screen_types_[size_t(slot)];
  screen_rng_ = scene_rng_(slot_name(slot), state_since_);
  stateful_screen_ = registry_.screens().make(configured.type, configured.params, registry_);
  if (stateful_screen_)
    stateful_screen_->start(canvas_, screen_rng_);
}

// Stateless screens (OTA, stream, offline): a generator of their own at each step, so that what they draw depends
// on the step only.
void Controller::render_slot_(Slot slot, Canvas &canvas, uint32_t now_ms, const char *status) {
  Screen *screen = screens_[size_t(slot)].get();
  if (screen == nullptr) {
    canvas.clear();
    return;
  }
  Rng rng = scene_rng_(slot_name(slot), step_);
  ScreenContext ctx{now_ms, kStepMs, clock_, rng, status};
  if (slot == Slot::OTA)
    ctx.progress = ota_progress_;
  screen->render(canvas, ctx);
}

void Controller::tick(uint32_t step) {
  advance_(step);
  if (offline_)
    render_slot_(Slot::OFFLINE, offline_canvas_, step_ * kStepMs, offline_since_.c_str());
}

void Controller::advance_(uint32_t step) {
  if (!started_) {
    step_ = step - 1;
    if (!mirror_) {
      // Before started_: set_state_ ignores the state it is already in once started.
      set_state_(config_.splash ? State::SPLASH : State::WAITING);
      started_ = true;
      run_step_(step);
      publish_display_();
      return;
    }
    started_ = true;
  }
  if (mirror_) {
    mirror_tick_(step);
    measure_power_();
    return;
  }
  uint32_t gap = step - step_;
  if (gap == 0 || gap > 0x80000000u)  // same step, or a step from the past: nothing to do
    return;
  if (gap > kMaxStepsPerTick) {
    // Time jump (clock set, device stalled): the scenes go on where they were, with the same generators.
    const uint32_t shift = gap - 1;
    seed_shift_ += shift;
    state_since_ += shift;
    effect_since_ += shift;
    current_.since_step += shift;
    changed_at_ += shift;
    step_ += shift;
    gap = 1;
  }
  for (uint32_t i = 0; i < gap; i++)
    run_step_(step_ + 1);
  measure_power_();
  publish_display_();
}

// Effects run on every step of the effects mode, under a notification too: the device and its mirrors then
// share the same effect state whatever was on screen.
void Controller::advance_effect_() {
  if (effect_ && effects_mode_() && (state_ == State::MAIN || state_ == State::NOTIFY))
    effect_->render(effect_canvas_, elapsed_ms_(effect_since_), kStepMs, effect_rng_);
}

void Controller::run_step_(uint32_t step) {
  step_ = step;
  in_step_ = true;
  if (!mirror_) {
    // The waiting screen tells whether the time is there (render_state_): a mirror learns it from the display state.
    if (clock_.valid != clock_published_) {
      clock_published_ = clock_.valid;
      changed_();
    }
    advance_lifecycle_();
    advance_stream_();
  }
  advance_effect_();
  render_state_();
  in_step_ = false;
}

// Stream mode (see controller.h): entered and left with the sources, decided at this step and published with the
// display state, so that the mirrors draw the same screen from the same step.
void Controller::advance_stream_() {
  const bool live = arbiter_.live(now_ms_());
  if (stream_muted_ && !live)
    stream_muted_ = false;  // the ignored stream has ended
  const bool in_stream = mode_ == "stream" || pending_mode_ == "stream";
  if (live && !stream_muted_ && !in_stream) {
    mode_before_stream_ = mode_.empty() ? pending_mode_ : mode_;
    enter_mode_("stream");
  } else if (!live && !stream_held_ && in_stream) {
    leave_stream_();
  }
  if (mode_ == "stream" && live != stream_live_) {
    stream_live_ = live;
    changed_();
  }
}

void Controller::leave_stream_() {
  stream_held_ = false;
  const std::string mode =
      mode_before_stream_.empty() || mode_before_stream_ == "stream" ? default_mode_() : mode_before_stream_;
  if (pending_mode_ == "stream")
    pending_mode_ = mode;  // still starting: the mode asked before the stream
  else
    enter_mode_(mode);
}

bool Controller::e131(const uint8_t *packet, size_t length) {
  if (mirror_)
    return false;
  E131Data data;
  if (!parse_e131(packet, length, data))
    return false;
  const bool was_live = arbiter_.live(now_ms_());
  const E131Decision decision = arbiter_.decide(data, now_ms_());
  if (decision == E131Decision::kIgnore)
    return false;
  if (!was_live)  // a new stream starts from black: nothing of the last one where it sends nothing
    std::fill(stream_rgb_.begin(), stream_rgb_.end(), 0);
  if (!apply_e131_rgb(data, config_.e131_universe, stream_rgb_.data(), int(config_.width) * config_.height,
                      decision == E131Decision::kTakeOver))
    return false;
  e131_packets_++;
  return true;
}

// Lifecycle changes decided at this step, applied before drawing it (see display_state()).
void Controller::advance_lifecycle_() {
  const uint32_t elapsed = elapsed_ms_(state_since_);
  switch (state_) {
    case State::SPLASH:
      // Played whole, then the wait if the time (Wi-Fi, Home Assistant) is not there yet.
      if (!stateful_screen_ || elapsed >= stateful_screen_->duration_ms()) {
        if (clock_.valid) {
          set_state_(State::MAIN);
          enter_mode_(start_mode_());
        } else {
          set_state_(State::WAITING);
        }
      }
      break;
    case State::WAITING:
      // The clock is the last thing the start waits for; without a splash before it, the wait lasts a little at least.
      if (clock_.valid && (config_.splash || elapsed >= config_.waiting_min_ms)) {
        set_state_(State::MAIN);
        enter_mode_(start_mode_());
      }
      break;
    case State::MAIN:
      if (!queue_.empty()) {
        set_state_(State::NOTIFY);
        show_next_notification_();
      }
      break;
    case State::NOTIFY:
      if (notification_done_) {
        if (queue_.empty())
          set_state_(State::MAIN);
        else
          show_next_notification_();
      }
      break;
    default:
      break;
  }
}

void Controller::render_state_() {
  const uint32_t elapsed = elapsed_ms_(state_since_);
  switch (state_) {
    case State::SPLASH:
    case State::WAITING:
      if (stateful_screen_) {
        const bool synced = mirror_ ? clock_published_ : clock_.valid;  // the device's, for a mirror
        const char *status = state_ == State::SPLASH ? "" : synced ? "STARTING" : "SYNCING TIME";
        const ScreenContext ctx{elapsed, kStepMs, clock_, screen_rng_, status};
        stateful_screen_->render(canvas_, ctx);
      }
      break;
    case State::MAIN:
      render_mode_();
      break;
    case State::NOTIFY:
      notification_done_ = !render_notification_();  // a blank frame at its end
      break;
    case State::OTA:
      render_slot_(Slot::OTA, canvas_, step_ * kStepMs, ota_status_);
      break;
    case State::SHUTDOWN:
      canvas_.clear();
      break;
  }
}

void Controller::on_ota_resume() {
  if (state_ != State::OTA)
    return;
  set_state_(State::MAIN);
  if (mode_.empty())  // the OTA came during the splash or the wait
    enter_mode_(start_mode_());
}

std::string Controller::start_mode_() {
  std::string mode = pending_mode_.empty() ? default_mode_() : pending_mode_;
  pending_mode_.clear();
  return mode;
}

void Controller::render_mode_() {
  const uint32_t now_ms = step_ * kStepMs;
  if (mode_ == "stream") {
    if (!stream_live_)
      render_slot_(Slot::STREAM_WAITING, canvas_, now_ms, "");
    else if (mirror_)
      render_slot_(Slot::STREAM_REMOTE, canvas_, now_ms, "");  // the frames come from outside: the relay brings them
    else
      std::memcpy(canvas_.data(), stream_rgb_.data(), stream_rgb_.size());
    return;
  }
  if (effects_mode_()) {
    if (effect_)
      std::memcpy(canvas_.data(), effect_canvas_.data(), size_t(canvas_.width()) * canvas_.height() * 3);
    else
      canvas_.clear();
    return;
  }
  Mode *mode = current_mode_();
  if (mode == nullptr) {
    canvas_.clear();
    return;
  }
  const ModeContext ctx{now_ms, kStepMs, clock_, inputs_};
  mode->render(canvas_, ctx);
}

bool Controller::render_notification_() {
  if (!notification_screen_)
    return false;
  Rng rng = scene_rng_(kNotificationSlot, step_);
  const ScreenContext ctx{elapsed_ms_(current_.since_step), kStepMs, clock_, rng, ""};
  return notification_screen_->render(canvas_, current_, ctx);
}

void Controller::measure_power_() {
  const uint8_t *p = canvas_.data();
  const size_t count = size_t(canvas_.width()) * canvas_.height() * 3;
  uint32_t sum = 0;
  for (size_t i = 0; i < count; i++)
    sum += p[i];
  power_w_ = config_.full_white_watts * (float(sum) / (255.0f * count)) * (brightness_ / 255.0f);
}

void Controller::enter_mode_(const std::string &name) {
  if (name != "stream" && mode_index_(name) < 0)
    return;
  // Another mode during a stream: the stream mode is left, and the stream ignored until it ends.
  if (name != "stream" && (mode_ == "stream" || pending_mode_ == "stream")) {
    stream_held_ = false;
    stream_muted_ = arbiter_.live(now_ms_());
  }
  if (state_ == State::SPLASH || state_ == State::WAITING) {
    pending_mode_ = name;  // the end of the start would replace it with the default mode
    return;
  }
  // Entering the effects mode restarts the effect: its state never depends on what happened before.
  const bool restart = !effects_mode_() && (!effect_ || effect_since_ != change_step_());
  mode_ = name;
  changed_();
  publish_("mode", mode_);
  if (effects_mode_() && (restart || !effect_))
    start_effect_(effect_index_ >= 0 ? effect_index_ : last_effect_index_);
  publish_("effect", effect());
}

void Controller::start_effect_(int index) { start_effect_at_(index, change_step_()); }

void Controller::start_effect_at_(int index, uint32_t since_step) {
  if (effects_.empty())
    return;
  index = (index % int(effects_.size()) + int(effects_.size())) % int(effects_.size());
  effect_ = registry_.effects().make(effects_[index].type, effects_[index].params, registry_);
  effect_index_ = effect_ ? index : -1;
  changed_();
  if (effect_) {
    last_effect_index_ = index;
    effect_since_ = since_step;
    effect_rng_ = scene_rng_(effects_[index].name.c_str(), since_step);
    effect_canvas_.clear();
    effect_->start(effect_canvas_, effect_rng_);
  }
  publish_("effect", effect());
}

void Controller::stop_effect_() {
  changed_();
  effect_.reset();
  effect_index_ = -1;
  publish_("effect", effect());
}

void Controller::push_notification_(int type, const std::string &text, uint32_t timeout_ms) {
  if (queue_.size() >= kMaxQueue)
    queue_.pop_front();
  Notification notification;
  notification.type = type;
  notification.text = text;
  notification.timeout_ms = timeout_ms;
  queue_.push_back(notification);
}

void Controller::show_next_notification_() {
  current_ = queue_.front();
  queue_.pop_front();
  current_.since_step = change_step_();
  notification_done_ = false;
  changed_();
}

// ---- display state and mirror

std::string Controller::display_state() const {
  const bool notify = state_ == State::NOTIFY;
  char text[250];
  std::snprintf(text, sizeof(text), "2;%s;%u;%u;%s;%u;%s;%u;%s;%s;%u;%d;%u;%u;%u;%08x;%d;%d;%u",
                config_.project.c_str(), unsigned(config_.width), unsigned(config_.height),
                config_.fingerprint.c_str(), unsigned(changed_at_), state_name(state_), unsigned(state_since_),
                mode_.c_str(), effect().c_str(), unsigned(effect_since_), notify ? current_.type : -1,
                unsigned(notify ? current_.since_step : 0), unsigned(notify ? current_.timeout_ms : 0),
                unsigned(brightness_), unsigned(config_.seed), stream_live_ ? 1 : 0, clock_published_ ? 1 : 0,
                unsigned(seed_shift_));
  return text;
}

void Controller::publish_display_() {
  const std::string display = display_state();
  if (display != published_display_) {
    published_display_ = display;
    revision_++;
    publish_("display", display);
  }
  if (current_.text != published_text_) {
    published_text_ = current_.text;
    revision_++;
    publish_("notification", published_text_);
  }
}

bool Controller::mirror(const std::string &display_state, const std::string &notification_text) {
  std::vector<std::string> f = split(display_state, ';');
  if (f.size() >= 17 && f[0] == "2") {
    f.erase(f.begin() + 1, f.begin() + 5);  // project, size, fingerprint: the mirror module's business
    f[0] = "1";
  }
  if (f.size() < 12 || f[0] != "1")
    return false;
  mirror_ = true;
  const uint32_t at = uint32_t(std::strtoul(f[1].c_str(), nullptr, 10));
  if (pending_.size() >= kMaxQueue)
    pending_.pop_front();
  pending_.push_back({at, std::move(f), notification_text});
  return true;
}

// Mirror: runs the steps up to `step`, applying each received display state at its own step.
void Controller::mirror_tick_(uint32_t step) {
  uint32_t gap = step - step_;
  if (gap == 0 || gap > 0x80000000u)
    return;
  if (gap > kMaxCatchUpSteps) {  // long pause (hidden tab): replay the scenes instead of running every step
    replay_screen_ = state_ == State::SPLASH || state_ == State::WAITING;
    replay_effect_ = effect_index_ >= 0;
    step_ = step - 1;
    gap = 1;
  }
  for (uint32_t i = 0; i < gap; i++) {
    const uint32_t s = step_ + 1;
    // Reached (or already late); a state announced for more than kMaxAheadSteps later cannot come from a device on
    // the same clock (a snapshot taken before the device's first step says step 0): applied at once rather than
    // holding the queue forever.
    while (!pending_.empty() &&
           (s - pending_.front().at < 0x80000000u || pending_.front().at - s > kMaxAheadSteps)) {
      apply_mirror_(pending_.front());
      pending_.pop_front();
    }
    if (replay_screen_ || replay_effect_)
      replay_(s);
    else
      run_step_(s);
  }
}

void Controller::apply_mirror_(const PendingState &p) {
  const std::vector<std::string> &f = p.fields;
  changed_at_ = p.at;
  seed_shift_ = f.size() > 14 ? uint32_t(std::strtoul(f[14].c_str(), nullptr, 10)) : 0;  // a device before it: 0
  config_.seed = uint32_t(std::strtoul(f[11].c_str(), nullptr, 16));
  brightness_ = uint8_t(std::atoi(f[10].c_str()));
  stream_live_ = f.size() < 13 || f[12] == "1";  // a device before the waiting screen: always live
  clock_published_ = f.size() < 14 || f[13] == "1";  // a device before this field: its time taken as set

  State state = state_;
  for (State s : kStates)
    if (f[2] == state_name(s))
      state = s;
  const uint32_t state_since = uint32_t(std::strtoul(f[3].c_str(), nullptr, 10));
  if (state != state_ || state_since != state_since_) {
    state_ = state;
    state_since_ = state_since;
    // Splash and waiting are stateful: restarted and replayed. Other screens only depend on the time.
    replay_screen_ = state_ == State::SPLASH || state_ == State::WAITING;
    if (!replay_screen_)
      start_screen_();
  }

  mode_ = f[4];
  const uint32_t effect_since = uint32_t(std::strtoul(f[6].c_str(), nullptr, 10));
  if (f[5] == "none") {
    effect_.reset();
    effect_index_ = -1;
  } else if (f[5] != effect() || effect_since != effect_since_) {
    for (size_t i = 0; i < effects_.size(); i++)
      if (effects_[i].name == f[5]) {
        effect_index_ = int(i);
        effect_since_ = effect_since;
        replay_effect_ = true;
      }
  }

  current_.type = std::atoi(f[7].c_str());
  current_.since_step = uint32_t(std::strtoul(f[8].c_str(), nullptr, 10));
  current_.timeout_ms = uint32_t(std::strtoul(f[9].c_str(), nullptr, 10));
  current_.text = p.text;
}

// Restarts what the last display state changed at the device's start step, then runs the steps up to `step`
// (at most kMaxCatchUpSteps: a mirror joining long after the start shows the same scene from a later point).
void Controller::replay_(uint32_t step) {
  uint32_t origin = step;
  auto older = [&](uint32_t since) {
    if (step - since < 0x80000000u && step - since > step - origin)
      origin = since;
  };
  if (replay_screen_) {
    start_screen_();
    older(state_since_);
  }
  if (replay_effect_) {
    if (effect_index_ >= 0)
      start_effect_at_(effect_index_, effect_since_);
    older(effect_since_);
  }
  replay_screen_ = replay_effect_ = false;
  uint32_t back = step - origin;
  if (back > kMaxCatchUpSteps)
    back = kMaxCatchUpSteps;
  step_ = step - back - 1;
  for (uint32_t i = 0; i <= back; i++)  // from the start step itself, drawn with 0 ms elapsed
    run_step_(step_ + 1);
}

bool Controller::call(const std::string &service, const ServiceArgs &args) {
  if (mirror_)
    return false;
  auto arg = [&args](const char *name) {
    auto it = args.find(name);
    return it == args.end() ? std::string() : it->second;
  };
  const int mode_count = int(modes_.size());

  if (service == "mode") {
    const std::string name = arg("name");
    if (mode_index_(name) < 0)
      return false;
    enter_mode_(name);
    return true;
  }
  if (service == "mode_next" || service == "mode_prev") {
    if (mode_count == 0)
      return false;
    const int step = service == "mode_next" ? 1 : -1;
    const int current = std::max(0, mode_index_(mode_));
    enter_mode_(modes_[(current + step + mode_count) % mode_count].name);
    return true;
  }
  if (service == "start_effect") {
    const std::string name = arg("name");
    const Mode *effects_mode = find_mode_of_type("effects");  // the first one, as everywhere else
    if (effects_mode == nullptr)
      return false;
    for (size_t i = 0; i < effects_.size(); i++)
      if (effects_[i].name == name) {
        start_effect_(int(i));
        enter_mode_(effects_mode->name());
        return true;
      }
    return false;
  }
  if (service == "start_stream") {
    stream_held_ = true;
    stream_muted_ = false;
    if (mode_ != "stream" && pending_mode_ != "stream") {
      mode_before_stream_ = mode_.empty() ? pending_mode_ : mode_;
      enter_mode_("stream");
    }
    return true;
  }
  if (service == "stop_stream") {
    if (mode_ == "stream" || pending_mode_ == "stream") {
      const bool live = arbiter_.live(now_ms_());
      leave_stream_();
      stream_muted_ = live;
    } else if (arbiter_.live(now_ms_())) {
      stream_muted_ = true;
    }
    return true;
  }
  if (service == "stop_effect") {
    stop_effect_();
    return true;
  }
  if (service == "next_effect" || service == "previous_effect") {
    if (!effects_mode_())
      return false;
    const int current = effect_index_ >= 0 ? effect_index_ : last_effect_index_;
    start_effect_(current + (service == "next_effect" ? 1 : -1));
    return true;
  }
  if (service == "notify" || service == "notify_timed") {
    const std::string content = arg("content");
    if (content.empty())
      return false;
    const int type = std::atoi(arg("type").c_str());
    const long timeout_s = service == "notify_timed" ? std::atol(arg("timeout").c_str()) : 0;
    push_notification_(type, content, timeout_s > 0 ? uint32_t(timeout_s) * 1000 : 0);
    return true;
  }
  return false;
}

}  // namespace zilloscope
