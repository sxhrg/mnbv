#include "serialization.hpp"
#include <algorithm>
#include <zlib.h>

namespace hala {
namespace db {

std::vector<uint8_t> DeltaSerializer::compute_delta(
    const std::vector<uint8_t>& old_data,
    const std::vector<uint8_t>& new_data) {

    SerializationBuffer buffer;

    // 写入新数据大小
    buffer.write<uint32_t>(static_cast<uint32_t>(new_data.size()));

    // 简单的差异算法：记录不同的字节位置和值
    size_t min_size = std::min(old_data.size(), new_data.size());
    std::vector<std::pair<uint32_t, uint8_t>> changes;

    for (size_t i = 0; i < min_size; ++i) {
        if (old_data[i] != new_data[i]) {
            changes.emplace_back(static_cast<uint32_t>(i), new_data[i]);
        }
    }

    // 如果新数据更长，添加额外的字节
    for (size_t i = min_size; i < new_data.size(); ++i) {
        changes.emplace_back(static_cast<uint32_t>(i), new_data[i]);
    }

    // 写入变化数量
    buffer.write<uint32_t>(static_cast<uint32_t>(changes.size()));

    // 写入每个变化
    for (const auto& [pos, value] : changes) {
        buffer.write<uint32_t>(pos);
        buffer.write<uint8_t>(value);
    }

    return buffer.data();
}

std::vector<uint8_t> DeltaSerializer::apply_delta(
    const std::vector<uint8_t>& old_data,
    const std::vector<uint8_t>& delta) {

    SerializationBuffer buffer(delta);

    // 读取新数据大小
    uint32_t new_size = buffer.read<uint32_t>();
    std::vector<uint8_t> new_data = old_data;
    new_data.resize(new_size);

    // 读取变化数量
    uint32_t change_count = buffer.read<uint32_t>();

    // 应用每个变化
    for (uint32_t i = 0; i < change_count; ++i) {
        uint32_t pos = buffer.read<uint32_t>();
        uint8_t value = buffer.read<uint8_t>();

        if (pos < new_data.size()) {
            new_data[pos] = value;
        }
    }

    return new_data;
}

std::vector<uint8_t> DeltaSerializer::compress(const std::vector<uint8_t>& data) {
    if (data.empty()) {
        return {};
    }

    uLongf compressed_size = compressBound(data.size());
    std::vector<uint8_t> compressed(compressed_size + sizeof(uint32_t));

    // 存储原始大小
    uint32_t original_size = static_cast<uint32_t>(data.size());
    std::memcpy(compressed.data(), &original_size, sizeof(uint32_t));

    // 压缩数据
    int result = compress2(
        compressed.data() + sizeof(uint32_t),
        &compressed_size,
        data.data(),
        data.size(),
        Z_DEFAULT_COMPRESSION
    );

    if (result != Z_OK) {
        throw SerializationError("Compression failed");
    }

    compressed.resize(compressed_size + sizeof(uint32_t));
    return compressed;
}

std::vector<uint8_t> DeltaSerializer::decompress(const std::vector<uint8_t>& data) {
    if (data.size() < sizeof(uint32_t)) {
        throw SerializationError("Invalid compressed data");
    }

    // 读取原始大小
    uint32_t original_size;
    std::memcpy(&original_size, data.data(), sizeof(uint32_t));

    std::vector<uint8_t> decompressed(original_size);
    uLongf decompressed_size = original_size;

    // 解压数据
    int result = uncompress(
        decompressed.data(),
        &decompressed_size,
        data.data() + sizeof(uint32_t),
        data.size() - sizeof(uint32_t)
    );

    if (result != Z_OK) {
        throw SerializationError("Decompression failed");
    }

    return decompressed;
}

} // namespace db
} // namespace hala
