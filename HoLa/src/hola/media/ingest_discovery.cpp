#include "hola/media/ingest_discovery.h"

#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cctype>
#include <deque>
#include <filesystem>
#include <system_error>
#include <unordered_map>
#include <unordered_set>

namespace hola::media {

namespace {

namespace fs = std::filesystem;
constexpr std::string_view kQueueSnapshotHeader = "HOLA_MEDIA_INGEST_QUEUE_SNAPSHOT_V1";
constexpr const char* kDomain = "media.ingest_discovery";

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
                "Recovery snapshot field has a trailing escape: " + std::string(field_name),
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
                    "Recovery snapshot field has an unknown escape sequence: " +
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
            "Recovery snapshot field is not a valid integer: " + std::string(field_name),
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
        "Recovery snapshot field is not a valid boolean: " + std::string(field_name),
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
            "Recovery snapshot field is not a valid StableId: " + std::string(field_name),
            kDomain);
    }
    return parsed.value();
}

Result<media_fmt::VolumeKind> parse_volume_kind(std::string_view text) {
    using Kind = media_fmt::VolumeKind;
    if (text == media_fmt::volume_kind_name(Kind::Unknown)) return Kind::Unknown;
    if (text == media_fmt::volume_kind_name(Kind::CameraCard)) return Kind::CameraCard;
    if (text == media_fmt::volume_kind_name(Kind::AudioCard)) return Kind::AudioCard;
    if (text == media_fmt::volume_kind_name(Kind::FieldSsd)) return Kind::FieldSsd;
    return Status::invalid_argument("Recovery snapshot field is not a valid volume kind", kDomain);
}

Result<media_fmt::VolumeLayoutKind> parse_volume_layout(std::string_view text) {
    using Kind = media_fmt::VolumeLayoutKind;
    if (text == media_fmt::volume_layout_name(Kind::Unknown)) return Kind::Unknown;
    if (text == media_fmt::volume_layout_name(Kind::GenericFilesystem)) return Kind::GenericFilesystem;
    if (text == media_fmt::volume_layout_name(Kind::DcimCamera)) return Kind::DcimCamera;
    if (text == media_fmt::volume_layout_name(Kind::PanasonicP2)) return Kind::PanasonicP2;
    if (text == media_fmt::volume_layout_name(Kind::CanonXf)) return Kind::CanonXf;
    if (text == media_fmt::volume_layout_name(Kind::SonyXdcam)) return Kind::SonyXdcam;
    if (text == media_fmt::volume_layout_name(Kind::Avchd)) return Kind::Avchd;
    if (text == media_fmt::volume_layout_name(Kind::AudioRecorder)) return Kind::AudioRecorder;
    if (text == media_fmt::volume_layout_name(Kind::SonyXavcS)) return Kind::SonyXavcS;
    if (text == media_fmt::volume_layout_name(Kind::CanonCrm)) return Kind::CanonCrm;
    if (text == media_fmt::volume_layout_name(Kind::BlackmagicRaw)) return Kind::BlackmagicRaw;
    if (text == media_fmt::volume_layout_name(Kind::RedcodeRaw)) return Kind::RedcodeRaw;
    if (text == media_fmt::volume_layout_name(Kind::ArriRaw)) return Kind::ArriRaw;
    return Status::invalid_argument("Recovery snapshot field is not a valid volume layout", kDomain);
}

Result<IngestQueueItemState> parse_queue_item_state(std::string_view text) {
    using State = IngestQueueItemState;
    if (text == ingest_queue_item_state_name(State::Pending)) return State::Pending;
    if (text == ingest_queue_item_state_name(State::Claimed)) return State::Claimed;
    if (text == ingest_queue_item_state_name(State::Completed)) return State::Completed;
    if (text == ingest_queue_item_state_name(State::Ignored)) return State::Ignored;
    if (text == ingest_queue_item_state_name(State::Failed)) return State::Failed;
    return Status::invalid_argument("Recovery snapshot field is not a valid queue state", kDomain);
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
                "Failed to create ingest queue snapshot parent directory: " +
                    parent.generic_string(),
                kDomain);
        }
    }
    return io::write_text_file(output_path, content);
}

struct PendingCandidate {
    std::string watch_root_path;
    std::string candidate_path;
    i32 root_index = 0;
    i32 depth = 0;
    DiscoveryRoot root;
};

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

std::string fold_windows_path(std::string_view value) {
    std::string out(value);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return out;
}

i64 now_utc_seconds() {
    const auto now = std::chrono::system_clock::now();
    return static_cast<i64>(std::chrono::duration_cast<std::chrono::seconds>(
        now.time_since_epoch()).count());
}

bool is_hidden_name(std::string_view name) {
    return !name.empty() && name.front() == '.';
}

bool has_direct_media(const media_fmt::VolumeInventory& inventory) {
    return std::any_of(inventory.entries.begin(), inventory.entries.end(), [](const auto& entry) {
        return !entry.is_directory && entry.is_media && path::parent(entry.normalized_relative_path).empty();
    });
}

