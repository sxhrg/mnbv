#include "hola/media/ingest_session.h"

#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <system_error>

namespace hola::media {

namespace {

namespace fs = std::filesystem;
constexpr std::string_view kLedgerSnapshotHeader = "HOLA_MEDIA_INGEST_LEDGER_SNAPSHOT_V1";
constexpr const char* kDomain = "media.ingest_session";

std::string escape_recovery_field(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        switch (ch) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out.push_back(ch); break;
        }
    }
    return out;
}

Result<std::string> unescape_recovery_field(std::string_view text,
                                            std::string_view field_name) {
    std::string out;
    out.reserve(text.size());
    for (size_t index = 0; index < text.size(); ++index) {
        const char ch = text[index];
        if (ch != '\\') {
            out.push_back(ch);
            continue;
        }
        if (index + 1 >= text.size()) {
            return Status::invalid_argument(
                "Ledger recovery field has a trailing escape: " + std::string(field_name),
                kDomain);
        }
        const char escaped = text[++index];
        switch (escaped) {
            case '\\': out.push_back('\\'); break;
            case 't': out.push_back('\t'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            default:
                return Status::invalid_argument(
                    "Ledger recovery field has an unknown escape sequence: " +
                        std::string(field_name),
                    kDomain);
        }
    }
    return out;
}

void append_recovery_field(std::string& out, std::string_view value) {
    out.push_back('\t');
    out += escape_recovery_field(value);
}

template <typename Integer>
void append_recovery_integer(std::string& out, Integer value) {
    append_recovery_field(out, std::to_string(value));
}

void append_recovery_bool(std::string& out, bool value) {
    append_recovery_field(out, value ? "1" : "0");
}

std::vector<std::string_view> split_recovery_fields(std::string_view line) {
    std::vector<std::string_view> fields;
    size_t start = 0;
    while (start <= line.size()) {
        const size_t tab = line.find('\t', start);
        if (tab == std::string_view::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

template <typename Integer>
Result<Integer> parse_recovery_integer(std::string_view text,
                                       std::string_view field_name) {
    Integer value{};
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        return Status::invalid_argument(
            "Ledger recovery field is not a valid integer: " + std::string(field_name),
            kDomain);
    }
    return value;
}

Result<bool> parse_recovery_bool(std::string_view text,
                                 std::string_view field_name) {
    if (text == "1") {
        return true;
    }
    if (text == "0") {
        return false;
    }
    return Status::invalid_argument(
        "Ledger recovery field is not a valid boolean: " + std::string(field_name),
        kDomain);
}

Result<StableId> parse_recovery_id(std::string_view text,
                                   std::string_view field_name) {
    if (text.empty()) {
        return StableId{};
    }
    auto parsed = StableId::parse(text, kDomain);
    if (!parsed) {
        return Status::invalid_argument(
            "Ledger recovery field is not a valid StableId: " + std::string(field_name),
            kDomain);
    }
    return parsed.value();
}

Result<IngestSessionState> parse_session_state(std::string_view text) {
    using State = IngestSessionState;
    if (text == ingest_session_state_name(State::Completed)) return State::Completed;
    if (text == ingest_session_state_name(State::CompletedWithIssues)) return State::CompletedWithIssues;
    if (text == ingest_session_state_name(State::Failed)) return State::Failed;
    if (text == ingest_session_state_name(State::Cancelled)) return State::Cancelled;
    return Status::invalid_argument("Ledger recovery field is not a valid session state", kDomain);
}

Result<IngestQueueItemState> parse_queue_state(std::string_view text) {
    using State = IngestQueueItemState;
    if (text == ingest_queue_item_state_name(State::Pending)) return State::Pending;
    if (text == ingest_queue_item_state_name(State::Claimed)) return State::Claimed;
    if (text == ingest_queue_item_state_name(State::Completed)) return State::Completed;
    if (text == ingest_queue_item_state_name(State::Ignored)) return State::Ignored;
    if (text == ingest_queue_item_state_name(State::Failed)) return State::Failed;
    return Status::invalid_argument("Ledger recovery field is not a valid queue state", kDomain);
}

Result<void> write_snapshot_file(std::string_view output_path,
                                 std::string_view content) {
    const fs::path path_value{std::string(output_path)};
    const fs::path parent = path_value.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        fs::create_directories(parent, ec);
        if (ec) {
            return Status::io_error(
                "Failed to create ingest ledger snapshot parent directory: " +
                    parent.generic_string(),
                kDomain);
        }
    }
    return io::write_text_file(output_path, content);
}

std::string normalize_absolute_path(const fs::path& value) {
    std::error_code ec;
    fs::path absolute = fs::absolute(value, ec);
    if (ec) {
        absolute = value.lexically_normal();
    } else {
        absolute = absolute.lexically_normal();
    }
    return path::normalize(absolute.generic_string());
}

IngestSessionIssue make_issue_from_card(const CardIngestIssue& issue) {
    IngestSessionIssue out;
    out.code = issue.code;
    out.origin = "ingest";
    out.stage = std::string(card_ingest_stage_name(issue.stage));
    out.path = issue.relative_path;
    out.destination_path = issue.destination_path;
    out.detail = issue.detail;
    out.fatal = issue.fatal;
    return out;
}

IngestSessionIssue make_issue_from_status(const Status& status,
                                          std::string_view origin,
                                          std::string_view stage,
                                          bool fatal) {
    IngestSessionIssue out;
    out.code = status.code();
    out.origin.assign(origin.begin(), origin.end());
    out.stage.assign(stage.begin(), stage.end());
    out.detail = status.to_string();
    out.fatal = fatal;
    return out;
}

bool has_fatal_issue(const std::vector<IngestSessionIssue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const IngestSessionIssue& issue) {
        return issue.fatal;
    });
}

