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

enum class AssetMonitorPathKind : i32 {
    Source = 0,
    Proxy,
};

enum class AssetMonitorFindingKind : i32 {
    EmptyPath = 0,
    MissingPath,
    InspectionFailed,
    FileSizeMismatch,
    ChecksumMismatch,
    MetadataMismatch,
    ProbeFailed,
};

struct AssetMonitorRequest {
    std::vector<StableId> asset_ids;
    bool include_source_paths = true;
    bool include_proxy_paths = true;
    bool verify_file_size = true;
    bool verify_checksum = false;
    bool probe_source_media = true;
    bool probe_proxy_media = false;
    bool apply_source_metadata_updates = false;
};

struct AssetMonitorProgress {
    i32 asset_index = 0;
    i32 asset_count = 0;
    StableId asset_id;
    AssetMonitorPathKind path_kind = AssetMonitorPathKind::Source;
    std::string asset_name;
    std::string current_path;
    std::string message;
};

struct AssetMonitorFinding {
    AssetMonitorFindingKind kind = AssetMonitorFindingKind::MissingPath;
    AssetMonitorPathKind path_kind = AssetMonitorPathKind::Source;
    StatusCode code = StatusCode::Ok;
    std::string path;
    std::string field;
    std::string expected_value;
    std::string actual_value;
    std::string detail;
};

struct AssetMonitorEntry {
    StableId asset_id;
    std::string asset_name;
    std::string source_path;
    std::string proxy_path;
    bool source_present = false;
    bool proxy_present = false;
    bool registry_updated = false;
    std::vector<std::string> updated_fields;
    std::vector<AssetMonitorFinding> findings;
};

struct AssetMonitorResult {
    i32 assets_scanned = 0;
    i32 healthy_assets = 0;
    i32 source_paths_scanned = 0;
    i32 proxy_paths_scanned = 0;
    i32 missing_paths = 0;
    i32 mismatch_count = 0;
    i32 probe_failures = 0;
    i32 assets_updated = 0;
    std::vector<AssetMonitorEntry> entries;
};

std::string_view asset_monitor_path_kind_name(AssetMonitorPathKind kind);
std::string_view asset_monitor_finding_kind_name(AssetMonitorFindingKind kind);

class AssetMonitor {
public:
    static Result<AssetMonitorResult> run(AssetRegistry& registry,
                                          const AssetMonitorRequest& request,
                                          Signal<AssetMonitorProgress>* progress = nullptr,
                                          CancelToken* cancel = nullptr);
};

} // namespace hola::media
