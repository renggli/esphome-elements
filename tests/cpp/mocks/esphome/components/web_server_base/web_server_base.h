#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace esphome {

enum HTTPMethod {
  HTTP_GET = 1,
  HTTP_POST = 2,
};

class AsyncWebParameter {
 public:
  explicit AsyncWebParameter(std::string value) : value_(std::move(value)) {}
  const std::string& value() const { return value_; }

 private:
  std::string value_;
};

class AsyncResponseStream {
 public:
  explicit AsyncResponseStream(std::string content_type)
      : content_type_(std::move(content_type)) {}

  void write(uint8_t byte) {
    bytes_.push_back(byte);
    write_calls_++;
  }
  void write(const uint8_t* data, size_t len) {
    bytes_.insert(bytes_.end(), data, data + len);
    write_calls_++;
  }
  void print(const std::string& str) {
    bytes_.insert(bytes_.end(), str.begin(), str.end());
    write_calls_++;
  }
  void addHeader(const char* name, const char* value) {
    headers_.insert_or_assign(name, value);
  }
  const std::map<std::string, std::string>& headers() const { return headers_; }
  const std::string& content_type() const { return content_type_; }
  const std::vector<uint8_t>& bytes() const { return bytes_; }
  size_t write_calls() const { return write_calls_; }

 private:
  std::string content_type_;
  std::vector<uint8_t> bytes_;
  std::map<std::string, std::string> headers_;
  size_t write_calls_ = 0;
};

class AsyncWebServerRequest {
 public:
  AsyncWebServerRequest(HTTPMethod method, std::string url)
      : method_(method), url_(std::move(url)) {}

  HTTPMethod method() const { return method_; }
  const std::string& url() const { return url_; }

  void set_param(const std::string& key, const std::string& val) {
    params_.insert_or_assign(key, AsyncWebParameter(val));
  }

  bool hasParam(const char* name) const {
    return params_.find(name) != params_.end();
  }

  const AsyncWebParameter* getParam(const char* name) const {
    auto it = params_.find(name);
    return it == params_.end() ? nullptr : &it->second;
  }

  void send(int code, const std::string& content_type,
            const std::string& content) {
    response_code_ = code;
    response_content_type_ = content_type;
    response_text_ = content;
  }

  AsyncResponseStream* beginResponseStream(const std::string& content_type) {
    stream_ = std::make_unique<AsyncResponseStream>(content_type);
    return stream_.get();
  }

  void send(AsyncResponseStream* stream) {
    response_code_ = 200;
    if (stream) {
      response_content_type_ = stream->content_type();
    }
  }

  int response_code() const { return response_code_; }
  const std::string& response_content_type() const {
    return response_content_type_;
  }
  const std::string& response_text() const { return response_text_; }
  std::string response_header(const std::string& name) const {
    if (!stream_) return "";
    auto it = stream_->headers().find(name);
    return it == stream_->headers().end() ? "" : it->second;
  }
  const std::vector<uint8_t>& response_bytes() const {
    static const std::vector<uint8_t> kEmpty;
    return stream_ ? stream_->bytes() : kEmpty;
  }
  size_t response_write_calls() const {
    return stream_ ? stream_->write_calls() : 0;
  }

 private:
  HTTPMethod method_;
  std::string url_;
  std::map<std::string, AsyncWebParameter> params_;
  int response_code_ = 0;
  std::string response_content_type_;
  std::string response_text_;
  std::unique_ptr<AsyncResponseStream> stream_;
};

class AsyncWebHandler {
 public:
  virtual ~AsyncWebHandler() = default;
  virtual bool canHandle(AsyncWebServerRequest* request) const = 0;
  virtual void handleRequest(AsyncWebServerRequest* request) = 0;
};

namespace web_server_base {

class WebServerBase {
 public:
  void add_handler(AsyncWebHandler* handler) {
    handlers_.emplace_back(handler);
  }
  const std::vector<std::unique_ptr<AsyncWebHandler>>& handlers() const {
    return handlers_;
  }

 private:
  std::vector<std::unique_ptr<AsyncWebHandler>> handlers_;
};

extern WebServerBase* global_web_server_base;

}  // namespace web_server_base
}  // namespace esphome
