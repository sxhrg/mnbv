#pragma once

#include "io_base.hpp"
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <future>

namespace hala {
namespace io {

// 异步I/O请求
struct AsyncIORequest {
    enum class Type {
        READ,
        WRITE
    };

    Type type;
    void* buffer;
    size_t size;
    int64_t offset;
    AsyncCallback callback;
    std::promise<size_t> promise;
};

// 异步文件I/O实现
class AsyncFileIO : public AsyncIO {
public:
    explicit AsyncFileIO(const std::string& filename, IOMode mode);
    ~AsyncFileIO() override;

    void async_read(void* buffer, size_t size, AsyncCallback callback) override;
    void async_write(const void* buffer, size_t size, AsyncCallback callback) override;
    void wait_all() override;
    void cancel_all() override;

    // 带偏移的异步读写
    void async_read_at(void* buffer, size_t size, int64_t offset, AsyncCallback callback);
    void async_write_at(const void* buffer, size_t size, int64_t offset, AsyncCallback callback);

    bool is_open() const { return file_handle_ != nullptr; }

private:
    void worker_thread();
    void process_request(AsyncIORequest& request);

    std::string filename_;
    IOMode mode_;
    void* file_handle_;

    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<AsyncIORequest> request_queue_;
    bool stop_;
    int64_t current_offset_;
};

// 异步I/O池
class AsyncIOPool {
public:
    explicit AsyncIOPool(size_t num_threads = 4);
    ~AsyncIOPool();

    std::future<size_t> submit_read(const std::string& filename,
                                    void* buffer, size_t size, int64_t offset = 0);

    std::future<size_t> submit_write(const std::string& filename,
                                     const void* buffer, size_t size, int64_t offset = 0);

    void wait_all();
    void shutdown();

    size_t num_threads() const { return workers_.size(); }
    size_t pending_requests() const;

private:
    void worker_thread();

    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<std::function<void()>> tasks_;
    bool stop_;
};

// 文件流实现
class FileStream : public StreamIO {
public:
    FileStream();
    ~FileStream() override;

    bool open(const std::string& filename, IOMode mode);
    void close() override;

    size_t read(void* buffer, size_t size) override;
    size_t write(const void* buffer, size_t size) override;
    void flush() override;
    void seek(int64_t offset, int whence = 0) override;
    int64_t tell() const override;
    bool eof() const override;

    bool is_open() const { return file_ != nullptr; }

private:
    void* file_;
    IOMode mode_;
    bool eof_flag_;
};

// 缓冲流
class BufferedStream : public StreamIO {
public:
    BufferedStream(std::unique_ptr<StreamIO> base_stream, size_t buffer_size = 8192);
    ~BufferedStream() override;

    size_t read(void* buffer, size_t size) override;
    size_t write(const void* buffer, size_t size) override;
    void flush() override;
    void seek(int64_t offset, int whence = 0) override;
    int64_t tell() const override;
    bool eof() const override;
    void close() override;

    void set_buffer_size(size_t size);
    size_t get_buffer_size() const { return buffer_.size(); }

private:
    void fill_buffer();
    void flush_write_buffer();

    std::unique_ptr<StreamIO> base_stream_;
    std::vector<uint8_t> buffer_;
    size_t buffer_pos_;
    size_t buffer_size_;
    bool writing_;
};

// 内存流
class MemoryStream : public StreamIO {
public:
    MemoryStream();
    explicit MemoryStream(const std::vector<uint8_t>& data);
    explicit MemoryStream(std::vector<uint8_t>&& data);
    ~MemoryStream() override;

    size_t read(void* buffer, size_t size) override;
    size_t write(const void* buffer, size_t size) override;
    void flush() override;
    void seek(int64_t offset, int whence = 0) override;
    int64_t tell() const override;
    bool eof() const override;
    void close() override;

    const std::vector<uint8_t>& data() const { return data_; }
    std::vector<uint8_t>& data() { return data_; }

    void clear();
    void reserve(size_t size);

private:
    std::vector<uint8_t> data_;
    size_t position_;
};

// 多路复用I/O
class MultiplexedIO {
public:
    MultiplexedIO();
    ~MultiplexedIO();

    // 添加文件描述符
    bool add_stream(int fd, uint32_t events);
    bool remove_stream(int fd);
    bool modify_stream(int fd, uint32_t events);

    // 等待事件
    struct Event {
        int fd;
        uint32_t events;
        void* user_data;
    };

    int wait(Event* events, int max_events, int timeout_ms = -1);

    // 事件类型
    static constexpr uint32_t EVENT_READ = 0x01;
    static constexpr uint32_t EVENT_WRITE = 0x02;
    static constexpr uint32_t EVENT_ERROR = 0x04;

private:
    void* epoll_fd_;  // Linux: epoll, Windows: IOCP
    std::map<int, void*> streams_;
};

// 零拷贝I/O
class ZeroCopyIO {
public:
    // sendfile系统调用封装
    static ssize_t send_file(int out_fd, int in_fd, off_t offset, size_t count);

    // splice系统调用封装
    static ssize_t splice(int fd_in, int fd_out, size_t len);

    // 直接I/O（绕过页缓存）
    static bool enable_direct_io(int fd);
    static bool disable_direct_io(int fd);
};

// I/O统计
struct IOStats {
    uint64_t bytes_read;
    uint64_t bytes_written;
    uint64_t read_operations;
    uint64_t write_operations;
    uint64_t seek_operations;
    double total_read_time;
    double total_write_time;

    void reset();
    double read_throughput() const;
    double write_throughput() const;
};

// 带统计的流包装器
class StatsStream : public StreamIO {
public:
    explicit StatsStream(std::unique_ptr<StreamIO> base_stream);
    ~StatsStream() override;

    size_t read(void* buffer, size_t size) override;
    size_t write(const void* buffer, size_t size) override;
    void flush() override;
    void seek(int64_t offset, int whence = 0) override;
    int64_t tell() const override;
    bool eof() const override;
    void close() override;

    const IOStats& get_stats() const { return stats_; }
    void reset_stats() { stats_.reset(); }

private:
    std::unique_ptr<StreamIO> base_stream_;
    IOStats stats_;
};

} // namespace io
} // namespace hala
