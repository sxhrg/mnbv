#include "async_io.hpp"
#include <stdexcept>
#include <algorithm>

namespace hala {
namespace network {

#ifdef _WIN32
IocpContext::IocpContext() {
    iocp_handle_ = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    if (iocp_handle_ == NULL) {
        throw std::runtime_error("Failed to create IOCP");
    }
}

IocpContext::~IocpContext() {
    if (iocp_handle_ != NULL) {
        CloseHandle(iocp_handle_);
    }
}

void IocpContext::associate(int socket_fd) {
    HANDLE h = CreateIoCompletionPort(reinterpret_cast<HANDLE>(socket_fd),
                                      iocp_handle_, socket_fd, 0);
    if (h == NULL) {
        throw std::runtime_error("Failed to associate socket with IOCP");
    }
}

void IocpContext::postCompletion(IoEvent* event) {
    if (!PostQueuedCompletionStatus(iocp_handle_, 0, event->fd,
                                    reinterpret_cast<LPOVERLAPPED>(event))) {
        throw std::runtime_error("Failed to post completion status");
    }
}

bool IocpContext::getCompletion(IoEvent** event, DWORD* bytes_transferred, DWORD timeout_ms) {
    ULONG_PTR completion_key;
    LPOVERLAPPED overlapped;

    BOOL result = GetQueuedCompletionStatus(iocp_handle_, bytes_transferred,
                                           &completion_key, &overlapped, timeout_ms);

    if (result || overlapped != NULL) {
        *event = reinterpret_cast<IoEvent*>(overlapped);
        return true;
    }

    return false;
}
#endif

AsyncSocket::AsyncSocket(IoContext& context, int fd)
    : context_(context), fd_(fd) {
    if (fd_ != -1) {
        context_.registerSocket(fd_);
    }
}

AsyncSocket::~AsyncSocket() {
    close();
}

void AsyncSocket::asyncRead(void* buffer, size_t size,
                           std::function<void(int, size_t)> callback) {
    IoEvent* event = new IoEvent();
    event->fd = fd_;
    event->operation = IoOperation::READ;
    event->buffer = buffer;
    event->size = size;
    event->callback = callback;
    context_.submitIo(event);
}

void AsyncSocket::asyncWrite(const void* buffer, size_t size,
                            std::function<void(int, size_t)> callback) {
    IoEvent* event = new IoEvent();
    event->fd = fd_;
    event->operation = IoOperation::WRITE;
    event->buffer = const_cast<void*>(buffer);
    event->size = size;
    event->callback = callback;
    context_.submitIo(event);
}

void AsyncSocket::asyncAccept(std::function<void(int, int)> callback) {
    IoEvent* event = new IoEvent();
    event->fd = fd_;
    event->operation = IoOperation::ACCEPT;
    event->callback = [callback](int error, size_t client_fd) {
        callback(error, static_cast<int>(client_fd));
    };
    context_.submitIo(event);
}

void AsyncSocket::asyncConnect(const std::string& address, uint16_t port,
                              std::function<void(int)> callback) {
    IoEvent* event = new IoEvent();
    event->fd = fd_;
    event->operation = IoOperation::CONNECT;
    event->callback = [callback](int error, size_t) {
        callback(error);
    };
    context_.submitIo(event);
}

void AsyncSocket::close() {
    if (fd_ != -1) {
        context_.unregisterSocket(fd_);
#ifdef _WIN32
        closesocket(fd_);
#else
        ::close(fd_);
#endif
        fd_ = -1;
    }
}

IoContext::IoContext() : running_(false) {
#ifdef _WIN32
    iocp_ = std::make_unique<IocpContext>();
#else
    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ < 0) {
        throw std::runtime_error("Failed to create epoll");
    }
#endif
}

IoContext::~IoContext() {
#ifndef _WIN32
    if (epoll_fd_ >= 0) {
        ::close(epoll_fd_);
    }
#endif
}

void IoContext::run() {
    running_ = true;
    while (running_) {
        processEvents();

        for (auto& handler : pending_handlers_) {
            handler();
        }
        pending_handlers_.clear();
    }
}

void IoContext::stop() {
    running_ = false;
}

void IoContext::post(std::function<void()> handler) {
    pending_handlers_.push_back(handler);
}

void IoContext::registerSocket(int fd) {
#ifdef _WIN32
    iocp_->associate(fd);
#else
    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLOUT | EPOLLET;
    ev.data.fd = fd;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev) < 0) {
        throw std::runtime_error("Failed to register socket with epoll");
    }
#endif
}

void IoContext::unregisterSocket(int fd) {
#ifndef _WIN32
    epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
#endif
}

void IoContext::submitIo(IoEvent* event) {
#ifdef _WIN32
    iocp_->postCompletion(event);
#else
    // For epoll, we would trigger the operation here
    // This is a simplified implementation
    if (event->callback) {
        event->callback(0, 0);
    }
    delete event;
#endif
}

size_t IoContext::poll(std::chrono::milliseconds timeout) {
    processEvents();
    return 0;
}

void IoContext::processEvents() {
#ifdef _WIN32
    IoEvent* event;
    DWORD bytes_transferred;
    if (iocp_->getCompletion(&event, &bytes_transferred, 100)) {
        if (event && event->callback) {
            event->callback(0, bytes_transferred);
        }
        delete event;
    }
#else
    struct epoll_event events[64];
    int nfds = epoll_wait(epoll_fd_, events, 64, 100);
    for (int i = 0; i < nfds; ++i) {
        // Process events
    }
#endif
}

AsyncTimer::AsyncTimer(IoContext& context)
    : context_(context), cancelled_(false) {
}

void AsyncTimer::expiresAfter(std::chrono::milliseconds duration) {
    expiry_time_ = std::chrono::steady_clock::now() + duration;
}

void AsyncTimer::asyncWait(std::function<void()> callback) {
    callback_ = callback;
    context_.post([this]() {
        auto now = std::chrono::steady_clock::now();
        if (!cancelled_ && now >= expiry_time_) {
            if (callback_) {
                callback_();
            }
        }
    });
}

void AsyncTimer::cancel() {
    cancelled_ = true;
}

Strand::Strand(IoContext& context)
    : context_(context), executing_(false) {
}

void Strand::post(std::function<void()> handler) {
    queue_.push_back(handler);
    if (!executing_) {
        dispatch(nullptr);
    }
}

void Strand::dispatch(std::function<void()> handler) {
    if (handler) {
        queue_.push_back(handler);
    }

    if (!executing_ && !queue_.empty()) {
        executing_ = true;
        auto h = queue_.front();
        queue_.erase(queue_.begin());
        context_.post([this, h]() {
            h();
            executing_ = false;
            if (!queue_.empty()) {
                dispatch(nullptr);
            }
        });
    }
}

} // namespace network
} // namespace hala
