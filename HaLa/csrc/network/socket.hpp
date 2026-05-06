#pragma once

#include <string>
#include <memory>
#include <vector>
#include <functional>
#include <chrono>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

namespace hala {
namespace network {

enum class SocketType {
    TCP,
    UDP
};

enum class SocketState {
    CLOSED,
    LISTENING,
    CONNECTED,
    ERROR_STATE
};

class SocketException : public std::runtime_error {
public:
    explicit SocketException(const std::string& msg) : std::runtime_error(msg) {}
};

class Socket {
public:
    Socket(SocketType type = SocketType::TCP);
    ~Socket();

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;

    void bind(const std::string& address, uint16_t port);
    void listen(int backlog = 128);
    std::unique_ptr<Socket> accept();
    void connect(const std::string& address, uint16_t port);
    void close();

    ssize_t send(const void* data, size_t size);
    ssize_t recv(void* buffer, size_t size);
    ssize_t sendTo(const void* data, size_t size, const std::string& address, uint16_t port);
    ssize_t recvFrom(void* buffer, size_t size, std::string& address, uint16_t& port);

    void setNonBlocking(bool enable);
    void setReuseAddr(bool enable);
    void setKeepAlive(bool enable);
    void setNoDelay(bool enable);
    void setSendTimeout(std::chrono::milliseconds timeout);
    void setRecvTimeout(std::chrono::milliseconds timeout);

    SocketState getState() const { return state_; }
    SocketType getType() const { return type_; }
    int getHandle() const { return socket_fd_; }
    bool isValid() const { return socket_fd_ != -1; }

private:
    explicit Socket(int fd, SocketType type);
    void initSocket();
    void cleanup();

    int socket_fd_;
    SocketType type_;
    SocketState state_;
    std::string local_address_;
    uint16_t local_port_;
};

class SocketBuffer {
public:
    SocketBuffer(size_t initial_size = 8192);

    void append(const void* data, size_t size);
    void consume(size_t size);
    void clear();
    void reserve(size_t size);

    const uint8_t* data() const { return buffer_.data() + read_pos_; }
    size_t size() const { return write_pos_ - read_pos_; }
    size_t capacity() const { return buffer_.size(); }
    bool empty() const { return read_pos_ == write_pos_; }

private:
    std::vector<uint8_t> buffer_;
    size_t read_pos_;
    size_t write_pos_;
};

} // namespace network
} // namespace hala
