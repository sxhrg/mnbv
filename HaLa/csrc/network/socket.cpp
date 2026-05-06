#include "socket.hpp"
#include <cstring>
#include <stdexcept>

#ifdef _WIN32
static bool wsa_initialized = false;
static void initWinsock() {
    if (!wsa_initialized) {
        WSADATA wsa_data;
        if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
            throw hala::network::SocketException("Failed to initialize Winsock");
        }
        wsa_initialized = true;
    }
}
#endif

namespace hala {
namespace network {

Socket::Socket(SocketType type)
    : socket_fd_(-1), type_(type), state_(SocketState::CLOSED), local_port_(0) {
#ifdef _WIN32
    initWinsock();
#endif
    initSocket();
}

Socket::Socket(int fd, SocketType type)
    : socket_fd_(fd), type_(type), state_(SocketState::CONNECTED), local_port_(0) {
}

Socket::~Socket() {
    cleanup();
}

Socket::Socket(Socket&& other) noexcept
    : socket_fd_(other.socket_fd_),
      type_(other.type_),
      state_(other.state_),
      local_address_(std::move(other.local_address_)),
      local_port_(other.local_port_) {
    other.socket_fd_ = -1;
    other.state_ = SocketState::CLOSED;
}

Socket& Socket::operator=(Socket&& other) noexcept {
    if (this != &other) {
        cleanup();
        socket_fd_ = other.socket_fd_;
        type_ = other.type_;
        state_ = other.state_;
        local_address_ = std::move(other.local_address_);
        local_port_ = other.local_port_;
        other.socket_fd_ = -1;
        other.state_ = SocketState::CLOSED;
    }
    return *this;
}

void Socket::initSocket() {
    int domain = AF_INET;
    int sock_type = (type_ == SocketType::TCP) ? SOCK_STREAM : SOCK_DGRAM;
    int protocol = (type_ == SocketType::TCP) ? IPPROTO_TCP : IPPROTO_UDP;

    socket_fd_ = socket(domain, sock_type, protocol);
    if (socket_fd_ < 0) {
        throw SocketException("Failed to create socket");
    }
}

void Socket::cleanup() {
    if (socket_fd_ != -1) {
#ifdef _WIN32
        closesocket(socket_fd_);
#else
        ::close(socket_fd_);
#endif
        socket_fd_ = -1;
        state_ = SocketState::CLOSED;
    }
}

void Socket::bind(const std::string& address, uint16_t port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (address.empty() || address == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) <= 0) {
            throw SocketException("Invalid address: " + address);
        }
    }

