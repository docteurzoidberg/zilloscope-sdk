// The packs of assets a display has on its memory card (asset_files.h), and how its controller waits for them: read into
// memory once, one at a time, never during a render. Those that fit in ControllerConfig::asset_preload are read ahead,
// in the effects' order, as soon as the card is in, and stay; another one when its effect is asked for, and until the
// next that is read so.
//
// The effect shown goes on until the next one's pack is there: then that one starts as any other, at a step of its
// own, and the mirrors see nothing else. Without a card, or when the pack cannot be read, it starts without it: the
// unavailable screen, which says why and names the file (the display state has the reason); then again once the pack
// comes. Apart from controller.cpp to be read on its own; the same class.
#include "controller.h"

#include <algorithm>

#include "unavailable.h"

namespace zilloscope {

bool Controller::has_assets_(int index) const {
  const AssetTable::Entry *entry = registry_.assets().find(effects_[size_t(index)].type);
  return entry == nullptr || !entry->pack.empty();
}

bool Controller::awaits_assets_(int index) const {
  return !mirror_ && asset_card_in_() && !has_assets_(index) &&
         !asset_loader_.failing(effects_[size_t(index)].type, change_step_());
}

bool Controller::asset_card_in_() const { return (present_ & capability_bit(Capability::SD)) != 0; }

AssetFileState Controller::missing_reason_() const {
  if (!asset_card_in_())
    return AssetFileState::NO_CARD;
  const AssetFileState why = asset_loader_.failure(lacking_assets_);
  if (why != AssetFileState::READY)
    return why;
  return asset_missing_ != AssetFileState::READY ? asset_missing_ : AssetFileState::UNREADABLE;  // being read: as before
}

void Controller::draw_missing_asset_(uint64_t now_ms) {
  const std::string &type = effects_[size_t(effect_index_)].type;
  const AssetTable::Entry *entry = registry_.assets().find(type);
  draw_missing_asset(effect_canvas_, asset_missing_, type, entry != nullptr ? entry->digest : 0, now_ms);
}

std::vector<AssetRequest> Controller::card_assets() const {
  std::vector<AssetRequest> out;
  for (const auto &entry : registry_.assets().entries())
    if (asset_loader_.brought(entry.first))
      out.push_back({entry.first, entry.second.digest, entry.second.size});
  return out;
}

// The packs read ahead: each effect's in turn, when it still fits.
void Controller::choose_preload_() {
  preload_.clear();
  preload_next_ = 0;
  size_t total = 0;
  for (const Configured &effect : effects_) {
    if (!asset_loader_.brought(effect.type) ||
        std::find(preload_.begin(), preload_.end(), effect.type) != preload_.end())
      continue;
    const size_t size = registry_.assets().find(effect.type)->size;
    if (size > config_.asset_preload - total)
      continue;
    total += size;
    preload_.push_back(effect.type);
  }
}

void Controller::drop_assets_(const std::string &shown) {
  std::vector<std::string> kept = preload_;
  kept.push_back(shown);
  asset_loader_.keep_only(kept);
}

// At each step of a display: starts the effect whose pack has come, then asks for the next one.
void Controller::advance_assets_() {
  const bool card = asset_card_in_();
  if (card && !asset_card_was_in_) {
    asset_loader_.retry();  // another card, or the same with other files
    choose_preload_();
  }
  asset_card_was_in_ = card;

  int wanted = -1;  // what the effects mode shows, or would
  if (effects_mode_()) {
    if (loading_effect_ >= 0 && !awaits_assets_(loading_effect_))
      start_effect_(loading_effect_);
    else if (loading_effect_ < 0 && !lacking_assets_.empty() && has_assets_(effect_index_))
      start_effect_(effect_index_);  // it started without
    if (!lacking_assets_.empty()) {
      const AssetFileState why = missing_reason_();
      if (why != asset_missing_) {
        asset_missing_ = why;
        changed_();
      }
    }
    wanted = loading_effect_ >= 0 ? loading_effect_ : !lacking_assets_.empty() ? effect_index_ : -1;
  }
  if (!card || asset_loader_.busy())
    return;
  if (wanted >= 0 && awaits_assets_(wanted)) {
    drop_assets_(effect_ && effect_index_ >= 0 ? effects_[size_t(effect_index_)].type : std::string());
    asset_loader_.want(effects_[size_t(wanted)].type, step_);
    return;
  }
  while (preload_next_ < preload_.size())
    if (asset_loader_.want(preload_[preload_next_++], step_) == AssetLoader::Want::WAITING)
      return;
}

}  // namespace zilloscope