bool has_clone_failure(const CardIngestResult& ingest_result) {
    return std::any_of(ingest_result.clones.begin(), ingest_result.clones.end(), [](const auto& clone) {
        return !clone.success;
    });
}

bool has_successful_clone(const CardIngestResult& ingest_result) {
    return std::any_of(ingest_result.clones.begin(), ingest_result.clones.end(), [](const auto& clone) {
        return clone.success;
    });
}

bool session_is_newer(const IngestSessionRecord& candidate,
                      const IngestSessionRecord* latest) {
    return latest == nullptr ||
           candidate.finished_utc_seconds > latest->finished_utc_seconds ||
           (candidate.finished_utc_seconds == latest->finished_utc_seconds &&
            candidate.started_utc_seconds > latest->started_utc_seconds);
}

template <typename Predicate>
const IngestSessionRecord* find_latest_session_if(
    const std::unordered_map<StableId, IngestSessionRecord, StableIdHash>& sessions,
    Predicate&& predicate) {
    const IngestSessionRecord* latest = nullptr;
    for (const auto& [_, record] : sessions) {
        if (!predicate(record)) {
            continue;
        }
        if (session_is_newer(record, latest)) {
            latest = &record;
        }
    }
    return latest;
}

IngestSessionState classify_state(const CardIngestResult& ingest_result,
                                  const IngestSessionContext& context) {
    if (context.state == IngestSessionState::Cancelled ||
        context.state == IngestSessionState::Failed ||
        context.state == IngestSessionState::CompletedWithIssues) {
        return context.state;
    }

    if (has_fatal_issue(context.supplemental_issues) ||
        std::any_of(ingest_result.issues.begin(), ingest_result.issues.end(), [](const CardIngestIssue& issue) {
            return issue.fatal;
        }) ||
        (!ingest_result.plan.clones.empty() && !has_successful_clone(ingest_result))) {
        return IngestSessionState::Failed;
    }

    if (!ingest_result.issues.empty() ||
        !context.supplemental_issues.empty() ||
        has_clone_failure(ingest_result)) {
        return IngestSessionState::CompletedWithIssues;
    }

    return IngestSessionState::Completed;
}

