#pragma once
// The memory card (the sd capability, capabilities.h): ESPHome has no component for it, so this one drives it with the
// ESP-IDF's SDMMC host (1 line) and FAT, mounted at /sd. The images of the web channel's "sd" volume
// (storage_feature.h) are .zsi files in /sd/zilloscope, the device's and the simulator's format
// (zilloscope_web/file_image_store.h). The packs of assets are .zsp files in /sd/zilloscope/assets
// (zilloscope/asset_files.h), read into the PSRAM.
//
// Every access to the card happens in a task of its own: a write or a read takes tens of milliseconds, which ESPHome's
// loop, where the display draws its steps, must not wait for. The loop's side (SdImageStore's ImageStore calls) keeps
// the list of the images and the card's room in memory, queues the writes (begin, append, commit, remove) and asks
// for reads (read_later); poll(), in the loop, takes what the task did. A write the task could not finish takes its
// image out of the list afterwards. A pack is read a piece at a time, the other requests served in between.
//
// No card-detect pin: the task looks for the card every 2 s, mounts it when it comes, unmounts it when it no longer
// answers. Never formatted: a card that cannot be mounted stays out.
//
// The setup assistant (sd_setup.h) gets the card's state from it (card()) and has it test the card (a witness file,
// in the task) or eject it: unmounted, then only probed (never mounted) until it no longer answers, taken out.
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "esphome/core/component.h"
#include "esp_err.h"
#include "sd_protocol_types.h"  // sdmmc_card_t

#include "../zilloscope/asset_files.h"
#include "../zilloscope/capability_esphome.h"
#include "../zilloscope_web/file_image_store.h"
#include "../zilloscope_web/zilloscope_web_esphome.h"
#include "card_files.h"
#include "card_http.h"
#include "sd_extension.h"


namespace esphome::zilloscope_esphome {

struct SdPins {
  int clk, cmd, d0, d3;  // 1-line SD mode; D3 held high (else the card would answer in SPI mode)
};

class SdImageStore : public ::zilloscope::ImageStore {
 public:
  SdImageStore();
  // Starts the task (on the other core than ESPHome's loop when there is one).
  bool start(const SdPins &pins);
  // In ESPHome's loop: what the task did; `changed` called when the card came, went, or lost an image.
  void poll();
  std::function<void()> changed;

  std::vector<::zilloscope::StoredImageInfo> list() override { return this->index_.images(); }
  bool exists(const std::string &id) override;
  bool begin(const ::zilloscope::StoredImageInfo &info, size_t length) override;
  bool append(const uint8_t *data, size_t length) override;
  bool commit() override;
  void abort() override;
  // Waits for the task (at most 3 s): only for the HTTP fallback, whose answer is due on return.
  bool read(const std::string &id, size_t length, std::vector<uint8_t> &out) override;
  bool remove(const std::string &id) override;
  uint64_t used() override { return this->used_; }
  uint64_t total() override { return this->total_; }
  bool available() override { return this->available_; }
  bool reads_later() const override { return true; }
  bool read_later(const std::string &id, size_t length, std::function<void(const uint8_t *pixels)> done) override;

  // A pack of assets, read into the PSRAM and checked in the task, then given to `asset_read` in poll(), or why it
  // could not be (NO_CARD when none is in). False if the task has too much to do: to be asked again.
  bool ask_asset(const ::zilloscope::AssetRequest &request);
  std::function<void(::zilloscope::AssetRead &&)> asset_read;

  // The packs the display expects on the card, told once; `pack_received`, in poll(): one of them has come.
  void expect_packs(std::vector<::zilloscope::AssetRequest> packs);
  void show_files(::zilloscope::CardShown shown);  // told once (card_files.h)
  std::function<void()> pack_received;
  // In poll(): how far the file being received is (card_files.h), each percent and at least every second.
  std::function<void(const ::zilloscope::Transfer &)> transfer;

  // Work on the card's files (card_files.h), done in the task, after what was asked before; a job it starts goes on
  // there, a step at a time. Waits for it: never from ESPHome's loop. False if it was not done, and will not be: the
  // task has too much to do, or has not come to it within kFilesWait.
  bool with_files(const std::function<void(::zilloscope::CardFiles &)> &work);

  // The setup assistant's: the card as the loop knows it; a witness test and an eject, answered to `tested` and
  // `ejected` in poll()
  const ::zilloscope::SdCard &card() const { return this->card_state_; }
  bool test();
  bool eject();
  std::function<void(const ::zilloscope::SdWitness &)> tested;
  std::function<void(bool)> ejected;

