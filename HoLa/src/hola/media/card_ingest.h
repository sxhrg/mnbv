#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media_fmt/volume_layout.h"

#include <string>
#include <string_view>
#include <map>
#include <vector>

namespace hola::media {

enum class CardIngestStage : i32 {
    Inspecting = 0,
    Planning,
    Copying,
    Verifying,
    Registering,
    Finished,
};

struct CardCloneTarget {
    std::string root_path;
    std::string folder_name;
    std::string label;
    bool primary = false;
    bool require_verification = true;
    bool allow_existing_directory = false;
    bool reuse_verified_existing_files = false;
};

struct CardIngestRequest {
    std::string source_root;
    std::string ingest_name;
    std::string operator_name;
    std::string project_name;
    std::string note;

    std::vector<CardCloneTarget> clone_targets;

    bool preserve_hidden_files = true;
    bool preserve_empty_directories = true;
    bool register_media_assets = true;
    bool reject_empty_volume = true;
    bool reject_symlink_entries = true;
    bool reject_inspection_errors = false;
    bool verify_source_stable_after_copy = true;
    i64 copy_block_bytes = 8 * 1024 * 1024;
};

struct CardIngestProgress {
    CardIngestStage stage = CardIngestStage::Inspecting;
    i32 target_index = 0;
    i32 target_count = 0;
    i64 file_index = 0;
    i64 file_count = 0;
    i64 bytes_done = 0;
    i64 bytes_total = 0;
    std::string current_source_path;
    std::string current_destination_path;
    std::string message;
};

struct CardIngestFilePlan {
    std::string relative_path;
    std::string source_path;
    i64 file_size = 0;
    bool is_media = false;
    bool is_hidden = false;
};

struct CardIngestClonePlan {
    CardCloneTarget target;
    std::string destination_root;
};

struct CardIngestPlan {
    CardIngestRequest request;
    media_fmt::VolumeInventory volume;
    std::string ingest_id;
    std::vector<std::string> directories;
    std::vector<CardIngestFilePlan> files;
    std::vector<CardIngestClonePlan> clones;
    i64 total_bytes = 0;
    i64 total_files = 0;
};

struct CardIngestIssue {
    StatusCode code = StatusCode::Ok;
    CardIngestStage stage = CardIngestStage::Inspecting;
    i32 target_index = -1;
    std::string relative_path;
    std::string destination_path;
    std::string detail;
    bool fatal = false;
};

struct CardIngestCloneFileResult {
    std::string destination_path;
    std::string sha256;
    bool copied = false;
    bool verified = false;
    bool reused_existing = false;
};

struct CardIngestFileResult {
    std::string relative_path;
    std::string source_path;
    i64 file_size = 0;
    bool is_media = false;
    std::string source_sha256;
    std::vector<CardIngestCloneFileResult> clones;
};

struct CardIngestAssetRecord {
    StableId asset_id;
    AssetInfo asset;
    std::string source_relative_path;
    std::string asset_path;
    std::string reel_name;
    std::string clip_name;
    std::string logical_clip_id;
    std::string volume_name;
    std::string volume_kind;
    std::string volume_layout;
    std::string media_class;
    bool is_image_sequence = false;
    bool is_spanned = false;
    std::string primary_media_checksum;
    std::string package_checksum;
    i64 primary_media_bytes = 0;
    i64 package_bytes = 0;
    std::vector<std::string> primary_paths;
    std::vector<std::string> companion_paths;
    std::vector<std::string> asset_primary_paths;
    std::vector<std::string> asset_companion_paths;
    std::map<std::string, std::string> metadata_tags;
};

struct CardIngestCloneResult {
    CardCloneTarget target;
    std::string destination_root;
    bool success = false;
    i64 copied_files = 0;
    i64 verified_files = 0;
    i64 copied_bytes = 0;
    std::vector<CardIngestIssue> issues;
};

struct CardIngestResult {
    CardIngestPlan plan;
    std::vector<CardIngestCloneResult> clones;
    std::vector<CardIngestFileResult> files;
    std::vector<CardIngestAssetRecord> assets;
    std::vector<CardIngestIssue> issues;
    std::string asset_root;
    bool assets_registered = false;
    std::string manifest_sha256;
    i64 started_utc_seconds = 0;
    i64 finished_utc_seconds = 0;
};

std::string_view card_ingest_stage_name(CardIngestStage stage);

class CardIngest {
public:
    static Result<CardIngestPlan> plan(const CardIngestRequest& request,
                                       Signal<CardIngestProgress>* progress = nullptr,
                                       CancelToken* cancel = nullptr);

    static Result<CardIngestResult> run(const CardIngestRequest& request,
                                        AssetRegistry* registry = nullptr,
                                        Signal<CardIngestProgress>* progress = nullptr,
                                        CancelToken* cancel = nullptr);

    static Result<CardIngestResult> run(const CardIngestPlan& plan,
                                        AssetRegistry* registry = nullptr,
                                        Signal<CardIngestProgress>* progress = nullptr,
                                        CancelToken* cancel = nullptr);

    static std::string manifest_json(const CardIngestResult& result);
    static Result<void> write_manifest(const CardIngestResult& result,
                                       std::string_view manifest_path);
};

} // namespace hola::media
