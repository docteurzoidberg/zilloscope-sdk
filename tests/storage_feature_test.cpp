// Native tests of the web channel's storage feature (components/zilloscope_web/storage_feature.h) on the memory store:
// an image sent in DATA pieces paced by NEXT, ITEMS to every client once kept, read back by GET, deleted; refused
// messages (an upload out of order, another client's DATA, no room, unknown ids).
#include <cstdio>
#include <string>
#include <vector>

#include "../components/zilloscope_web/storage_feature.h"

using zilloscope::MemoryImageStore;
using zilloscope::StorageFeature;
using zilloscope::WebApi;
using zilloscope::WebClient;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

using Bytes = std::vector<uint8_t>;

constexpr int W = 35, H = 25;
constexpr size_t kSize = W * H * 3;

struct Device {
  WebApi api{W, H};
  MemoryImageStore store;
  StorageFeature storage;
  struct Sent {
    WebClient to;
    uint8_t type;
    Bytes payload;
  };
  std::vector<Sent> sent;

  explicit Device(size_t capacity = 10 * kSize) : store(capacity) {
    api.set_sender([this](WebClient to, WebClient except, const uint8_t *data, size_t length) {
      sent.push_back({to, data[1], Bytes(data + 2, data + length)});
    });
    storage.attach(api, &store);
  }

  void receive(WebClient client, uint8_t type, const Bytes &payload) {
    const Bytes message = WebApi::message(type, payload.data(), payload.size());
    api.handle(client, message.data(), message.size());
  }

  const Sent *last() const { return sent.empty() ? nullptr : &sent.back(); }
};

