#include "http.hpp"
#include <sstream>
#include <algorithm>
#include <thread>
#include <vector>

namespace hala {
namespace network {

static std::string methodToString(HttpMethod method) {
    switch (method) {
        case HttpMethod::GET: return "GET";
        case HttpMethod::POST: return "POST";
        case HttpMethod::PUT: return "PUT";
        case HttpMethod::DELETE: return "DELETE";
        case HttpMethod::HEAD: return "HEAD";
        case HttpMethod::OPTIONS: return "OPTIONS";
        case HttpMethod::PATCH: return "PATCH";
        default: return "GET";
    }
}

static HttpMethod stringToMethod(const std::string& str) {
    if (str == "GET") return HttpMethod::GET;
    if (str == "POST") return HttpMethod::POST;
    if (str == "PUT") return HttpMethod::PUT;
    if (str == "DELETE") return HttpMethod::DELETE;
    if (str == "HEAD") return HttpMethod::HEAD;
    if (str == "OPTIONS") return HttpMethod::OPTIONS;
    if (str == "PATCH") return HttpMethod::PATCH;
    return HttpMethod::GET;
}

static std::string versionToString(HttpVersion version) {
    return (version == HttpVersion::HTTP_1_1) ? "HTTP/1.1" : "HTTP/1.0";
}

std::string HttpRequest::getHeader(const std::string& key) const {
    auto it = headers_.find(key);
    return (it != headers_.end()) ? it->second : "";
}

std::string HttpRequest::toString() const {
    std::ostringstream oss;
    oss << methodToString(method_) << " " << uri_ << " " << versionToString(version_) << "\r\n";

    for (const auto& [key, value] : headers_) {
        oss << key << ": " << value << "\r\n";
    }

    if (!body_.empty()) {
        oss << "Content-Length: " << body_.size() << "\r\n";
    }

    oss << "\r\n";

    if (!body_.empty()) {
        oss << body_;
    }

    return oss.str();
}

HttpRequest HttpRequest::parse(const std::string& data) {
    HttpRequest request;
    std::istringstream iss(data);
    std::string line;

    if (std::getline(iss, line)) {
        line.erase(line.find_last_not_of("\r\n") + 1);
        std::istringstream line_stream(line);
        std::string method_str, uri, version_str;
        line_stream >> method_str >> uri >> version_str;

        request.setMethod(stringToMethod(method_str));
        request.setUri(uri);
        request.setVersion(version_str == "HTTP/1.0" ? HttpVersion::HTTP_1_0 : HttpVersion::HTTP_1_1);
    }

    while (std::getline(iss, line) && line != "\r" && !line.empty()) {
        line.erase(line.find_last_not_of("\r\n") + 1);
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            request.setHeader(key, value);
        }
    }

    std::string body((std::istreambuf_iterator<char>(iss)), std::istreambuf_iterator<char>());
    if (!body.empty()) {
        request.setBody(body);
    }

    return request;
}

std::string HttpResponse::getHeader(const std::string& key) const {
    auto it = headers_.find(key);
    return (it != headers_.end()) ? it->second : "";
}

std::string HttpResponse::toString() const {
    std::ostringstream oss;
    oss << versionToString(version_) << " " << status_code_ << " " << status_message_ << "\r\n";

    for (const auto& [key, value] : headers_) {
        oss << key << ": " << value << "\r\n";
    }

    if (!body_.empty()) {
        oss << "Content-Length: " << body_.size() << "\r\n";
    }

    oss << "\r\n";

    if (!body_.empty()) {
        oss << body_;
    }

    return oss.str();
}

HttpResponse HttpResponse::parse(const std::string& data) {
    HttpResponse response;
    std::istringstream iss(data);
    std::string line;

    if (std::getline(iss, line)) {
        line.erase(line.find_last_not_of("\r\n") + 1);
        std::istringstream line_stream(line);
        std::string version_str;
        int status_code;
        line_stream >> version_str >> status_code;

        std::string status_message;
        std::getline(line_stream, status_message);
        status_message.erase(0, status_message.find_first_not_of(" \t"));

        response.setVersion(version_str == "HTTP/1.0" ? HttpVersion::HTTP_1_0 : HttpVersion::HTTP_1_1);
        response.setStatusCode(status_code);
        response.setStatusMessage(status_message);
    }

    while (std::getline(iss, line) && line != "\r" && !line.empty()) {
        line.erase(line.find_last_not_of("\r\n") + 1);
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            response.setHeader(key, value);
        }
    }

