#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <cstdint>
#include <stdexcept>

namespace hala {
namespace io {

// I/O错误类型
class IOError : public std::runtime_error {
public:
    explicit IOError(const std::string& msg) : std::runtime_error(msg)
};

// 压缩类型
enum class CompressionType {
    NONE,
    GZIP,
    ZSTD,
    LZ4
};

// I/O模式
enum class IOMode {
    READ,
    WRITE,
    APPEND,
    READ_WRITE
};

// 缓冲策略
enum class BufferStrategy {
    NO_BUFFER,
    LINE_BUFFER,
    FULL_BUFFER,
    CUSTOM
};

// 数据类型枚举
enum class DataType {
    INT8, INT16, INT32, INT64,
    UINT8, UINT16, UINT32, UINT64,
    FLOAT32, FLOAT64,
    COMPLEX64, COMPLEX128,
    STRING, BOOL
};

// 缓冲区管理器
class BufferManager {
public:
    BufferManager(size_t buffer_size = 8192);
    ~BufferManager();

    void* allocate(size_t size);
    void deallocate(void* ptr);
    void resize(size_t new_size);
    void clear();

    size_t capacity() const { return buffer_size_; }
    size_t used() const { return used_size_; }

private:
    size_t buffer_size_;
    size_t used_size_;
    std::vector<uint8_t> buffer_;
};

// 流式I/O接口基类
class StreamIO {
public:
    virtual ~StreamIO() = default;

    virtual size_t read(void* buffer, size_t size) = 0;
    virtual size_t write(const void* buffer, size_t size) = 0;
    virtual void flush() = 0;
    virtual void seek(int64_t offset, int whence = 0) = 0;
    virtual int64_t tell() const = 0;
    virtual bool eof() const = 0;
    virtual void close() = 0;
};

// 异步I/O回调
using AsyncCallback = std::function<void(bool success, size_t bytes_transferred, const std::string& error)>;

// 异步I/O接口
class AsyncIO {
public:
    virtual ~AsyncIO() = default;

    virtual void async_read(void* buffer, size_t size, AsyncCallback callback) = 0;
    virtual void async_write(const void* buffer, size_t size, AsyncCallback callback) = 0;
    virtual void wait_all() = 0;
    virtual void cancel_all() = 0;
};

// 内存映射文件
class MemoryMappedFile {
public:
    MemoryMappedFile();
    ~MemoryMappedFile();

    bool open(const std::string& filename, IOMode mode, size_t size = 0);
    void close();

    void* data() { return data_; }
    const void* data() const { return data_; }
    size_t size() const { return size_; }

    bool is_open() const { return data_ != nullptr; }
    void sync();

private:
    void* data_;
    size_t size_;
    void* handle_;
    IOMode mode_;
};

// 分块处理器
class ChunkProcessor {
public:
    using ChunkCallback = std::function<bool(const void* data, size_t size, size_t chunk_index)>;

    ChunkProcessor(size_t chunk_size = 1024 * 1024);

    void process_file(const std::string& filename, ChunkCallback callback);
    void set_chunk_size(size_t size) { chunk_size_ = size; }
    size_t get_chunk_size() const { return chunk_size_; }

private:
    size_t chunk_size_;
};

// 数据类型工具
class DataTypeUtils {
public:
    static size_t size_of(DataType type);
    static std::string to_string(DataType type);
    static DataType from_string(const std::string& str);
    static bool is_integer(DataType type);
    static bool is_floating(DataType type);
    static bool is_complex(DataType type);
};

} // namespace io
} // namespace hala
