#include "zilloscope_web_esphome.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include <lwip/sockets.h>

#include "esphome/core/application.h"
#include "esphome/core/log.h"

// Written by __init__.py into main.cpp: our page, and the script of ESPHome's v3 interface (gzip).
extern const uint8_t ZILLOSCOPE_WEB_PAGE_GZ[];
extern const size_t ZILLOSCOPE_WEB_PAGE_GZ_SIZE;
#ifdef USE_ZILLOSCOPE_WEB_ESPHOME_UI
extern const uint8_t ZILLOSCOPE_WEB_ESPHOME_JS_GZ[];
extern const size_t ZILLOSCOPE_WEB_ESPHOME_JS_GZ_SIZE;
#endif
#ifdef USE_ZILLOSCOPE_WEB_MIRROR
extern const uint8_t ZILLOSCOPE_WEB_MIRROR_GZ[];
extern const size_t ZILLOSCOPE_WEB_MIRROR_GZ_SIZE;
#endif

namespace esphome::zilloscope_web_esphome {

static const char *const TAG = "zilloscope_web";
static const char *const PREFIX = "/zilloscope/";
static const size_t QUEUE_LIMIT = 32;
static const uint32_t HTTP_WAIT_MS = 500;

static void set_nodelay(int fd) {
  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
}

namespace {
// A frame to send from the WebSocket server's task (httpd_queue_work).
struct SendWork {
  httpd_handle_t server;
  int fd;
  std::vector<uint8_t> data;
};

void send_work(void *arg) {
  auto *work = static_cast<SendWork *>(arg);
  httpd_ws_frame_t frame = {};
  frame.type = HTTPD_WS_TYPE_BINARY;
  frame.payload = work->data.data();
  frame.len = work->data.size();
  httpd_ws_send_frame_async(work->server, work->fd, &frame);
  delete work;
}
}  // namespace

void ZilloscopeWebComponent::setup() {
  this->queue_.reserve(QUEUE_LIMIT);
  this->http_done_ = xSemaphoreCreateBinary();
  this->api_.set_sender([this](::zilloscope::WebClient client, ::zilloscope::WebClient except, const uint8_t *data,
                               size_t length) { this->send_(client, except, data, length); });
  ::zilloscope::HomeFeature::Hooks hooks;
  hooks.project = this->project_;
  hooks.mirror = this->mirror_;
  hooks.set_power = [this](bool on) { this->parent_->on_display(on); };
#ifdef USE_ZILLOSCOPE_WEB_BRIGHTNESS_LIGHT
  if (this->brightness_light_ != nullptr) {
    hooks.set_brightness = [this](float percent) {
      auto call = this->brightness_light_->make_call();
      call.set_brightness(percent / 100.0f);
      call.perform();
    };
    hooks.brightness = [this] { return this->brightness_light_->remote_values.get_brightness() * 100.0f; };
  }
#endif
  if (!hooks.set_brightness)
    hooks.set_brightness = [this](float percent) { this->parent_->on_brightness(percent); };
  this->home_.attach(this->api_, [this] { return this->parent_->controller(); }, std::move(hooks));
#ifdef USE_ZILLOSCOPE_WEB_STORAGE
  // The images kept on the display: without the partition (a firmware sent by OTA), no storage feature
  if (this->store_.mount("zsimages"))
    this->storage_.attach(this->api_, &this->store_);
#endif
  this->base_->init();
  this->base_->add_handler(this);
  if (!this->start_ws_())
    this->status_set_warning();
}

void ZilloscopeWebComponent::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Zilloscope web page:\n"
                "  Size: %u x %u\n"
                "  WebSocket port: %u (%s)\n"
                "  ESPHome interface: %s\n"
                "  Mirror: %s",
                this->api_.width(), this->api_.height(), this->ws_port_,
                this->ws_server_ != nullptr ? "running" : "NOT STARTED",
#ifdef USE_ZILLOSCOPE_WEB_ESPHOME_UI
                "yes"
#else
                "no"
#endif
                ,
                this->mirror_ ? "yes" : "no");
  if (!this->gallery_.empty())
    ESP_LOGCONFIG(TAG, "  Gallery: %s", this->gallery_.c_str());
  for (const auto &feature : this->api_.features())
    ESP_LOGCONFIG(TAG, "  Feature: %s", feature.c_str());
}

void ZilloscopeWebComponent::enqueue_(Queued &&item) {
  {
    std::lock_guard<std::mutex> lock(this->mutex_);
    if (this->queue_.size() >= QUEUE_LIMIT) {
      ESP_LOGW(TAG, "Queue full: a message is dropped");
      return;
    }
    this->queue_.push_back(std::move(item));
  }
  App.wake_loop_threadsafe();  // else the loop may sleep for up to its 16 ms interval (PLAN-WEB, W2)
}

