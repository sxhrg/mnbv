#pragma once

#include <string>
#include <vector>
#include <memory>
#include <type_traits>
#include <cstring>
#include <stdexcept>

namespace hala {
namespace db {

// 序列化错误
class SerializationError : public std::runtime_error {
public:
    explicit SerializationError(const std::string& msg)
        : std::runtime_error(msg) {}
};

// 序列化缓冲区
class SerializationBuffer {
public:
    SerializationBuffer() : pos_(0) {}

    explicit SerializationBuffer(const std::vector<uint8_t>& data)
        : data_(data), pos_(0) {}

    // 写入基本类型
    template<typename T>
    typename std::enable_if<std::is_arithmetic<T>::value, void>::type
    write(const T& value) {
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&value);
        data_.insert(data_.end(), bytes, bytes + sizeof(T));
    }

    // 写入字符串
    void write(const std::string& str) {
        write<uint32_t>(static_cast<uint32_t>(str.size()));
        data_.insert(data_.end(), str.begin(), str.end());
    }

    // 写入字节数组
    void write(const std::vector<uint8_t>& bytes) {
        write<uint32_t>(static_cast<uint32_t>(bytes.size()));
        data_.insert(data_.end(), bytes.begin(), bytes.end());
    }

    // 写入原始字节
    void write_raw(const void* data, size_t size) {
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(data);
        data_.insert(data_.end(), bytes, bytes + size);
    }

    // 读取基本类型
    template<typename T>
    typename std::enable_if<std::is_arithmetic<T>::value, T>::type
    read() {
        if (pos_ + sizeof(T) > data_.size()) {
            throw SerializationError("Buffer underflow");
        }

        T value;
        std::memcpy(&value, &data_[pos_], sizeof(T));
        pos_ += sizeof(T);
        return value;
    }

    // 读取字符串
    std::string read_string() {
        uint32_t size = read<uint32_t>();
        if (pos_ + size > data_.size()) {
            throw SerializationError("Buffer underflow");
        }

        std::string str(reinterpret_cast<const char*>(&data_[pos_]), size);
        pos_ += size;
        return str;
    }

    // 读取字节数组
    std::vector<uint8_t> read_bytes() {
        uint32_t size = read<uint32_t>();
        if (pos_ + size > data_.size()) {
            throw SerializationError("Buffer underflow");
        }

        std::vector<uint8_t> bytes(data_.begin() + pos_, data_.begin() + pos_ + size);
        pos_ += size;
        return bytes;
    }

    // 读取原始字节
    void read_raw(void* dest, size_t size) {
        if (pos_ + size > data_.size()) {
            throw SerializationError("Buffer underflow");
        }

        std::memcpy(dest, &data_[pos_], size);
        pos_ += size;
    }

    const std::vector<uint8_t>& data() const { return data_; }
    size_t size() const { return data_.size(); }
    size_t position() const { return pos_; }
    void reset() { pos_ = 0; }
    void clear() { data_.clear(); pos_ = 0; }

private:
    std::vector<uint8_t> data_;
    size_t pos_;
};

// 可序列化接口
class ISerializable {
public:
    virtual ~ISerializable() = default;

    virtual void serialize(SerializationBuffer& buffer) const = 0;
    virtual void deserialize(SerializationBuffer& buffer) = 0;
    virtual uint32_t version() const = 0;
};

// 对象序列化器
class ObjectSerializer {
public:
    // 序列化对象
    template<typename T>
    static std::vector<uint8_t> serialize(const T& obj) {
        static_assert(std::is_base_of<ISerializable, T>::value,
                     "T must inherit from ISerializable");

        SerializationBuffer buffer;

        // 写入魔数和版本
        buffer.write<uint32_t>(MAGIC_NUMBER);
        buffer.write<uint32_t>(obj.version());

        // 序列化对象
        obj.serialize(buffer);

        return buffer.data();
    }

    // 反序列化对象
    template<typename T>
    static T deserialize(const std::vector<uint8_t>& data) {
        static_assert(std::is_base_of<ISerializable, T>::value,
                     "T must inherit from ISerializable");

        SerializationBuffer buffer(data);

        // 验证魔数
        uint32_t magic = buffer.read<uint32_t>();
        if (magic != MAGIC_NUMBER) {
            throw SerializationError("Invalid magic number");
        }

        // 读取版本
        uint32_t version = buffer.read<uint32_t>();

        // 反序列化对象
        T obj;
        obj.deserialize(buffer);

        return obj;
    }

    // 序列化到文件
    template<typename T>
    static bool serialize_to_file(const T& obj, const std::string& path) {
        try {
            auto data = serialize(obj);
            std::ofstream file(path, std::ios::binary);
            if (!file) {
                return false;
            }
            file.write(reinterpret_cast<const char*>(data.data()), data.size());
            return file.good();
        } catch (...) {
            return false;
        }
    }

    // 从文件反序列化
    template<typename T>
    static T deserialize_from_file(const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            throw SerializationError("Failed to open file");
        }

        file.seekg(0, std::ios::end);
        size_t size = file.tellg();
        file.seekg(0, std::ios::beg);

        std::vector<uint8_t> data(size);
        file.read(reinterpret_cast<char*>(data.data()), size);

        return deserialize<T>(data);
    }

private:
    static constexpr uint32_t MAGIC_NUMBER = 0x48414C41; // "HALA"
};

// 增量序列化支持
class DeltaSerializer {
public:
    // 计算差异
    static std::vector<uint8_t> compute_delta(
        const std::vector<uint8_t>& old_data,
        const std::vector<uint8_t>& new_data);

    // 应用差异
    static std::vector<uint8_t> apply_delta(
        const std::vector<uint8_t>& old_data,
        const std::vector<uint8_t>& delta);

    // 压缩数据
    static std::vector<uint8_t> compress(const std::vector<uint8_t>& data);

    // 解压数据
    static std::vector<uint8_t> decompress(const std::vector<uint8_t>& data);
};

} // namespace db
} // namespace hala
