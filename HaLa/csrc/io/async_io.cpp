#include "async_io.hpp"
#include <chrono>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/sendfile.h>
#endif

namespace hala {
namespace io {

// AsyncFileIO实现
AsyncFileIO::AsyncFileIO(const std::string& filename, IOMode mode)
    : filename_(filename), mode_(mode), file_handle_(nullptr),
      stop_(false), current_offset_(0) {

#ifdef _WIN32
    DWORD access = 0;
    DWORD creation = 0;

    if (mode == IOMode::READ) {
        access = GENERIC_READ;
        creation = OPEN_EXISTING;
    } else if (mode == IOMode::WRITE) {
        access = GENERIC_WRITE;
        creation = CREATE_ALWAYS;
    } else {
        access = GENERIC_READ | GENERIC_WRITE;
        creation = OPEN_ALWAYS;
    }

    file_handle_ = CreateFileA(filename.c_str(), access, FILE_SHARE_READ,
                               nullptr, creation, FILE_FLAG_OVERLAPPED, nullptr);
#else
    int flags = 0;
    if (mode == IOMode::READ) {
        flags = O_RDONLY;
    } else if (mode == IOMode::WRITE) {
        flags = O_WRONLY | O_CREAT | O_TRUNC;
    } else {
        flags = O_RDWR | O_CREAT;
    }

    int fd = ::open(filename.c_str(), flags, 0644);
    file_handle_ = reinterpret_cast<void*>(static_cast<intptr_t>(fd));
#endif

    if (is_open()) {
        worker_ = std::thread(&AsyncFileIO::worker_thread, this);
    }
}

AsyncFileIO::~AsyncFileIO() {
    cancel_all();

    if (worker_.joinable()) {
        worker_.join();
    }

#ifdef _WIN32
    if (file_handle_ && file_handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(static_cast<HANDLE>(file_handle_));
    }
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_handle_));
    if (fd >= 0) {
        ::close(fd);
    }
#endif
}

void AsyncFileIO::async_read(void* buffer, size_t size, AsyncCallback callback) {
    async_read_at(buffer, size, current_offset_, callback);
    current_offset_ += size;
}

void AsyncFileIO::async_write(const void* buffer, size_t size, AsyncCallback callback) {
    async_write_at(buffer, size, current_offset_, callback);
    current_offset_ += size;
}

void AsyncFileIO::async_read_at(void* buffer, size_t size, int64_t offset, AsyncCallback callback) {
    AsyncIORequest request;
    request.type = AsyncIORequest::Type::READ;
    request.buffer = buffer;
    request.size = size;
    request.offset = offset;
    request.callback = callback;

    std::lock_guard<std::mutex> lock(mutex_);
    request_queue_.push(std::move(request));
    cv_.notify_one();
}

void AsyncFileIO::async_write_at(const void* buffer, size_t size, int64_t offset, AsyncCallback callback) {
    AsyncIORequest request;
    request.type = AsyncIORequest::Type::WRITE;
    request.buffer = const_cast<void*>(buffer);
    request.size = size;
    request.offset = offset;
    request.callback = callback;

    std::lock_guard<std::mutex> lock(mutex_);
    request_queue_.push(std::move(request));
    cv_.notify_one();
}

void AsyncFileIO::wait_all() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [this] { return request_queue_.empty(); });
}

void AsyncFileIO::cancel_all() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        while (!request_queue_.empty()) {
            request_queue_.pop();
        }
    }
    cv_.notify_all();
}

void AsyncFileIO::worker_thread() {
    while (true) {
        AsyncIORequest request;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stop_ || !request_queue_.empty(); });

            if (stop_) {
                break;
            }

            if (request_queue_.empty()) {
                continue;
            }

            request = std::move(request_queue_.front());
            request_queue_.pop();
        }

        process_request(request);
    }
}