void write_string_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<std::string>& values) {
    writer.key(key);
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

void write_asset_info(JsonWriter& writer, const AssetInfo& asset) {
    writer.begin_object();
    writer.write("id", std::string_view(asset.id.to_string()));
    writer.write("name", std::string_view(asset.name));
    writer.write("source_path", std::string_view(asset.source_path));
    writer.write("proxy_path", std::string_view(asset.proxy_path));
    writer.write("checksum", std::string_view(asset.checksum));
    writer.write("file_size", asset.file_size);
    writer.write("import_timestamp", asset.import_timestamp);
    writer.write("media_type", std::string_view(asset.media_type));
    writer.write("width", static_cast<i64>(asset.width));
    writer.write("height", static_cast<i64>(asset.height));
    writer.write("duration_seconds", asset.duration_seconds);
    writer.write("frame_rate", asset.frame_rate);
    writer.write("sample_rate", static_cast<i64>(asset.sample_rate));
    writer.write("channels", static_cast<i64>(asset.channels));
    writer.write("codec", std::string_view(asset.codec));
    writer.write("pixel_format", std::string_view(asset.pixel_format));
    writer.end_object();
}

void write_card_clone_target(JsonWriter& writer, const CardCloneTarget& target) {
    writer.begin_object();
    writer.write("root_path", std::string_view(target.root_path));
    writer.write("folder_name", std::string_view(target.folder_name));
    writer.write("label", std::string_view(target.label));
    writer.write("primary", target.primary);
    writer.write("require_verification", target.require_verification);
    writer.write("allow_existing_directory", target.allow_existing_directory);
    writer.write("reuse_verified_existing_files", target.reuse_verified_existing_files);
    writer.end_object();
}

void write_session_issue(JsonWriter& writer, const IngestSessionIssue& issue) {
    writer.begin_object();
    writer.write("code", std::string_view(status_code_name(issue.code)));
    writer.write("origin", std::string_view(issue.origin));
    writer.write("stage", std::string_view(issue.stage));
    writer.write("path", std::string_view(issue.path));
    writer.write("destination_path", std::string_view(issue.destination_path));
    writer.write("detail", std::string_view(issue.detail));
    writer.write("fatal", issue.fatal);
    writer.end_object();
}

void write_volume_issue(JsonWriter& writer, const media_fmt::VolumeIssue& issue) {
    writer.begin_object();
    writer.write("severity", std::string_view(media_fmt::volume_issue_severity_name(issue.severity)));
    writer.write("code", std::string_view(media_fmt::volume_issue_code_name(issue.code)));
    writer.write("path", std::string_view(issue.path));
    writer.write("detail", std::string_view(issue.detail));
    writer.end_object();
}

void write_volume_entry(JsonWriter& writer, const media_fmt::VolumeFileEntry& entry) {
    writer.begin_object();
    writer.write("relative_path", std::string_view(entry.relative_path));
    writer.write("normalized_relative_path", std::string_view(entry.normalized_relative_path));
    writer.write("size", entry.size);
    writer.write("is_directory", entry.is_directory);
    writer.write("is_hidden", entry.is_hidden);
    writer.write("is_symlink", entry.is_symlink);
    writer.write("is_media", entry.is_media);
    writer.end_object();
}

void write_volume_clip(JsonWriter& writer, const media_fmt::VolumeClipCandidate& clip) {
    writer.begin_object();
    writer.write("clip_name", std::string_view(clip.clip_name));
    writer.write("reel_name", std::string_view(clip.reel_name));
    writer.write("relative_path", std::string_view(clip.relative_path));
    writer.write("group_key", std::string_view(clip.group_key));
    writer.write("logical_clip_id", std::string_view(clip.logical_clip_id));
    writer.write("media_class", std::string_view(media_fmt::volume_media_class_name(clip.media_class)));
    writer.write("is_image_sequence", clip.is_image_sequence);
    writer.write("is_spanned", clip.is_spanned);
    writer.write("total_size", clip.total_size);
    writer.write("package_size", clip.package_size);
    writer.write("primary_file_count", static_cast<i64>(clip.primary_file_count));
    writer.write("companion_file_count", static_cast<i64>(clip.companion_file_count));
    write_string_array(writer, "primary_paths", clip.primary_paths);
    write_string_array(writer, "companion_paths", clip.companion_paths);
    writer.end_object();
}

void write_volume_summary(JsonWriter& writer, const media_fmt::VolumeInventory& volume) {
    writer.begin_object();
    writer.write("root_path", std::string_view(volume.root_path));
    writer.write("normalized_root_path", std::string_view(volume.normalized_root_path));
    writer.write("volume_name", std::string_view(volume.volume_name));
    writer.write("reel_name", std::string_view(volume.reel_name));
    writer.write("kind", std::string_view(media_fmt::volume_kind_name(volume.kind)));
    writer.write("layout", std::string_view(media_fmt::volume_layout_name(volume.layout)));
    writer.write("directory_fingerprint", std::string_view(volume.directory_fingerprint));
    writer.write("total_bytes", volume.total_bytes);
    writer.write("media_bytes", volume.media_bytes);
    writer.write("file_count", volume.file_count);
    writer.write("directory_count", volume.directory_count);
    writer.write("media_file_count", volume.media_file_count);
    writer.write("hidden_entry_count", volume.hidden_entry_count);
    writer.write("symlink_count", volume.symlink_count);
    writer.write("clip_count", volume.clip_count);
    writer.write("sidecar_file_count", volume.sidecar_file_count);
    writer.write("info_issue_count", volume.info_issue_count);
    writer.write("warning_issue_count", volume.warning_issue_count);
    writer.write("error_issue_count", volume.error_issue_count);
    writer.write("has_video", volume.has_video);
    writer.write("has_audio", volume.has_audio);
    writer.write("has_image", volume.has_image);
    writer.write("has_hidden_files", volume.has_hidden_files);
    writer.write("has_sidecars", volume.has_sidecars);
    writer.write("has_image_sequences", volume.has_image_sequences);
    writer.write("has_symlinks", volume.has_symlinks);

    write_string_array(writer, "detected_markers", volume.detected_markers);

    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : volume.issues) {
        write_volume_issue(writer, issue);
    }
    writer.end_array();

    writer.key("clips");
    writer.begin_array();
    for (const auto& clip : volume.clips) {
        write_volume_clip(writer, clip);
    }
    writer.end_array();

    writer.key("entries");
    writer.begin_array();
    for (const auto& entry : volume.entries) {
        write_volume_entry(writer, entry);
    }
    writer.end_array();
    writer.end_object();
}

