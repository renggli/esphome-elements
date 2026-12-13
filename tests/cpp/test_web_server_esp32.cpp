#ifdef ELEMENTS_TEST_ESP32_STREAM
#include <cstdint>
#include <vector>

#include "component.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"
#include "web_server.h"

namespace esphome::elements::test {

namespace {

int open_stream_client(ElementComponentHandler* handler, httpd_req_t& req_out) {
  auto& env = esp32_mock::mock_env();
  const int fd = env.open_socket();
  req_out = httpd_req_t{};
  req_out.handle = reinterpret_cast<httpd_handle_t>(0x1);
  req_out.sockfd = fd;

  AsyncWebServerRequest req(HTTP_GET, "/stream");
  req.attach_httpd_req(&req_out);

  env.on_httpd_task = true;
  env.active_req = &req_out;
  handler->handleRequest(&req);
  env.active_req = nullptr;
  env.sockets[fd].sess_ctx = req_out.sess_ctx;
  env.sockets[fd].free_ctx = req_out.free_ctx;
  env.on_httpd_task = false;
  return fd;
}

}  // namespace

TEST(WebServerEsp32, StreamSocketOpsStayOnHttpdTaskAndIgnoreReusedFd) {
  auto& env = esp32_mock::mock_env();
  env.reset();

  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(8, 8);
  MockElement root;
  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  // 1. Open stream on httpd task, then run loopTask poll & publish_frame.
  httpd_req_t req{};
  const int fd = open_stream_client(handler, req);
  ASSERT_TRUE(env.sockets[fd].sess_ctx != nullptr);

  // Clear initial keepalive header sent during handle_stream_request_.
  env.sockets[fd].sent_bytes.clear();

  // Off-httpd-task loop calls must never call httpd_sess_get_ctx/send/sendmsg.
  handler->poll(100);
  EXPECT_EQ(env.off_task_violations, 0);

  std::vector<uint16_t> frame(64, 0xF800);
  handler->publish_frame(frame.data(), 8, 8, 200);
  EXPECT_EQ(env.off_task_violations, 0);

  // Flushing queued work on httpd task delivers the HTTP chunked frame.
  env.run_all_queued_work();
  EXPECT_GT(env.sockets[fd].sent_bytes.size(), size_t(FRAME_HEADER_SIZE));

  // 2. FD reuse race: publish_frame queues work from loopTask, then httpd
  // closes fd and lwIP reassigns the same fd to an unrelated session BEFORE
  // the queued work runs. Zero bytes may be written to the reused fd.
  std::vector<uint16_t> frame2(64, 0x07E0);
  handler->publish_frame(frame2.data(), 8, 8, 300);
  EXPECT_EQ(env.off_task_violations, 0);

  env.close_and_destroy_on_httpd(fd);
  env.reuse_fd_for_unrelated_client(fd);
  env.run_all_queued_work();
  EXPECT_EQ(env.sockets[fd].sent_bytes.size(), size_t(0));
  EXPECT_EQ(env.sockets[fd].shutdown_calls, 0);

  // Poll reaps the closed session cleanly.
  handler->poll(400);
  EXPECT_FALSE(handler->has_clients());
  EXPECT_EQ(env.off_task_violations, 0);

  // 3. EAGAIN partial/stalled sends drain via poll() and close on timeout.
  httpd_req_t req2{};
  const int fd2 = open_stream_client(handler, req2);
  env.sockets[fd2].sent_bytes.clear();
  env.sockets[fd2].eagain_remaining = 10;
  handler->poll(500);
  handler->publish_frame(frame.data(), 8, 8, 520);
  env.run_all_queued_work();
  EXPECT_EQ(env.sockets[fd2].sent_bytes.size(), size_t(0));
  EXPECT_TRUE(handler->has_clients());

  // Polling past SEND_STALL_TIMEOUT_MS queues close_session_work_ on httpd.
  handler->poll(520 + ElementComponentHandler::SEND_STALL_TIMEOUT_MS);
  env.run_all_queued_work();
  EXPECT_EQ(env.sockets[fd2].shutdown_calls, 1);
  env.close_and_destroy_on_httpd(fd2);
  handler->poll(520 + ElementComponentHandler::SEND_STALL_TIMEOUT_MS + 10);
  EXPECT_FALSE(handler->has_clients());
  EXPECT_EQ(env.off_task_violations, 0);
}

TEST(WebServerEsp32, StallTimeoutWorksWhenStallStartsAtZeroMillis) {
  auto& env = esp32_mock::mock_env();
  env.reset();
  ::esphome::test::g_mock_millis = 0;

  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(8, 8);
  MockElement root;
  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  httpd_req_t req{};
  const int fd = open_stream_client(handler, req);
  env.sockets[fd].sent_bytes.clear();
  env.sockets[fd].eagain_remaining = 10;

  std::vector<uint16_t> frame(64, 0xF800);
  handler->poll(0);
  handler->publish_frame(frame.data(), 8, 8, 0);
  env.run_all_queued_work();
  EXPECT_EQ(env.sockets[fd].sent_bytes.size(), size_t(0));
  EXPECT_TRUE(handler->has_clients());

  handler->poll(ElementComponentHandler::SEND_STALL_TIMEOUT_MS);
  env.run_all_queued_work();
  EXPECT_EQ(env.sockets[fd].shutdown_calls, 1);
  env.close_and_destroy_on_httpd(fd);
  handler->poll(ElementComponentHandler::SEND_STALL_TIMEOUT_MS + 10);
  EXPECT_FALSE(handler->has_clients());
}

TEST(WebServerEsp32, LoopStaysEnabledWhileStreamClientsExistWhenDisabled) {
  auto& env = esp32_mock::mock_env();
  env.reset();
  ::esphome::test::g_mock_millis = 100;

  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(8, 8);
  MockElement root;
  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.set_enabled(false, TransitionType::NONE);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  // Initially disabled with no clients: loop can remain disabled.
  EXPECT_FALSE(comp.is_loop_enabled());

  // Connecting a stream client while disabled must enable component loop.
  httpd_req_t req{};
  const int fd = open_stream_client(handler, req);
  EXPECT_TRUE(comp.is_loop_enabled());

  // Loop stays enabled while stream client remains connected (disabled state).
  ::esphome::test::g_mock_millis = 200;
  comp.loop();
  EXPECT_TRUE(comp.is_loop_enabled());

  // Disabling after enabling with an active client must keep loop enabled.
  comp.set_enabled(true, TransitionType::NONE);
  ::esphome::test::g_mock_millis = 300;
  comp.loop();
  comp.set_enabled(false, TransitionType::NONE);
  EXPECT_TRUE(comp.is_loop_enabled());

  // Once queued send work finishes and poll reaps closed clients, loop disables
  // again.
  env.close_and_destroy_on_httpd(fd);
  env.run_all_queued_work();
  ::esphome::test::g_mock_millis = 400;
  comp.loop();
  EXPECT_FALSE(handler->has_clients());
  EXPECT_FALSE(comp.is_loop_enabled());
}

TEST(WebServerEsp32, HandlerDestructorDetachesInFlightSessionSafely) {
  auto& env = esp32_mock::mock_env();
  env.reset();

  httpd_req_t req{};
  int fd = -1;
  {
    web_server_base::WebServerBase ws;
    web_server_base::global_web_server_base = &ws;

    MockDisplay disp(8, 8);
    MockElement root;
    ElementComponent comp;
    comp.set_display(&disp);
    comp.set_root(&root);
    comp.setup();

    ASSERT_TRUE(ws.handlers().size() == 1);
    auto* handler =
        static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

    fd = open_stream_client(handler, req);
    handler->poll(100);
    std::vector<uint16_t> frame(64, 0xF800);
    handler->publish_frame(frame.data(), 8, 8, 200);
  }
  web_server_base::global_web_server_base = nullptr;

  // Handler destroyed while send_work_queued == true and socket fd is open.
  EXPECT_FALSE(env.work_queue.empty());
  env.run_all_queued_work();
  env.close_and_destroy_on_httpd(fd);
  EXPECT_EQ(env.off_task_violations, 0);

  // Reverse teardown order: httpd destroys sess_ctx before queued work runs.
  env.reset();
  req = httpd_req_t{};
  fd = -1;
  {
    web_server_base::WebServerBase ws;
    web_server_base::global_web_server_base = &ws;

    MockDisplay disp(8, 8);
    MockElement root;
    ElementComponent comp;
    comp.set_display(&disp);
    comp.set_root(&root);
    comp.setup();

    ASSERT_TRUE(ws.handlers().size() == 1);
    auto* handler =
        static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

    fd = open_stream_client(handler, req);
    handler->poll(100);
    std::vector<uint16_t> frame(64, 0x07E0);
    handler->publish_frame(frame.data(), 8, 8, 200);
  }
  web_server_base::global_web_server_base = nullptr;

  EXPECT_FALSE(env.work_queue.empty());
  env.close_and_destroy_on_httpd(fd);
  env.run_all_queued_work();
  EXPECT_EQ(env.off_task_violations, 0);
}

TEST(WebServerEsp32, StreamRequestOomDoesNotClobberPriorSessCtx) {
  auto& env = esp32_mock::mock_env();
  env.reset();

  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(8, 8);
  MockElement root;
  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  const int fd = env.open_socket();
  static int prior_free_calls = 0;
  prior_free_calls = 0;
  int sentinel = 123;
  httpd_req_t req{};
  req.handle = reinterpret_cast<httpd_handle_t>(0x1);
  req.sockfd = fd;
  req.sess_ctx = &sentinel;
  req.free_ctx = [](void*) { ++prior_free_calls; };

  AsyncWebServerRequest web_req(HTTP_GET, "/stream");
  web_req.attach_httpd_req(&req);

  esphome::test::g_mock_ram_alloc_fail_after = 0;
  env.on_httpd_task = true;
  env.active_req = &req;
  handler->handleRequest(&web_req);
  esphome::test::g_mock_ram_alloc_fail_after = -1;
  env.active_req = nullptr;
  env.on_httpd_task = false;
  EXPECT_EQ(req.sess_ctx, &sentinel);
  EXPECT_EQ(prior_free_calls, 0);
  EXPECT_EQ(env.sockets[fd].sent_bytes.size(), size_t(0));

  // Subsequent non-OOM stream request must free prior sess_ctx before
  // replacing it.
  env.on_httpd_task = true;
  env.active_req = &req;
  handler->handleRequest(&web_req);
  env.active_req = nullptr;
  env.on_httpd_task = false;
  EXPECT_EQ(prior_free_calls, 1);
  EXPECT_TRUE(req.sess_ctx != nullptr && req.sess_ctx != &sentinel);
  env.sockets[fd].sess_ctx = req.sess_ctx;
  env.sockets[fd].free_ctx = req.free_ctx;
  env.close_and_destroy_on_httpd(fd);
  env.run_all_queued_work();
}

}  // namespace esphome::elements::test
#endif