void AsyncFileIO::process_request(AsyncIORequest& request) {
    bool success = false;
    size_t bytes_transferred = 0;
    std::string error;

#ifdef _WIN32
    OVERLAPPED overlapped = {0};
    overlapped.Offset = static_cast<DWORD>(request.offset & 0xFFFFFFFF);
    overlapped.OffsetHigh = static_cast<DWORD>(request.offset >> 32);

    DWORD bytes;
    if (request.type == AsyncIORequest::Type::READ) {
        success = ReadFile(static_cast<HANDLE>(file_handle_),
                          request.buffer, static_cast<DWORD>(request.size),
                          &bytes, &overlapped);
    } else {
        success = WriteFile(static_cast<HANDLE>(file_handle_),
                           request.buffer, static_cast<DWORD>(request.size),
                           &bytes, &overlapped);
    }
    bytes_transferred = bytes;
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_handle_));
    ssize_t result;

    if (request.type == AsyncIORequest::Type::READ) {
        result = pread(fd, request.buffer, request.size, request.offset);
    } else {
        result = pwrite(fd, request.buffer, request.size, request.offset);
    }

    if (result >= 0) {
        success = true;
        bytes_transferred = result;
    } else {
        error = "I/O error";
    }
#endif

    if (request.callback) {
        request.callback(success, bytes_transferred, error);
    }

    request.promise.set_value(bytes_transferred);
}

// AsyncIOPool实现
AsyncIOPool::AsyncIOPool(size_t num_threads) : stop_(false) {
    for (size_t i = 0; i < num_threads; i++) {
        workers_.emplace_back(&AsyncIOPool::worker_thread, this);
    }
}

AsyncIOPool::~AsyncIOPool() {
    shutdown();
}

std::future<size_t> AsyncIOPool::submit_read(const std::string& filename,
                                             void* buffer, size_t size, int64_t offset) {
    auto task = std::make_shared<std::packaged_task<size_t()>>(
        [filename, buffer, size, offset]() -> size_t {
#ifdef _WIN32
            HANDLE file = CreateFileA(filename.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                     nullptr, OPEN_EXISTING, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) {
                return 0;
            }

            OVERLAPPED overlapped = {0};
            overlapped.Offset = static_cast<DWORD>(offset & 0xFFFFFFFF);
            overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);

            DWORD bytes_read;
            ReadFile(file, buffer, static_cast<DWORD>(size), &bytes_read, &overlapped);
            CloseHandle(file);
            return bytes_read;
#else
            int fd = ::open(filename.c_str(), O_RDONLY);
            if (fd < 0) {
                return 0;
            }

            ssize_t result = pread(fd, buffer, size, offset);
            ::close(fd);
            return result >= 0 ? result : 0;
#endif
        }
    );

    std::future<size_t> result = task->get_future();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.emplace([task]() { (*task)(); });
    }
    cv_.notify_one();

    return result;
}

std::future<size_t> AsyncIOPool::submit_write(const std::string& filename,
                                              const void* buffer, size_t size, int64_t offset) {
    auto task = std::make_shared<std::packaged_task<size_t()>>(
        [filename, buffer, size, offset]() -> size_t {
#ifdef _WIN32
            HANDLE file = CreateFileA(filename.c_str(), GENERIC_WRITE, 0,
                                     nullptr, OPEN_ALWAYS, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) {
                return 0;
            }

            OVERLAPPED overlapped = {0};
            overlapped.Offset = static_cast<DWORD>(offset & 0xFFFFFFFF);
            overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);

            DWORD bytes_written;
            WriteFile(file, buffer, static_cast<DWORD>(size), &bytes_written, &overlapped);
            CloseHandle(file);
            return bytes_written;
#else
            int fd = ::open(filename.c_str(), O_WRONLY | O_CREAT, 0644);
            if (fd < 0) {
                return 0;
            }

            ssize_t result = pwrite(fd, buffer, size, offset);
            ::close(fd);
            return result >= 0 ? result : 0;
#endif
        }
    );

    std::future<size_t> result = task->get_future();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.emplace([task]() { (*task)(); });
    }
    cv_.notify_one();

    return result;
}