void ZilloscopeWebComponent::loop() {
  this->home_.update();
  std::vector<Queued> items;
  {
    std::lock_guard<std::mutex> lock(this->mutex_);
    if (this->queue_.empty())
      return;
    items.swap(this->queue_);
    this->queue_.reserve(QUEUE_LIMIT);
  }
  for (auto &item : items) {
    this->api_.handle(item.client, item.data.data(), item.data.size());
    if (item.client == kHttpClient)
      xSemaphoreGive(this->http_done_);
  }
}

// Called in the loop, by the WebApi.
void ZilloscopeWebComponent::send_(::zilloscope::WebClient client, ::zilloscope::WebClient except,
                                   const uint8_t *data, size_t length) {
  if (client == kHttpClient) {
    // Framed for the POST's answer: length (u16, little endian), then the message.
    this->http_replies_.push_back(uint8_t(length));
    this->http_replies_.push_back(uint8_t(length >> 8));
    this->http_replies_.insert(this->http_replies_.end(), data, data + length);
    return;
  }
  if (this->ws_server_ == nullptr)
    return;
  int fds[8];
  size_t count = 0;
  if (client == ::zilloscope::kBroadcast) {
    size_t listed = sizeof(fds) / sizeof(fds[0]);
    if (httpd_get_client_list(this->ws_server_, &listed, fds) != ESP_OK)
      return;
    for (size_t i = 0; i < listed; i++) {
      if (fds[i] != except && httpd_ws_get_fd_info(this->ws_server_, fds[i]) == HTTPD_WS_CLIENT_WEBSOCKET)
        fds[count++] = fds[i];
    }
  } else {
    fds[count++] = client;
  }
  for (size_t i = 0; i < count; i++) {
    auto *work = new SendWork{this->ws_server_, fds[i], std::vector<uint8_t>(data, data + length)};
    if (httpd_queue_work(this->ws_server_, send_work, work) != ESP_OK)
      delete work;
  }
}

bool ZilloscopeWebComponent::canHandle(AsyncWebServerRequest *request) const {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(buf);
  if (url == "/" || url == "/favicon.ico")
    return true;
  return url.size() > strlen(PREFIX) && strncmp(url.c_str(), PREFIX, strlen(PREFIX)) == 0;
}

void ZilloscopeWebComponent::handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index,
                                        size_t total) {
  if (index == 0) {
    this->body_.clear();
    this->body_too_long_ = total > ::zilloscope::kWebMaxMessage;
    if (!this->body_too_long_)
      this->body_.reserve(total);
  }
  if (!this->body_too_long_)
    this->body_.insert(this->body_.end(), data, data + len);
}

// A JSON string: quotes, backslashes and control characters escaped.
static std::string json_string(const std::string &text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      char escaped[8];
      snprintf(escaped, sizeof(escaped), "\\u%04x", c);
      out += escaped;
    } else {
      out += c;
    }
  }
  return out + "\"";
}

