#pragma once
// The "live" feature of the web channel (protocol.h): what a mirror needs to follow a live effect that saves its
// state (zilloscope/live_state.h), for a client that subscribes (the add-on's relay, which serves it to the cards).
// Always added by zilloscope_web; it sends nothing while no client subscribes, nor while no such effect is drawn.
//
// Message types, from 40 (payloads little endian):
//   SUBSCRIBE  40  client -> device: u8, 1 to subscribe, 0 to stop. Subscribing (again: a snapshot on demand) is
//                  answered by SNAPSHOT, carrying the request's number, when a live effect that saves its state is
//                  drawn; by nothing otherwise (the snapshot comes when one starts). Refused from the HTTP fallback
//                  (not connected) or with another payload.
//   SNAPSHOT   41  device -> subscribers: a part of a snapshot (Controller::live_snapshot): its number u16 (each
//                  snapshot the next), the part's index u8, the part count u8, then the part's bytes; parts in order,
//                  each message kWebMaxMessage bytes at most. Sent to a client when it subscribes, to every subscriber
//                  when such an effect starts, restarts or is drawn again (a mode, a capability come back), and every
//                  kSnapshotEvery steps while it runs.
//   SENSED     42  device -> subscribers: the values the effect drew from, step by step: a count u8 (kStepsPerMessage
//                  at most), then for each step its number u32 and its values (write_sensed: the mask of the effect's
//                  live capabilities, then their values).
// A mirror reads them with LiveReader, below.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../zilloscope/controller.h"
#include "protocol.h"

namespace zilloscope {

class LiveFeature {
 public:
  static constexpr uint8_t kSubscribe = web_protocol::live::kSubscribe, kSnapshot = web_protocol::live::kSnapshot,
                           kSensed = web_protocol::live::kSensed;  // protocol.json
  static constexpr uint32_t kSnapshotEvery = 300;                  // steps: 10 s
  static constexpr size_t kStepsPerMessage = 4;                    // 132 ms of values
  static constexpr size_t kPartBytes = kWebMaxMessage - kWebHeader - 4;  // a snapshot's bytes in one message
  // Values kept for the next SENSED while no update() sends them (a stalled loop): the oldest are dropped beyond.
  static constexpr size_t kMaxPending = 64;

  // Adds the feature to the channel. The controller may come later (the device makes it after the web server
  // starts): until then SUBSCRIBE is refused. The feature is the controller's live recorder.
  bool attach(WebApi &api, std::function<Controller *()> controller);
  // In the platform's loop, after the controller's tick: sends the values recorded since, a snapshot when one is due.
  void update();
  size_t subscribers() const { return this->subscribers_.size(); }

 private:
  ErrorCode handle_(const WebRequest &request, const uint8_t *payload, size_t length);
  void left_(WebClient client);
  Controller *bind_();
  // A snapshot of the running effect, in parts: to a request's client (its number), or to every subscriber.
  void send_snapshot_(const Controller &c, const WebRequest *request);
  void flush_();
  void forget_();  // no subscriber left: nothing kept
  void send_all_(const std::vector<uint8_t> &message) const;

  struct Recorded {
    uint32_t step;
    Sensed sensed;
    CapabilityMask live;
  };
  WebApi *api_{nullptr};
  std::function<Controller *()> controller_;
  Controller *bound_{nullptr};  // the controller whose recorder this is
  std::vector<WebClient> subscribers_;
  std::vector<Recorded> pending_;
  std::vector<uint8_t> snapshot_;  // kept: no allocation per snapshot
  uint16_t snapshot_number_{0};
  // The followed effect, as last seen: a snapshot when it changes
  bool followed_{false};
  std::string effect_;
  uint32_t since_{0};
  uint32_t snapshot_step_{0};  // the step of the last snapshot sent to every subscriber
};

// The other end, a mirror's (the simulator page, the card; the messages come through the relay or the simulator):
// a snapshot's parts put together and given to the controller (Controller::live_state), the values given step by
// step (live_sensed). A part out of order drops the snapshot it belongs to: the next one comes within 10 s.
class LiveReader {
 public:
  // A whole message of the feature, its header included. False if it is not SNAPSHOT nor SENSED, or malformed.
  bool read(Controller &mirror, const uint8_t *message, size_t length);
  // Snapshots given to the controller, and refused by it, since the start (for the tests and the page's status).
  uint32_t snapshots() const { return this->snapshots_; }
  uint32_t refused() const { return this->refused_; }

 private:
  std::vector<uint8_t> parts_;
  uint16_t number_{0};
  uint8_t next_{0};  // the part expected; 0: none being put together
  uint32_t snapshots_{0}, refused_{0};
};

}  // namespace zilloscope