void AsyncIOPool::wait_all() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [this] { return tasks_.empty(); });
}

void AsyncIOPool::shutdown() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();

    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

size_t AsyncIOPool::pending_requests() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tasks_.size();
}

void AsyncIOPool::worker_thread() {
    while (true) {
        std::function<void()> task;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });

            if (stop_ && tasks_.empty()) {
                break;
            }

            if (tasks_.empty()) {
                continue;
            }

            task = std::move(tasks_.front());
            tasks_.pop();
        }

        task();
    }
}

// FileStream实现
FileStream::FileStream() : file_(nullptr), mode_(IOMode::READ), eof_flag_(false) {
}

FileStream::~FileStream() {
    close();
}

bool FileStream::open(const std::string& filename, IOMode mode) {
    close();
    mode_ = mode;

#ifdef _WIN32
    DWORD access = 0;
    DWORD creation = 0;

    if (mode == IOMode::READ) {
        access = GENERIC_READ;
        creation = OPEN_EXISTING;
    } else if (mode == IOMode::WRITE) {
        access = GENERIC_WRITE;
        creation = CREATE_ALWAYS;
    } else {
        access = GENERIC_READ | GENERIC_WRITE;
        creation = OPEN_ALWAYS;
    }

    file_ = CreateFileA(filename.c_str(), access, FILE_SHARE_READ,
                       nullptr, creation, 0, nullptr);
    return file_ != INVALID_HANDLE_VALUE;
#else
    int flags = 0;
    if (mode == IOMode::READ) {
        flags = O_RDONLY;
    } else if (mode == IOMode::WRITE) {
        flags = O_WRONLY | O_CREAT | O_TRUNC;
    } else {
        flags = O_RDWR | O_CREAT;
    }

    int fd = ::open(filename.c_str(), flags, 0644);
    file_ = reinterpret_cast<void*>(static_cast<intptr_t>(fd));
    return fd >= 0;
#endif
}

void FileStream::close() {
    if (!file_) return;

#ifdef _WIN32
    CloseHandle(static_cast<HANDLE>(file_));
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_));
    ::close(fd);
#endif

    file_ = nullptr;
}

size_t FileStream::read(void* buffer, size_t size) {
    if (!file_) return 0;

#ifdef _WIN32
    DWORD bytes_read;
    if (ReadFile(static_cast<HANDLE>(file_), buffer, static_cast<DWORD>(size), &bytes_read, nullptr)) {
        if (bytes_read == 0) {
            eof_flag_ = true;
        }
        return bytes_read;
    }
    return 0;
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_));
    ssize_t result = ::read(fd, buffer, size);
    if (result == 0) {
        eof_flag_ = true;
    }
    return result >= 0 ? result : 0;
#endif
}

size_t FileStream::write(const void* buffer, size_t size) {
    if (!file_) return 0;

#ifdef _WIN32
    DWORD bytes_written;
    if (WriteFile(static_cast<HANDLE>(file_), buffer, static_cast<DWORD>(size), &bytes_written, nullptr)) {
        return bytes_written;
    }
    return 0;
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_));
    ssize_t result = ::write(fd, buffer, size);
    return result >= 0 ? result : 0;
#endif
}

void FileStream::flush() {
#ifdef _WIN32
    if (file_) {
        FlushFileBuffers(static_cast<HANDLE>(file_));
    }
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_));
    if (fd >= 0) {
        fsync(fd);
    }
#endif
}