bool qualifies_volume(const media_fmt::VolumeInventory& inventory,
                      const DiscoveryRequest& request) {
    if (inventory.media_file_count < request.minimum_media_files &&
        inventory.detected_markers.empty()) {
        return false;
    }

    const bool known_layout =
        inventory.layout != media_fmt::VolumeLayoutKind::Unknown &&
        inventory.layout != media_fmt::VolumeLayoutKind::GenericFilesystem;
    const bool classified_generic_layout =
        inventory.layout == media_fmt::VolumeLayoutKind::GenericFilesystem &&
        inventory.kind != media_fmt::VolumeKind::Unknown;

    if (!request.include_generic_filesystem &&
        inventory.layout == media_fmt::VolumeLayoutKind::GenericFilesystem) {
        return false;
    }
    if (!request.include_unknown_layouts &&
        inventory.layout == media_fmt::VolumeLayoutKind::Unknown &&
        inventory.kind == media_fmt::VolumeKind::Unknown) {
        return false;
    }

    if (inventory.layout == media_fmt::VolumeLayoutKind::GenericFilesystem &&
        !has_direct_media(inventory) &&
        !known_layout &&
        !classified_generic_layout &&
        inventory.detected_markers.empty()) {
        return false;
    }

    return inventory.media_file_count > 0 ||
           known_layout ||
           classified_generic_layout ||
           !inventory.detected_markers.empty();
}

void emit_progress(Signal<DiscoveryProgress>* progress,
                   i32 root_index,
                   i32 root_count,
                   i32 depth,
                   i64 scanned_directories,
                   i64 discovered_volumes,
                   i64 current_files,
                   i64 current_bytes,
                   const std::string& watch_root_path,
                   const std::string& current_path,
                   const std::string& message) {
    if (!progress) {
        return;
    }

    DiscoveryProgress state;
    state.root_index = root_index;
    state.root_count = root_count;
    state.current_depth = depth;
    state.scanned_directories = scanned_directories;
    state.discovered_volumes = discovered_volumes;
    state.current_files = current_files;
    state.current_bytes = current_bytes;
    state.watch_root_path = watch_root_path;
    state.current_path = current_path;
    state.message = message;
    progress->emit(state);
}

void enqueue_children(std::deque<PendingCandidate>& pending,
                      std::unordered_set<std::string>& enqueued,
                      const PendingCandidate& parent) {
    std::error_code ec;
    const fs::path parent_path(parent.candidate_path);
    if (!fs::exists(parent_path, ec) || !fs::is_directory(parent_path, ec)) {
        return;
    }

    for (fs::directory_iterator it(parent_path, fs::directory_options::skip_permission_denied, ec), end;
         it != end;
         it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }

        const fs::directory_entry& entry = *it;
        if (!entry.is_directory(ec)) {
            ec.clear();
            continue;
        }
        if (entry.is_symlink(ec)) {
            ec.clear();
            continue;
        }

        const std::string name = entry.path().filename().generic_string();
        if (!parent.root.include_hidden_directories && is_hidden_name(name)) {
            continue;
        }

        const std::string normalized_child = normalize_absolute_path(entry.path());
        const std::string key = fold_windows_path(normalized_child);
        if (!enqueued.insert(key).second) {
            continue;
        }

        PendingCandidate child = parent;
        child.candidate_path = normalized_child;
        child.depth += 1;
        pending.push_back(std::move(child));
    }
}

std::vector<DiscoveredVolume> sorted_volumes(std::vector<DiscoveredVolume> volumes) {
    std::sort(volumes.begin(), volumes.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.root_path < rhs.root_path;
    });
    return volumes;
}

std::vector<DiscoveryEvent> sorted_events(std::vector<DiscoveryEvent> events) {
    std::sort(events.begin(), events.end(), [](const auto& lhs, const auto& rhs) {
        const std::string& lhs_path = lhs.kind == DiscoveryEventKind::Removed
            ? lhs.previous_volume.root_path
            : lhs.current_volume.root_path;
        const std::string& rhs_path = rhs.kind == DiscoveryEventKind::Removed
            ? rhs.previous_volume.root_path
            : rhs.current_volume.root_path;
        if (lhs_path != rhs_path) {
            return lhs_path < rhs_path;
        }
        return static_cast<i32>(lhs.kind) < static_cast<i32>(rhs.kind);
    });
    return events;
}

DiscoverySnapshot finalize_snapshot(DiscoverySnapshot snapshot) {
    snapshot.volumes = sorted_volumes(std::move(snapshot.volumes));
    return snapshot;
}

