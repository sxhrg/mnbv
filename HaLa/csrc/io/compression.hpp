#pragma once

#include "io_base.hpp"

namespace hala {
namespace io {

// 压缩接口
class Compressor {
public:
    virtual ~Compressor() = default;

    virtual bool compress(const void* input, size_t input_size,
                         void* output, size_t& output_size) = 0;

    virtual bool decompress(const void* input, size_t input_size,
                           void* output, size_t& output_size) = 0;

    virtual size_t max_compressed_size(size_t input_size) const = 0;
    virtual CompressionType type() const = 0;
};

// GZIP压缩器
class GZIPCompressor : public Compressor {
public:
    explicit GZIPCompressor(int level = 6);
    ~GZIPCompressor() override;

    bool compress(const void* input, size_t input_size,
                 void* output, size_t& output_size) override;

    bool decompress(const void* input, size_t input_size,
                   void* output, size_t& output_size) override;

    size_t max_compressed_size(size_t input_size) const override;
    CompressionType type() const override { return CompressionType::GZIP; }

    void set_level(int level) { level_ = level; }
    int get_level() const { return level_; }

private:
    int level_;
};

// ZSTD压缩器
class ZSTDCompressor : public Compressor {
public:
    explicit ZSTDCompressor(int level = 3);
    ~ZSTDCompressor() override;

    bool compress(const void* input, size_t input_size,
                 void* output, size_t& output_size) override;

    bool decompress(const void* input, size_t input_size,
                   void* output, size_t& output_size) override;

    size_t max_compressed_size(size_t input_size) const override;
    CompressionType type() const override { return CompressionType::ZSTD; }

    void set_level(int level) { level_ = level; }
    int get_level() const { return level_; }

private:
    int level_;
    void* cctx_;
    void* dctx_;
};

// LZ4压缩器
class LZ4Compressor : public Compressor {
public:
    explicit LZ4Compressor(int level = 1);
    ~LZ4Compressor() override;

    bool compress(const void* input, size_t input_size,
                 void* output, size_t& output_size) override;

    bool decompress(const void* input, size_t input_size,
                   void* output, size_t& output_size) override;

    size_t max_compressed_size(size_t input_size) const override;
    CompressionType type() const override { return CompressionType::LZ4; }

    void set_level(int level) { level_ = level; }
    int get_level() const { return level_; }

private:
    int level_;
};

// 压缩工厂
class CompressionFactory {
public:
    static std::unique_ptr<Compressor> create(CompressionType type, int level = -1);
};

// 压缩流
class CompressedStream : public StreamIO {
public:
    CompressedStream(std::unique_ptr<StreamIO> base_stream,
                    std::unique_ptr<Compressor> compressor);
    ~CompressedStream() override;

    size_t read(void* buffer, size_t size) override;
    size_t write(const void* buffer, size_t size) override;
    void flush() override;
    void seek(int64_t offset, int whence = 0) override;
    int64_t tell() const override;
    bool eof() const override;
    void close() override;

private:
    std::unique_ptr<StreamIO> base_stream_;
    std::unique_ptr<Compressor> compressor_;
    std::vector<uint8_t> compress_buffer_;
    std::vector<uint8_t> decompress_buffer_;
    size_t buffer_pos_;
    size_t buffer_size_;
};

// 压缩文件读取器
class CompressedFileReader {
public:
    CompressedFileReader();
    ~CompressedFileReader();

    bool open(const std::string& filename, CompressionType type = CompressionType::GZIP);
    void close();

    size_t read(void* buffer, size_t size);
    bool eof() const;

private:
    std::unique_ptr<StreamIO> stream_;
    std::unique_ptr<Compressor> compressor_;
    std::vector<uint8_t> internal_buffer_;
};

// 压缩文件写入器
class CompressedFileWriter {
public:
    CompressedFileWriter();
    ~CompressedFileWriter();

    bool open(const std::string& filename, CompressionType type = CompressionType::GZIP, int level = 6);
    void close();

    size_t write(const void* buffer, size_t size);
    void flush();

private:
    std::unique_ptr<StreamIO> stream_;
    std::unique_ptr<Compressor> compressor_;
    std::vector<uint8_t> internal_buffer_;
};

} // namespace io
} // namespace hala