void FileStream::seek(int64_t offset, int whence) {
    if (!file_) return;

#ifdef _WIN32
    DWORD method = FILE_BEGIN;
    if (whence == 1) method = FILE_CURRENT;
    else if (whence == 2) method = FILE_END;

    LARGE_INTEGER li;
    li.QuadPart = offset;
    SetFilePointerEx(static_cast<HANDLE>(file_), li, nullptr, method);
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_));
    lseek(fd, offset, whence);
#endif

    eof_flag_ = false;
}

int64_t FileStream::tell() const {
    if (!file_) return 0;

#ifdef _WIN32
    LARGE_INTEGER li = {0};
    LARGE_INTEGER result;
    SetFilePointerEx(static_cast<HANDLE>(file_), li, &result, FILE_CURRENT);
    return result.QuadPart;
#else
    int fd = static_cast<int>(reinterpret_cast<intptr_t>(file_));
    return lseek(fd, 0, SEEK_CUR);
#endif
}

bool FileStream::eof() const {
    return eof_flag_;
}

// BufferedStream实现
BufferedStream::BufferedStream(std::unique_ptr<StreamIO> base_stream, size_t buffer_size)
    : base_stream_(std::move(base_stream)), buffer_pos_(0), buffer_size_(0), writing_(false) {
    buffer_.resize(buffer_size);
}

BufferedStream::~BufferedStream() {
    close();
}

size_t BufferedStream::read(void* buffer, size_t size) {
    if (writing_) {
        flush_write_buffer();
        writing_ = false;
    }

    size_t total_read = 0;
    uint8_t* dest = static_cast<uint8_t*>(buffer);

    while (total_read < size) {
        if (buffer_pos_ >= buffer_size_) {
            fill_buffer();
            if (buffer_size_ == 0) {
                break;
            }
        }

        size_t available = buffer_size_ - buffer_pos_;
        size_t to_copy = std::min(available, size - total_read);
        std::memcpy(dest + total_read, buffer_.data() + buffer_pos_, to_copy);
        buffer_pos_ += to_copy;
        total_read += to_copy;
    }

    return total_read;
}

size_t BufferedStream::write(const void* buffer, size_t size) {
    if (!writing_) {
        buffer_pos_ = 0;
        buffer_size_ = 0;
        writing_ = true;
    }

    size_t total_written = 0;
    const uint8_t* src = static_cast<const uint8_t*>(buffer);

    while (total_written < size) {
        if (buffer_pos_ >= buffer_.size()) {
            flush_write_buffer();
        }

        size_t available = buffer_.size() - buffer_pos_;
        size_t to_copy = std::min(available, size - total_written);
        std::memcpy(buffer_.data() + buffer_pos_, src + total_written, to_copy);
        buffer_pos_ += to_copy;
        total_written += to_copy;
    }

    return total_written;
}

void BufferedStream::flush() {
    if (writing_) {
        flush_write_buffer();
    }
    if (base_stream_) {
        base_stream_->flush();
    }
}

void BufferedStream::seek(int64_t offset, int whence) {
    flush();
    buffer_pos_ = 0;
    buffer_size_ = 0;
    if (base_stream_) {
        base_stream_->seek(offset, whence);
    }
}

int64_t BufferedStream::tell() const {
    if (!base_stream_) return 0;
    int64_t pos = base_stream_->tell();
    if (writing_) {
        return pos + buffer_pos_;
    } else {
        return pos - (buffer_size_ - buffer_pos_);
    }
}

bool BufferedStream::eof() const {
    return base_stream_ && base_stream_->eof() && buffer_pos_ >= buffer_size_;
}

void BufferedStream::close() {
    flush();
    if (base_stream_) {
        base_stream_->close();
    }
}

void BufferedStream::set_buffer_size(size_t size) {
    flush();
    buffer_.resize(size);
    buffer_pos_ = 0;
    buffer_size_ = 0;
}

void BufferedStream::fill_buffer() {
    if (!base_stream_) return;
    buffer_size_ = base_stream_->read(buffer_.data(), buffer_.size());
    buffer_pos_ = 0;
}