Result<DiscoverySnapshot> scan_impl(const DiscoveryRequest& request,
                                    Signal<DiscoveryProgress>* progress,
                                    CancelToken* cancel) {
    if (request.roots.empty()) {
        return Status::invalid_argument("Discovery request has no roots", "media.ingest_discovery");
    }

    DiscoverySnapshot snapshot;
    snapshot.request = request;
    snapshot.scanned_utc_seconds = now_utc_seconds();

    std::deque<PendingCandidate> pending;
    std::unordered_set<std::string> enqueued;
    std::unordered_set<std::string> discovered_paths;
    i64 scanned_directories = 0;

    for (size_t i = 0; i < request.roots.size(); ++i) {
        const DiscoveryRoot& root = request.roots[i];
        if (root.path.empty()) {
            return Status::invalid_argument("Discovery root path is empty", "media.ingest_discovery");
        }
        if (root.max_depth < 0) {
            return Status::invalid_argument(
                "Discovery root max_depth must be non-negative",
                "media.ingest_discovery");
        }
        if (request.minimum_media_files < 0) {
            return Status::invalid_argument(
                "Discovery request minimum_media_files must be non-negative",
                "media.ingest_discovery");
        }

        const std::string normalized_root = normalize_absolute_path(fs::path(root.path));
        std::error_code ec;
        if (!fs::exists(fs::path(normalized_root), ec)) {
            return Status::not_found("Discovery root not found: " + normalized_root, "media.ingest_discovery");
        }
        if (!fs::is_directory(fs::path(normalized_root), ec)) {
            return Status::invalid_argument(
                "Discovery root is not a directory: " + normalized_root,
                "media.ingest_discovery");
        }

        PendingCandidate candidate;
        candidate.watch_root_path = normalized_root;
        candidate.candidate_path = normalized_root;
        candidate.root_index = static_cast<i32>(i + 1);
        candidate.depth = 0;
        candidate.root = root;

        if (root.inspect_root) {
            pending.push_back(candidate);
            enqueued.insert(fold_windows_path(normalized_root));
        } else if (root.scan_children) {
            enqueue_children(pending, enqueued, candidate);
        }
    }

    while (!pending.empty()) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Discovery scan cancelled", "media.ingest_discovery");
        }

        PendingCandidate candidate = std::move(pending.front());
        pending.pop_front();
        scanned_directories += 1;

        Signal<media_fmt::VolumeScanProgress> nested_progress;
        i64 nested_files = 0;
        i64 nested_bytes = 0;
        if (progress) {
            nested_progress.connect([&](media_fmt::VolumeScanProgress state) {
                nested_files = state.visited_files;
                nested_bytes = state.total_bytes;
                emit_progress(progress,
                              candidate.root_index,
                              static_cast<i32>(request.roots.size()),
                              candidate.depth,
                              scanned_directories,
                              static_cast<i64>(snapshot.volumes.size()),
                              nested_files,
                              nested_bytes,
                              candidate.watch_root_path,
                              candidate.candidate_path,
                              "scanning");
            });
        }

        auto inventory_result = media_fmt::VolumeInspector::inspect(candidate.candidate_path,
                                                                    progress ? &nested_progress : nullptr,
                                                                    cancel);
        if (!inventory_result) {
            if (inventory_result.error().code() == StatusCode::Cancelled) {
                return inventory_result.error();
            }
            continue;
        }

        const auto& inventory = inventory_result.value();
        const bool qualifies = qualifies_volume(inventory, request);

        if (qualifies) {
            const std::string key = fold_windows_path(inventory.normalized_root_path);
            if (discovered_paths.insert(key).second) {
                DiscoveredVolume volume;
                volume.discovery_id = StableId::generate();
                volume.watch_root_path = candidate.watch_root_path;
                volume.root_path = inventory.normalized_root_path;
                volume.fingerprint = inventory.directory_fingerprint;
                volume.inventory = inventory;
                volume.depth = candidate.depth;
                volume.priority = candidate.root.priority;
                volume.auto_queue = candidate.root.auto_queue;
                volume.first_seen_utc_seconds = snapshot.scanned_utc_seconds;
                volume.last_seen_utc_seconds = snapshot.scanned_utc_seconds;
                snapshot.volumes.push_back(std::move(volume));

                emit_progress(progress,
                              candidate.root_index,
                              static_cast<i32>(request.roots.size()),
                              candidate.depth,
                              scanned_directories,
                              static_cast<i64>(snapshot.volumes.size()),
                              inventory.file_count,
                              inventory.total_bytes,
                              candidate.watch_root_path,
                              candidate.candidate_path,
                              "discovered");
            }
        }

        if (!candidate.root.scan_children) {
            continue;
        }
        if (candidate.depth >= candidate.root.max_depth) {
            continue;
        }
        if (qualifies && candidate.root.stop_at_volume_boundary) {
            continue;
        }

        enqueue_children(pending, enqueued, candidate);
    }

    return finalize_snapshot(std::move(snapshot));
}

bool volume_changed(const DiscoveredVolume& previous, const DiscoveredVolume& current) {
    return previous.root_path != current.root_path ||
           previous.fingerprint != current.fingerprint ||
           previous.priority != current.priority ||
           previous.auto_queue != current.auto_queue ||
           previous.depth != current.depth ||
           previous.watch_root_path != current.watch_root_path;
}

std::string volume_change_reason(const DiscoveredVolume& previous, const DiscoveredVolume& current) {
    if (previous.root_path != current.root_path) {
        return "root_path_changed";
    }
    if (previous.fingerprint != current.fingerprint) {
        return "fingerprint_changed";
    }
    if (previous.priority != current.priority) {
        return "priority_changed";
    }
    if (previous.auto_queue != current.auto_queue) {
        return "queue_policy_changed";
    }
    if (previous.depth != current.depth || previous.watch_root_path != current.watch_root_path) {
        return "location_policy_changed";
    }
    return "updated";
}

IngestQueueItem make_queue_item(const DiscoveredVolume& volume, i64 updated_utc_seconds) {
    IngestQueueItem item;
    item.queue_id = StableId::generate();
    item.discovery_id = volume.discovery_id;
    item.watch_root_path = volume.watch_root_path;
    item.root_path = volume.root_path;
    item.volume_name = volume.inventory.volume_name;
    item.fingerprint = volume.fingerprint;
    item.kind = volume.inventory.kind;
    item.layout = volume.inventory.layout;
    item.total_bytes = volume.inventory.total_bytes;
    item.media_bytes = volume.inventory.media_bytes;
    item.clip_count = volume.inventory.clip_count;
    item.priority = volume.priority;
    item.present = true;
    item.state = volume.auto_queue ? IngestQueueItemState::Pending : IngestQueueItemState::Ignored;
    item.first_seen_utc_seconds = volume.first_seen_utc_seconds;
    item.last_seen_utc_seconds = volume.last_seen_utc_seconds;
    item.updated_utc_seconds = updated_utc_seconds;
    if (!volume.auto_queue) {
        item.note = "auto_queue_disabled";
    }
    return item;
}

bool queue_claim_order(const IngestQueueItem& lhs, const IngestQueueItem& rhs) {
    if (lhs.priority != rhs.priority) {
        return lhs.priority > rhs.priority;
    }
    if (lhs.first_seen_utc_seconds != rhs.first_seen_utc_seconds) {
        return lhs.first_seen_utc_seconds < rhs.first_seen_utc_seconds;
    }
    return lhs.root_path < rhs.root_path;
}