void write_asset_record(JsonWriter& writer, const CardIngestAssetRecord& asset) {
    writer.begin_object();
    writer.write("asset_id", std::string_view(asset.asset_id.to_string()));
    writer.write("source_relative_path", std::string_view(asset.source_relative_path));
    writer.write("asset_path", std::string_view(asset.asset_path));
    writer.write("reel_name", std::string_view(asset.reel_name));
    writer.write("clip_name", std::string_view(asset.clip_name));
    writer.write("logical_clip_id", std::string_view(asset.logical_clip_id));
    writer.write("volume_name", std::string_view(asset.volume_name));
    writer.write("volume_kind", std::string_view(asset.volume_kind));
    writer.write("volume_layout", std::string_view(asset.volume_layout));
    writer.write("media_class", std::string_view(asset.media_class));
    writer.write("is_image_sequence", asset.is_image_sequence);
    writer.write("is_spanned", asset.is_spanned);
    writer.write("primary_media_checksum", std::string_view(asset.primary_media_checksum));
    writer.write("package_checksum", std::string_view(asset.package_checksum));
    writer.write("primary_media_bytes", asset.primary_media_bytes);
    writer.write("package_bytes", asset.package_bytes);
    writer.key("asset");
    write_asset_info(writer, asset.asset);
    write_string_array(writer, "primary_paths", asset.primary_paths);
    write_string_array(writer, "companion_paths", asset.companion_paths);
    write_string_array(writer, "asset_primary_paths", asset.asset_primary_paths);
    write_string_array(writer, "asset_companion_paths", asset.asset_companion_paths);
    writer.end_object();
}

void write_clone_record(JsonWriter& writer, const IngestSessionCloneRecord& clone) {
    writer.begin_object();
    writer.key("target");
    write_card_clone_target(writer, clone.target);
    writer.write("destination_root", std::string_view(clone.destination_root));
    writer.write("verification_requested", clone.verification_requested);
    writer.write("verification_complete", clone.verification_complete);
    writer.write("success", clone.success);
    writer.write("copied_files", clone.copied_files);
    writer.write("verified_files", clone.verified_files);
    writer.write("copied_bytes", clone.copied_bytes);
    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : clone.issues) {
        write_session_issue(writer, issue);
    }
    writer.end_array();
    writer.end_object();
}

void write_plan_summary(JsonWriter& writer,
                        i64 file_count,
                        i64 total_bytes,
                        const std::vector<std::string>& directories) {
    writer.begin_object();
    writer.write("directory_count", static_cast<i64>(directories.size()));
    writer.write("file_count", file_count);
    writer.write("total_bytes", total_bytes);
    write_string_array(writer, "directories", directories);
    writer.end_object();
}

