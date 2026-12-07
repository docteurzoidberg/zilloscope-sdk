#pragma once
// Binding of the speaker capability (__init__.py): the core's SOUND events played by a speaker media player.
#include <string>
#include <vector>

#include "esphome/components/audio/audio.h"
#include "esphome/components/speaker/media_player/speaker_media_player.h"
#include "esphome/core/log.h"

#include "../zilloscope/capability_esphome.h"
#include "../zilloscope/zilloscope_esphome.h"

namespace esphome::zilloscope_esphome {

class SpeakerBinding : public CapabilityBinding {
 public:
  SpeakerBinding() : CapabilityBinding(::zilloscope::Capability::SPEAKER) {}
  void set_player(speaker::SpeakerMediaPlayer *player) { this->player_ = player; }
  void add_file(const char *name, const audio::AudioFile *file) { this->sounds_.push_back({name, file, ""}); }
  void add_url(const char *name, const char *url) { this->sounds_.push_back({name, nullptr, url}); }

  // Present from the start: the player is in the firmware (whether a speaker is plugged in, nothing tells).
  void setup() override { this->set_present_(true); }
  // The controller is made by the display component's setup, after this one's: its events are followed from then on
  void loop() override {
    if (this->listening_)
      return;
    ::zilloscope::Controller *controller = this->parent_->controller();
    if (controller == nullptr)
      return;
    this->listening_ = true;
    controller->add_event_listener([this](const ::zilloscope::Event &event) {
      if (event.kind == ::zilloscope::EventKind::SOUND)
        this->play_(event.name);
    });
  }
  void dump_config() override {
    ESP_LOGCONFIG(TAG, "Capability speaker: %u sound(s) on a speaker media player", unsigned(this->sounds_.size()));
  }

 protected:
  static constexpr const char *TAG = "zilloscope.speaker";
  struct Sound {
    std::string name;
    const audio::AudioFile *file;
    std::string url;
  };

  // An announcement: the music, if any, ducks under it and comes back after
  void play_(const std::string &name) {
    for (const Sound &sound : this->sounds_) {
      if (sound.name != name)
        continue;
      ESP_LOGD(TAG, "Sound of %s", name.c_str());
      if (sound.file != nullptr)
        this->player_->play_file(sound.file, true, false);
      else
        this->player_->make_call().set_media_url(sound.url).set_announcement(true).perform();
      return;
    }
  }

  speaker::SpeakerMediaPlayer *player_{nullptr};
  std::vector<Sound> sounds_;
  bool listening_{false};
};

}  // namespace esphome::zilloscope_esphome