std::vector<IngestQueueItem> sorted_items(std::vector<IngestQueueItem> items) {
    std::sort(items.begin(), items.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.state != rhs.state) {
            return static_cast<i32>(lhs.state) < static_cast<i32>(rhs.state);
        }
        if (lhs.present != rhs.present) {
            return lhs.present > rhs.present;
        }
        return queue_claim_order(lhs, rhs);
    });
    return items;
}

} // namespace

std::string_view discovery_event_kind_name(DiscoveryEventKind kind) {
    switch (kind) {
        case DiscoveryEventKind::Added: return "added";
        case DiscoveryEventKind::Modified: return "modified";
        case DiscoveryEventKind::Removed: return "removed";
        default: return "unknown";
    }
}

std::string_view ingest_queue_item_state_name(IngestQueueItemState state) {
    switch (state) {
        case IngestQueueItemState::Pending: return "pending";
        case IngestQueueItemState::Claimed: return "claimed";
        case IngestQueueItemState::Completed: return "completed";
        case IngestQueueItemState::Ignored: return "ignored";
        case IngestQueueItemState::Failed: return "failed";
        default: return "unknown";
    }
}

Result<DiscoverySnapshot> IngestDiscovery::scan(const DiscoveryRequest& request,
                                                Signal<DiscoveryProgress>* progress,
                                                CancelToken* cancel) {
    return scan_impl(request, progress, cancel);
}

Result<DiscoveryRefreshResult> IngestDiscovery::refresh(const DiscoveryRequest& request,
                                                        const DiscoverySnapshot& previous,
                                                        Signal<DiscoveryProgress>* progress,
                                                        CancelToken* cancel) {
    auto current_result = scan_impl(request, progress, cancel);
    if (!current_result) {
        return current_result.error();
    }

    DiscoveryRefreshResult refresh;
    refresh.snapshot = std::move(current_result.value());

    struct PreviousVolumeState {
        DiscoveredVolume volume;
        bool matched = false;
    };

    std::vector<PreviousVolumeState> previous_volumes;
    previous_volumes.reserve(previous.volumes.size());

    std::unordered_map<std::string, size_t> previous_by_path;
    previous_by_path.reserve(previous.volumes.size());

    std::unordered_map<std::string, std::vector<size_t>> previous_by_fingerprint;
    previous_by_fingerprint.reserve(previous.volumes.size());

    for (const auto& volume : previous.volumes) {
        const size_t index = previous_volumes.size();
        previous_volumes.push_back({volume, false});
        previous_by_path.emplace(fold_windows_path(volume.root_path), index);
        if (!volume.fingerprint.empty()) {
            previous_by_fingerprint[volume.fingerprint].push_back(index);
        }
    }

    const auto find_unique_previous_by_fingerprint =
        [&](std::string_view fingerprint,
            std::string_view watch_root_path) -> PreviousVolumeState* {
        if (fingerprint.empty()) {
            return nullptr;
        }

        auto it = previous_by_fingerprint.find(std::string(fingerprint));
        if (it == previous_by_fingerprint.end()) {
            return nullptr;
        }

        PreviousVolumeState* preferred = nullptr;
        PreviousVolumeState* fallback = nullptr;
        bool preferred_ambiguous = false;
        bool fallback_ambiguous = false;

        for (size_t index : it->second) {
            auto& candidate = previous_volumes[index];
            if (candidate.matched) {
                continue;
            }

            if (candidate.volume.watch_root_path == watch_root_path) {
                if (preferred != nullptr) {
                    preferred_ambiguous = true;
                } else {
                    preferred = &candidate;
                }
            }

            if (fallback != nullptr) {
                fallback_ambiguous = true;
            } else {
                fallback = &candidate;
            }
        }

        if (preferred != nullptr) {
            return preferred_ambiguous ? nullptr : preferred;
        }
        if (fallback != nullptr && !fallback_ambiguous) {
            return fallback;
        }
        return nullptr;
    };

    for (auto& current : refresh.snapshot.volumes) {
        PreviousVolumeState* matched_previous = nullptr;

        const std::string key = fold_windows_path(current.root_path);
        auto previous_it = previous_by_path.find(key);
        if (previous_it != previous_by_path.end() &&
            !previous_volumes[previous_it->second].matched) {
            matched_previous = &previous_volumes[previous_it->second];
        } else {
            matched_previous =
                find_unique_previous_by_fingerprint(current.fingerprint, current.watch_root_path);
        }

        if (matched_previous == nullptr) {
            DiscoveryEvent event;
            event.kind = DiscoveryEventKind::Added;
            event.reason = "new_volume";
            event.current_volume = current;
            refresh.events.push_back(std::move(event));
            continue;
        }

        matched_previous->matched = true;
        const DiscoveredVolume& prior = matched_previous->volume;
        current.discovery_id = prior.discovery_id;
        current.first_seen_utc_seconds = prior.first_seen_utc_seconds;
        current.last_seen_utc_seconds = refresh.snapshot.scanned_utc_seconds;

        if (volume_changed(prior, current)) {
            DiscoveryEvent event;
            event.kind = DiscoveryEventKind::Modified;
            event.reason = volume_change_reason(prior, current);
            event.previous_volume = prior;
            event.current_volume = current;
            refresh.events.push_back(std::move(event));
        }

    }

    for (const auto& prior : previous_volumes) {
        if (prior.matched) {
            continue;
        }
        DiscoveryEvent event;
        event.kind = DiscoveryEventKind::Removed;
        event.reason = "volume_missing";
        event.previous_volume = prior.volume;
        refresh.events.push_back(std::move(event));
    }

    refresh.events = sorted_events(std::move(refresh.events));
    return refresh;
}

