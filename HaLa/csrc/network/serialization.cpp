#include "serialization.hpp"
#include <cstring>
#include <sstream>
#include <stdexcept>

namespace hala {
namespace network {

std::string JsonSerializer::serialize(const void* data, size_t size) {
    // Simple JSON serialization (in production, use a proper JSON library)
    std::ostringstream oss;
    oss << "{\"data\":\"";
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
        oss << static_cast<int>(bytes[i]);
        if (i < size - 1) oss << ",";
    }
    oss << "\"}";
    return oss.str();
}

void JsonSerializer::deserialize(const std::string& data, void* output, size_t size) {
    // Simple JSON deserialization (in production, use a proper JSON library)
    // This is a placeholder implementation
    std::memset(output, 0, size);
}

std::string BinarySerializer::serialize(const void* data, size_t size) {
    return std::string(static_cast<const char*>(data), size);
}

void BinarySerializer::deserialize(const std::string& data, void* output, size_t size) {
    if (data.size() < size) {
        throw std::runtime_error("Insufficient data for deserialization");
    }
    std::memcpy(output, data.data(), size);
}

std::string MessagePackSerializer::serialize(const void* data, size_t size) {
    // MessagePack serialization (in production, use msgpack-c library)
    // This is a simplified implementation
    std::string result;
    result.push_back(0xc4); // bin8 format
    result.push_back(static_cast<uint8_t>(size));
    result.append(static_cast<const char*>(data), size);
    return result;
}

void MessagePackSerializer::deserialize(const std::string& data, void* output, size_t size) {
    // MessagePack deserialization (in production, use msgpack-c library)
    if (data.size() < 2 || data[0] != 0xc4) {
        throw std::runtime_error("Invalid MessagePack format");
    }
    size_t payload_size = static_cast<uint8_t>(data[1]);
    if (payload_size > size || data.size() < 2 + payload_size) {
        throw std::runtime_error("Invalid MessagePack data size");
    }
    std::memcpy(output, data.data() + 2, payload_size);
}

std::unique_ptr<Serializer> SerializerFactory::create(SerializationFormat format) {
    switch (format) {
        case SerializationFormat::JSON:
            return std::make_unique<JsonSerializer>();
        case SerializationFormat::BINARY:
            return std::make_unique<BinarySerializer>();
        case SerializationFormat::MESSAGEPACK:
            return std::make_unique<MessagePackSerializer>();
        default:
            return std::make_unique<BinarySerializer>();
    }
}

std::string Message::serialize(SerializationFormat format) const {
    auto serializer = SerializerFactory::create(format);

    std::ostringstream oss;
    oss << id << "|" << type << "|";

    for (const auto& [key, value] : headers) {
        oss << key << ":" << value << ";";
    }
    oss << "|" << payload;

    std::string data = oss.str();
    return serializer->serialize(data.data(), data.size());
}

Message Message::deserialize(const std::string& data, SerializationFormat format) {
    auto serializer = SerializerFactory::create(format);

    std::vector<char> buffer(data.size() * 2);
    serializer->deserialize(data, buffer.data(), buffer.size());

    Message msg;
    std::string str(buffer.data());
    std::istringstream iss(str);

    std::string token;
    std::getline(iss, token, '|');
    msg.id = std::stoul(token);

    std::getline(iss, token, '|');
    msg.type = std::stoul(token);

    std::getline(iss, token, '|');
    std::istringstream header_stream(token);
    std::string header_pair;
    while (std::getline(header_stream, header_pair, ';')) {
        if (!header_pair.empty()) {
            size_t colon = header_pair.find(':');
            if (colon != std::string::npos) {
                std::string key = header_pair.substr(0, colon);
                std::string value = header_pair.substr(colon + 1);
                msg.headers[key] = value;
            }
        }
    }

    std::getline(iss, msg.payload);

    return msg;
}

SerializationFormat MessageCodec::format_ = SerializationFormat::BINARY;

std::string MessageCodec::encode(const Message& msg) {
    return msg.serialize(format_);
}

Message MessageCodec::decode(const std::string& data) {
    return Message::deserialize(data, format_);
}

} // namespace network
} // namespace hala
