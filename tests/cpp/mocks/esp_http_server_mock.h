#pragma once

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <vector>

using esp_err_t = int;
inline constexpr esp_err_t ESP_OK = 0;
inline constexpr esp_err_t ESP_FAIL = -1;

using httpd_handle_t = void*;
inline constexpr const char* HTTPD_200 = "200 OK";
inline constexpr int HTTPD_SOCK_ERR_INVALID = -1;
inline constexpr int HTTPD_SOCK_ERR_TIMEOUT = -2;
inline constexpr int HTTPD_SOCK_ERR_FAIL = -3;

inline constexpr int IPPROTO_TCP = 6;
inline constexpr int TCP_NODELAY = 1;
inline constexpr int MSG_DONTWAIT = 0x40;
inline constexpr int SHUT_RDWR = 2;

struct iovec {
  void* iov_base;
  size_t iov_len;
};

struct msghdr {
  struct iovec* msg_iov;
  int msg_iovlen;
};

struct httpd_req_t {
  httpd_handle_t handle{nullptr};
  void* sess_ctx{nullptr};
  void (*free_ctx)(void*){nullptr};
  int sockfd{0};
};

using httpd_work_fn_t = void (*)(void* arg);
using httpd_send_func_t = int (*)(httpd_handle_t hd, int sockfd,
                                  const char* buf, size_t buf_len, int flags);

namespace esphome::elements::esp32_mock {

struct SocketState {
  int fd{0};
  void* sess_ctx{nullptr};
  void (*free_ctx)(void*){nullptr};
  bool nodelay{false};
  bool closed{false};
  bool fail_next_send{false};
  size_t eagain_remaining{0};
  size_t max_bytes_per_send{0};  // 0 = unlimited
  int lru_updates{0};
  int shutdown_calls{0};
  std::vector<uint8_t> sent_bytes;
};

struct QueuedWork {
  httpd_work_fn_t fn{nullptr};
  void* arg{nullptr};
};

struct HttpdMockEnv {
  bool on_httpd_task{false};
  int off_task_violations{0};
  int next_fd{10};
  std::map<int, SocketState> sockets;
  std::deque<QueuedWork> work_queue;
  httpd_req_t* active_req{nullptr};

  void reset() {
    on_httpd_task = false;
    off_task_violations = 0;
    next_fd = 10;
    sockets.clear();
    work_queue.clear();
    active_req = nullptr;
  }

  void assert_httpd_task() {
    if (!on_httpd_task) {
      ++off_task_violations;
    }
  }

  int open_socket() {
    const int fd = next_fd++;
    SocketState st;
    st.fd = fd;
    sockets[fd] = std::move(st);
    return fd;
  }

  void close_and_destroy_on_httpd(int fd) {
    bool prev = on_httpd_task;
    on_httpd_task = true;
    auto it = sockets.find(fd);
    if (it != sockets.end()) {
      if (it->second.free_ctx != nullptr && it->second.sess_ctx != nullptr) {
        it->second.free_ctx(it->second.sess_ctx);
      }
      it->second.sess_ctx = nullptr;
      it->second.free_ctx = nullptr;
      it->second.closed = true;
    }
    on_httpd_task = prev;
  }

  void reuse_fd_for_unrelated_client(int fd) {
    auto& st = sockets[fd];
    st = SocketState{};
    st.fd = fd;
    st.sess_ctx = reinterpret_cast<void*>(0xDEADBEEF);
  }

  size_t run_all_queued_work() {
    bool prev = on_httpd_task;
    on_httpd_task = true;
    size_t ran = 0;
    while (!work_queue.empty()) {
      QueuedWork w = work_queue.front();
      work_queue.pop_front();
      if (w.fn != nullptr) w.fn(w.arg);
      ++ran;
    }
    on_httpd_task = prev;
    return ran;
  }
};

inline HttpdMockEnv& mock_env() {
  static HttpdMockEnv env;
  return env;
}

}  // namespace esphome::elements::esp32_mock

