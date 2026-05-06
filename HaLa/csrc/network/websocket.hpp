#pragma once

#include <string>
#include <memory>
#include <map>
#include <vector>
#include <chrono>
#include <functional>

namespace hala {
namespace network {

enum class WebSocketOpcode {
    CONTINUATION = 0x0,
    TEXT = 0x1,
    BINARY = 0x2,
    CLOSE = 0x8,
    PING = 0x9,
    PONG = 0xA
};

struct WebSocketFrame {
    bool fin;
    WebSocketOpcode opcode;
    bool masked;
    uint64_t payload_length;
    uint32_t masking_key;
    std::vector<uint8_t> payload;

    std::vector<uint8_t> encode() const;
    static WebSocketFrame decode(const std::vector<uint8_t>& data);
};

class WebSocketConnection {
public:
    using MessageHandler = std::function<void(const std::string&)>;
    using BinaryHandler = std::function<void(const std::vector<uint8_t>&)>;
    using CloseHandler = std::function<void(uint16_t, const std::string&)>;

    WebSocketConnection(int socket_fd);
    ~WebSocketConnection();

    void sendText(const std::string& message);
    void sendBinary(const std::vector<uint8_t>& data);
    void sendPing(const std::string& payload = "");
    void sendPong(const std::string& payload = "");
    void close(uint16_t code = 1000, const std::string& reason = "");

    void onMessage(MessageHandler handler) { message_handler_ = handler; }
    void onBinary(BinaryHandler handler) { binary_handler_ = handler; }
    void onClose(CloseHandler handler) { close_handler_ = handler; }

    void processIncoming();
    bool isOpen() const { return open_; }

private:
    void sendFrame(const WebSocketFrame& frame);
    void handleFrame(const WebSocketFrame& frame);

    int socket_fd_;
    bool open_;
    MessageHandler message_handler_;
    BinaryHandler binary_handler_;
    CloseHandler close_handler_;
    std::vector<uint8_t> receive_buffer_;
};

class WebSocketServer {
public:
    using ConnectionHandler = std::function<void(std::shared_ptr<WebSocketConnection>)>;

    WebSocketServer(const std::string& address, uint16_t port);
    ~WebSocketServer();

    void onConnection(ConnectionHandler handler) { connection_handler_ = handler; }

    void start();
    void stop();

    void setThreadPoolSize(size_t size) { thread_pool_size_ = size; }

private:
    void acceptLoop();
    void handleClient(int client_fd);
    bool performHandshake(int client_fd);

    std::string address_;
    uint16_t port_;
    bool running_;
    size_t thread_pool_size_;
    int server_fd_;
    ConnectionHandler connection_handler_;
    std::vector<std::shared_ptr<WebSocketConnection>> connections_;
};

class WebSocketClient {
public:
    using MessageHandler = std::function<void(const std::string&)>;
    using BinaryHandler = std::function<void(const std::vector<uint8_t>&)>;
    using ConnectHandler = std::function<void(bool)>;

    WebSocketClient();
    ~WebSocketClient();

    void connect(const std::string& url, ConnectHandler handler);
    void disconnect();

    void sendText(const std::string& message);
    void sendBinary(const std::vector<uint8_t>& data);

    void onMessage(MessageHandler handler) { message_handler_ = handler; }
    void onBinary(BinaryHandler handler) { binary_handler_ = handler; }

    bool isConnected() const { return connected_; }

private:
    void receiveLoop();
    bool performHandshake(const std::string& host, const std::string& path);

    std::unique_ptr<WebSocketConnection> connection_;
    bool connected_;
    MessageHandler message_handler_;
    BinaryHandler binary_handler_;
    std::thread receive_thread_;
};

std::string generateWebSocketKey();
std::string computeWebSocketAccept(const std::string& key);

} // namespace network
} // namespace hala