void BufferedStream::flush_write_buffer() {
    if (!base_stream_ || buffer_pos_ == 0) return;
    base_stream_->write(buffer_.data(), buffer_pos_);
    buffer_pos_ = 0;
}

// MemoryStream实现
MemoryStream::MemoryStream() : position_(0) {
}

MemoryStream::MemoryStream(const std::vector<uint8_t>& data)
    : data_(data), position_(0) {
}

MemoryStream::MemoryStream(std::vector<uint8_t>&& data)
    : data_(std::move(data)), position_(0) {
}

MemoryStream::~MemoryStream() {
}

size_t MemoryStream::read(void* buffer, size_t size) {
    size_t available = data_.size() - position_;
    size_t to_read = std::min(size, available);
    std::memcpy(buffer, data_.data() + position_, to_read);
    position_ += to_read;
    return to_read;
}

size_t MemoryStream::write(const void* buffer, size_t size) {
    if (position_ + size > data_.size()) {
        data_.resize(position_ + size);
    }
    std::memcpy(data_.data() + position_, buffer, size);
    position_ += size;
    return size;
}

void MemoryStream::flush() {
    // No-op for memory stream
}

void MemoryStream::seek(int64_t offset, int whence) {
    if (whence == 0) {
        position_ = std::min(static_cast<size_t>(offset), data_.size());
    } else if (whence == 1) {
        position_ = std::min(position_ + offset, static_cast<int64_t>(data_.size()));
    } else if (whence == 2) {
        position_ = data_.size();
    }
}

int64_t MemoryStream::tell() const {
    return position_;
}

bool MemoryStream::eof() const {
    return position_ >= data_.size();
}

void MemoryStream::close() {
    // No-op for memory stream
}

void MemoryStream::clear() {
    data_.clear();
    position_ = 0;
}

void MemoryStream::reserve(size_t size) {
    data_.reserve(size);
}

// IOStats实现
void IOStats::reset() {
    bytes_read = 0;
    bytes_written = 0;
    read_operations = 0;
    write_operations = 0;
    seek_operations = 0;
    total_read_time = 0.0;
    total_write_time = 0.0;
}

double IOStats::read_throughput() const {
    return total_read_time > 0 ? bytes_read / total_read_time : 0.0;
}

double IOStats::write_throughput() const {
    return total_write_time > 0 ? bytes_written / total_write_time : 0.0;
}

// StatsStream实现
StatsStream::StatsStream(std::unique_ptr<StreamIO> base_stream)
    : base_stream_(std::move(base_stream)) {
    stats_.reset();
}

StatsStream::~StatsStream() {
    close();
}

size_t StatsStream::read(void* buffer, size_t size) {
    auto start = std::chrono::high_resolution_clock::now();
    size_t result = base_stream_->read(buffer, size);
    auto end = std::chrono::high_resolution_clock::now();

    stats_.bytes_read += result;
    stats_.read_operations++;
    stats_.total_read_time += std::chrono::duration<double>(end - start).count();

    return result;
}

size_t StatsStream::write(const void* buffer, size_t size) {
    auto start = std::chrono::high_resolution_clock::now();
    size_t result = base_stream_->write(buffer, size);
    auto end = std::chrono::high_resolution_clock::now();

    stats_.bytes_written += result;
    stats_.write_operations++;
    stats_.total_write_time += std::chrono::duration<double>(end - start).count();

    return result;
}

void StatsStream::flush() {
    base_stream_->flush();
}

void StatsStream::seek(int64_t offset, int whence) {
    stats_.seek_operations++;
    base_stream_->seek(offset, whence);
}

int64_t StatsStream::tell() const {
    return base_stream_->tell();
}

bool StatsStream::eof() const {
    return base_stream_->eof();
}

void StatsStream::close() {
    if (base_stream_) {
        base_stream_->close();
    }
}

} // namespace io
} // namespace hala
