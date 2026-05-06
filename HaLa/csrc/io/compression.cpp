#include "compression.hpp"
#include <cstring>
#include <algorithm>

// 注意：这是压缩接口的框架实现
// 实际使用需要链接相应的压缩库：
// - GZIP: zlib
// - ZSTD: libzstd
// - LZ4: liblz4

namespace hala {
namespace io {

// GZIPCompressor实现
GZIPCompressor::GZIPCompressor(int level) : level_(level) {
    if (level_ < 0 || level_ > 9) {
        level_ = 6;
    }
}

GZIPCompressor::~GZIPCompressor() {
}

bool GZIPCompressor::compress(const void* input, size_t input_size,
                              void* output, size_t& output_size) {
    // 实际实现需要使用zlib：
    // z_stream stream;
    // stream.zalloc = Z_NULL;
    // stream.zfree = Z_NULL;
    // stream.opaque = Z_NULL;
    // deflateInit2(&stream, level_, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY);
    // stream.next_in = (Bytef*)input;
    // stream.avail_in = input_size;
    // stream.next_out = (Bytef*)output;
    // stream.avail_out = output_size;
    // deflate(&stream, Z_FINISH);
    // output_size = stream.total_out;
    // deflateEnd(&stream);

    // 框架实现
    if (output_size < input_size) {
        return false;
    }
    std::memcpy(output, input, input_size);
    output_size = input_size;
    return true;
}

bool GZIPCompressor::decompress(const void* input, size_t input_size,
                                void* output, size_t& output_size) {
    // 实际实现需要使用zlib：
    // z_stream stream;
    // stream.zalloc = Z_NULL;
    // stream.zfree = Z_NULL;
    // stream.opaque = Z_NULL;
    // inflateInit2(&stream, 15 + 16);
    // stream.next_in = (Bytef*)input;
    // stream.avail_in = input_size;
    // stream.next_out = (Bytef*)output;
    // stream.avail_out = output_size;
    // inflate(&stream, Z_FINISH);
    // output_size = stream.total_out;
    // inflateEnd(&stream);

    // 框架实现
    if (output_size < input_size) {
        return false;
    }
    std::memcpy(output, input, input_size);
    output_size = input_size;
    return true;
}

size_t GZIPCompressor::max_compressed_size(size_t input_size) const {
    // zlib的compressBound函数
    return input_size + (input_size >> 12) + (input_size >> 14) + (input_size >> 25) + 13;
}

// ZSTDCompressor实现
ZSTDCompressor::ZSTDCompressor(int level)
    : level_(level), cctx_(nullptr), dctx_(nullptr) {
    if (level_ < 1 || level_ > 22) {
        level_ = 3;
    }

    // 实际实现：
    // cctx_ = ZSTD_createCCtx();
    // dctx_ = ZSTD_createDCtx();
}

ZSTDCompressor::~ZSTDCompressor() {
    // 实际实现：
    // if (cctx_) ZSTD_freeCCtx((ZSTD_CCtx*)cctx_);
    // if (dctx_) ZSTD_freeDCtx((ZSTD_DCtx*)dctx_);
}

bool ZSTDCompressor::compress(const void* input, size_t input_size,
                              void* output, size_t& output_size) {
    // 实际实现：
    // size_t result = ZSTD_compressCCtx((ZSTD_CCtx*)cctx_,
    //                                   output, output_size,
    //                                   input, input_size, level_);
    // if (ZSTD_isError(result)) {
    //     return false;
    // }
    // output_size = result;
    // return true;

    // 框架实现
    if (output_size < input_size) {
        return false;
    }
    std::memcpy(output, input, input_size);
    output_size = input_size;
    return true;
}

bool ZSTDCompressor::decompress(const void* input, size_t input_size,
                                void* output, size_t& output_size) {
    // 实际实现：
    // size_t result = ZSTD_decompressDCtx((ZSTD_DCtx*)dctx_,
    //                                     output, output_size,
    //                                     input, input_size);
    // if (ZSTD_isError(result)) {
    //     return false;
    // }
    // output_size = result;
    // return true;

    // 框架实现
    if (output_size < input_size) {
        return false;
    }
    std::memcpy(output, input, input_size);
    output_size = input_size;
    return true;
}

size_t ZSTDCompressor::max_compressed_size(size_t input_size) const {
    // 实际实现：return ZSTD_compressBound(input_size);
    return input_size + (input_size >> 8) + 64;
}

// LZ4Compressor实现
LZ4Compressor::LZ4Compressor(int level) : level_(level) {
    if (level_ < 1 || level_ > 12) {
        level_ = 1;
    }
}

LZ4Compressor::~LZ4Compressor() {
}

bool LZ4Compressor::compress(const void* input, size_t input_size,
                             void* output, size_t& output_size) {
    // 实际实现：
    // int result;
    // if (level_ == 1) {
    //     result = LZ4_compress_default((const char*)input, (char*)output,
    //                                   input_size, output_size);
    // } else {
    //     result = LZ4_compress_HC((const char*)input, (char*)output,
    //                              input_size, output_size, level_);
    // }
    // if (result <= 0) {
    //     return false;
    // }
    // output_size = result;
    // return true;

    // 框架实现
    if (output_size < input_size) {
        return false;
    }
    std::memcpy(output, input, input_size);
    output_size = input_size;
    return true;
}

bool LZ4Compressor::decompress(const void* input, size_t input_size,
                               void* output, size_t& output_size) {
    // 实际实现：
    // int result = LZ4_decompress_safe((const char*)input, (char*)output,
    //                                  input_size, output_size);
    // if (result < 0) {
    //     return false;
    // }
    // output_size = result;
    // return true;

    // 框架实现
    if (output_size < input_size) {
        return false;
    }
    std::memcpy(output, input, input_size);
    output_size = input_size;
    return true;
}

size_t LZ4Compressor::max_compressed_size(size_t input_size) const {
    // 实际实现：return LZ4_compressBound(input_size);
    return input_size + (input_size / 255) + 16;
}

// CompressionFactory实现
std::unique_ptr<Compressor> CompressionFactory::create(CompressionType type, int level) {
    switch (type) {
        case CompressionType::GZIP:
            return std::make_unique<GZIPCompressor>(level >= 0 ? level : 6);
        case CompressionType::ZSTD:
            return std::make_unique<ZSTDCompressor>(level >= 0 ? level : 3);
        case CompressionType::LZ4:
            return std::make_unique<LZ4Compressor>(level >= 0 ? level : 1);
        default:
            return nullptr;
    }
}

// CompressedStream实现
CompressedStream::CompressedStream(std::unique_ptr<StreamIO> base_stream,
                                   std::unique_ptr<Compressor> compressor)
    : base_stream_(std::move(base_stream)),
      compressor_(std::move(compressor)),
      buffer_pos_(0),
      buffer_size_(0) {
    compress_buffer_.resize(64 * 1024);
    decompress_buffer_.resize(64 * 1024);
}

CompressedStream::~CompressedStream() {
    close();
}

size_t CompressedStream::read(void* buffer, size_t size) {
    if (!base_stream_) {
        return 0;
    }

    // 简化实现
    return base_stream_->read(buffer, size);
}

size_t CompressedStream::write(const void* buffer, size_t size) {
    if (!base_stream_ || !compressor_) {
        return 0;
    }

    // 压缩数据
    size_t compressed_size = compress_buffer_.size();
    if (!compressor_->compress(buffer, size, compress_buffer_.data(), compressed_size)) {
        return 0;
    }

    // 写入压缩数据
    return base_stream_->write(compress_buffer_.data(), compressed_size);
}

void CompressedStream::flush() {
    if (base_stream_) {
        base_stream_->flush();
    }
}

void CompressedStream::seek(int64_t offset, int whence) {
    if (base_stream_) {
        base_stream_->seek(offset, whence);
    }
}

int64_t CompressedStream::tell() const {
    return base_stream_ ? base_stream_->tell() : 0;
}

bool CompressedStream::eof() const {
    return base_stream_ ? base_stream_->eof() : true;
}

void CompressedStream::close() {
    if (base_stream_) {
        base_stream_->close();
    }
}

// CompressedFileReader实现
CompressedFileReader::CompressedFileReader() {
}

CompressedFileReader::~CompressedFileReader() {
    close();
}

bool CompressedFileReader::open(const std::string& filename, CompressionType type) {
    compressor_ = CompressionFactory::create(type);
    if (!compressor_) {
        return false;
    }

    // 实际实现需要打开文件流
    internal_buffer_.resize(64 * 1024);
    return true;
}

void CompressedFileReader::close() {
    if (stream_) {
        stream_->close();
    }
}

size_t CompressedFileReader::read(void* buffer, size_t size) {
    if (!stream_ || !compressor_) {
        return 0;
    }

    // 读取压缩数据并解压
    size_t compressed_size = stream_->read(internal_buffer_.data(), internal_buffer_.size());
    if (compressed_size == 0) {
        return 0;
    }

    size_t decompressed_size = size;
    if (!compressor_->decompress(internal_buffer_.data(), compressed_size, buffer, decompressed_size)) {
        return 0;
    }

    return decompressed_size;
}

bool CompressedFileReader::eof() const {
    return stream_ ? stream_->eof() : true;
}

// CompressedFileWriter实现
CompressedFileWriter::CompressedFileWriter() {
}

CompressedFileWriter::~CompressedFileWriter() {
    close();
}

bool CompressedFileWriter::open(const std::string& filename, CompressionType type, int level) {
    compressor_ = CompressionFactory::create(type, level);
    if (!compressor_) {
        return false;
    }

    // 实际实现需要打开文件流
    internal_buffer_.resize(64 * 1024);
    return true;
}

void CompressedFileWriter::close() {
    if (stream_) {
        flush();
        stream_->close();
    }
}

size_t CompressedFileWriter::write(const void* buffer, size_t size) {
    if (!stream_ || !compressor_) {
        return 0;
    }

    // 压缩数据
    size_t compressed_size = internal_buffer_.size();
    if (!compressor_->compress(buffer, size, internal_buffer_.data(), compressed_size)) {
        return 0;
    }

    // 写入压缩数据
    return stream_->write(internal_buffer_.data(), compressed_size);
}

void CompressedFileWriter::flush() {
    if (stream_) {
        stream_->flush();
    }
}

} // namespace io
} // namespace hala