IngestDiscoveryWatcher::~IngestDiscoveryWatcher() {
    stop();
}

Result<void> IngestDiscoveryWatcher::start(const DiscoveryWatchRequest& request,
                                           IngestQueue* queue) {
    if (request.poll_interval_ms <= 0) {
        return Status::invalid_argument(
            "Discovery watch poll_interval_ms must be positive",
            "media.ingest_discovery");
    }
    if (request.discovery_request.roots.empty()) {
        return Status::invalid_argument(
            "Discovery watch request has no roots",
            "media.ingest_discovery");
    }
    if (request.discovery_request.minimum_media_files < 0) {
        return Status::invalid_argument(
            "Discovery watch request minimum_media_files must be non-negative",
            "media.ingest_discovery");
    }
    for (const auto& root : request.discovery_request.roots) {
        if (root.path.empty()) {
            return Status::invalid_argument(
                "Discovery watch root path is empty",
                "media.ingest_discovery");
        }
        if (root.max_depth < 0) {
            return Status::invalid_argument(
                "Discovery watch root max_depth must be non-negative",
                "media.ingest_discovery");
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (running_ || worker_.joinable()) {
        return Status::already_exists(
            "Ingest discovery watcher is already running",
            "media.ingest_discovery");
    }

    request_ = request;
    snapshot_ = {};
    has_snapshot_ = false;
    running_ = true;
    stop_requested_ = false;
    refresh_index_ = 0;
    last_refresh_utc_seconds = 0;
    queue_size_ = 0;
    pending_queue_items_ = 0;
    last_error_ = {};
    queue_ = queue;
    active_cancel_ = std::make_unique<CancelToken>();
    worker_ = std::thread([this]() {
        run_loop();
    });
    return {};
}

void IngestDiscoveryWatcher::stop() {
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!worker_.joinable() && !running_) {
            return;
        }

        stop_requested_ = true;
        if (active_cancel_) {
            active_cancel_->cancel_with_reason("watcher_stopped");
        }
        wake_.notify_all();
        worker = std::move(worker_);
    }

    if (worker.joinable()) {
        worker.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
    active_cancel_.reset();
    queue_ = nullptr;
}

bool IngestDiscoveryWatcher::running() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
}

DiscoveryWatchState IngestDiscoveryWatcher::state() const {
    std::lock_guard<std::mutex> lock(mutex_);

    DiscoveryWatchState state;
    state.running = running_;
    state.refresh_index = refresh_index_;
    state.last_refresh_utc_seconds = last_refresh_utc_seconds;
    state.queue_size = queue_size_;
    state.pending_queue_items = pending_queue_items_;
    state.last_error = last_error_;
    return state;
}

Result<DiscoverySnapshot> IngestDiscoveryWatcher::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!has_snapshot_) {
        return Status::not_found(
            "Discovery watcher has not produced a snapshot yet",
            "media.ingest_discovery");
    }
    return snapshot_;
}

