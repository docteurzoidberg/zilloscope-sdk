#pragma once
// The "storage" feature of the web channel (protocol.h): the images a display keeps itself (zilloscope_web storage:,
// a LittleFS partition; image_store.h), for every browser of its page. Present only when the display has its store.
//
// Message types, from 32 (payloads little endian; a text: its length u8, then its bytes):
//   LIST    32  client -> device: no payload; answered by ITEMS
//   ITEMS   33  device -> client: JSON {"images":[{"id","name","saved"}],"used","total"} (newest first); sent to
//               every client after a change
//   SAVE    34  client -> device: saved u32 (seconds since the epoch), name (text, 64 bytes at most): an image of
//               the display's size (width x height RGB bytes, rows from the top) follows in DATA messages
//   DATA    35  client -> device: offset u32, then bytes (in order, from 0)
//   NEXT    36  device -> client: the offset u32 expected next, after SAVE and each DATA (the client sends one DATA at
//               a time: the device queues few messages); the whole length once kept, then ITEMS to every client
//   GET     37  client -> device: id (text); answered by IMAGE
//   IMAGE   38  device -> client: id (text), then the image's RGB bytes
//   DELETE  39  client -> device: id (text); answered by ITEMS to every client
// A refused message (no room, an unknown id, a DATA out of order) is answered by ERROR REFUSED (protocol.h); a
// refused SAVE or DATA ends the upload.
#include <cstdint>
#include <string>

#include "image_store.h"
#include "protocol.h"

namespace zilloscope {

class StorageFeature {
 public:
  static constexpr uint8_t kList = 32, kItems = 33, kSave = 34, kData = 35, kNext = 36, kGet = 37, kImage = 38,
                           kDelete = 39;
  static constexpr size_t kMaxName = 64;

  bool attach(WebApi &api, ImageStore *store);
  std::string items() const;

 private:
  bool handle_(WebClient client, uint8_t type, const uint8_t *payload, size_t length);
  void send_next_(WebClient client, uint32_t offset) const;
  void end_upload_();

  WebApi *api_ = nullptr;
  ImageStore *store_ = nullptr;
  bool uploading_ = false;
  WebClient uploader_ = 0;
  uint32_t received_ = 0;
};

}  // namespace zilloscope
