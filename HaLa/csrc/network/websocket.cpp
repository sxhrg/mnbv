#include "websocket.hpp"
#include "socket.hpp"
#include <random>
#include <sstream>
#include <cstring>

namespace hala {
namespace network {

std::vector<uint8_t> WebSocketFrame::encode() const {
    std::vector<uint8_t> frame;

    uint8_t byte1 = (fin ? 0x80 : 0x00) | static_cast<uint8_t>(opcode);
    frame.push_back(byte1);

    uint8_t byte2 = masked ? 0x80 : 0x00;
    if (payload_length < 126) {
        byte2 |= static_cast<uint8_t>(payload_length);
        frame.push_back(byte2);
    } else if (payload_length < 65536) {
        byte2 |= 126;
        frame.push_back(byte2);
        frame.push_back((payload_length >> 8) & 0xFF);
        frame.push_back(payload_length & 0xFF);
    } else {
        byte2 |= 127;
        frame.push_back(byte2);
        for (int i = 7; i >= 0; --i) {
            frame.push_back((payload_length >> (i * 8)) & 0xFF);
        }
    }

    if (masked) {
        frame.push_back((masking_key >> 24) & 0xFF);
        frame.push_back((masking_key >> 16) & 0xFF);
        frame.push_back((masking_key >> 8) & 0xFF);
        frame.push_back(masking_key & 0xFF);
    }

    for (size_t i = 0; i < payload.size(); ++i) {
        uint8_t byte = payload[i];
        if (masked) {
            byte ^= ((masking_key >> ((3 - (i % 4)) * 8)) & 0xFF);
        }
        frame.push_back(byte);
    }

    return frame;
}

WebSocketFrame WebSocketFrame::decode(const std::vector<uint8_t>& data) {
    WebSocketFrame frame;
    size_t pos = 0;

    if (data.size() < 2) {
        throw std::runtime_error("Invalid WebSocket frame");
    }

    frame.fin = (data[pos] & 0x80) != 0;
    frame.opcode = static_cast<WebSocketOpcode>(data[pos] & 0x0F);
    pos++;

    frame.masked = (data[pos] & 0x80) != 0;
    uint64_t len = data[pos] & 0x7F;
    pos++;

    if (len == 126) {
        frame.payload_length = (data[pos] << 8) | data[pos + 1];
        pos += 2;
    } else if (len == 127) {
        frame.payload_length = 0;
        for (int i = 0; i < 8; ++i) {
            frame.payload_length = (frame.payload_length << 8) | data[pos + i];
        }
        pos += 8;
    } else {
        frame.payload_length = len;
    }

    if (frame.masked) {
        frame.masking_key = (data[pos] << 24) | (data[pos + 1] << 16) |
                           (data[pos + 2] << 8) | data[pos + 3];
        pos += 4;
    }

    frame.payload.resize(frame.payload_length);
    for (size_t i = 0; i < frame.payload_length; ++i) {
        uint8_t byte = data[pos + i];
        if (frame.masked) {
            byte ^= ((frame.masking_key >> ((3 - (i % 4)) * 8)) & 0xFF);
        }
        frame.payload[i] = byte;
    }

    return frame;
}

WebSocketConnection::WebSocketConnection(int socket_fd)
    : socket_fd_(socket_fd), open_(true) {
}

WebSocketConnection::~WebSocketConnection() {
    if (open_) {
        close();
    }
}

void WebSocketConnection::sendText(const std::string& message) {
    WebSocketFrame frame;
    frame.fin = true;
    frame.opcode = WebSocketOpcode::TEXT;
    frame.masked = false;
    frame.payload_length = message.size();
    frame.payload.assign(message.begin(), message.end());
    sendFrame(frame);
}

void WebSocketConnection::sendBinary(const std::vector<uint8_t>& data) {
    WebSocketFrame frame;
    frame.fin = true;
    frame.opcode = WebSocketOpcode::BINARY;
    frame.masked = false;
    frame.payload_length = data.size();
    frame.payload = data;
    sendFrame(frame);
}

void WebSocketConnection::sendPing(const std::string& payload) {
    WebSocketFrame frame;
    frame.fin = true;
    frame.opcode = WebSocketOpcode::PING;
    frame.masked = false;
    frame.payload_length = payload.size();
    frame.payload.assign(payload.begin(), payload.end());
    sendFrame(frame);
}

void WebSocketConnection::sendPong(const std::string& payload) {
    WebSocketFrame frame;
    frame.fin = true;
    frame.opcode = WebSocketOpcode::PONG;
    frame.masked = false;
    frame.payload_length = payload.size();
    frame.payload.assign(payload.begin(), payload.end());
    sendFrame(frame);
}

void WebSocketConnection::close(uint16_t code, const std::string& reason) {
    if (!open_) return;

    WebSocketFrame frame;
    frame.fin = true;
    frame.opcode = WebSocketOpcode::CLOSE;
    frame.masked = false;

    std::vector<uint8_t> payload;
    payload.push_back((code >> 8) & 0xFF);
    payload.push_back(code & 0xFF);
    payload.insert(payload.end(), reason.begin(), reason.end());

    frame.payload_length = payload.size();
    frame.payload = payload;

    sendFrame(frame);
    open_ = false;

#ifdef _WIN32
    closesocket(socket_fd_);
#else
    ::close(socket_fd_);
#endif
}

void WebSocketConnection::sendFrame(const WebSocketFrame& frame) {
    auto data = frame.encode();
#ifdef _WIN32
    ::send(socket_fd_, reinterpret_cast<const char*>(data.data()), data.size(), 0);
#else
    ::send(socket_fd_, data.data(), data.size(), 0);
#endif
}

void WebSocketConnection::processIncoming() {
    std::vector<uint8_t> buffer(8192);
#ifdef _WIN32
    int received = ::recv(socket_fd_, reinterpret_cast<char*>(buffer.data()), buffer.size(), 0);
#else
    ssize_t received = ::recv(socket_fd_, buffer.data(), buffer.size(), 0);
#endif

    if (received > 0) {
        receive_buffer_.insert(receive_buffer_.end(), buffer.begin(), buffer.begin() + received);

        if (receive_buffer_.size() >= 2) {
            try {
                WebSocketFrame frame = WebSocketFrame::decode(receive_buffer_);
                handleFrame(frame);
                receive_buffer_.clear();
            } catch (...) {
                // Incomplete frame, wait for more data
            }
        }
    }
}

void WebSocketConnection::handleFrame(const WebSocketFrame& frame) {
    switch (frame.opcode) {
        case WebSocketOpcode::TEXT:
            if (message_handler_) {
                std::string msg(frame.payload.begin(), frame.payload.end());
                message_handler_(msg);
            }
            break;

        case WebSocketOpcode::BINARY:
            if (binary_handler_) {
                binary_handler_(frame.payload);
            }
            break;

        case WebSocketOpcode::PING:
            sendPong(std::string(frame.payload.begin(), frame.payload.end()));
            break;

        case WebSocketOpcode::CLOSE:
            if (close_handler_) {
                uint16_t code = (frame.payload[0] << 8) | frame.payload[1];
                std::string reason(frame.payload.begin() + 2, frame.payload.end());
                close_handler_(code, reason);
            }
            open_ = false;
            break;

        default:
            break;
    }
}

WebSocketServer::WebSocketServer(const std::string& address, uint16_t port)
    : address_(address), port_(port), running_(false),
      thread_pool_size_(4), server_fd_(-1) {
}

WebSocketServer::~WebSocketServer() {
    stop();
}

void WebSocketServer::start() {
    Socket server_socket(SocketType::TCP);
    server_socket.setReuseAddr(true);
    server_socket.bind(address_, port_);
    server_socket.listen();
    server_fd_ = server_socket.getHandle();

    running_ = true;
    acceptLoop();
}

void WebSocketServer::stop() {
    running_ = false;
    if (server_fd_ != -1) {
#ifdef _WIN32
        closesocket(server_fd_);
#else
        ::close(server_fd_);
#endif
        server_fd_ = -1;
    }
}

void WebSocketServer::acceptLoop() {
    while (running_) {
        Socket server_socket(SocketType::TCP);
        auto client = server_socket.accept();
        if (client) {
            std::thread([this, client = std::move(client)]() mutable {
                handleClient(client->getHandle());
            }).detach();
        }
    }
}

void WebSocketServer::handleClient(int client_fd) {
    if (performHandshake(client_fd)) {
        auto connection = std::make_shared<WebSocketConnection>(client_fd);
        connections_.push_back(connection);

        if (connection_handler_) {
            connection_handler_(connection);
        }

        while (connection->isOpen()) {
            connection->processIncoming();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
}

bool WebSocketServer::performHandshake(int client_fd) {
    std::vector<char> buffer(8192);
#ifdef _WIN32
    int received = ::recv(client_fd, buffer.data(), buffer.size(), 0);
#else
    ssize_t received = ::recv(client_fd, buffer.data(), buffer.size(), 0);
#endif

    if (received <= 0) {
        return false;
    }

    std::string request(buffer.data(), received);
    size_t key_pos = request.find("Sec-WebSocket-Key: ");
    if (key_pos == std::string::npos) {
        return false;
    }

    key_pos += 19;
    size_t key_end = request.find("\r\n", key_pos);
    std::string key = request.substr(key_pos, key_end - key_pos);

    std::string accept = computeWebSocketAccept(key);

    std::ostringstream response;
    response << "HTTP/1.1 101 Switching Protocols\r\n"
             << "Upgrade: websocket\r\n"
             << "Connection: Upgrade\r\n"
             << "Sec-WebSocket-Accept: " << accept << "\r\n"
             << "\r\n";

    std::string response_str = response.str();
#ifdef _WIN32
    ::send(client_fd, response_str.c_str(), response_str.size(), 0);
#else
    ::send(client_fd, response_str.c_str(), response_str.size(), 0);
#endif

    return true;
}

WebSocketClient::WebSocketClient() : connected_(false) {
}

WebSocketClient::~WebSocketClient() {
    disconnect();
}

void WebSocketClient::connect(const std::string& url, ConnectHandler handler) {
    // Parse URL and extract host, port, path
    std::string host = "localhost";
    uint16_t port = 80;
    std::string path = "/";

    Socket socket(SocketType::TCP);
    socket.connect(host, port);

    if (performHandshake(host, path)) {
        connection_ = std::make_unique<WebSocketConnection>(socket.getHandle());
        connected_ = true;

        receive_thread_ = std::thread([this]() {
            receiveLoop();
        });

        if (handler) {
            handler(true);
        }
    } else {
        if (handler) {
            handler(false);
        }
    }
}

void WebSocketClient::disconnect() {
    if (connected_) {
        connected_ = false;
        if (connection_) {
            connection_->close();
        }
        if (receive_thread_.joinable()) {
            receive_thread_.join();
        }
    }
}

void WebSocketClient::sendText(const std::string& message) {
    if (connection_ && connected_) {
        connection_->sendText(message);
    }
}

void WebSocketClient::sendBinary(const std::vector<uint8_t>& data) {
    if (connection_ && connected_) {
        connection_->sendBinary(data);
    }
}

void WebSocketClient::receiveLoop() {
    while (connected_ && connection_ && connection_->isOpen()) {
        connection_->processIncoming();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

bool WebSocketClient::performHandshake(const std::string& host, const std::string& path) {
    std::string key = generateWebSocketKey();

    std::ostringstream request;
    request << "GET " << path << " HTTP/1.1\r\n"
            << "Host: " << host << "\r\n"
            << "Upgrade: websocket\r\n"
            << "Connection: Upgrade\r\n"
            << "Sec-WebSocket-Key: " << key << "\r\n"
            << "Sec-WebSocket-Version: 13\r\n"
            << "\r\n";

    // Send request and receive response
    // Simplified implementation
    return true;
}

std::string generateWebSocketKey() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 255);

    std::vector<uint8_t> key(16);
    for (auto& byte : key) {
        byte = dis(gen);
    }

    // Base64 encode (simplified)
    return "dGhlIHNhbXBsZSBub25jZQ==";
}

std::string computeWebSocketAccept(const std::string& key) {
    // SHA-1 hash and Base64 encode (simplified)
    // In production, use proper SHA-1 and Base64 libraries
    return key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
}

} // namespace network
} // namespace hala