Bytes u32(uint32_t v) { return {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; }

Bytes text(const std::string &s) {
  Bytes out{uint8_t(s.size())};
  out.insert(out.end(), s.begin(), s.end());
  return out;
}

Bytes cat(Bytes a, const Bytes &b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

std::string str(const Bytes &b) { return std::string(b.begin(), b.end()); }

uint32_t next_offset(const Device &d) {
  const auto *s = d.last();
  return s && s->type == StorageFeature::kNext && s->payload.size() == 4
             ? uint32_t(s->payload[0]) | s->payload[1] << 8 | s->payload[2] << 16 | uint32_t(s->payload[3]) << 24
             : 0xffffffff;
}

// Sends an image the way the page does: SAVE, then a DATA after each NEXT. True once NEXT says it is all kept.
bool upload(Device &d, WebClient client, uint32_t saved, const std::string &name, uint8_t fill) {
  d.receive(client, StorageFeature::kSave, cat(u32(saved), text(name)));
  const Bytes image(kSize, fill);
  for (int guard = 0; guard < 100; guard++) {
    // The last NEXT for this client
    uint32_t offset = 0xffffffff;
    for (auto it = d.sent.rbegin(); it != d.sent.rend(); ++it)
      if (it->to == client && it->type == StorageFeature::kNext) {
        offset = uint32_t(it->payload[0]) | it->payload[1] << 8 | it->payload[2] << 16 | uint32_t(it->payload[3]) << 24;
        break;
      } else if (it->to == client && it->type == 5) {
        return false;  // ERROR
      }
    if (offset == kSize)
      return true;
    if (offset == 0xffffffff)
      return false;
    const size_t count = std::min<size_t>(1000, kSize - offset);
    d.receive(client, StorageFeature::kData, cat(u32(offset), Bytes(image.begin() + offset, image.begin() + offset + count)));
  }
  return false;
}

void test_save_list_get_delete() {
  Device d;
  check(upload(d, 7, 0x6a000000, "Café", 0x42), "an image is kept after its pieces");
  const auto *items = d.last();  // NEXT with the whole length, then ITEMS
  check(items && items->type == StorageFeature::kItems && items->to == zilloscope::kBroadcast,
        "ITEMS to every client once kept");
  check(items && str(items->payload).find("\"name\":\"Café\"") != std::string::npos, "its name in ITEMS");
  check(items && str(items->payload).find("\"id\":\"6a000000\"") != std::string::npos, "its id: the time in hexadecimal");
  check(upload(d, 7, 0x6a000000, "same second", 0x10), "a second image at the same time");
  check(str(d.last()->payload).find("\"id\":\"6a000000a\"") != std::string::npos, "its id gets a letter");

  d.receive(8, StorageFeature::kGet, text("6a000000"));
  const auto *image = d.last();
  check(image && image->type == StorageFeature::kImage && image->to == 8, "IMAGE to the client that asks");
  check(image && image->payload.size() == 1 + 8 + kSize && image->payload[9] == 0x42 && image->payload.back() == 0x42,
        "the pixels read back");

  d.receive(8, StorageFeature::kDelete, text("6a000000"));
  check(d.last()->type == StorageFeature::kItems && str(d.last()->payload).find("\"6a000000\"") == std::string::npos,
        "deleted, ITEMS without it");
  d.receive(8, StorageFeature::kList, {});
  check(d.last()->type == StorageFeature::kItems && d.last()->to == 8 &&
            str(d.last()->payload).find("\"used\":" + std::to_string(kSize)) != std::string::npos,
        "LIST: ITEMS to the client, with the room used");
}

void test_refused() {
  Device d(kSize + 10);  // room for one image
  check(upload(d, 1, 100, "one", 1), "the first image fits");
  check(!upload(d, 1, 200, "two", 2), "no room for a second one");

  Device e;
  e.receive(1, StorageFeature::kSave, cat(u32(300), text("x")));
  check(next_offset(e) == 0, "NEXT 0 after SAVE");
  e.receive(2, StorageFeature::kData, cat(u32(0), Bytes(10, 0)));
  check(e.last()->type == 5 && e.last()->to == 2, "another client's DATA refused");
  e.receive(1, StorageFeature::kData, cat(u32(500), Bytes(10, 0)));
  check(e.last()->type == 5, "DATA out of order refused");
  e.receive(1, StorageFeature::kData, cat(u32(0), Bytes(10, 0)));
  check(e.last()->type == 5, "the upload ended with it");
  check(e.store.list().empty(), "nothing kept");

  e.receive(1, StorageFeature::kGet, text("nothere"));
  check(e.last()->type == 5, "GET of an unknown id refused");
  e.receive(1, StorageFeature::kDelete, text("../x"));
  check(e.last()->type == 5, "DELETE of an invalid id refused");
  e.receive(1, StorageFeature::kSave, cat(u32(1), text(std::string(65, 'n'))));
  check(e.last()->type == 5, "a name over 64 bytes refused");
}

// A client that leaves during its upload (its page closed): the upload ends, and the store keeps nothing of it.
void test_uploader_leaves() {
  Device d;
  d.receive(3, StorageFeature::kSave, cat(u32(400), text("left")));
  check(next_offset(d) == 0, "leaving: NEXT 0 after SAVE");
  d.receive(3, StorageFeature::kData, cat(u32(0), Bytes(10, 0)));
  d.api.closed(4);  // another client: the upload goes on
  d.receive(3, StorageFeature::kData, cat(u32(10), Bytes(10, 0)));
  check(next_offset(d) == 20, "leaving: another client's leaving does not end it");
  d.api.closed(3);
  d.receive(3, StorageFeature::kData, cat(u32(20), Bytes(10, 0)));
  check(d.last()->type == 5, "leaving: the upload ended when its client left");
  check(d.store.list().empty(), "leaving: nothing kept");
  check(upload(d, 5, 500, "next", 3), "leaving: a new upload works");
}

}  // namespace

int main() {
  test_save_list_get_delete();
  test_refused();
  test_uploader_leaves();
  std::printf("storage feature: %s\n", g_failures ? "FAILED" : "OK");
  return g_failures ? 1 : 0;
}