 protected:
  // What the loop asks the task to do, in order.
  struct Op {
    enum Kind { BEGIN, APPEND, COMMIT, ABORT, READ, REMOVE, TEST, EJECT, ASSET, FILES } kind;
    ::zilloscope::StoredImageInfo info;  // BEGIN; READ and REMOVE: its id
    size_t length = 0;                   // BEGIN, READ
    std::vector<uint8_t> data;           // APPEND
    uint32_t token = 0;                  // READ
    ::zilloscope::AssetRequest asset{};  // ASSET
    std::function<void(::zilloscope::CardFiles &)> files;  // FILES
  };
  // What the task tells the loop.
  struct Event {
    enum Kind { MOUNTED, UNMOUNTED, ROOM, LOST, READ, LOOKED, TESTED, EJECTED, ASSET, PACK, TRANSFER } kind;
    std::vector<::zilloscope::StoredImageInfo> images;  // MOUNTED
    uint64_t used = 0, total = 0;                       // MOUNTED, ROOM
    std::string id;                                     // LOST
    uint32_t token = 0;                                 // READ
    bool ok = false;                                    // READ, EJECTED
    std::vector<uint8_t> data;                          // READ
    std::string file_system;                            // MOUNTED
    ::zilloscope::SdCard::State state = ::zilloscope::SdCard::NONE;  // LOOKED: no card mounted, and why
    ::zilloscope::SdWitness witness;                    // TESTED
    ::zilloscope::AssetRead asset;                      // ASSET
    ::zilloscope::Transfer transfer;                    // TRANSFER
  };

  static void task_(void *self);
  void run_();
  void work_(Op &op);
  void read_assets_();  // one piece of the packs asked for
  void step_files_();   // one step of the files' job
  void look_for_card_();
  bool mount_();
  void unmount_();
  bool probe_();  // whether a card answers, without mounting it
  void looked_(::zilloscope::SdCard::State state);
  void tell_(Event *event);
  void tell_room_();
  void tell_transfer_(const ::zilloscope::Transfer &transfer);
  bool ask_(Op *op);
  void handle_(Event &event);

  // The task's
  SdPins pins_{};
  sdmmc_card_t *card_ = nullptr;
  esp_err_t mount_error_ = ESP_OK;  // the last failure to mount, told once (the task's only)
  std::unique_ptr<::zilloscope::FileImageStore> files_;
  ::zilloscope::AssetFiles assets_;
  ::zilloscope::CardFiles card_files_;
  ::zilloscope::Transfer told_transfer_;  // as last told to the loop, and when
  TickType_t told_transfer_at_{0};
  uint64_t told_free_{0};  // the card's free bytes, as last told to the loop
  bool writing_ok_ = false;
  bool ejected_ = false;  // ejected, not taken out yet
  ::zilloscope::SdCard::State looked_state_ = ::zilloscope::SdCard::NONE;
  // Between the two
  QueueHandle_t ops_ = nullptr;
  QueueHandle_t events_ = nullptr;
  // The loop's
  bool available_ = false;
  ::zilloscope::ImageIndex index_;
  uint64_t used_ = 0, total_ = 0;  // a card may hold more than 4 GB
  ::zilloscope::SdCard card_state_;
  bool writing_ = false;
  ::zilloscope::StoredImageInfo writing_info_;  // its length: the pixels'
  uint32_t next_token_ = 1;
  bool changed_ = false;
  std::map<uint32_t, std::function<void(const uint8_t *)>> reads_;
};

// zilloscope_sd: the card's binding. The sd capability present while a card is mounted; its images, the "sd" volume
// of the display's page (zilloscope_web).
// The card's files over HTTP (card_http.h), on the task of the page's server.
class CardRoute : public zilloscope_web_esphome::WebRoute {
 public:
  explicit CardRoute(SdImageStore &store)
      : exchange_([&store](const std::function<void(::zilloscope::CardFiles &)> &work) {
          return store.with_files(work);
        }) {}
  void begin(size_t total) override { this->exchange_.begin(total); }
  void receive(const uint8_t *data, size_t length) override;
  void answer(AsyncWebServerRequest *request) override;
  // From ESPHome's loop: whether what is received may come as fast as the network brings it.
  void set_full_speed(bool full) { this->full_speed_ = full; }

 protected:
  ::zilloscope::CardExchange exchange_;
  size_t unpaused_{0};  // bytes received since the last pause
  std::atomic<bool> full_speed_{false};
};

class SdBinding : public CapabilityBinding {
 public:
  SdBinding() : CapabilityBinding(::zilloscope::Capability::SD) {}
  void set_pins(int clk, int cmd, int d0, int d3) { this->pins_ = SdPins{clk, cmd, d0, d3}; }
  void set_web(zilloscope_web_esphome::ZilloscopeWebComponent *web) {
    this->web_ = web;
    web->set_route(::zilloscope::kCardFilesUrl, &this->route_);
  }
  SdImageStore *store() { return &this->store_; }
  void setup() override;
  void loop() override;
  void dump_config() override;

 protected:
  SdPins pins_{};
  SdImageStore store_;
  CardRoute route_{store_};
  zilloscope_web_esphome::ZilloscopeWebComponent *web_ = nullptr;
  ::zilloscope::SdExtension *extension_ = nullptr;
  void pace_();
  uint32_t late_seen_{0}, late_since_{0};  // ZilloscopeComponent::late_steps() at the start of the last second, and when
  bool transfer_slow_{false};  // the file being received made the display late
  // For the log, at its end: whether one was being received, since when (ms), the late steps before it
  bool receiving_{false};
  uint32_t receiving_since_{0}, late_before_{0};
};

}  // namespace esphome::zilloscope_esphome
