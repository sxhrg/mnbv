#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::media {

enum class AssetRelinkPathKind : i32 {
    Source = 0,
    Proxy,
};

struct AssetRelinkRequest {
    std::vector<StableId> asset_ids;
    std::vector<std::string> search_roots;
    bool include_source_paths = true;
    bool include_proxy_paths = true;
    bool recursive = true;
    bool apply_updates = true;
    bool apply_source_metadata_updates = true;
    bool require_existing_search_roots = true;
    bool prefer_checksum = true;
    bool probe_media_candidates = true;
    i32 max_candidates_per_asset = 8;
};

struct AssetRelinkProgress {
    i32 root_index = 0;
    i32 root_count = 0;
    i64 indexed_files = 0;
    i32 asset_index = 0;
    i32 asset_count = 0;
    StableId asset_id;
    AssetRelinkPathKind path_kind = AssetRelinkPathKind::Source;
    std::string asset_name;
    std::string current_path;
    std::string message;
};

struct AssetRelinkCandidate {
    std::string path;
    i64 file_size = 0;
    f64 score = 0.0;
    bool filename_match = false;
    bool stem_match = false;
    bool extension_match = false;
    bool size_match = false;
    bool checksum_match = false;
    bool metadata_match = false;
};

struct AssetRelinkEntry {
    StableId asset_id;
    std::string asset_name;
    AssetRelinkPathKind path_kind = AssetRelinkPathKind::Source;
    std::string original_path;
    std::string resolved_path;
    bool updated = false;
    std::vector<AssetRelinkCandidate> candidates;
};

struct AssetRelinkResult {
    i32 assets_scanned = 0;
    i32 offline_paths_scanned = 0;
    i32 offline_paths_matched = 0;
    i32 offline_paths_updated = 0;
    i32 source_paths_updated = 0;
    i32 proxy_paths_updated = 0;
    i64 indexed_files = 0;
    std::vector<AssetRelinkEntry> entries;
};

std::string_view asset_relink_path_kind_name(AssetRelinkPathKind kind);

class AssetRelinker {
public:
    static Result<AssetRelinkResult> run(AssetRegistry& registry,
                                         const AssetRelinkRequest& request,
                                         Signal<AssetRelinkProgress>* progress = nullptr,
                                         CancelToken* cancel = nullptr);
};

} // namespace hola::media