std::vector<IngestSessionIssue> merge_issues(const CardIngestResult& ingest_result,
                                             const IngestSessionContext& context) {
    std::vector<IngestSessionIssue> issues;
    issues.reserve(ingest_result.issues.size() + context.supplemental_issues.size());
    for (const auto& issue : ingest_result.issues) {
        issues.push_back(make_issue_from_card(issue));
    }
    issues.insert(issues.end(), context.supplemental_issues.begin(), context.supplemental_issues.end());
    return issues;
}

} // namespace

std::string_view ingest_session_state_name(IngestSessionState state) {
    switch (state) {
        case IngestSessionState::Completed: return "completed";
        case IngestSessionState::CompletedWithIssues: return "completed_with_issues";
        case IngestSessionState::Failed: return "failed";
        case IngestSessionState::Cancelled: return "cancelled";
        default: return "unknown";
    }
}

IngestSessionRecord IngestSession::build(const CardIngestResult& ingest_result,
                                         const IngestSessionContext& context) {
    IngestSessionRecord record;
    record.session_id = context.session_id.is_nil() ? StableId::generate() : context.session_id;
    record.queue_id = context.queue_id;
    record.discovery_id = context.discovery_id;
    record.previous_session_id = context.previous_session_id;
    record.ingest_id = ingest_result.plan.ingest_id;
    record.previous_ingest_id = context.previous_ingest_id;
    record.source_root = ingest_result.plan.volume.normalized_root_path;
    record.source_fingerprint = ingest_result.plan.volume.directory_fingerprint.empty()
        ? context.source_fingerprint
        : ingest_result.plan.volume.directory_fingerprint;
    record.watch_root_path = context.watch_root_path;
    record.asset_root = ingest_result.asset_root;
    record.project_name = ingest_result.plan.request.project_name;
    record.operator_name = ingest_result.plan.request.operator_name;
    record.note = ingest_result.plan.request.note;
    record.manifest_sha256 = ingest_result.manifest_sha256;
    record.state = classify_state(ingest_result, context);
    record.queue_state = context.queue_state;
    record.queue_note = context.queue_note;
    record.assets_registered = ingest_result.assets_registered;
    record.started_utc_seconds = ingest_result.started_utc_seconds;
    record.finished_utc_seconds = ingest_result.finished_utc_seconds;
    record.source_volume = ingest_result.plan.volume;
    record.planned_file_count = ingest_result.plan.total_files;
    record.planned_total_bytes = ingest_result.plan.total_bytes;
    record.planned_directories = ingest_result.plan.directories;
    record.manifests = context.manifests;
    record.assets = ingest_result.assets;
    record.issues = merge_issues(ingest_result, context);

    record.clones.reserve(ingest_result.clones.size());
    for (const auto& clone : ingest_result.clones) {
        IngestSessionCloneRecord clone_record;
        clone_record.target = clone.target;
        clone_record.destination_root = clone.destination_root;
        clone_record.verification_requested = clone.target.require_verification;
        clone_record.verification_complete =
            !clone.target.require_verification || (clone.success && clone.verified_files >= clone.copied_files);
        clone_record.success = clone.success;
        clone_record.copied_files = clone.copied_files;
        clone_record.verified_files = clone.verified_files;
        clone_record.copied_bytes = clone.copied_bytes;
        clone_record.issues.reserve(clone.issues.size());
        for (const auto& issue : clone.issues) {
            clone_record.issues.push_back(make_issue_from_card(issue));
        }
        record.clones.push_back(std::move(clone_record));
    }

    for (auto& manifest : record.manifests) {
        if (manifest.manifest_sha256.empty()) {
            manifest.manifest_sha256 = record.manifest_sha256;
        }
    }

    return record;
}