    if (::bind(socket_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        throw SocketException("Failed to bind socket");
    }

    local_address_ = address;
    local_port_ = port;
}

void Socket::listen(int backlog) {
    if (type_ != SocketType::TCP) {
        throw SocketException("Only TCP sockets can listen");
    }

    if (::listen(socket_fd_, backlog) < 0) {
        throw SocketException("Failed to listen on socket");
    }

    state_ = SocketState::LISTENING;
}

std::unique_ptr<Socket> Socket::accept() {
    if (state_ != SocketState::LISTENING) {
        throw SocketException("Socket is not in listening state");
    }

    sockaddr_in client_addr{};
    socklen_t addr_len = sizeof(client_addr);

#ifdef _WIN32
    SOCKET client_fd = ::accept(socket_fd_, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
    if (client_fd == INVALID_SOCKET) {
        return nullptr;
    }
#else
    int client_fd = ::accept(socket_fd_, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
    if (client_fd < 0) {
        return nullptr;
    }
#endif

    return std::unique_ptr<Socket>(new Socket(client_fd, type_));
}

void Socket::connect(const std::string& address, uint16_t port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) <= 0) {
        throw SocketException("Invalid address: " + address);
    }

    if (::connect(socket_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        throw SocketException("Failed to connect to " + address + ":" + std::to_string(port));
    }

    state_ = SocketState::CONNECTED;
}

void Socket::close() {
    cleanup();
}

ssize_t Socket::send(const void* data, size_t size) {
    if (state_ != SocketState::CONNECTED) {
        throw SocketException("Socket is not connected");
    }

#ifdef _WIN32
    int result = ::send(socket_fd_, static_cast<const char*>(data), static_cast<int>(size), 0);
#else
    ssize_t result = ::send(socket_fd_, data, size, 0);
#endif

    if (result < 0) {
        state_ = SocketState::ERROR_STATE;
        throw SocketException("Failed to send data");
    }

    return result;
}

ssize_t Socket::recv(void* buffer, size_t size) {
    if (state_ != SocketState::CONNECTED) {
        throw SocketException("Socket is not connected");
    }

#ifdef _WIN32
    int result = ::recv(socket_fd_, static_cast<char*>(buffer), static_cast<int>(size), 0);
#else
    ssize_t result = ::recv(socket_fd_, buffer, size, 0);
#endif

    if (result < 0) {
        state_ = SocketState::ERROR_STATE;
        throw SocketException("Failed to receive data");
    }

    return result;
}

ssize_t Socket::sendTo(const void* data, size_t size, const std::string& address, uint16_t port) {
    if (type_ != SocketType::UDP) {
        throw SocketException("sendTo is only supported for UDP sockets");
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) <= 0) {
        throw SocketException("Invalid address: " + address);
    }

#ifdef _WIN32
    int result = ::sendto(socket_fd_, static_cast<const char*>(data), static_cast<int>(size), 0,
                          reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
#else
    ssize_t result = ::sendto(socket_fd_, data, size, 0,
                              reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
#endif

    if (result < 0) {
        throw SocketException("Failed to send data");
    }

    return result;
}

ssize_t Socket::recvFrom(void* buffer, size_t size, std::string& address, uint16_t& port) {
    if (type_ != SocketType::UDP) {
        throw SocketException("recvFrom is only supported for UDP sockets");
    }

    sockaddr_in addr{};
    socklen_t addr_len = sizeof(addr);

#ifdef _WIN32
    int result = ::recvfrom(socket_fd_, static_cast<char*>(buffer), static_cast<int>(size), 0,
                            reinterpret_cast<sockaddr*>(&addr), &addr_len);
#else
    ssize_t result = ::recvfrom(socket_fd_, buffer, size, 0,
                                reinterpret_cast<sockaddr*>(&addr), &addr_len);
#endif

    if (result < 0) {
        throw SocketException("Failed to receive data");
    }

    char addr_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr.sin_addr, addr_str, INET_ADDRSTRLEN);
    address = addr_str;
    port = ntohs(addr.sin_port);

    return result;
}

void Socket::setNonBlocking(bool enable) {
#ifdef _WIN32
    u_long mode = enable ? 1 : 0;
    if (ioctlsocket(socket_fd_, FIONBIO, &mode) != 0) {
        throw SocketException("Failed to set non-blocking mode");
    }
#else
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    if (flags < 0) {
        throw SocketException("Failed to get socket flags");
    }
    flags = enable ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
    if (fcntl(socket_fd_, F_SETFL, flags) < 0) {
        throw SocketException("Failed to set non-blocking mode");
    }
#endif
}

void Socket::setReuseAddr(bool enable) {
    int opt = enable ? 1 : 0;
    if (setsockopt(socket_fd_, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&opt), sizeof(opt)) < 0) {
        throw SocketException("Failed to set SO_REUSEADDR");
    }
}

void Socket::setKeepAlive(bool enable) {
    int opt = enable ? 1 : 0;
    if (setsockopt(socket_fd_, SOL_SOCKET, SO_KEEPALIVE,
                   reinterpret_cast<const char*>(&opt), sizeof(opt)) < 0) {
        throw SocketException("Failed to set SO_KEEPALIVE");
    }
}

void Socket::setNoDelay(bool enable) {
    if (type_ != SocketType::TCP) {
        throw SocketException("TCP_NODELAY is only supported for TCP sockets");
    }
    int opt = enable ? 1 : 0;
    if (setsockopt(socket_fd_, IPPROTO_TCP, TCP_NODELAY,
                   reinterpret_cast<const char*>(&opt), sizeof(opt)) < 0) {
        throw SocketException("Failed to set TCP_NODELAY");
    }
}

void Socket::setSendTimeout(std::chrono::milliseconds timeout) {
#ifdef _WIN32
    DWORD ms = static_cast<DWORD>(timeout.count());
    if (setsockopt(socket_fd_, SOL_SOCKET, SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&ms), sizeof(ms)) < 0) {
        throw SocketException("Failed to set send timeout");
    }
#else
    struct timeval tv;
    tv.tv_sec = timeout.count() / 1000;
    tv.tv_usec = (timeout.count() % 1000) * 1000;
    if (setsockopt(socket_fd_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0) {
        throw SocketException("Failed to set send timeout");
    }
#endif
}

void Socket::setRecvTimeout(std::chrono::milliseconds timeout) {
#ifdef _WIN32
    DWORD ms = static_cast<DWORD>(timeout.count());
    if (setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO,
                   reinterpret_cast<const char*>(&ms), sizeof(ms)) < 0) {
        throw SocketException("Failed to set receive timeout");
    }
#else
    struct timeval tv;
    tv.tv_sec = timeout.count() / 1000;
    tv.tv_usec = (timeout.count() % 1000) * 1000;
    if (setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
        throw SocketException("Failed to set receive timeout");
    }
#endif
}

SocketBuffer::SocketBuffer(size_t initial_size)
    : buffer_(initial_size), read_pos_(0), write_pos_(0) {
}

void SocketBuffer::append(const void* data, size_t size) {
    if (write_pos_ + size > buffer_.size()) {
        reserve(write_pos_ + size);
    }
    std::memcpy(buffer_.data() + write_pos_, data, size);
    write_pos_ += size;
}

void SocketBuffer::consume(size_t size) {
    if (size > this->size()) {
        size = this->size();
    }
    read_pos_ += size;
    if (read_pos_ == write_pos_) {
        read_pos_ = write_pos_ = 0;
    }
}

void SocketBuffer::clear() {
    read_pos_ = write_pos_ = 0;
}

void SocketBuffer::reserve(size_t size) {
    if (size > buffer_.size()) {
        std::vector<uint8_t> new_buffer(size);
        if (write_pos_ > read_pos_) {
            std::memcpy(new_buffer.data(), buffer_.data() + read_pos_, write_pos_ - read_pos_);
        }
        write_pos_ -= read_pos_;
        read_pos_ = 0;
        buffer_ = std::move(new_buffer);
    }
}

} // namespace network
} // namespace hala
