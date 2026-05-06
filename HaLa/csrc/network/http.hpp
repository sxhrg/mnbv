#pragma once

#include "socket.hpp"
#include <string>
#include <map>
#include <memory>
#include <functional>

namespace hala {
namespace network {

enum class HttpMethod {
    GET,
    POST,
    PUT,
    DELETE,
    HEAD,
    OPTIONS,
    PATCH
};

enum class HttpVersion {
    HTTP_1_0,
    HTTP_1_1
};

class HttpRequest {
public:
    HttpRequest() : method_(HttpMethod::GET), version_(HttpVersion::HTTP_1_1) {}

    void setMethod(HttpMethod method) { method_ = method; }
    void setUri(const std::string& uri) { uri_ = uri; }
    void setVersion(HttpVersion version) { version_ = version; }
    void setHeader(const std::string& key, const std::string& value) { headers_[key] = value; }
    void setBody(const std::string& body) { body_ = body; }

    HttpMethod getMethod() const { return method_; }
    const std::string& getUri() const { return uri_; }
    HttpVersion getVersion() const { return version_; }
    const std::map<std::string, std::string>& getHeaders() const { return headers_; }
    std::string getHeader(const std::string& key) const;
    const std::string& getBody() const { return body_; }

    std::string toString() const;
    static HttpRequest parse(const std::string& data);

private:
    HttpMethod method_;
    std::string uri_;
    HttpVersion version_;
    std::map<std::string, std::string> headers_;
    std::string body_;
};

class HttpResponse {
public:
    HttpResponse() : status_code_(200), version_(HttpVersion::HTTP_1_1) {}

    void setStatusCode(int code) { status_code_ = code; }
    void setStatusMessage(const std::string& message) { status_message_ = message; }
    void setVersion(HttpVersion version) { version_ = version; }
    void setHeader(const std::string& key, const std::string& value) { headers_[key] = value; }
    void setBody(const std::string& body) { body_ = body; }

    int getStatusCode() const { return status_code_; }
    const std::string& getStatusMessage() const { return status_message_; }
    HttpVersion getVersion() const { return version_; }
    const std::map<std::string, std::string>& getHeaders() const { return headers_; }
    std::string getHeader(const std::string& key) const;
    const std::string& getBody() const { return body_; }

    std::string toString() const;
    static HttpResponse parse(const std::string& data);

private:
    int status_code_;
    std::string status_message_;
    HttpVersion version_;
    std::map<std::string, std::string> headers_;
    std::string body_;
};

class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    HttpResponse get(const std::string& url);
    HttpResponse post(const std::string& url, const std::string& body,
                     const std::string& content_type = "application/json");
    HttpResponse put(const std::string& url, const std::string& body,
                    const std::string& content_type = "application/json");
    HttpResponse del(const std::string& url);
    HttpResponse request(const HttpRequest& request, const std::string& host, uint16_t port = 80);

    void setTimeout(std::chrono::milliseconds timeout) { timeout_ = timeout; }
    void setHeader(const std::string& key, const std::string& value) { default_headers_[key] = value; }

private:
    std::chrono::milliseconds timeout_;
    std::map<std::string, std::string> default_headers_;
};

using HttpHandler = std::function<HttpResponse(const HttpRequest&)>;

class HttpServer {
public:
    HttpServer(const std::string& address, uint16_t port);
    ~HttpServer();

    void route(const std::string& path, HttpMethod method, HttpHandler handler);
    void start();
    void stop();

    void setThreadPoolSize(size_t size) { thread_pool_size_ = size; }

private:
    void handleClient(std::unique_ptr<Socket> client);
    HttpResponse dispatch(const HttpRequest& request);

    std::string address_;
    uint16_t port_;
    std::unique_ptr<Socket> server_socket_;
    bool running_;
    size_t thread_pool_size_;
    std::map<std::string, std::map<HttpMethod, HttpHandler>> routes_;
};

} // namespace network
} // namespace hala