void IngestDiscoveryWatcher::run_loop() {
    DiscoveryWatchRequest request;
    CancelToken* cancel = nullptr;
    IngestQueue* queue = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        request = request_;
        cancel = active_cancel_.get();
        queue = queue_;
    }

    auto should_stop = [this]() {
        std::lock_guard<std::mutex> lock(mutex_);
        return stop_requested_;
    };

    auto wait_interval = [this, &request]() {
        std::unique_lock<std::mutex> lock(mutex_);
        return wake_.wait_for(lock,
                              std::chrono::milliseconds(request.poll_interval_ms),
                              [this]() {
                                  return stop_requested_;
                              });
    };

    auto set_error = [this](const Status& status) {
        std::lock_guard<std::mutex> lock(mutex_);
        last_error_ = status;
    };

    auto commit_snapshot = [this, queue](const DiscoverySnapshot& snapshot,
                                         i64 refresh_index) {
        size_t queue_size = 0;
        size_t pending_queue_items = 0;
        if (queue != nullptr) {
            queue_size = queue->size();
            pending_queue_items = queue->pending_count();
        }

        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_ = snapshot;
        has_snapshot_ = true;
        refresh_index_ = refresh_index;
        last_refresh_utc_seconds = snapshot.scanned_utc_seconds;
        queue_size_ = queue_size;
        pending_queue_items_ = pending_queue_items;
        last_error_ = {};
    };

    auto emit_update = [this](const DiscoverySnapshot& snapshot,
                              std::vector<DiscoveryEvent> events,
                              i64 refresh_index,
                              size_t queue_size,
                              size_t pending_queue_items,
                              bool initial_scan) {
        DiscoveryWatchUpdate update;
        update.snapshot = snapshot;
        update.events = std::move(events);
        update.refresh_index = refresh_index;
        update.queue_size = queue_size;
        update.pending_queue_items = pending_queue_items;
        update.initial_scan = initial_scan;
        on_update.emit(update);
    };

    Signal<DiscoveryProgress> forwarded_progress;
    forwarded_progress.connect([this](DiscoveryProgress progress) {
        on_progress.emit(progress);
    });

    DiscoverySnapshot current_snapshot;
    bool has_current_snapshot = false;
    i64 refresh_index = 0;

    while (!should_stop()) {
        if (!has_current_snapshot) {
            auto scan_result = IngestDiscovery::scan(request.discovery_request,
                                                     &forwarded_progress,
                                                     cancel);
            if (!scan_result) {
                if (scan_result.error().code() == StatusCode::Cancelled && should_stop()) {
                    break;
                }
                set_error(scan_result.error());
                on_error.emit(scan_result.error());
                if (wait_interval()) {
                    break;
                }
                continue;
            }

            current_snapshot = std::move(scan_result.value());
            if (queue != nullptr) {
                auto apply_result = queue->apply(current_snapshot);
                if (!apply_result) {
                    set_error(apply_result.error());
                    on_error.emit(apply_result.error());
                    if (wait_interval()) {
                        break;
                    }
                    continue;
                }
            }

            has_current_snapshot = true;
            commit_snapshot(current_snapshot, refresh_index);

            size_t queue_size = 0;
            size_t pending_queue_items = 0;
            if (queue != nullptr) {
                queue_size = queue->size();
                pending_queue_items = queue->pending_count();
            }

            if (request.emit_initial_update) {
                emit_update(current_snapshot,
                            {},
                            refresh_index,
                            queue_size,
                            pending_queue_items,
                            true);
            }
            continue;
        }

        if (wait_interval()) {
            break;
        }

        auto refresh_result = IngestDiscovery::refresh(request.discovery_request,
                                                       current_snapshot,
                                                       &forwarded_progress,
                                                       cancel);
        if (!refresh_result) {
            if (refresh_result.error().code() == StatusCode::Cancelled && should_stop()) {
                break;
            }
            set_error(refresh_result.error());
            on_error.emit(refresh_result.error());
            continue;
        }

        DiscoveryRefreshResult refresh = std::move(refresh_result.value());
        if (queue != nullptr) {
            auto apply_result = queue->apply(refresh);
            if (!apply_result) {
                set_error(apply_result.error());
                on_error.emit(apply_result.error());
                continue;
            }
        }

        current_snapshot = refresh.snapshot;
        refresh_index += 1;
        commit_snapshot(current_snapshot, refresh_index);

        size_t queue_size = 0;
        size_t pending_queue_items = 0;
        if (queue != nullptr) {
            queue_size = queue->size();
            pending_queue_items = queue->pending_count();
        }

        if (request.emit_empty_refreshes || !refresh.events.empty()) {
            emit_update(current_snapshot,
                        std::move(refresh.events),
                        refresh_index,
                        queue_size,
                        pending_queue_items,
                        false);
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
}

Result<void> IngestQueue::apply(const DiscoverySnapshot& snapshot) {
    const i64 applied_utc_seconds =
        snapshot.scanned_utc_seconds > 0 ? snapshot.scanned_utc_seconds : now_utc_seconds();
    constexpr size_t kNoMatch = static_cast<size_t>(-1);

    std::lock_guard<std::mutex> lock(mutex_);
    std::unordered_set<std::string> previously_present_claimed_roots;
    previously_present_claimed_roots.reserve(items_.size());
    std::unordered_set<size_t> matched_item_indices;
    matched_item_indices.reserve(items_.size());
    for (auto& item : items_) {
        if (item.present && item.state == IngestQueueItemState::Claimed) {
            previously_present_claimed_roots.insert(fold_windows_path(item.root_path));
        }
        item.present = false;
        item.updated_utc_seconds = applied_utc_seconds;
    }

    for (const auto& volume : snapshot.volumes) {
        const std::string key = fold_windows_path(volume.root_path);
        size_t item_index = kNoMatch;

        for (size_t i = 0; i < items_.size(); ++i) {
            if (matched_item_indices.contains(i)) {
                continue;
            }
            if (fold_windows_path(items_[i].root_path) == key) {
                item_index = i;
                break;
            }
        }

        const auto find_unique_match = [&](auto&& predicate) {
            size_t match_index = kNoMatch;
            for (size_t i = 0; i < items_.size(); ++i) {
                if (matched_item_indices.contains(i) || !predicate(items_[i])) {
                    continue;
                }
                if (match_index != kNoMatch) {
                    return kNoMatch;
                }
                match_index = i;
            }
            return match_index;
        };

        if (item_index == kNoMatch && !volume.discovery_id.is_nil()) {
            item_index = find_unique_match([&](const IngestQueueItem& item) {
                return item.discovery_id == volume.discovery_id;
            });
        }

        if (item_index == kNoMatch && !volume.fingerprint.empty()) {
            item_index = find_unique_match([&](const IngestQueueItem& item) {
                return item.fingerprint == volume.fingerprint &&
                       item.watch_root_path == volume.watch_root_path;
            });
        }

        if (item_index == kNoMatch && !volume.fingerprint.empty()) {
            item_index = find_unique_match([&](const IngestQueueItem& item) {
                return item.fingerprint == volume.fingerprint;
            });
        }

        if (item_index == kNoMatch) {
            items_.push_back(make_queue_item(volume, applied_utc_seconds));
            matched_item_indices.insert(items_.size() - 1);
            continue;
        }

        matched_item_indices.insert(item_index);
        IngestQueueItem& item = items_[item_index];
        const bool changed = item.fingerprint != volume.fingerprint ||
                             item.priority != volume.priority ||
                             item.watch_root_path != volume.watch_root_path ||
                             item.kind != volume.inventory.kind ||
                             item.layout != volume.inventory.layout;
        const bool ignored_by_auto_queue_policy =
            item.state == IngestQueueItemState::Ignored &&
            item.note == "auto_queue_disabled";
        const bool reappeared_after_claim =
            item.state == IngestQueueItemState::Claimed &&
            !previously_present_claimed_roots.contains(key);

        item.discovery_id = volume.discovery_id;
        item.watch_root_path = volume.watch_root_path;
        item.root_path = volume.root_path;
        item.volume_name = volume.inventory.volume_name;
        item.fingerprint = volume.fingerprint;
        item.kind = volume.inventory.kind;
        item.layout = volume.inventory.layout;
        item.total_bytes = volume.inventory.total_bytes;
        item.media_bytes = volume.inventory.media_bytes;
        item.clip_count = volume.inventory.clip_count;
        item.priority = volume.priority;
        item.present = true;
        item.first_seen_utc_seconds = std::min(item.first_seen_utc_seconds > 0
                                                   ? item.first_seen_utc_seconds
                                                   : volume.first_seen_utc_seconds,
                                               volume.first_seen_utc_seconds);
        item.last_seen_utc_seconds = volume.last_seen_utc_seconds;
        item.updated_utc_seconds = applied_utc_seconds;

        if (reappeared_after_claim) {
            item.state = IngestQueueItemState::Pending;
            item.note = "volume_reappeared";
            continue;
        }

        if (!volume.auto_queue) {
            if (item.state == IngestQueueItemState::Pending ||
                item.state == IngestQueueItemState::Claimed) {
                item.state = IngestQueueItemState::Ignored;
            }
            item.note = "auto_queue_disabled";
            continue;
        }

        if (ignored_by_auto_queue_policy) {
            item.state = IngestQueueItemState::Pending;
            item.note = "queue_policy_changed";
            continue;
        }

        if (changed &&
            item.state != IngestQueueItemState::Pending &&
            item.state != IngestQueueItemState::Claimed) {
            item.state = IngestQueueItemState::Pending;
            item.note = "volume_updated";
        } else if (item.note == "auto_queue_disabled") {
            item.note.clear();
        }
    }

    return {};
}

Result<void> IngestQueue::apply(const DiscoveryRefreshResult& refresh) {
    return apply(refresh.snapshot);
}

Result<IngestQueueItem> IngestQueue::claim_next() {
    std::lock_guard<std::mutex> lock(mutex_);

    IngestQueueItem* best = nullptr;
    for (auto& item : items_) {
        if (!item.present || item.state != IngestQueueItemState::Pending) {
            continue;
        }
        if (best == nullptr || queue_claim_order(item, *best)) {
            best = &item;
        }
    }

    if (best == nullptr) {
        return Status::not_found("No pending ingest volumes available", "media.ingest_discovery");
    }

    best->state = IngestQueueItemState::Claimed;
    best->attempt_count += 1;
    best->updated_utc_seconds = now_utc_seconds();
    best->note.clear();
    return *best;
}

size_t IngestQueue::recover_claimed_items(std::string_view note) {
    std::lock_guard<std::mutex> lock(mutex_);

    size_t recovered = 0;
    const i64 updated_utc_seconds = now_utc_seconds();
    for (auto& item : items_) {
        if (item.state != IngestQueueItemState::Claimed) {
            continue;
        }
        item.state = IngestQueueItemState::Pending;
        item.updated_utc_seconds = updated_utc_seconds;
        item.note.assign(note.begin(), note.end());
        ++recovered;
    }

    return recovered;
}

Result<void> IngestQueue::mark_completed(const StableId& queue_id, std::string_view note) {
    return update_item_state(queue_id, IngestQueueItemState::Completed, note);
}

Result<void> IngestQueue::mark_failed(const StableId& queue_id, std::string_view note) {
    return update_item_state(queue_id, IngestQueueItemState::Failed, note);
}

Result<void> IngestQueue::mark_ignored(const StableId& queue_id, std::string_view note) {
    return update_item_state(queue_id, IngestQueueItemState::Ignored, note);
}

Result<void> IngestQueue::requeue(const StableId& queue_id, std::string_view note) {
    return update_item_state(queue_id, IngestQueueItemState::Pending, note);
}

Result<IngestQueueItem> IngestQueue::find(const StableId& queue_id) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto item_it = std::find_if(items_.begin(), items_.end(), [&](const IngestQueueItem& item) {
        return item.queue_id == queue_id;
    });
    if (item_it == items_.end()) {
        return Status::not_found("Ingest queue item was not found", "media.ingest_discovery");
    }
    return *item_it;
}

