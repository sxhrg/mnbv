#pragma once

#include <string>
#include <memory>
#include <functional>
#include <vector>
#include <chrono>

#ifdef _WIN32
#include <winsock2.h>
#include <mswsock.h>
#else
#include <sys/epoll.h>
#endif

namespace hala {
namespace network {

class IoContext;

enum class IoOperation {
    READ,
    WRITE,
    ACCEPT,
    CONNECT
};

struct IoEvent {
    int fd;
    IoOperation operation;
    void* buffer;
    size_t size;
    std::function<void(int, size_t)> callback;
    void* user_data;
};

#ifdef _WIN32
class IocpContext {
public:
    IocpContext();
    ~IocpContext();

    void associate(int socket_fd);
    void postCompletion(IoEvent* event);
    bool getCompletion(IoEvent** event, DWORD* bytes_transferred, DWORD timeout_ms);

    HANDLE getHandle() const { return iocp_handle_; }

private:
    HANDLE iocp_handle_;
};
#endif

class AsyncSocket {
public:
    AsyncSocket(IoContext& context, int fd = -1);
    ~AsyncSocket();

    void asyncRead(void* buffer, size_t size, std::function<void(int, size_t)> callback);
    void asyncWrite(const void* buffer, size_t size, std::function<void(int, size_t)> callback);
    void asyncAccept(std::function<void(int, int)> callback);
    void asyncConnect(const std::string& address, uint16_t port,
                     std::function<void(int)> callback);

    int getHandle() const { return fd_; }
    void close();

private:
    IoContext& context_;
    int fd_;
};

class IoContext {
public:
    IoContext();
    ~IoContext();

    void run();
    void stop();
    void post(std::function<void()> handler);

    void registerSocket(int fd);
    void unregisterSocket(int fd);
    void submitIo(IoEvent* event);

    size_t poll(std::chrono::milliseconds timeout = std::chrono::milliseconds(0));

private:
    void processEvents();

    bool running_;
#ifdef _WIN32
    std::unique_ptr<IocpContext> iocp_;
#else
    int epoll_fd_;
#endif
    std::vector<std::function<void()>> pending_handlers_;
};

class AsyncTimer {
public:
    AsyncTimer(IoContext& context);

    void expiresAfter(std::chrono::milliseconds duration);
    void asyncWait(std::function<void()> callback);
    void cancel();

private:
    IoContext& context_;
    std::chrono::steady_clock::time_point expiry_time_;
    std::function<void()> callback_;
    bool cancelled_;
};

class Strand {
public:
    explicit Strand(IoContext& context);

    void post(std::function<void()> handler);
    void dispatch(std::function<void()> handler);

private:
    IoContext& context_;
    std::vector<std::function<void()>> queue_;
    bool executing_;
};

} // namespace network
} // namespace hala