IngestSessionRecord IngestSession::build_failed(const CardIngestRequest& request,
                                                const Status& status,
                                                const IngestSessionContext& context) {
    IngestSessionRecord record;
    record.session_id = context.session_id.is_nil() ? StableId::generate() : context.session_id;
    record.queue_id = context.queue_id;
    record.discovery_id = context.discovery_id;
    record.previous_session_id = context.previous_session_id;
    record.previous_ingest_id = context.previous_ingest_id;
    record.source_root = request.source_root.empty()
        ? std::string()
        : normalize_absolute_path(fs::path(request.source_root));
    record.source_fingerprint = context.source_fingerprint;
    record.watch_root_path = context.watch_root_path;
    record.project_name = request.project_name;
    record.operator_name = request.operator_name;
    record.note = request.note;
    record.state = context.state == IngestSessionState::Completed
        ? (status.code() == StatusCode::Cancelled
               ? IngestSessionState::Cancelled
               : IngestSessionState::Failed)
        : context.state;
    record.queue_state = context.queue_state;
    record.queue_note = context.queue_note;
    record.manifests = context.manifests;
    record.issues = context.supplemental_issues;
    record.issues.push_back(make_issue_from_status(
        status,
        "workflow",
        status.code() == StatusCode::Cancelled ? "cancelled" : "failed",
        true));
    return record;
}

std::string IngestSession::json(const IngestSessionRecord& record) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("session_id", std::string_view(record.session_id.to_string()));
    writer.write("queue_id", std::string_view(record.queue_id.to_string()));
    writer.write("discovery_id", std::string_view(record.discovery_id.to_string()));
    writer.write("previous_session_id", std::string_view(record.previous_session_id.to_string()));
    writer.write("ingest_id", std::string_view(record.ingest_id));
    writer.write("previous_ingest_id", std::string_view(record.previous_ingest_id));
    writer.write("source_root", std::string_view(record.source_root));
    writer.write("source_fingerprint", std::string_view(record.source_fingerprint));
    writer.write("watch_root_path", std::string_view(record.watch_root_path));
    writer.write("asset_root", std::string_view(record.asset_root));
    writer.write("project_name", std::string_view(record.project_name));
    writer.write("operator_name", std::string_view(record.operator_name));
    writer.write("note", std::string_view(record.note));
    writer.write("manifest_sha256", std::string_view(record.manifest_sha256));
    writer.write("state", std::string_view(ingest_session_state_name(record.state)));
    writer.write("queue_state", std::string_view(ingest_queue_item_state_name(record.queue_state)));
    writer.write("queue_note", std::string_view(record.queue_note));
    writer.write("assets_registered", record.assets_registered);
    writer.write("started_utc_seconds", record.started_utc_seconds);
    writer.write("finished_utc_seconds", record.finished_utc_seconds);

    writer.key("plan");
    write_plan_summary(writer,
                       record.planned_file_count,
                       record.planned_total_bytes,
                       record.planned_directories);

    writer.key("source_volume");
    write_volume_summary(writer, record.source_volume);

    writer.key("manifests");
    writer.begin_array();
    for (const auto& manifest : record.manifests) {
        writer.begin_object();
        writer.write("root_path", std::string_view(manifest.root_path));
        writer.write("manifest_path", std::string_view(manifest.manifest_path));
        writer.write("manifest_sha256", std::string_view(manifest.manifest_sha256));
        writer.end_object();
    }
    writer.end_array();

    writer.key("clones");
    writer.begin_array();
    for (const auto& clone : record.clones) {
        write_clone_record(writer, clone);
    }
    writer.end_array();

    writer.key("assets");
    writer.begin_array();
    for (const auto& asset : record.assets) {
        write_asset_record(writer, asset);
    }
    writer.end_array();

    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : record.issues) {
        write_session_issue(writer, issue);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

Result<void> IngestSession::write_json(const IngestSessionRecord& record,
                                       std::string_view output_path) {
    const fs::path json_path{std::string(output_path)};
    const fs::path parent = json_path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        fs::create_directories(parent, ec);
        if (ec) {
            return Status::io_error(
                "Failed to create ingest session parent directory: " + parent.generic_string(),
                "media.ingest_session");
        }
    }
    return io::write_text_file(output_path, json(record));
}

StableId IngestLedger::record_session(IngestSessionRecord record) {
    if (record.session_id.is_nil()) {
        record.session_id = StableId::generate();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const StableId session_id = record.session_id;
    sessions_[session_id] = std::move(record);
    return session_id;
}

Result<void> IngestLedger::update_session(const StableId& session_id,
                                          const IngestSessionRecord& record) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return Status::not_found("Ingest session was not found", "media.ingest_session");
    }

    IngestSessionRecord updated = record;
    updated.session_id = session_id;
    it->second = std::move(updated);
    return {};
}