Result<IngestQueueItem> IngestQueue::find_by_root(std::string_view root_path) const {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string key = fold_windows_path(path::normalize(root_path));
    auto item_it = std::find_if(items_.begin(), items_.end(), [&](const IngestQueueItem& item) {
        return fold_windows_path(item.root_path) == key;
    });
    if (item_it == items_.end()) {
        return Status::not_found("Ingest queue root was not found", "media.ingest_discovery");
    }
    return *item_it;
}

std::vector<IngestQueueItem> IngestQueue::items() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sorted_items(items_);
}

std::vector<IngestQueueItem> IngestQueue::items(IngestQueueItemState state) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<IngestQueueItem> filtered;
    filtered.reserve(items_.size());
    for (const auto& item : items_) {
        if (item.state == state) {
            filtered.push_back(item);
        }
    }
    return sorted_items(std::move(filtered));
}

size_t IngestQueue::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return items_.size();
}

size_t IngestQueue::pending_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<size_t>(std::count_if(items_.begin(), items_.end(), [](const IngestQueueItem& item) {
        return item.present && item.state == IngestQueueItemState::Pending;
    }));
}

Result<void> IngestQueue::update_item_state(const StableId& queue_id,
                                            IngestQueueItemState state,
                                            std::string_view note) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto item_it = std::find_if(items_.begin(), items_.end(), [&](const IngestQueueItem& item) {
        return item.queue_id == queue_id;
    });
    if (item_it == items_.end()) {
        return Status::not_found("Ingest queue item was not found", "media.ingest_discovery");
    }

    item_it->state = state;
    item_it->updated_utc_seconds = now_utc_seconds();
    item_it->note.assign(note.begin(), note.end());
    return {};
}

