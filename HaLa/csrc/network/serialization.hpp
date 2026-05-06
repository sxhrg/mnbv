#pragma once

#include <string>
#include <vector>
#include <memory>
#include <map>

namespace hala {
namespace network {

enum class SerializationFormat {
    JSON,
    BINARY,
    PROTOBUF,
    MESSAGEPACK
};

class Serializer {
public:
    virtual ~Serializer() = default;

    virtual std::string serialize(const void* data, size_t size) = 0;
    virtual void deserialize(const std::string& data, void* output, size_t size) = 0;

    virtual SerializationFormat getFormat() const = 0;
};

class JsonSerializer : public Serializer {
public:
    std::string serialize(const void* data, size_t size) override;
    void deserialize(const std::string& data, void* output, size_t size) override;

    SerializationFormat getFormat() const override { return SerializationFormat::JSON; }

    template<typename T>
    std::string serializeValue(const T& value);

    template<typename T>
    T deserializeValue(const std::string& data);
};

class BinarySerializer : public Serializer {
public:
    std::string serialize(const void* data, size_t size) override;
    void deserialize(const std::string& data, void* output, size_t size) override;

    SerializationFormat getFormat() const override { return SerializationFormat::BINARY; }
};

class MessagePackSerializer : public Serializer {
public:
    std::string serialize(const void* data, size_t size) override;
    void deserialize(const std::string& data, void* output, size_t size) override;

    SerializationFormat getFormat() const override { return SerializationFormat::MESSAGEPACK; }
};

class SerializerFactory {
public:
    static std::unique_ptr<Serializer> create(SerializationFormat format);
};

struct Message {
    uint32_t id;
    uint32_t type;
    std::string payload;
    std::map<std::string, std::string> headers;

    std::string serialize(SerializationFormat format = SerializationFormat::BINARY) const;
    static Message deserialize(const std::string& data, SerializationFormat format = SerializationFormat::BINARY);
};

class MessageCodec {
public:
    static std::string encode(const Message& msg);
    static Message decode(const std::string& data);

    static void setFormat(SerializationFormat format) { format_ = format; }
    static SerializationFormat getFormat() { return format_; }

private:
    static SerializationFormat format_;
};

} // namespace network
} // namespace hala
