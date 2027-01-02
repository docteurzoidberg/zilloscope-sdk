#include "sd_esphome.h"

#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <cstdint>

#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "esphome/core/log.h"
#include "esphome/core/time.h"
#include "sdmmc_cmd.h"
#include "soc/soc_caps.h"

namespace esphome::zilloscope_esphome {

static const char *const TAG = "zilloscope.sd";
static const char *const MOUNT = "/sd";
static const char *const FOLDER = "/sd/zilloscope";
static constexpr TickType_t kLookEvery = pdMS_TO_TICKS(2000);
static constexpr TickType_t kReadWait = pdMS_TO_TICKS(3000);
static constexpr TickType_t kFilesWait = pdMS_TO_TICKS(5000);
static constexpr TickType_t kReadPause = pdMS_TO_TICKS(20);
// A file received at the network's own pace (640 KB/s) takes the processor from the loop, whatever this task's priority
// and even if nothing is written: measured on Megazillo with `fighters`, one step in five to one in two late. Nothing is
// read from the connection during a pause, and TCP holds the sender: at 200 KB/s, one step late in 900, or none. The
// heaviest effects stay late even so (getaway_night): a long file stops the effect and has a screen (transfer.h), without
// any pause. Nor is there one in the other modes, until the display is late (SdBinding::pace_).
static constexpr size_t kReceivePiece = 4096;
static constexpr TickType_t kReceivePause = pdMS_TO_TICKS(20);
// More late steps than this in a second (one in five) slow a file down. At full speed, one in ten is usual, on the
// transfer screen as elsewhere: not seen on the panels.
static constexpr uint32_t kLateSteps = 6;
static constexpr UBaseType_t kQueue = 64;  // a whole image of Megazillo in pieces of 1000 bytes fits

// ---- The loop's side

SdImageStore::SdImageStore()
    : assets_([](size_t size) {
        return static_cast<uint8_t *>(heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      }) {
  this->card_files_.room = [this] {
    uint64_t total = 0, free = 0;
    return this->card_ != nullptr && esp_vfs_fat_info(MOUNT, &total, &free) == ESP_OK ? free : uint64_t(0);
  };
  // ESPHome's localtime_r() follows the time zone, libc's mktime() does not: the local time FAT keeps is read as UTC
  this->card_files_.epoch_of = [](uint32_t time) {
    ESPTime local = ESPTime::from_epoch_utc(time_t(time));
    local.recalc_timestamp_local();
    return local.timestamp > 0 ? uint32_t(local.timestamp) : 0;
  };
  this->card_files_.pack_received = [this] { this->tell_(new Event{Event::PACK}); };
  this->card_files_.transfer = [this](const ::zilloscope::Transfer &transfer) { this->tell_transfer_(transfer); };
  ::zilloscope::share_card(
      this->card_files_, this->assets_, [this] { return this->files_.get(); },
      [this](const std::string &id) {  // out of the loop's list
        auto *event = new Event{Event::LOST};
        event->id = id;
        this->tell_(event);
      });
}

bool SdImageStore::start(const SdPins &pins) {
  this->pins_ = pins;
  this->ops_ = xQueueCreate(kQueue, sizeof(Op *));
  this->events_ = xQueueCreate(kQueue, sizeof(Event *));
  if (this->ops_ == nullptr || this->events_ == nullptr)
    return false;
  const BaseType_t core = portNUM_PROCESSORS > 1 ? 1 - xPortGetCoreID() : 0;
  return xTaskCreatePinnedToCore(SdImageStore::task_, "zs_sd", 6144, this, 1, nullptr, core) == pdPASS;
}

bool SdImageStore::ask_(Op *op) {
  if (this->ops_ != nullptr && xQueueSend(this->ops_, &op, 0) == pdTRUE)
    return true;
  delete op;
  return false;
}

void SdImageStore::poll() {
  Event *event;
  while (this->events_ != nullptr && xQueueReceive(this->events_, &event, 0) == pdTRUE) {
    this->handle_(*event);
    delete event;
  }
  if (this->changed_) {
    this->changed_ = false;
    if (this->changed)
      this->changed();
  }
}

void SdImageStore::handle_(Event &event) {
  switch (event.kind) {
    case Event::MOUNTED:
      this->available_ = true;
      this->index_.assign(std::move(event.images));
      this->used_ = event.used;
      this->total_ = event.total;
      this->card_state_.state = ::zilloscope::SdCard::MOUNTED;
      this->card_state_.file_system = event.file_system;
      this->card_state_.total = event.total;
      this->card_state_.free = event.total - event.used;
      this->changed_ = true;
      break;
    case Event::LOOKED:
      this->card_state_.state = event.state;
      break;
    case Event::TESTED:
      if (this->tested)
        this->tested(event.witness);
      break;
    case Event::EJECTED:
      if (this->ejected)
        this->ejected(event.ok);
      break;
    case Event::ASSET:
      if (this->asset_read)
        this->asset_read(std::move(event.asset));
      break;
    case Event::PACK:
      if (this->pack_received)
        this->pack_received();
      break;
    case Event::TRANSFER:
      if (this->transfer)
        this->transfer(event.transfer);
      break;
    case Event::UNMOUNTED: {
      this->available_ = false;
      this->index_.clear();
      this->used_ = this->total_ = 0;
      this->card_state_ = ::zilloscope::SdCard();
      this->writing_ = false;
      auto reads = std::move(this->reads_);
      this->reads_.clear();
      for (auto &read : reads)
        read.second(nullptr);
      this->changed_ = true;
      break;
    }
    case Event::ROOM:
      this->used_ = event.used;
      this->total_ = event.total;
      this->card_state_.total = event.total;
      this->card_state_.free = event.total - event.used;
      break;
    case Event::LOST: {
      if (this->index_.erase(event.id))
        this->changed_ = true;
      break;
    }
    case Event::READ: {
      auto found = this->reads_.find(event.token);
      if (found == this->reads_.end())
        break;  // the card went meanwhile: already answered
      auto done = std::move(found->second);
      this->reads_.erase(found);
      done(event.ok ? event.data.data() : nullptr);
      break;
    }
  }
}

bool SdImageStore::exists(const std::string &id) { return this->index_.exists(id); }

bool SdImageStore::begin(const ::zilloscope::StoredImageInfo &info, size_t length) {
  this->abort();
  const uint64_t needed = ::zilloscope::zsi_header_size(info) + length + 32768;  // 32768: FAT's clusters
  if (!this->available_ || this->used_ + needed > this->total_)
    return false;
  auto *op = new Op{Op::BEGIN};
  op->info = info;
  op->length = length;
  if (!this->ask_(op))
    return false;
  this->writing_ = true;
  this->writing_info_ = info;
  this->writing_info_.length = length;
  return true;
}

bool SdImageStore::append(const uint8_t *data, size_t length) {
  if (!this->writing_)
    return false;
  auto *op = new Op{Op::APPEND};
  op->data.assign(data, data + length);
  if (this->ask_(op))
    return true;
  this->abort();
  return false;
}

bool SdImageStore::commit() {
  if (!this->writing_)
    return false;
  this->writing_ = false;
  auto *op = new Op{Op::COMMIT};
  op->info = this->writing_info_;
  if (!this->ask_(op)) {
    this->ask_(new Op{Op::ABORT});
    return false;
  }
  // In the list at once: the task writes it; if it cannot, LOST takes it out
  ::zilloscope::StoredImageInfo replaced;
  if (this->index_.put(this->writing_info_, &replaced))
    this->used_ -= std::min<uint64_t>(this->used_, ::zilloscope::zsi_file_size(replaced));
  this->used_ += ::zilloscope::zsi_file_size(this->writing_info_);
  return true;
}

void SdImageStore::abort() {
  if (!this->writing_)
    return;
  this->writing_ = false;
  this->ask_(new Op{Op::ABORT});
}

bool SdImageStore::read_later(const std::string &id, size_t length, std::function<void(const uint8_t *)> done) {
  if (!this->available_ || !this->exists(id))
    return false;
  auto *op = new Op{Op::READ};
  op->info.id = id;
  op->length = length;
  op->token = this->next_token_++;
  const uint32_t token = op->token;
  if (!this->ask_(op))
    return false;
  this->reads_[token] = std::move(done);
  return true;
}

bool SdImageStore::read(const std::string &id, size_t length, std::vector<uint8_t> &out) {
  bool got = false, ok = false;
  const bool asked = this->read_later(id, length, [&](const uint8_t *pixels) {
    got = true;
    if (pixels != nullptr) {
      out.insert(out.end(), pixels, pixels + length);
      ok = true;
    }
  });
  if (!asked)
    return false;
  // Waits for the answer; what the task tells meanwhile is handled as poll() would
  const TickType_t until = xTaskGetTickCount() + kReadWait;
  Event *event;
  while (!got && int32_t(until - xTaskGetTickCount()) > 0 &&
         xQueueReceive(this->events_, &event, until - xTaskGetTickCount()) == pdTRUE) {
    this->handle_(*event);
    delete event;
  }
  if (!got)  // too slow: the answer will be dropped
    for (auto it = this->reads_.begin(); it != this->reads_.end(); ++it)
      if (it->first == this->next_token_ - 1) {
        this->reads_.erase(it);
        break;
      }
  return ok;
}

bool SdImageStore::test() { return this->available_ && this->ask_(new Op{Op::TEST}); }

bool SdImageStore::eject() { return this->available_ && this->ask_(new Op{Op::EJECT}); }

bool SdImageStore::ask_asset(const ::zilloscope::AssetRequest &request) {
  auto *op = new Op{Op::ASSET};
  op->asset = request;
  return this->ask_(op);
}

void SdImageStore::expect_packs(std::vector<::zilloscope::AssetRequest> packs) {
  auto *op = new Op{Op::FILES};
  op->files = [packs](::zilloscope::CardFiles &files) { files.expect_packs(packs); };
  if (!this->ask_(op))
    ESP_LOGE(TAG, "The card's task does not know the packs expected");
}

void SdImageStore::show_files(::zilloscope::CardShown shown) {
  auto *op = new Op{Op::FILES};
  op->files = [shown](::zilloscope::CardFiles &files) { files.show(shown); };
  if (!this->ask_(op))
    ESP_LOGE(TAG, "The card's task does not know what to show");
}

bool SdImageStore::with_files(const std::function<void(::zilloscope::CardFiles &)> &work) {
  // `work` and what it refers to belong to the caller: the task takes its turn only if the caller still waits, and the
  // caller leaves only before that, or once it is done
  enum : int { WAITING, TAKEN, LEFT };
  struct Turn {
    std::atomic<int> state{WAITING};
    SemaphoreHandle_t done{xSemaphoreCreateBinary()};
    ~Turn() {
      if (this->done != nullptr)
        vSemaphoreDelete(this->done);
    }
  };
  auto turn = std::make_shared<Turn>();
  if (turn->done == nullptr)
    return false;
  auto *op = new Op{Op::FILES};
  op->files = [turn, &work](::zilloscope::CardFiles &files) {
    int waiting = WAITING;
    if (!turn->state.compare_exchange_strong(waiting, TAKEN))
      return;
    work(files);
    xSemaphoreGive(turn->done);
  };
  if (!this->ask_(op))
    return false;
  if (xSemaphoreTake(turn->done, kFilesWait) == pdTRUE)
    return true;
  int waiting = WAITING;
  if (turn->state.compare_exchange_strong(waiting, LEFT))
    return false;
  return xSemaphoreTake(turn->done, portMAX_DELAY) == pdTRUE;  // being done
}

bool SdImageStore::remove(const std::string &id) {
  if (!this->index_.exists(id))
    return false;
  auto *op = new Op{Op::REMOVE};
  op->info.id = id;
  if (!this->ask_(op))
    return false;
  ::zilloscope::StoredImageInfo removed;
  this->index_.erase(id, &removed);
  this->used_ -= std::min<uint64_t>(this->used_, ::zilloscope::zsi_file_size(removed));
  return true;
}

// ---- The task's side

void SdImageStore::task_(void *self) { static_cast<SdImageStore *>(self)->run_(); }

void SdImageStore::run_() {
  // Looking for a card every 2 s while none is in would log ESP-IDF's errors each time: they go, a failure is told once
  // below
  for (const char *tag : {"sdmmc_common", "sdmmc_init", "sdmmc_sd", "sdmmc_cmd", "vfs_fat_sdmmc"})
    esp_log_level_set(tag, ESP_LOG_NONE);
  TickType_t looked = xTaskGetTickCount();
  this->look_for_card_();
  for (;;) {
    Op *op;
    if (xQueueReceive(this->ops_, &op, this->assets_.busy() || this->card_files_.job().running ? 0 : kLookEvery) == pdTRUE) {
      this->work_(*op);
      delete op;
    }
    this->read_assets_();
    this->step_files_();
    if (xTaskGetTickCount() - looked >= kLookEvery) {
      looked = xTaskGetTickCount();
      this->look_for_card_();
    }
  }
}

void SdImageStore::read_assets_() {
  ::zilloscope::AssetRead read;
  if (!this->assets_.step(read))
    return;
  if (read.state == ::zilloscope::AssetFileState::UNREADABLE) {
    this->look_for_card_();  // taken out, most likely: told now rather than in 2 s
    if (this->card_ == nullptr)
      read.state = ::zilloscope::AssetFileState::NO_CARD;
  }
  auto *event = new Event{Event::ASSET};
  event->asset = std::move(read);
  this->tell_(event);
}

void SdImageStore::step_files_() {
  if (!this->card_files_.job().running)
    return;
  this->card_files_.step();
  if (!this->card_files_.job().running && this->card_files_.job().kind != ::zilloscope::CardJob::COUNT)
    this->tell_room_();
}

void SdImageStore::tell_(Event *event) { xQueueSend(this->events_, &event, portMAX_DELAY); }

void SdImageStore::tell_room_() {
  uint64_t total = 0, free = 0;
  if (this->card_ == nullptr || esp_vfs_fat_info(MOUNT, &total, &free) != ESP_OK)
    return;
  auto *event = new Event{Event::ROOM};
  event->used = total - free;
  event->total = total;
  this->told_free_ = free;
  this->tell_(event);
}

void SdImageStore::work_(Op &op) {
  auto *files = this->files_.get();
  switch (op.kind) {
    case Op::BEGIN:
      this->writing_ok_ = files != nullptr && files->begin(op.info, op.length);
      break;
    case Op::APPEND:
      if (this->writing_ok_)
        this->writing_ok_ = files != nullptr && files->append(op.data.data(), op.data.size());
      break;
    case Op::COMMIT: {
      const bool ok = this->writing_ok_ && files != nullptr && files->commit();
      this->writing_ok_ = false;
      if (!ok) {
        if (files != nullptr)
          files->abort();
        ESP_LOGW(TAG, "Image %s not written on the card", op.info.id.c_str());
        auto *event = new Event{Event::LOST};
        event->id = op.info.id;
        this->tell_(event);
      }
      this->tell_room_();
      break;
    }
    case Op::ABORT:
      if (files != nullptr)
        files->abort();
      this->writing_ok_ = false;
      break;
    case Op::READ: {
      auto *event = new Event{Event::READ};
      event->token = op.token;
      event->data.reserve(op.length);
      event->ok = files != nullptr && files->read(op.info.id, op.length, event->data);
      this->tell_(event);
      break;
    }
    case Op::REMOVE:
      if (files != nullptr)
        files->remove(op.info.id);
      this->tell_room_();
      break;
    case Op::ASSET:
      this->assets_.ask(op.asset);
      break;
    case Op::FILES:
      op.files(this->card_files_);
      if (this->card_files_.room() != this->told_free_)
        this->tell_room_();
      break;
    case Op::TEST: {
      auto *event = new Event{Event::TESTED};
      if (this->card_ != nullptr)
        event->witness = ::zilloscope::sd_witness_test(FOLDER, ::zilloscope::kWitnessBytes,
                                                       [] { return double(esp_timer_get_time()) / 1000.0; });
      else
        event->witness.error = "no card mounted";
      this->tell_(event);
      this->tell_room_();
      break;
    }
    case Op::EJECT: {
      auto *event = new Event{Event::EJECTED};
      event->ok = this->card_ != nullptr;
      if (event->ok) {
        ESP_LOGI(TAG, "Card ejected: it can be taken out");
        this->unmount_();
        this->ejected_ = true;
        this->tell_(new Event{Event::UNMOUNTED});
        this->looked_(::zilloscope::SdCard::EJECTED);
      }
      this->tell_(event);
      break;
    }
  }
}

void SdImageStore::looked_(::zilloscope::SdCard::State state) {
  if (state == this->looked_state_)
    return;
  this->looked_state_ = state;
  auto *event = new Event{Event::LOOKED};
  event->state = state;
  this->tell_(event);
}

void SdImageStore::look_for_card_() {
  if (this->card_ != nullptr) {
    if (sdmmc_get_status(this->card_) == ESP_OK)
      return;
    ESP_LOGI(TAG, "Card taken out");
    this->unmount_();
    this->tell_(new Event{Event::UNMOUNTED});
    this->looked_(::zilloscope::SdCard::NONE);
    return;
  }
  if (this->ejected_) {  // left alone until taken out
    if (this->probe_())
      return;
    ESP_LOGI(TAG, "Ejected card taken out");
    this->ejected_ = false;
    this->looked_(::zilloscope::SdCard::NONE);
    return;
  }
  if (!this->mount_()) {
    this->looked_(this->mount_error_ == ESP_OK || this->mount_error_ == ESP_ERR_TIMEOUT
                      ? ::zilloscope::SdCard::NONE
                      : ::zilloscope::SdCard::UNREADABLE);
    return;
  }
  this->looked_state_ = ::zilloscope::SdCard::MOUNTED;
  uint64_t total = 0, free = 0;
  esp_vfs_fat_info(MOUNT, &total, &free);
  auto *event = new Event{Event::MOUNTED};
  FATFS *fs = nullptr;
  DWORD free_clusters = 0;
  if (f_getfree("0:", &free_clusters, &fs) == FR_OK && fs != nullptr)
    event->file_system = fs->fs_type == FS_FAT32 ? "FAT32" : fs->fs_type == FS_FAT16 ? "FAT16" : "FAT12";
  event->images = this->files_->list();
  event->used = total - free;
  event->total = total;
  ESP_LOGI(TAG, "Card in: %u images, %llu of %llu MB used", unsigned(event->images.size()),
           (unsigned long long) (event->used >> 20), (unsigned long long) (total >> 20));
  this->tell_(event);
}

// The SDMMC host and its slot, 1 line, on the binding's pins
static void sd_host(const SdPins &pins, sdmmc_host_t &host, sdmmc_slot_config_t &slot) {
  // D3 high: the card stays in SD mode (low at its first command, it would answer in SPI mode)
  if (pins.d3 >= 0) {
    gpio_reset_pin(gpio_num_t(pins.d3));
    gpio_set_direction(gpio_num_t(pins.d3), GPIO_MODE_INPUT);
    gpio_pullup_en(gpio_num_t(pins.d3));
  }
  host = SDMMC_HOST_DEFAULT();
  host.max_freq_khz = SDMMC_FREQ_DEFAULT;
  slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.width = 1;
#ifdef SOC_SDMMC_USE_GPIO_MATRIX  // the ESP32-S3: any pins; the ESP32's are fixed (the YAML must give those)
  slot.clk = gpio_num_t(pins.clk);
  slot.cmd = gpio_num_t(pins.cmd);
  slot.d0 = gpio_num_t(pins.d0);
  slot.d1 = slot.d2 = slot.d3 = GPIO_NUM_NC;
  slot.d4 = slot.d5 = slot.d6 = slot.d7 = GPIO_NUM_NC;
#endif
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
}

bool SdImageStore::probe_() {
  sdmmc_host_t host;
  sdmmc_slot_config_t slot;
  sd_host(this->pins_, host, slot);
  if (host.init() != ESP_OK)
    return false;
  bool answers = false;
  if (sdmmc_host_init_slot(host.slot, &slot) == ESP_OK) {
    sdmmc_card_t card{};
    answers = sdmmc_card_init(&host, &card) == ESP_OK;
  }
  host.deinit();
  return answers;
}

bool SdImageStore::mount_() {
  sdmmc_host_t host;
  sdmmc_slot_config_t slot;
  sd_host(this->pins_, host, slot);
  esp_vfs_fat_mount_config_t mount{};
  mount.format_if_mount_failed = false;  // never: the card may hold someone's files
  mount.max_files = 5;  // an image, a pack, the witness, a file sent or fetched, one to spare
  mount.allocation_unit_size = 16 * 1024;
  sdmmc_card_t *card = nullptr;
  const esp_err_t error = esp_vfs_fat_sdmmc_mount(MOUNT, &host, &slot, &mount, &card);
  if (error != ESP_OK) {  // no card (looked for again in 2 s), or one without a FAT file system
    if (error != this->mount_error_ && error != ESP_ERR_TIMEOUT)  // a card is in, but not readable: told once
      ESP_LOGW(TAG, "A card that cannot be mounted (%s): FAT32 only, never formatted here", esp_err_to_name(error));
    this->mount_error_ = error;
    return false;
  }
  this->mount_error_ = ESP_OK;
  this->card_ = card;
  this->card_files_.open(MOUNT);
  this->assets_.open(std::string(FOLDER) + "/" + ::zilloscope::kAssetFolder);
  mkdir(FOLDER, 0775);
  this->files_.reset(new ::zilloscope::FileImageStore(FOLDER, SIZE_MAX));  // the room: the card's (tell_room_)
  if (!this->files_->open()) {
    ESP_LOGW(TAG, "Card in, but %s cannot be read", FOLDER);
    this->unmount_();
    return false;
  }
  return true;
}

void SdImageStore::unmount_() {
  this->files_.reset();  // closes and forgets what it was writing
  this->assets_.close();  // its file, before the card goes
  this->card_files_.close();
  this->writing_ok_ = false;
  if (this->card_ != nullptr)
    esp_vfs_fat_sdcard_unmount(MOUNT, this->card_);
  this->card_ = nullptr;
}

void SdImageStore::tell_transfer_(const ::zilloscope::Transfer &transfer) {
  const auto percent = [](const ::zilloscope::Transfer &t) { return t.size == 0 ? 100 : t.done * 100 / t.size; };
  const ::zilloscope::Transfer &told = this->told_transfer_;
  if (transfer.phase == told.phase && transfer.name == told.name && transfer.size == told.size &&
      percent(transfer) == percent(told) && xTaskGetTickCount() - this->told_transfer_at_ < pdMS_TO_TICKS(1000))
    return;
  this->told_transfer_ = transfer;
  this->told_transfer_at_ = xTaskGetTickCount();
  auto *event = new Event{Event::TRANSFER};
  event->transfer = transfer;
  this->tell_(event);
}

// ---- The card's files over HTTP

// The guard of ESPHome's server, which refuses other sites' pages and asks for the password before a body is read: an
// ESPHome without it does not compile here, rather than leave the card open to any page.
using Guard = web_server_base::internal::GuardMiddlewareHandler;
static_assert(sizeof(Guard) > 0, "ESPHome's web server must check where a request comes from");

void CardRoute::receive(const uint8_t *data, size_t length) {
  this->exchange_.receive(data, length);
  this->unpaused_ += length;
  if (this->unpaused_ < kReceivePiece || this->full_speed_)
    return;
  this->unpaused_ = 0;
  vTaskDelay(kReceivePause);
}

void CardRoute::answer(AsyncWebServerRequest *request) {
  const ::zilloscope::CardAnswer answer = this->exchange_.finish();
  if (!answer.bytes) {
    request->send(request->beginResponse(answer.status, "application/json", answer.json));
    return;
  }
  // By pieces with a pause after each, as every large answer (zilloscope_web_esphome.cpp, send_paced): the display
  // draws meanwhile
  httpd_req_t *req = *request;
  httpd_resp_set_type(req, "application/octet-stream");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  std::vector<uint8_t> piece;
  for (;;) {
    if (!this->exchange_.read(piece)) {  // the card went: the answer stays cut, the client sees it
      httpd_sess_trigger_close(req->handle, httpd_req_to_sockfd(req));
      return;
    }
    if (httpd_resp_send_chunk(req, reinterpret_cast<const char *>(piece.data()), piece.size()) != ESP_OK ||
        piece.empty())  // the reader has gone; or the end, which an empty chunk tells
      return;
    vTaskDelay(kReadPause);
  }
}

// ---- The binding

// A pack the card's task has read, or why it could not.
static void take_asset(::zilloscope::Controller &controller, ::zilloscope::AssetRead &&read) {
  const std::string file = ::zilloscope::asset_file(read.request);
  if (read.state == ::zilloscope::AssetFileState::READY) {
    const auto result = controller.asset_bytes(read.request.name, std::move(read.bytes), read.request.size, true);
    ESP_LOGI(TAG, "%s: %s", file.c_str(), ::zilloscope::asset_result_name(result));
    return;
  }
  controller.asset_failed(read.request.name, read.state);
  ESP_LOGW(TAG, "%s: %s", file.c_str(),
           read.state == ::zilloscope::AssetFileState::REFUSED ? ::zilloscope::asset_result_name(read.refusal)
                                                               : ::zilloscope::asset_file_state_name(read.state));
}

void SdBinding::setup() {
  this->store_.changed = [this] {
    this->set_present_(this->store_.available());
    if (this->web_ != nullptr)
      this->web_->storage_volumes_changed();
  };
  this->set_present_(false);
  if (!this->store_.start(this->pins_)) {
    ESP_LOGE(TAG, "No task for the card");
    this->mark_failed();
  }
}

void SdBinding::loop() {
  this->store_.poll();
  if (this->extension_ == nullptr) {
    ::zilloscope::Controller *controller = this->parent_->controller();
    if (controller == nullptr)
      return;
    // The binding registers it: always an SdExtension
    this->extension_ = static_cast<::zilloscope::SdExtension *>(controller->extension("sd"));
    if (this->extension_ == nullptr)
      return;
    ::zilloscope::SdProcedure *procedure = &this->extension_->procedure();
    this->store_.tested = [procedure](const ::zilloscope::SdWitness &witness) { procedure->report_test(witness); };
    this->store_.ejected = [procedure](bool ok) { procedure->report_eject(ok); };
    controller->set_asset_preload(
        std::min(size_t(4 * 1024 * 1024), heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 4));
    this->store_.expect_packs(controller->card_assets());
    this->store_.show_files(this->extension_->shown());
    this->store_.pack_received = [controller] { controller->card_assets_changed(); };
    this->store_.transfer = [controller](const ::zilloscope::Transfer &transfer) { controller->card_transfer(transfer); };
    this->store_.asset_read = [controller](::zilloscope::AssetRead &&read) { take_asset(*controller, std::move(read)); };
  }
  for (const ::zilloscope::AssetRequest &request : this->parent_->controller()->asset_requests())
    if (!this->store_.ask_asset(request))
      this->parent_->controller()->asset_failed(request.name);  // asked for again later
  this->pace_();
  ::zilloscope::SdProcedure &procedure = this->extension_->procedure();
  procedure.set_card(this->store_.card());
  switch (procedure.take_request()) {
    case ::zilloscope::SdRequest::TEST:
      if (!this->store_.test())
        procedure.report_test(::zilloscope::SdWitness{false, 0, 0, "no card mounted"});
      break;
    case ::zilloscope::SdRequest::EJECT:
      if (!this->store_.eject())
        procedure.report_eject(false);
      break;
    default:
      break;
  }
}

// How fast a file is received: slowly where it would make the display late, which is seen for what the modes draw.
void SdBinding::pace_() {
  const ::zilloscope::Controller &controller = *this->parent_->controller();
  const uint32_t late = this->parent_->late_steps();
  const bool receiving = controller.transfer_running();
  if (receiving && !this->receiving_) {
    this->receiving_since_ = millis();
    this->late_before_ = late;
  } else if (!receiving && this->receiving_) {
    ESP_LOGI(TAG, "A file received in %u ms, %u late steps%s", unsigned(millis() - this->receiving_since_),
             unsigned(late - this->late_before_), this->transfer_slow_ ? ", slowed down" : "");
  }
  this->receiving_ = receiving;
  if (!receiving)
    this->transfer_slow_ = false;
  if (!receiving || millis() - this->late_since_ >= 1000) {
    if (receiving && late - this->late_seen_ > kLateSteps)
      this->transfer_slow_ = true;
    this->late_seen_ = late;
    this->late_since_ = millis();
  }
  this->route_.set_full_speed(controller.transfer_at_full_speed() &&
                              (controller.shown_transfer().shown || !this->transfer_slow_));
}

void SdBinding::dump_config() {
  ESP_LOGCONFIG(TAG, "Capability sd: a memory card, SDMMC 1 line (CLK %d, CMD %d, D0 %d, D3 %d), FAT at %s",
                this->pins_.clk, this->pins_.cmd, this->pins_.d0, this->pins_.d3, MOUNT);
}

}  // namespace esphome::zilloscope_esphome
