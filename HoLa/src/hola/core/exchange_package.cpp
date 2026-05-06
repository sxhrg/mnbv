// hola/core/exchange_package.cpp - simple binary asset package
#include "hola/core/exchange_package.h"

#include "hola/core/path_utils.h"

#include <cstring>
#include <fstream>

namespace hola::media {

namespace {

constexpr char kDomain[] = "media.exchange_package";
constexpr u32 kLegacyFormatVersion = 1;
constexpr u32 kFormatVersion = 2;
constexpr char kMagic[4] = {'H', 'P', 'K', 'G'};
constexpr u64 kFNVOffsetBasis = 14695981039346656037ULL;
constexpr u64 kFNVPrime = 1099511628211ULL;

u64 fnv1a64_update(u64 hash, const void* data, size_t size) {
    const auto* bytes = static_cast<const u8*>(data);
    for (size_t i = 0; i < size; ++i) {
        hash ^= static_cast<u64>(bytes[i]);
        hash *= kFNVPrime;
    }
    return hash;
}

template <typename T>
void hash_pod(u64& hash, const T& value) {
    hash = fnv1a64_update(hash, &value, sizeof(T));
}

template <typename T>
void write_pod(std::ofstream& output, const T& value) {
    output.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <typename T>
bool read_pod(std::ifstream& input, T& value) {
    input.read(reinterpret_cast<char*>(&value), sizeof(T));
    return static_cast<bool>(input);
}

Result<void> write_string(std::ofstream& output, std::string_view value, u64* checksum = nullptr) {
    const auto size = static_cast<u32>(value.size());
    write_pod(output, size);
    if (checksum) {
        hash_pod(*checksum, size);
    }
    if (size > 0) {
        output.write(value.data(), static_cast<std::streamsize>(size));
        if (checksum) {
            *checksum = fnv1a64_update(*checksum, value.data(), value.size());
        }
    }
    if (!output) {
        return Status::io_error("failed to write string field", kDomain);
    }
    return {};
}

Result<std::string> read_string(std::ifstream& input, u64* checksum = nullptr) {
    u32 size = 0;
    if (!read_pod(input, size)) {
        return Status::parse_error("failed to read string length", kDomain);
    }
    if (checksum) {
        hash_pod(*checksum, size);
    }

    std::string value(static_cast<size_t>(size), '\0');
    if (size > 0) {
        input.read(value.data(), static_cast<std::streamsize>(size));
        if (!input) {
            return Status::parse_error("failed to read string payload", kDomain);
        }
        if (checksum) {
            *checksum = fnv1a64_update(*checksum, value.data(), value.size());
        }
    }
    return value;
}

} // namespace

Result<void> ExchangePackage::add_asset(const StableId& asset_id,
                                        std::string name,
                                        std::span<const u8> data) {
    if (asset_id.is_nil()) {
        return Status::invalid_argument("asset id must not be nil", kDomain);
    }
    if (name.empty()) {
        return Status::invalid_argument("asset name must not be empty", kDomain);
    }
    for (const auto& asset : assets_) {
        if (asset.id == asset_id) {
            return Status::already_exists("asset id already exists", kDomain);
        }
    }

    AssetRecord asset;
    asset.id = asset_id;
    asset.name = std::move(name);
    asset.data.assign(data.begin(), data.end());
    assets_.push_back(std::move(asset));
    return {};
}

Result<void> ExchangePackage::add_asset(const StableId& asset_id,
                                        std::string name,
                                        std::vector<u8> data) {
    if (asset_id.is_nil()) {
        return Status::invalid_argument("asset id must not be nil", kDomain);
    }
    if (name.empty()) {
        return Status::invalid_argument("asset name must not be empty", kDomain);
    }
    for (const auto& asset : assets_) {
        if (asset.id == asset_id) {
            return Status::already_exists("asset id already exists", kDomain);
        }
    }

    assets_.push_back({asset_id, std::move(name), std::move(data)});
    return {};
}

Result<std::span<const u8>> ExchangePackage::get_asset(const StableId& asset_id) const {
    for (const auto& asset : assets_) {
        if (asset.id == asset_id) {
            return std::span<const u8>(asset.data.data(), asset.data.size());
        }
    }
    return Status::not_found("asset not found", kDomain);
}

std::vector<std::pair<StableId, std::string>> ExchangePackage::list_assets() const {
    std::vector<std::pair<StableId, std::string>> list;
    list.reserve(assets_.size());
    for (const auto& asset : assets_) {
        list.emplace_back(asset.id, asset.name);
    }
    return list;
}

void ExchangePackage::set_metadata(std::string key, std::string value) {
    for (auto& entry : metadata_) {
        if (entry.first == key) {
            entry.second = std::move(value);
            return;
        }
    }
    metadata_.emplace_back(std::move(key), std::move(value));
}

std::optional<std::string> ExchangePackage::get_metadata(std::string_view key) const {
    for (const auto& entry : metadata_) {
        if (entry.first == key) {
            return entry.second;
        }
    }
    return std::nullopt;
}

void ExchangePackage::clear() {
    assets_.clear();
    metadata_.clear();
}

Result<void> ExchangePackage::save(std::string_view path) const {
    std::ofstream output(path::to_native(path), std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        return Status::io_error("failed to open package for writing: " + std::string(path), kDomain);
    }

    output.write(kMagic, sizeof(kMagic));
    write_pod(output, kFormatVersion);
    const auto metadata_count = static_cast<u32>(metadata_.size());
    const auto asset_count = static_cast<u32>(assets_.size());
    write_pod(output, metadata_count);
    write_pod(output, asset_count);

    u64 checksum = kFNVOffsetBasis;
    hash_pod(checksum, kFormatVersion);
    hash_pod(checksum, metadata_count);
    hash_pod(checksum, asset_count);

    for (const auto& [key, value] : metadata_) {
        HOLA_TRY(write_string(output, key, &checksum));
        HOLA_TRY(write_string(output, value, &checksum));
    }

    for (const auto& asset : assets_) {
        write_pod(output, asset.id.high());
        write_pod(output, asset.id.low());
        hash_pod(checksum, asset.id.high());
        hash_pod(checksum, asset.id.low());
        HOLA_TRY(write_string(output, asset.name, &checksum));
        const auto size = static_cast<u64>(asset.data.size());
        write_pod(output, size);
        hash_pod(checksum, size);
        if (size > 0) {
            output.write(reinterpret_cast<const char*>(asset.data.data()),
                         static_cast<std::streamsize>(size));
            checksum = fnv1a64_update(checksum, asset.data.data(), asset.data.size());
        }
        if (!output) {
            return Status::io_error("failed to write asset payload", kDomain);
        }
    }

    write_pod(output, checksum);
    if (!output) {
        return Status::io_error("failed to write package checksum", kDomain);
    }

    return {};
}

Result<void> ExchangePackage::load(std::string_view path) {
    std::ifstream input(path::to_native(path), std::ios::binary);
    if (!input.is_open()) {
        return Status::io_error("failed to open package for reading: " + std::string(path), kDomain);
    }

    char magic[4] = {};
    input.read(magic, sizeof(magic));
    if (!input || std::memcmp(magic, kMagic, sizeof(kMagic)) != 0) {
        return Status::parse_error("invalid exchange package magic", kDomain);
    }

    u32 version = 0;
    u32 metadata_count = 0;
    u32 asset_count = 0;
    if (!read_pod(input, version) ||
        !read_pod(input, metadata_count) ||
        !read_pod(input, asset_count)) {
        return Status::parse_error("package header is truncated", kDomain);
    }
    if (version != kLegacyFormatVersion && version != kFormatVersion) {
        return Status::unsupported("unsupported exchange package version", kDomain);
    }
    const bool has_checksum = version >= kFormatVersion;

    ExchangePackage loaded;
    loaded.metadata_.reserve(metadata_count);
    loaded.assets_.reserve(asset_count);

    u64 checksum = kFNVOffsetBasis;
    if (has_checksum) {
        hash_pod(checksum, version);
        hash_pod(checksum, metadata_count);
        hash_pod(checksum, asset_count);
    }

    for (u32 i = 0; i < metadata_count; ++i) {
        auto key = read_string(input, has_checksum ? &checksum : nullptr);
        if (!key.ok()) {
            return key.error();
        }
        auto value = read_string(input, has_checksum ? &checksum : nullptr);
        if (!value.ok()) {
            return value.error();
        }
        loaded.metadata_.emplace_back(std::move(key.value()), std::move(value.value()));
    }

    for (u32 i = 0; i < asset_count; ++i) {
        u64 high = 0;
        u64 low = 0;
        if (!read_pod(input, high) || !read_pod(input, low)) {
            return Status::parse_error("asset header is truncated", kDomain);
        }
        if (has_checksum) {
            hash_pod(checksum, high);
            hash_pod(checksum, low);
        }

        auto name = read_string(input, has_checksum ? &checksum : nullptr);
        if (!name.ok()) {
            return name.error();
        }

        u64 size = 0;
        if (!read_pod(input, size)) {
            return Status::parse_error("asset payload length is truncated", kDomain);
        }
        if (has_checksum) {
            hash_pod(checksum, size);
        }

        AssetRecord asset;
        asset.id = StableId(high, low);
        asset.name = std::move(name.value());
        asset.data.resize(static_cast<size_t>(size));
        if (size > 0) {
            input.read(reinterpret_cast<char*>(asset.data.data()), static_cast<std::streamsize>(size));
            if (!input) {
                return Status::parse_error("asset payload is truncated", kDomain);
            }
            if (has_checksum) {
                checksum = fnv1a64_update(checksum, asset.data.data(), asset.data.size());
            }
        }
        loaded.assets_.push_back(std::move(asset));
    }

    if (has_checksum) {
        u64 stored_checksum = 0;
        if (!read_pod(input, stored_checksum)) {
            return Status::parse_error("package checksum is truncated", kDomain);
        }
        if (stored_checksum != checksum) {
            return Status::data_loss("exchange package checksum mismatch", kDomain);
        }
    }

    clear();
    assets_ = std::move(loaded.assets_);
    metadata_ = std::move(loaded.metadata_);
    return {};
}

} // namespace hola::media
