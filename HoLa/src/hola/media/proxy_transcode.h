#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/cancel_token.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::media {

enum class ProxyMediaKind : i32 {
    Unknown = 0,
    Image,
    Audio,
    Video,
};

enum class ProxyTaskState : i32 {
    Completed = 0,
    Skipped,
    Failed,
};

struct ProxyProfile {
    std::string name = "proxy";
    std::string output_root;

    std::string image_extension = ".bmp";
    std::string audio_extension = ".m4a";
    std::string video_extension = ".mp4";

    std::string audio_codec = "aac";
    std::string video_codec = "h264";

    i32 max_width = 1280;
    i32 max_height = 720;
    Rational max_frame_rate = Rational(30, 1);

    i64 audio_bitrate = 128'000;
    i64 video_bitrate = 4'000'000;
    i32 audio_sample_rate = 48'000;
    i32 quality = 23;

    bool include_audio = true;
    bool overwrite_existing = false;
    bool update_registry = true;
};

struct ProxyRequest {
    StableId asset_id;
    AssetInfo asset;
    std::string output_path;
    ProxyProfile profile;
};

struct ProxyProgress {
    StableId asset_id;
    i32 asset_index = 0;
    i32 asset_count = 0;
    ProxyMediaKind media_kind = ProxyMediaKind::Unknown;
    std::string source_path;
    std::string destination_path;
    i64 units_done = 0;
    i64 units_total = 0;
    f64 asset_percent = 0.0;
    f64 total_percent = 0.0;
    std::string message;
};

struct ProxyResult {
    StableId asset_id;
    ProxyTaskState state = ProxyTaskState::Completed;
    ProxyMediaKind media_kind = ProxyMediaKind::Unknown;
    std::string source_path;
    std::string destination_path;
    std::string detail;
    bool reused_existing = false;
    bool registry_updated = false;
    i64 video_frames_written = 0;
    i64 audio_frames_written = 0;
    i32 output_width = 0;
    i32 output_height = 0;
    i32 output_sample_rate = 0;
};

struct ProxyBatchRequest {
    ProxyProfile profile;
    std::vector<StableId> asset_ids;
};

struct ProxyBatchResult {
    std::vector<ProxyResult> items;
    i32 completed = 0;
    i32 skipped = 0;
    i32 failed = 0;
};

std::string_view proxy_media_kind_name(ProxyMediaKind kind);
std::string_view proxy_task_state_name(ProxyTaskState state);

class ProxyTranscoder {
public:
    static Result<std::string> make_output_path(const ProxyRequest& request,
                                                AssetRegistry* registry = nullptr);

    static Result<ProxyResult> run(const ProxyRequest& request,
                                   AssetRegistry* registry = nullptr,
                                   Signal<ProxyProgress>* progress = nullptr,
                                   CancelToken* cancel = nullptr);

    // When asset_ids is empty, all assets in the registry are considered.
    static Result<ProxyBatchResult> run_batch(const ProxyBatchRequest& request,
                                              AssetRegistry& registry,
                                              Signal<ProxyProgress>* progress = nullptr,
                                              CancelToken* cancel = nullptr);
};

} // namespace hola::media