const IngestSessionRecord* IngestLedger::find(const StableId& session_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sessions_.find(session_id);
    return it != sessions_.end() ? &it->second : nullptr;
}

const IngestSessionRecord* IngestLedger::find_by_ingest_id(std::string_view ingest_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = std::find_if(sessions_.begin(), sessions_.end(),
                                 [&](const auto& entry) { return entry.second.ingest_id == ingest_id; });
    return it != sessions_.end() ? &it->second : nullptr;
}

const IngestSessionRecord* IngestLedger::find_latest_by_queue_id(const StableId& queue_id) const {
    if (queue_id.is_nil()) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    return find_latest_session_if(sessions_, [&](const IngestSessionRecord& record) {
        return record.queue_id == queue_id;
    });
}

const IngestSessionRecord* IngestLedger::find_latest_by_source_fingerprint(
    std::string_view source_fingerprint) const {
    if (source_fingerprint.empty()) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    return find_latest_session_if(sessions_, [&](const IngestSessionRecord& record) {
        return record.source_fingerprint == source_fingerprint;
    });
}

std::vector<const IngestSessionRecord*> IngestLedger::sessions() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<const IngestSessionRecord*> out;
    out.reserve(sessions_.size());
    for (const auto& [_, record] : sessions_) {
        out.push_back(&record);
    }

    std::sort(out.begin(), out.end(), [](const IngestSessionRecord* lhs, const IngestSessionRecord* rhs) {
        if (lhs->started_utc_seconds != rhs->started_utc_seconds) {
            return lhs->started_utc_seconds < rhs->started_utc_seconds;
        }
        return lhs->session_id < rhs->session_id;
    });
    return out;
}

size_t IngestLedger::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sessions_.size();
}

void IngestLedger::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.clear();
}

Result<void> IngestLedger::write_recovery_snapshot(std::string_view output_path) const {
    std::string content;
    content.append(kLedgerSnapshotHeader);
    content.push_back('\n');

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [_, record] : sessions_) {
        content.append("session");
        append_recovery_field(content, record.session_id.to_string());
        append_recovery_field(content, record.queue_id.to_string());
        append_recovery_field(content, record.discovery_id.to_string());
        append_recovery_field(content, record.previous_session_id.to_string());
        append_recovery_field(content, record.ingest_id);
        append_recovery_field(content, record.previous_ingest_id);
        append_recovery_field(content, record.source_root);
        append_recovery_field(content, record.source_fingerprint);
        append_recovery_field(content, record.watch_root_path);
        append_recovery_field(content, record.asset_root);
        append_recovery_field(content, record.project_name);
        append_recovery_field(content, record.operator_name);
        append_recovery_field(content, record.note);
        append_recovery_field(content, record.manifest_sha256);
        append_recovery_field(content, ingest_session_state_name(record.state));
        append_recovery_field(content, ingest_queue_item_state_name(record.queue_state));
        append_recovery_field(content, record.queue_note);
        append_recovery_bool(content, record.assets_registered);
        append_recovery_integer(content, record.started_utc_seconds);
        append_recovery_integer(content, record.finished_utc_seconds);
        content.push_back('\n');
    }

    return write_snapshot_file(output_path, content);
}