Result<void> IngestQueue::write_recovery_snapshot(std::string_view output_path) const {
    std::string content;
    content.append(kQueueSnapshotHeader);
    content.push_back('\n');

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& item : items_) {
        content.append("item");
        append_recovery_field(content, item.queue_id.to_string());
        append_recovery_field(content, item.discovery_id.to_string());
        append_recovery_field(content, item.watch_root_path);
        append_recovery_field(content, item.root_path);
        append_recovery_field(content, item.volume_name);
        append_recovery_field(content, item.fingerprint);
        append_recovery_field(content, media_fmt::volume_kind_name(item.kind));
        append_recovery_field(content, media_fmt::volume_layout_name(item.layout));
        append_recovery_integer(content, item.total_bytes);
        append_recovery_integer(content, item.media_bytes);
        append_recovery_integer(content, item.clip_count);
        append_recovery_integer(content, item.priority);
        append_recovery_integer(content, item.attempt_count);
        append_recovery_bool(content, item.present);
        append_recovery_field(content, ingest_queue_item_state_name(item.state));
        append_recovery_integer(content, item.first_seen_utc_seconds);
        append_recovery_integer(content, item.last_seen_utc_seconds);
        append_recovery_integer(content, item.updated_utc_seconds);
        append_recovery_field(content, item.note);
        content.push_back('\n');
    }

    return write_snapshot_file(output_path, content);
}

Result<void> IngestQueue::load_recovery_snapshot(std::string_view input_path) {
    auto read_result = io::read_text_file(input_path);
    if (!read_result) {
        return read_result.error();
    }

    std::vector<IngestQueueItem> loaded_items;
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
            if (line != kQueueSnapshotHeader) {
                return Status::invalid_argument(
                    "Invalid ingest queue recovery snapshot header",
                    kDomain);
            }
            saw_header = true;
            continue;
        }

        const auto fields = split_recovery_fields(line);
        if (fields.size() != 20 || fields[0] != "item") {
            return Status::invalid_argument(
                "Invalid ingest queue recovery snapshot row at line " +
                    std::to_string(line_number),
                kDomain);
        }

        IngestQueueItem item;
        auto queue_id = parse_recovery_id(fields[1], "queue_id");
        if (!queue_id) return queue_id.error();
        auto discovery_id = parse_recovery_id(fields[2], "discovery_id");
        if (!discovery_id) return discovery_id.error();
        auto watch_root_path = unescape_recovery_field(fields[3], "watch_root_path");
        if (!watch_root_path) return watch_root_path.error();
        auto root_path = unescape_recovery_field(fields[4], "root_path");
        if (!root_path) return root_path.error();
        auto volume_name = unescape_recovery_field(fields[5], "volume_name");
        if (!volume_name) return volume_name.error();
        auto fingerprint = unescape_recovery_field(fields[6], "fingerprint");
        if (!fingerprint) return fingerprint.error();
        auto kind = parse_volume_kind(fields[7]);
        if (!kind) return kind.error();
        auto layout = parse_volume_layout(fields[8]);
        if (!layout) return layout.error();
        auto total_bytes = parse_recovery_integer<i64>(fields[9], "total_bytes");
        if (!total_bytes) return total_bytes.error();
        auto media_bytes = parse_recovery_integer<i64>(fields[10], "media_bytes");
        if (!media_bytes) return media_bytes.error();
        auto clip_count = parse_recovery_integer<i64>(fields[11], "clip_count");
        if (!clip_count) return clip_count.error();
        auto priority = parse_recovery_integer<i32>(fields[12], "priority");
        if (!priority) return priority.error();
        auto attempt_count = parse_recovery_integer<i32>(fields[13], "attempt_count");
        if (!attempt_count) return attempt_count.error();
        auto present = parse_recovery_bool(fields[14], "present");
        if (!present) return present.error();
        auto state = parse_queue_item_state(fields[15]);
        if (!state) return state.error();
        auto first_seen = parse_recovery_integer<i64>(fields[16], "first_seen_utc_seconds");
        if (!first_seen) return first_seen.error();
        auto last_seen = parse_recovery_integer<i64>(fields[17], "last_seen_utc_seconds");
        if (!last_seen) return last_seen.error();
        auto updated = parse_recovery_integer<i64>(fields[18], "updated_utc_seconds");
        if (!updated) return updated.error();
        auto note = unescape_recovery_field(fields[19], "note");
        if (!note) return note.error();

        item.queue_id = queue_id.value();
        item.discovery_id = discovery_id.value();
        item.watch_root_path = std::move(watch_root_path.value());
        item.root_path = std::move(root_path.value());
        item.volume_name = std::move(volume_name.value());
        item.fingerprint = std::move(fingerprint.value());
        item.kind = kind.value();
        item.layout = layout.value();
        item.total_bytes = total_bytes.value();
        item.media_bytes = media_bytes.value();
        item.clip_count = clip_count.value();
        item.priority = priority.value();
        item.attempt_count = attempt_count.value();
        item.present = present.value();
        item.state = state.value();
        item.first_seen_utc_seconds = first_seen.value();
        item.last_seen_utc_seconds = last_seen.value();
        item.updated_utc_seconds = updated.value();
        item.note = std::move(note.value());
        loaded_items.push_back(std::move(item));
    }

    if (!saw_header) {
        return Status::invalid_argument("Ingest queue recovery snapshot is empty", kDomain);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    items_ = std::move(loaded_items);
    return {};
}

} // namespace hola::media
