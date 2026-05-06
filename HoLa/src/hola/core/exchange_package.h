// hola/core/exchange_package.h - simple binary asset package
#pragma once

#include "hola/core/stable_id.h"
#include "hola/core/status.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hola::media {

class ExchangePackage {
public:
    Result<void> add_asset(const StableId& asset_id,
                           std::string name,
                           std::span<const u8> data);
    Result<void> add_asset(const StableId& asset_id,
                           std::string name,
                           std::vector<u8> data);

    Result<std::span<const u8>> get_asset(const StableId& asset_id) const;
    std::vector<std::pair<StableId, std::string>> list_assets() const;
    size_t asset_count() const { return assets_.size(); }

    void set_metadata(std::string key, std::string value);
    std::optional<std::string> get_metadata(std::string_view key) const;

    void clear();
    Result<void> save(std::string_view path) const;
    Result<void> load(std::string_view path);

private:
    struct AssetRecord {
        StableId id;
        std::string name;
        std::vector<u8> data;
    };

    std::vector<AssetRecord> assets_;
    std::vector<std::pair<std::string, std::string>> metadata_;
};

} // namespace hola::media