void ZilloscopeWebComponent::send_info_(AsyncWebServerRequest *request) {
  const std::string name = App.get_friendly_name().empty() ? App.get_name().str() : App.get_friendly_name().str();
  std::string json = "{\"name\":" + json_string(name) +
                     ",\"protocol\":" + std::to_string(::zilloscope::kWebProtocolVersion) +
                     ",\"width\":" + std::to_string(this->api_.width()) +
                     ",\"height\":" + std::to_string(this->api_.height()) +
                     ",\"ws_port\":" + std::to_string(this->ws_port_) + ",\"esphome_ui\":" +
#ifdef USE_ZILLOSCOPE_WEB_ESPHOME_UI
                     "true"
#else
                     "false"
#endif
                     + (this->gallery_.empty() ? "" : ",\"gallery\":" + json_string(this->gallery_)) +
                     ",\"home_entities\":" + this->home_entities_ + ",\"features\":[";
  bool first = true;
  for (const auto &feature : this->api_.features()) {  // fixed after setup: safe from the server's task
    json += (first ? "\"" : ",\"") + feature + "\"";
    first = false;
  }
  json += "]}";
  auto *response = request->beginResponse(200, "application/json", json);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

// The channel's fallback: one message in the body, the answers of the loop in the response (framed by send_).
void ZilloscopeWebComponent::handle_message_post_(AsyncWebServerRequest *request) {
  if (this->body_too_long_ || this->body_.empty()) {
    request->send(request->beginResponse(this->body_too_long_ ? 413 : 400, "text/plain", std::string("bad body")));
    return;
  }
  this->http_replies_.clear();
  xSemaphoreTake(this->http_done_, 0);  // a give left by a request that timed out
  this->enqueue_({kHttpClient, std::move(this->body_)});
  this->body_.clear();
  if (xSemaphoreTake(this->http_done_, pdMS_TO_TICKS(HTTP_WAIT_MS)) != pdTRUE) {
    request->send(request->beginResponse(504, "text/plain", std::string("no answer")));
    return;
  }
  auto *response = request->beginResponse(200, "application/octet-stream", this->http_replies_.data(),
                                           this->http_replies_.size());
  request->send(response);
}

void ZilloscopeWebComponent::handleRequest(AsyncWebServerRequest *request) {
  set_nodelay(httpd_req_to_sockfd(*request));
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(buf);
  if (url == "/") {
    auto *response =
        request->beginResponse(200, "text/html", ZILLOSCOPE_WEB_PAGE_GZ, ZILLOSCOPE_WEB_PAGE_GZ_SIZE);
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "no-cache");
    request->send(response);
  } else if (url == "/favicon.ico") {
    request->send(request->beginResponse(204, "image/x-icon"));
  } else if (url == "/zilloscope/info") {
    this->send_info_(request);
  } else if (url == "/zilloscope/message" && request->method() == HTTP_POST) {
    this->handle_message_post_(request);
#ifdef USE_ZILLOSCOPE_WEB_ESPHOME_UI
  } else if (url == "/zilloscope/esphome.js") {
    auto *response = request->beginResponse(200, "text/javascript", ZILLOSCOPE_WEB_ESPHOME_JS_GZ,
                                            ZILLOSCOPE_WEB_ESPHOME_JS_GZ_SIZE);
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "no-cache");
    request->send(response);
#endif
#ifdef USE_ZILLOSCOPE_WEB_MIRROR
  } else if (url == "/zilloscope/mirror.js") {
    auto *response =
        request->beginResponse(200, "text/javascript", ZILLOSCOPE_WEB_MIRROR_GZ, ZILLOSCOPE_WEB_MIRROR_GZ_SIZE);
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "no-cache");
    request->send(response);
#endif
  } else {
    request->send(request->beginResponse(404, "text/plain", std::string("not found")));
  }
}

bool ZilloscopeWebComponent::start_ws_() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = this->ws_port_;
  config.ctrl_port = config.ctrl_port + 1;  // ESPHome's server keeps the default one
  config.max_open_sockets = this->ws_clients_;
  config.lru_purge_enable = true;
  config.stack_size = 4096;
  config.open_fn = [](httpd_handle_t, int fd) {
    set_nodelay(fd);
    return ESP_OK;
  };
  if (httpd_start(&this->ws_server_, &config) != ESP_OK) {
    ESP_LOGE(TAG, "WebSocket server not started on port %u", this->ws_port_);
    this->ws_server_ = nullptr;
    return false;
  }
  httpd_uri_t uri = {};
  uri.uri = "/ws";
  uri.method = HTTP_GET;
  uri.handler = ZilloscopeWebComponent::ws_handler_;
  uri.user_ctx = this;
  uri.is_websocket = true;
  httpd_register_uri_handler(this->ws_server_, &uri);
  return true;
}

// On the WebSocket server's task, once per frame (ESP-IDF answers the handshake without calling it: the client asks
// for HELLO itself).
esp_err_t ZilloscopeWebComponent::ws_handler_(httpd_req_t *req) {
  auto *self = static_cast<ZilloscopeWebComponent *>(req->user_ctx);
  const int fd = httpd_req_to_sockfd(req);
  httpd_ws_frame_t frame = {};
  esp_err_t err = httpd_ws_recv_frame(req, &frame, 0);
  if (err != ESP_OK)
    return err;
  if (frame.type != HTTPD_WS_TYPE_BINARY)
    return ESP_OK;  // control frames are answered by the server; text frames are not ours
  if (frame.len > ::zilloscope::kWebMaxMessage) {
    // Not read: the WebApi answers TOO_LONG (type unknown, 0), then the server closes the connection.
    std::vector<uint8_t> data(::zilloscope::kWebMaxMessage + 1, 0);
    data[0] = ::zilloscope::kWebProtocolVersion;
    self->enqueue_({fd, std::move(data)});
    return ESP_ERR_INVALID_SIZE;
  }
  std::vector<uint8_t> data(frame.len);
  frame.payload = data.data();
  err = httpd_ws_recv_frame(req, &frame, frame.len);
  if (err != ESP_OK)
    return err;
  self->enqueue_({fd, std::move(data)});
  return ESP_OK;
}

}  // namespace esphome::zilloscope_web_esphome