Result<void> IngestLedger::load_recovery_snapshot(std::string_view input_path) {
    auto read_result = io::read_text_file(input_path);
    if (!read_result) {
        return read_result.error();
    }

    std::unordered_map<StableId, IngestSessionRecord, StableIdHash> loaded;
    size_t cursor = 0;
    size_t line_number = 0;
    bool saw_header = false;
    const std::string& input = read_result.value();
    while (cursor <= input.size()) {
        const size_t line_end = input.find('\n', cursor);
        std::string_view line = line_end == std::string::npos
            ? std::string_view(input).substr(cursor)
            : std::string_view(input).substr(cursor, line_end - cursor);
        cursor = line_end == std::string::npos ? input.size() + 1 : line_end + 1;
        ++line_number;

        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        if (line.empty()) {
            continue;
        }
        if (!saw_header) {
            if (line != kLedgerSnapshotHeader) {
                return Status::invalid_argument(
                    "Invalid ingest ledger recovery snapshot header",
                    kDomain);
            }
            saw_header = true;
            continue;
        }

        const auto fields = split_recovery_fields(line);
        if (fields.size() != 21 || fields[0] != "session") {
            return Status::invalid_argument(
                "Invalid ingest ledger recovery snapshot row at line " +
                    std::to_string(line_number),
                kDomain);
        }

        IngestSessionRecord record;
        auto session_id = parse_recovery_id(fields[1], "session_id");
        if (!session_id) return session_id.error();
        auto queue_id = parse_recovery_id(fields[2], "queue_id");
        if (!queue_id) return queue_id.error();
        auto discovery_id = parse_recovery_id(fields[3], "discovery_id");
        if (!discovery_id) return discovery_id.error();
        auto previous_session_id = parse_recovery_id(fields[4], "previous_session_id");
        if (!previous_session_id) return previous_session_id.error();
        auto ingest_id = unescape_recovery_field(fields[5], "ingest_id");
        if (!ingest_id) return ingest_id.error();
        auto previous_ingest_id = unescape_recovery_field(fields[6], "previous_ingest_id");
        if (!previous_ingest_id) return previous_ingest_id.error();
        auto source_root = unescape_recovery_field(fields[7], "source_root");
        if (!source_root) return source_root.error();
        auto source_fingerprint = unescape_recovery_field(fields[8], "source_fingerprint");
        if (!source_fingerprint) return source_fingerprint.error();
        auto watch_root_path = unescape_recovery_field(fields[9], "watch_root_path");
        if (!watch_root_path) return watch_root_path.error();
        auto asset_root = unescape_recovery_field(fields[10], "asset_root");
        if (!asset_root) return asset_root.error();
        auto project_name = unescape_recovery_field(fields[11], "project_name");
        if (!project_name) return project_name.error();
        auto operator_name = unescape_recovery_field(fields[12], "operator_name");
        if (!operator_name) return operator_name.error();
        auto note = unescape_recovery_field(fields[13], "note");
        if (!note) return note.error();
        auto manifest_sha256 = unescape_recovery_field(fields[14], "manifest_sha256");
        if (!manifest_sha256) return manifest_sha256.error();
        auto state = parse_session_state(fields[15]);
        if (!state) return state.error();
        auto queue_state = parse_queue_state(fields[16]);
        if (!queue_state) return queue_state.error();
        auto queue_note = unescape_recovery_field(fields[17], "queue_note");
        if (!queue_note) return queue_note.error();
        auto assets_registered = parse_recovery_bool(fields[18], "assets_registered");
        if (!assets_registered) return assets_registered.error();
        auto started = parse_recovery_integer<i64>(fields[19], "started_utc_seconds");
        if (!started) return started.error();
        auto finished = parse_recovery_integer<i64>(fields[20], "finished_utc_seconds");
        if (!finished) return finished.error();

        record.session_id = session_id.value();
        record.queue_id = queue_id.value();
        record.discovery_id = discovery_id.value();
        record.previous_session_id = previous_session_id.value();
        record.ingest_id = std::move(ingest_id.value());
        record.previous_ingest_id = std::move(previous_ingest_id.value());
        record.source_root = std::move(source_root.value());
        record.source_fingerprint = std::move(source_fingerprint.value());
        record.watch_root_path = std::move(watch_root_path.value());
        record.asset_root = std::move(asset_root.value());
        record.project_name = std::move(project_name.value());
        record.operator_name = std::move(operator_name.value());
        record.note = std::move(note.value());
        record.manifest_sha256 = std::move(manifest_sha256.value());
        record.state = state.value();
        record.queue_state = queue_state.value();
        record.queue_note = std::move(queue_note.value());
        record.assets_registered = assets_registered.value();
        record.started_utc_seconds = started.value();
        record.finished_utc_seconds = finished.value();

        if (record.session_id.is_nil()) {
            return Status::invalid_argument(
                "Ingest ledger recovery snapshot contained a nil session_id at line " +
                    std::to_string(line_number),
                kDomain);
        }
        loaded[record.session_id] = std::move(record);
    }

    if (!saw_header) {
        return Status::invalid_argument("Ingest ledger recovery snapshot is empty", kDomain);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    sessions_ = std::move(loaded);
    return {};
}

} // namespace hola::media