inline esp_err_t httpd_resp_set_status(httpd_req_t* /*r*/,
                                       const char* /*status*/) {
  return ESP_OK;
}
inline esp_err_t httpd_resp_set_type(httpd_req_t* /*r*/, const char* /*type*/) {
  return ESP_OK;
}
inline esp_err_t httpd_resp_set_hdr(httpd_req_t* /*r*/, const char* /*field*/,
                                    const char* /*value*/) {
  return ESP_OK;
}
inline esp_err_t httpd_resp_send_chunk(httpd_req_t* r, const char* buf,
                                       ssize_t buf_len) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  env.assert_httpd_task();
  if (r == nullptr) return ESP_FAIL;
  auto it = env.sockets.find(r->sockfd);
  if (it == env.sockets.end() || it->second.closed) return ESP_FAIL;
  if (buf != nullptr && buf_len > 0) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(buf);
    it->second.sent_bytes.insert(it->second.sent_bytes.end(), bytes,
                                 bytes + buf_len);
  }
  return ESP_OK;
}

inline int httpd_req_to_sockfd(httpd_req_t* r) {
  return r != nullptr ? r->sockfd : -1;
}

inline esp_err_t httpd_sess_set_send_override(httpd_handle_t /*hd*/,
                                              int /*sockfd*/,
                                              httpd_send_func_t /*fn*/) {
  return ESP_OK;
}

inline void* httpd_sess_get_ctx(httpd_handle_t /*hd*/, int sockfd) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  env.assert_httpd_task();
  if (env.active_req != nullptr && env.active_req->sockfd == sockfd) {
    return env.active_req->sess_ctx;
  }
  auto it = env.sockets.find(sockfd);
  if (it == env.sockets.end() || it->second.closed) return nullptr;
  return it->second.sess_ctx;
}

inline esp_err_t httpd_sess_update_lru_counter(httpd_handle_t /*hd*/,
                                               int sockfd) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  env.assert_httpd_task();
  auto it = env.sockets.find(sockfd);
  if (it == env.sockets.end() || it->second.closed) return ESP_FAIL;
  ++it->second.lru_updates;
  return ESP_OK;
}

inline esp_err_t httpd_queue_work(httpd_handle_t /*hd*/, httpd_work_fn_t work,
                                  void* arg) {
  esphome::elements::esp32_mock::mock_env().work_queue.push_back({work, arg});
  return ESP_OK;
}

inline int setsockopt(int sockfd, int /*level*/, int optname,
                      const void* optval, size_t /*optlen*/) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  auto it = env.sockets.find(sockfd);
  if (it == env.sockets.end()) return -1;
  if (optname == TCP_NODELAY && optval != nullptr) {
    it->second.nodelay = (*static_cast<const int*>(optval) != 0);
  }
  return 0;
}

inline ssize_t send(int sockfd, const void* buf, size_t len, int /*flags*/) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  env.assert_httpd_task();
  auto it = env.sockets.find(sockfd);
  if (it == env.sockets.end() || it->second.closed) {
    errno = EBADF;
    return -1;
  }
  auto& st = it->second;
  if (st.fail_next_send) {
    st.fail_next_send = false;
    errno = ECONNRESET;
    return -1;
  }
  if (st.eagain_remaining > 0) {
    --st.eagain_remaining;
    errno = EAGAIN;
    return -1;
  }
  size_t n = len;
  if (st.max_bytes_per_send > 0 && n > st.max_bytes_per_send) {
    n = st.max_bytes_per_send;
  }
  const auto* bytes = static_cast<const uint8_t*>(buf);
  st.sent_bytes.insert(st.sent_bytes.end(), bytes, bytes + n);
  return static_cast<ssize_t>(n);
}

inline ssize_t sendmsg(int sockfd, const struct msghdr* msg, int flags) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  env.assert_httpd_task();
  if (msg == nullptr) {
    errno = EINVAL;
    return -1;
  }
  std::vector<uint8_t> flat;
  for (int i = 0; i < msg->msg_iovlen; ++i) {
    const auto* p = static_cast<const uint8_t*>(msg->msg_iov[i].iov_base);
    flat.insert(flat.end(), p, p + msg->msg_iov[i].iov_len);
  }
  return send(sockfd, flat.data(), flat.size(), flags);
}

inline int shutdown(int sockfd, int /*how*/) {
  auto& env = esphome::elements::esp32_mock::mock_env();
  env.assert_httpd_task();
  auto it = env.sockets.find(sockfd);
  if (it == env.sockets.end()) return -1;
  ++it->second.shutdown_calls;
  it->second.closed = true;
  return 0;
}
