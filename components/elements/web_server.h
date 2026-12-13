#pragma once

#include "esphome/core/hal.h"

#ifdef USE_WEBSERVER

#include <cstddef>
#include <cstdint>

#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
#include <atomic>
#include <mutex>
#include <vector>
#endif

#include "esphome/components/web_server_base/web_server_base.h"
#include "ram_buffer.h"

namespace esphome::elements {

class ElementComponent;

/// Binary stream wire format constants for `/stream`.
inline constexpr uint8_t FRAME_MAGIC = 0x45;
inline constexpr uint8_t FRAME_FORMAT_KEEPALIVE = 0x00;
inline constexpr uint8_t FRAME_FORMAT_RGB565_RAW = 0x01;
inline constexpr uint8_t FRAME_FORMAT_RGB565_RLE = 0x02;
inline constexpr size_t FRAME_HEADER_SIZE = 10;

/// Encodes an RGB565 pixel buffer (or all-black when `pixels == nullptr`)
/// into `out` with a 10-byte header, picking PackBits RLE (`0x02`) when
/// smaller than raw RGB565 (`0x01`). Returns total encoded byte count.
size_t encode_frame_rgb565(const uint16_t* pixels, uint16_t width,
                           uint16_t height, RAMBuffer<uint8_t>& out);

/// HTTP handler serving the `/preview` live canvas and `/stream` binary frame
/// feed.
class ElementComponentHandler : public AsyncWebHandler {
 public:
  static constexpr size_t MAX_STREAM_CLIENTS = 3;
  static constexpr uint32_t DEFAULT_STREAM_FPS = 25;
  static constexpr uint32_t MAX_STREAM_FPS = 50;
  static constexpr uint32_t KEEPALIVE_INTERVAL_MS = 5000;
  static constexpr uint32_t LRU_REFRESH_INTERVAL_MS = 1000;
  static constexpr uint32_t SEND_STALL_TIMEOUT_MS = 10000;

  explicit ElementComponentHandler(ElementComponent* component)
      : component_(component) {}
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  ~ElementComponentHandler() override;
#else
  ~ElementComponentHandler() override = default;
#endif

  bool canHandle(AsyncWebServerRequest* request) const override;
  void handleRequest(AsyncWebServerRequest* request) override;

  /// Main-loop upkeep: adopts new stream sessions, frees dead sessions,
  /// drains stalled chunks, and sends periodic keepalives.
  void poll(uint32_t now);

  /// Returns true when at least one active stream client is connected.
  bool has_clients() const;

  /// Returns true when at least one stream client is ready for a new frame.
  bool wants_frame(uint32_t now) const;

  /// Encodes and pushes `pixels` to ready stream clients (deduplicated against
  /// the previous frame).
  void publish_frame(const uint16_t* pixels, int width, int height,
                     uint32_t now);

  /// Encodes and pushes an all-black frame to all active stream clients.
  void push_black_frame(int width, int height, uint32_t now);

 protected:
  void handle_preview_request_(AsyncWebServerRequest* request);
  void handle_stream_request_(AsyncWebServerRequest* request);

#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  struct StreamSession;

  void adopt_pending_sessions_();
  void send_to_ready_sessions_(uint32_t now, bool force);
  static int nonblocking_send_(httpd_handle_t hd, int sockfd, const char* buf,
                               size_t buf_len, int flags);
  static void send_work_(void* arg);
  static void refresh_lru_work_(void* arg);
  static void close_session_work_(void* arg);
  void queue_send_work_(StreamSession* session);
  bool send_chunk_(StreamSession* session, const uint8_t* data, size_t len,
                   uint32_t now);
  void drain_pending_(StreamSession* session, uint32_t now);
  void request_close_(StreamSession* session);
  void refresh_lru_(StreamSession* session, uint32_t now);
#endif

  ElementComponent* component_;
  RAMBuffer<uint16_t> last_frame_;
  int last_width_{0};
  int last_height_{0};
  bool has_last_frame_{false};
  uint32_t frame_seq_{0};
  RAMBuffer<uint8_t> encoded_buf_;

#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  std::vector<StreamSession*> sessions_;
  std::vector<StreamSession*> pending_sessions_;
  mutable std::mutex pending_mutex_;
  std::atomic<bool> has_pending_sessions_{false};
  std::atomic<size_t> active_socket_count_{0};
#endif
};

/// Registers the ElementComponent web handler when global_web_server_base is
/// set.
ElementComponentHandler* register_web_server_handler(
    ElementComponent* component);

}  // namespace esphome::elements

#endif