    std::string body((std::istreambuf_iterator<char>(iss)), std::istreambuf_iterator<char>());
    if (!body.empty()) {
        response.setBody(body);
    }

    return response;
}

HttpClient::HttpClient() : timeout_(std::chrono::seconds(30)) {
    default_headers_["User-Agent"] = "HaLa-HttpClient/1.0";
}

HttpClient::~HttpClient() = default;

HttpResponse HttpClient::get(const std::string& url) {
    HttpRequest request;
    request.setMethod(HttpMethod::GET);
    request.setUri(url);
    return request(request, "localhost", 80);
}

HttpResponse HttpClient::post(const std::string& url, const std::string& body,
                              const std::string& content_type) {
    HttpRequest request;
    request.setMethod(HttpMethod::POST);
    request.setUri(url);
    request.setHeader("Content-Type", content_type);
    request.setBody(body);
    return this->request(request, "localhost", 80);
}

HttpResponse HttpClient::put(const std::string& url, const std::string& body,
                             const std::string& content_type) {
    HttpRequest request;
    request.setMethod(HttpMethod::PUT);
    request.setUri(url);
    request.setHeader("Content-Type", content_type);
    request.setBody(body);
    return this->request(request, "localhost", 80);
}

HttpResponse HttpClient::del(const std::string& url) {
    HttpRequest request;
    request.setMethod(HttpMethod::DELETE);
    request.setUri(url);
    return this->request(request, "localhost", 80);
}

HttpResponse HttpClient::request(const HttpRequest& req, const std::string& host, uint16_t port) {
    Socket socket(SocketType::TCP);
    socket.connect(host, port);
    socket.setSendTimeout(timeout_);
    socket.setRecvTimeout(timeout_);

    HttpRequest request = req;
    for (const auto& [key, value] : default_headers_) {
        if (request.getHeader(key).empty()) {
            request.setHeader(key, value);
        }
    }
    request.setHeader("Host", host);

    std::string request_str = request.toString();
    socket.send(request_str.data(), request_str.size());

    std::vector<char> buffer(8192);
    std::string response_data;
    ssize_t received;

    while ((received = socket.recv(buffer.data(), buffer.size())) > 0) {
        response_data.append(buffer.data(), received);
        if (response_data.find("\r\n\r\n") != std::string::npos) {
            break;
        }
    }

    return HttpResponse::parse(response_data);
}

HttpServer::HttpServer(const std::string& address, uint16_t port)
    : address_(address), port_(port), running_(false), thread_pool_size_(4) {
}

HttpServer::~HttpServer() {
    stop();
}

void HttpServer::route(const std::string& path, HttpMethod method, HttpHandler handler) {
    routes_[path][method] = handler;
}

void HttpServer::start() {
    server_socket_ = std::make_unique<Socket>(SocketType::TCP);
    server_socket_->setReuseAddr(true);
    server_socket_->bind(address_, port_);
    server_socket_->listen();

    running_ = true;

    std::vector<std::thread> threads;
    for (size_t i = 0; i < thread_pool_size_; ++i) {
        threads.emplace_back([this]() {
            while (running_) {
                auto client = server_socket_->accept();
                if (client) {
                    handleClient(std::move(client));
                }
            }
        });
    }

    for (auto& thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
}

void HttpServer::stop() {
    running_ = false;
    if (server_socket_) {
        server_socket_->close();
    }
}

void HttpServer::handleClient(std::unique_ptr<Socket> client) {
    try {
        std::vector<char> buffer(8192);
        std::string request_data;
        ssize_t received;

        while ((received = client->recv(buffer.data(), buffer.size())) > 0) {
            request_data.append(buffer.data(), received);
            if (request_data.find("\r\n\r\n") != std::string::npos) {
                break;
            }
        }

        if (received <= 0) {
            return;
        }

        HttpRequest request = HttpRequest::parse(request_data);
        HttpResponse response = dispatch(request);

        std::string response_str = response.toString();
        client->send(response_str.data(), response_str.size());
    } catch (const std::exception&) {
        // Log error
    }
}

HttpResponse HttpServer::dispatch(const HttpRequest& request) {
    auto path_it = routes_.find(request.getUri());
    if (path_it != routes_.end()) {
        auto method_it = path_it->second.find(request.getMethod());
        if (method_it != path_it->second.end()) {
            return method_it->second(request);
        }
    }

    HttpResponse response;
    response.setStatusCode(404);
    response.setStatusMessage("Not Found");
    response.setBody("404 Not Found");
    return response;
}

} // namespace network
} // namespace hala
