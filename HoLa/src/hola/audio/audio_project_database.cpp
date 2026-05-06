#include "hola/audio/audio_project_database.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <unordered_set>

namespace hola::audio {
namespace {

using Token = JsonReader::Token;
constexpr std::string_view kSnapshotDomain = "audio_project_database.snapshot";
constexpr i64 kSnapshotVersion = 9;
constexpr std::string_view kImportReceiptSchema = "hola.audio.import_receipt";
constexpr i64 kImportReceiptSchemaVersion = 1;
constexpr std::string_view kExportManifestSchema = "hola.audio.export_manifest";
constexpr i64 kExportManifestSchemaVersion = 6;

i64 now_utc_us() {
    using clock = std::chrono::system_clock;
    return std::chrono::duration_cast<std::chrono::microseconds>(
               clock::now().time_since_epoch())
        .count();
}

void renumber_tracks(AudioProjectDatabase& database, const AudioSessionObject& session) {
    for (i32 index = 0; index < static_cast<i32>(session.track_ids.size()); ++index) {
        auto* track = const_cast<AudioTrackObject*>(
            database.find_track(session.track_ids[static_cast<size_t>(index)]));
        if (track != nullptr) {
            track->order = index;
        }
    }
}

bool is_formal_delivery_state(AudioDeliveryState state) {
    return state == AudioDeliveryState::ReadyForDelivery ||
           state == AudioDeliveryState::Delivered ||
           state == AudioDeliveryState::Published ||
           state == AudioDeliveryState::Archived;
}

bool same_rules(const AudioGovernanceRules& lhs, const AudioGovernanceRules& rhs) {
    return lhs.require_project_database_identity == rhs.require_project_database_identity &&
           lhs.require_unique_timeline_binding == rhs.require_unique_timeline_binding &&
           lhs.require_formal_object_import == rhs.require_formal_object_import &&
           lhs.require_formal_object_export == rhs.require_formal_object_export &&
           lhs.require_version_head_for_objects == rhs.require_version_head_for_objects &&
           lhs.require_formal_state_transitions == rhs.require_formal_state_transitions &&
           lhs.require_approved_delivery == rhs.require_approved_delivery;
}

struct MediaSourceVersionKey {
    AudioMediaSourceId id;
    AudioVersionId version_id;

    bool operator==(const MediaSourceVersionKey& other) const {
        return id == other.id && version_id == other.version_id;
    }
};

struct MediaSourceVersionKeyHash {
    size_t operator()(const MediaSourceVersionKey& key) const {
        size_t hash = TypedIdHash<AudioMediaSourceIdTag>{}(key.id);
        hash ^= TypedIdHash<AudioVersionIdTag>{}(key.version_id) + 0x9e3779b9u + (hash << 6u) + (hash >> 2u);
        return hash;
    }
};

struct ResolvedMediaSourceBinding {
    AudioMediaSourceId source_id;
    AudioVersionId version_id;
    AudioImportReceipt receipt;
    bool pinned_to_receipt_version = false;
};

bool has_import_receipt_payload(const AudioImportReceipt& receipt) {
    return receipt.media_source.object.is_valid() || !receipt.media_source.version_id.is_nil() ||
           !receipt.project_asset_id.is_nil() || !receipt.display_name.empty() ||
           !receipt.source_path.empty() || !receipt.conformed_path.empty() || !receipt.checksum.empty() ||
           !receipt.codec.empty() || receipt.imported_at_us != 0;
}

Result<ResolvedMediaSourceBinding> resolve_media_source_binding(const AudioProjectDatabase& database,
                                                               AudioMediaSourceId source_id,
                                                               const AudioImportReceipt& receipt,
                                                               std::string_view object_name) {
    if (has_import_receipt_payload(receipt)) {
        auto canonical_receipt_res = database.validate_formal_import_receipt(receipt);
        if (!canonical_receipt_res.ok()) {
            return canonical_receipt_res.error().with_context(std::string(object_name));
        }
        const AudioImportReceipt canonical_receipt = canonical_receipt_res.value();
        const AudioMediaSourceId receipt_source_id(canonical_receipt.media_source.object.id);
        if (!source_id.is_nil() && source_id != receipt_source_id) {
            return Status::failed_precondition(std::string(object_name) +
                                                  " media source id does not match the formal import receipt",
                                              "audio_project_database");
        }
        return ResolvedMediaSourceBinding{
            receipt_source_id,
            canonical_receipt.media_source.version_id,
            canonical_receipt,
            true};
    }

    if (source_id.is_nil()) {
        return Status::invalid_argument(
            std::string(object_name) + " requires a media source id or formal import receipt",
            "audio_project_database");
    }
    auto source_ref_res = database.media_source_ref(source_id);
    if (!source_ref_res.ok()) {
        return source_ref_res.error().with_context(std::string(object_name));
    }
    auto canonical_receipt_res = database.build_import_receipt(source_id, source_ref_res.value().version_id);
    if (!canonical_receipt_res.ok()) {
        return canonical_receipt_res.error().with_context(std::string(object_name));
    }
    return ResolvedMediaSourceBinding{
        source_id,
        source_ref_res.value().version_id,
        canonical_receipt_res.value(),
        false};
}

bool same_audio_format(const AudioFormatDescriptor& lhs, const AudioFormatDescriptor& rhs) {
    return lhs.sample_rate == rhs.sample_rate &&
           lhs.channel_count == rhs.channel_count &&
           lhs.sample_format == rhs.sample_format &&
           lhs.channel_layout == rhs.channel_layout;
}

bool same_audio_time_context(const AudioTimeContext& lhs, const AudioTimeContext& rhs) {
    return lhs.sample_rate == rhs.sample_rate &&
           lhs.frame_rate == rhs.frame_rate &&
           lhs.session_start_sample == rhs.session_start_sample;
}

bool same_session_settings(const AudioSessionSettings& lhs, const AudioSessionSettings& rhs) {
    return lhs.name == rhs.name &&
           lhs.sample_rate == rhs.sample_rate &&
           lhs.channel_count == rhs.channel_count &&
           lhs.sample_format == rhs.sample_format &&
           lhs.channel_layout == rhs.channel_layout &&
           lhs.frame_rate == rhs.frame_rate &&
           lhs.start_sample == rhs.start_sample &&
           lhs.tempo_milli_bpm == rhs.tempo_milli_bpm;
}

bool same_track_state(const AudioTrackObject& track,
                      const std::string& name,
                      AudioTrackRole role,
                      i32 channel_count,
                      i32 order,
                      bool muted,
                      bool solo,
                      bool record_enabled,
                      bool locked) {
    return track.name == name &&
           track.role == role &&
           track.channel_count == channel_count &&
           track.order == order &&
           track.muted == muted &&
           track.solo == solo &&
           track.record_enabled == record_enabled &&
           track.locked == locked;
}

bool same_clip_state(const AudioClipObject& clip,
                     const std::string& name,
                     i64 timeline_start_samples,
                     i64 duration_samples,
                     bool locked_to_picture,
                     AudioMediaReferenceId primary_media_reference_id) {
    return clip.name == name &&
           clip.timeline_start_samples == timeline_start_samples &&
           clip.duration_samples == duration_samples &&
           clip.locked_to_picture == locked_to_picture &&
           clip.primary_media_reference_id == primary_media_reference_id;
}

bool same_media_source_state(const AudioMediaSource& source,
                             const std::string& display_name,
                             const std::string& source_path,
                             const std::string& conformed_path,
                             const std::string& checksum,
                             const std::string& codec,
                             AudioMediaOrigin origin,
                             i32 sample_rate,
                             i32 channel_count,
                             i64 total_samples,
                             SampleFormat sample_format,
                             AudioChannelLayout channel_layout) {
    return source.display_name == display_name &&
           source.source_path == source_path &&
           source.conformed_path == conformed_path &&
           source.checksum == checksum &&
           source.codec == codec &&
           source.origin == origin &&
           source.sample_rate == sample_rate &&
           source.channel_count == channel_count &&
           source.total_samples == total_samples &&
           source.sample_format == sample_format &&
           source.channel_layout == channel_layout;
}

bool same_media_reference_state(const AudioMediaReference& reference,
                                AudioMediaSourceId media_source_id,
                                AudioVersionId media_source_version_id,
                                const std::string& role,
                                i64 source_in_samples,
                                i64 source_duration_samples,
                                f64 rate_scalar,
                                bool preserve_pitch) {
    return reference.media_source_id == media_source_id &&
           reference.media_source_version_id == media_source_version_id &&
           reference.role == role &&
           reference.source_in_samples == source_in_samples &&
           reference.source_duration_samples == source_duration_samples &&
           reference.rate_scalar == rate_scalar &&
           reference.preserve_pitch == preserve_pitch;
}

std::string readiness_object_label(const AudioIdentityRef& ref) {
    std::string label(audio_project_object_kind_name(ref.object.kind));
    if (!ref.display_name.empty()) {
        label += " \"" + ref.display_name + "\"";
    } else {
        label += " " + ref.object.id.to_string();
    }
    return label;
}

void append_delivery_blocker(std::vector<AudioFormalStateBlocker>& blockers,
                             const AudioIdentityRef& ref) {
    if (ref.approval_state != AudioApprovalState::Approved) {
        AudioFormalStateBlocker blocker;
        blocker.kind = AudioFormalStateBlockerKind::ApprovalPending;
        blocker.object = ref;
        blocker.required_approval_state = AudioApprovalState::Approved;
        blocker.required_delivery_state = AudioDeliveryState::ReadyForDelivery;
        blocker.reason =
            readiness_object_label(ref) + " must be approved before formal export can proceed";
        blockers.push_back(std::move(blocker));
        return;
    }
    if (!is_formal_delivery_state(ref.delivery_state)) {
        AudioFormalStateBlocker blocker;
        blocker.kind = AudioFormalStateBlockerKind::DeliveryPending;
        blocker.object = ref;
        blocker.required_approval_state = AudioApprovalState::Approved;
        blocker.required_delivery_state = AudioDeliveryState::ReadyForDelivery;
        blocker.reason =
            readiness_object_label(ref) +
            " must reach a formal delivery state before formal export can proceed";
        blockers.push_back(std::move(blocker));
    }
}

bool clip_update_changes_primary_reference(const AudioClipUpdateInfo& info) {
    return info.primary_media_source_id.has_value() ||
           has_import_receipt_payload(info.primary_media_source_receipt) ||
           info.primary_media_reference_role.has_value() ||
           info.primary_source_in_samples.has_value() ||
           info.primary_source_duration_samples.has_value() ||
           info.primary_rate_scalar.has_value() ||
           info.primary_preserve_pitch.has_value();
}

struct AudioRevisionState {
    AudioApprovalState approval_state = AudioApprovalState::Draft;
    AudioDeliveryState delivery_state = AudioDeliveryState::Working;
};

AudioRevisionState mutation_revision_state(const AudioVersionNode& head) {
    AudioRevisionState state;
    switch (head.approval_state) {
    case AudioApprovalState::Draft:
    case AudioApprovalState::Rejected:
        state.approval_state = AudioApprovalState::Draft;
        break;
    case AudioApprovalState::InReview:
    case AudioApprovalState::ChangesRequested:
    case AudioApprovalState::Approved:
        state.approval_state = AudioApprovalState::ChangesRequested;
        break;
    case AudioApprovalState::Superseded:
        state.approval_state = AudioApprovalState::Superseded;
        break;
    }

    state.delivery_state = head.approval_state == AudioApprovalState::Superseded
                               ? head.delivery_state
                               : AudioDeliveryState::Working;
    return state;
}

Result<AudioSessionSettings> normalize_session_settings(const AudioSessionSettings& input) {
    AudioSessionSettings settings = input;
    if (settings.channel_layout == AudioChannelLayout::Unknown) {
        settings.channel_layout = infer_channel_layout(settings.channel_count);
    }
    auto frame_rate_res = normalize_frame_rate(settings.frame_rate);
    if (!frame_rate_res.ok()) {
        return Status::invalid_argument("Audio session frame rate is invalid",
                                        "audio_project_database");
    }
    settings.frame_rate = frame_rate_res.value();
    auto format_res = validate_audio_format({settings.sample_rate,
                                             settings.channel_count,
                                             settings.sample_format,
                                             settings.channel_layout});
    if (!format_res.ok()) {
        return Status::invalid_argument("Audio session format is invalid", "audio_project_database");
    }
    auto time_res =
        validate_audio_time_context({settings.sample_rate, settings.frame_rate, settings.start_sample});
    if (!time_res.ok()) {
        return Status::invalid_argument("Audio session time context is invalid",
                                        "audio_project_database");
    }
    return settings;
}

bool same_export_request(const AudioExportRequest& lhs, const AudioExportRequest& rhs) {
    return lhs.id == rhs.id &&
           lhs.session_id == rhs.session_id &&
           lhs.version_id == rhs.version_id &&
           lhs.project_version_id == rhs.project_version_id &&
           lhs.destination_path == rhs.destination_path &&
           lhs.container == rhs.container &&
           lhs.include_all_media_references == rhs.include_all_media_references &&
           lhs.policy == rhs.policy;
}

bool same_export_request_semantics(const AudioExportRequest& lhs, const AudioExportRequest& rhs) {
    return lhs.session_id == rhs.session_id &&
           lhs.version_id == rhs.version_id &&
           lhs.project_version_id == rhs.project_version_id &&
           lhs.destination_path == rhs.destination_path &&
           lhs.container == rhs.container &&
           lhs.include_all_media_references == rhs.include_all_media_references &&
           lhs.policy == rhs.policy;
}

bool same_export_manifest(const AudioExportManifest& lhs, const AudioExportManifest& rhs) {
    return same_export_request(lhs.request, rhs.request) &&
           lhs.database_id == rhs.database_id &&
           lhs.project_id == rhs.project_id &&
           lhs.project_version_id == rhs.project_version_id &&
           lhs.project_name == rhs.project_name &&
           lhs.session_id == rhs.session_id &&
           lhs.session_version_id == rhs.session_version_id &&
           same_audio_format(lhs.session_format, rhs.session_format) &&
           same_audio_time_context(lhs.session_time_context, rhs.session_time_context) &&
           lhs.approval_state == rhs.approval_state &&
           lhs.delivery_state == rhs.delivery_state &&
           lhs.generated_at_us == rhs.generated_at_us &&
           lhs.track_ids == rhs.track_ids &&
           lhs.track_version_ids == rhs.track_version_ids &&
           lhs.clip_ids == rhs.clip_ids &&
           lhs.clip_version_ids == rhs.clip_version_ids &&
           lhs.media_reference_ids == rhs.media_reference_ids &&
           lhs.media_reference_version_ids == rhs.media_reference_version_ids &&
           lhs.media_source_ids == rhs.media_source_ids &&
           lhs.media_source_version_ids == rhs.media_source_version_ids;
}

bool matches_timeline_binding(const AudioIdentityRef& ref, const StableId& timeline_object_id) {
    return ref.timeline_binding.is_valid() && ref.timeline_binding.timeline_object_id == timeline_object_id;
}

struct FormalObjectVersionKey {
    AudioProjectObjectKind kind = AudioProjectObjectKind::None;
    StableId object_id;
    AudioVersionId version_id;

    bool operator==(const FormalObjectVersionKey& other) const {
        return kind == other.kind && object_id == other.object_id && version_id == other.version_id;
    }
};

struct FormalObjectVersionKeyHash {
    size_t operator()(const FormalObjectVersionKey& key) const {
        size_t hash = StableIdHash{}(key.object_id);
        hash ^= TypedIdHash<AudioVersionIdTag>{}(key.version_id) + 0x9e3779b9u + (hash << 6u) + (hash >> 2u);
        hash ^= std::hash<i32>{}(static_cast<i32>(key.kind)) + 0x9e3779b9u + (hash << 6u) + (hash >> 2u);
        return hash;
    }
};

FormalObjectVersionKey make_formal_object_version_key(const AudioIdentityRef& ref) {
    return {ref.object.kind, ref.object.id, ref.version_id};
}

const AudioIdentityRef* find_timeline_owner_ref_in_clip_node(const AudioClipIdentityNode& node,
                                                             const StableId& timeline_object_id) {
    if (matches_timeline_binding(node.clip, timeline_object_id)) {
        return &node.clip;
    }
    for (const auto& reference : node.media_references) {
        if (matches_timeline_binding(reference, timeline_object_id)) {
            return &reference;
        }
    }
    return nullptr;
}

const AudioIdentityRef* find_timeline_owner_ref_in_track_node(const AudioTrackIdentityNode& node,
                                                              const StableId& timeline_object_id) {
    if (matches_timeline_binding(node.track, timeline_object_id)) {
        return &node.track;
    }
    for (const auto& clip_node : node.clips) {
        const AudioIdentityRef* clip_owner =
            find_timeline_owner_ref_in_clip_node(clip_node, timeline_object_id);
        if (clip_owner != nullptr) {
            return clip_owner;
        }
    }
    return nullptr;
}

const AudioIdentityRef* find_timeline_owner_ref_in_session_graph(
    const AudioSessionIdentityGraph& graph,
    const StableId& timeline_object_id) {
    if (matches_timeline_binding(graph.session, timeline_object_id)) {
        return &graph.session;
    }
    for (const auto& track_node : graph.tracks) {
        const AudioIdentityRef* track_owner =
            find_timeline_owner_ref_in_track_node(track_node, timeline_object_id);
        if (track_owner != nullptr) {
            return track_owner;
        }
    }
    return nullptr;
}

const AudioIdentityRef* find_timeline_owner_ref_in_project_graph(
    const AudioProjectIdentityGraph& graph,
    const StableId& timeline_object_id) {
    for (const auto& session_graph : graph.sessions) {
        const AudioIdentityRef* session_owner =
            find_timeline_owner_ref_in_session_graph(session_graph, timeline_object_id);
        if (session_owner != nullptr) {
            return session_owner;
        }
    }
    return nullptr;
}

void append_timeline_binding_records_from_session_graph(
    const AudioSessionIdentityGraph& graph,
    std::vector<AudioTimelineBindingRecord>& records) {
    const AudioSessionId session_id(graph.session.object.id);
    records.push_back({graph.session, session_id, {}, {}});

    for (const auto& track_node : graph.tracks) {
        const AudioTrackId track_id(track_node.track.object.id);
        records.push_back({track_node.track, session_id, track_id, {}});

        for (const auto& clip_node : track_node.clips) {
            const AudioClipId clip_id(clip_node.clip.object.id);
            records.push_back({clip_node.clip, session_id, track_id, clip_id});

            for (const auto& reference : clip_node.media_references) {
                records.push_back({reference, session_id, track_id, clip_id});
            }
        }
    }
}

void append_formal_object_record_once(
    const AudioFormalObjectRecord& record,
    std::unordered_set<FormalObjectVersionKey, FormalObjectVersionKeyHash>& seen_records,
    std::vector<AudioFormalObjectRecord>& records) {
    if (seen_records.insert(make_formal_object_version_key(record.object)).second) {
        records.push_back(record);
    }
}

void append_formal_object_records_from_session_graph(
    const AudioSessionIdentityGraph& graph,
    std::unordered_set<FormalObjectVersionKey, FormalObjectVersionKeyHash>& seen_records,
    std::vector<AudioFormalObjectRecord>& records) {
    const AudioSessionId session_id(graph.session.object.id);
    append_formal_object_record_once({graph.session, session_id, {}, {}}, seen_records, records);

    for (const auto& track_node : graph.tracks) {
        const AudioTrackId track_id(track_node.track.object.id);
        append_formal_object_record_once({track_node.track, session_id, track_id, {}},
                                         seen_records,
                                         records);

        for (const auto& clip_node : track_node.clips) {
            const AudioClipId clip_id(clip_node.clip.object.id);
            append_formal_object_record_once({clip_node.clip, session_id, track_id, clip_id},
                                             seen_records,
                                             records);

            for (const auto& reference : clip_node.media_references) {
                append_formal_object_record_once({reference, session_id, track_id, clip_id},
                                                 seen_records,
                                                 records);
            }
        }
    }

    for (const auto& media_source : graph.media_sources) {
        append_formal_object_record_once({media_source, {}, {}, {}}, seen_records, records);
    }
}

std::string live_display_name_for_subject(const AudioProjectDatabase& database,
                                          const AudioObjectHandle& subject) {
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        return database.project_name();
    case AudioProjectObjectKind::Session: {
        const auto* session = database.find_session(AudioSessionId(subject.id));
        return session == nullptr ? std::string{} : session->settings.name;
    }
    case AudioProjectObjectKind::Track: {
        const auto* track = database.find_track(AudioTrackId(subject.id));
        return track == nullptr ? std::string{} : track->name;
    }
    case AudioProjectObjectKind::Clip: {
        const auto* clip = database.find_clip(AudioClipId(subject.id));
        return clip == nullptr ? std::string{} : clip->name;
    }
    case AudioProjectObjectKind::MediaSource: {
        const auto* source = database.find_media_source(AudioMediaSourceId(subject.id));
        return source == nullptr ? std::string{} : source->display_name;
    }
    case AudioProjectObjectKind::MediaReference: {
        const auto* reference = database.find_media_reference(AudioMediaReferenceId(subject.id));
        return reference == nullptr ? std::string{} : reference->role;
    }
    default:
        return {};
    }
}

Result<std::string> version_display_name_for_subject(const AudioProjectDatabase& database,
                                                     const AudioObjectHandle& subject,
                                                     AudioVersionId version_id) {
    if (version_id.is_nil()) {
        return live_display_name_for_subject(database, subject);
    }

    switch (subject.kind) {
    case AudioProjectObjectKind::Project: {
        auto snapshot_res = database.project_version_snapshot(version_id);
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        if (!snapshot_res.value().name.empty()) {
            return snapshot_res.value().name;
        }
        break;
    }
    case AudioProjectObjectKind::Session: {
        auto snapshot_res = database.session_version_snapshot(AudioSessionId(subject.id), version_id);
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        if (!snapshot_res.value().settings.name.empty()) {
            return snapshot_res.value().settings.name;
        }
        break;
    }
    case AudioProjectObjectKind::Track: {
        auto snapshot_res = database.track_version_snapshot(AudioTrackId(subject.id), version_id);
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        if (!snapshot_res.value().name.empty()) {
            return snapshot_res.value().name;
        }
        break;
    }
    case AudioProjectObjectKind::Clip: {
        auto snapshot_res = database.clip_version_snapshot(AudioClipId(subject.id), version_id);
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        if (!snapshot_res.value().name.empty()) {
            return snapshot_res.value().name;
        }
        break;
    }
    case AudioProjectObjectKind::MediaSource: {
        auto snapshot_res =
            database.media_source_version_snapshot(AudioMediaSourceId(subject.id), version_id);
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        if (!snapshot_res.value().display_name.empty()) {
            return snapshot_res.value().display_name;
        }
        break;
    }
    case AudioProjectObjectKind::MediaReference: {
        auto snapshot_res =
            database.media_reference_version_snapshot(AudioMediaReferenceId(subject.id), version_id);
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        if (!snapshot_res.value().role.empty()) {
            return snapshot_res.value().role;
        }
        break;
    }
    default:
        return Status::invalid_argument("Unsupported audio subject kind for version display name",
                                        "audio_project_database");
    }

    return live_display_name_for_subject(database, subject);
}

void write_id(JsonWriter& writer, std::string_view key, const StableId& id) {
    writer.write(key, id.to_string());
}

template <typename Id>
void write_id(JsonWriter& writer, std::string_view key, const Id& id) {
    writer.write(key, id.to_string());
}

template <typename Id>
void write_id_array(JsonWriter& writer, std::string_view key, const std::vector<Id>& ids) {
    writer.key(key);
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(id.to_string());
    }
    writer.end_array();
}

void write_rational(JsonWriter& writer, std::string_view key, const Rational& value) {
    writer.key(key);
    writer.begin_array();
    writer.value_i64(value.num());
    writer.value_i64(value.den());
    writer.end_array();
}

void write_audio_format(JsonWriter& writer,
                        const AudioFormatDescriptor& format,
                        bool include_sample_rate = true) {
    writer.begin_object();
    if (include_sample_rate) {
        writer.write("sample_rate", static_cast<i64>(format.sample_rate));
    }
    writer.write("channel_count", static_cast<i64>(format.channel_count));
    writer.write("sample_format", static_cast<i64>(format.sample_format));
    writer.write("channel_layout", static_cast<i64>(format.channel_layout));
    writer.end_object();
}

void write_audio_time_context(JsonWriter& writer, const AudioTimeContext& context) {
    writer.begin_object();
    writer.write("sample_rate", static_cast<i64>(context.sample_rate));
    write_rational(writer, "frame_rate", context.frame_rate);
    writer.write("session_start_sample", context.session_start_sample);
    writer.end_object();
}

void write_export_manifest_payload(JsonWriter& writer, const AudioExportManifest& manifest) {
    write_id(writer, "export_id", manifest.request.id);
    write_id(writer, "database_id", manifest.database_id);
    write_id(writer, "project_id", manifest.project_id);
    write_id(writer, "project_version_id", manifest.project_version_id);
    writer.write("project_name", manifest.project_name);
    write_id(writer, "session_id", manifest.session_id);
    write_id(writer, "session_version_id", manifest.session_version_id);
    writer.key("session_format");
    write_audio_format(writer, manifest.session_format);
    writer.key("session_time_context");
    write_audio_time_context(writer, manifest.session_time_context);
    writer.write("destination_path", manifest.request.destination_path);
    writer.write("container", manifest.request.container);
    writer.write("include_all_media_references", manifest.request.include_all_media_references);
    writer.write("policy", static_cast<i64>(manifest.request.policy));
    writer.write("approval_state", static_cast<i64>(manifest.approval_state));
    writer.write("delivery_state", static_cast<i64>(manifest.delivery_state));
    writer.write("generated_at_us", manifest.generated_at_us);
    write_id_array(writer, "track_ids", manifest.track_ids);
    write_id_array(writer, "track_version_ids", manifest.track_version_ids);
    write_id_array(writer, "clip_ids", manifest.clip_ids);
    write_id_array(writer, "clip_version_ids", manifest.clip_version_ids);
    write_id_array(writer, "media_reference_ids", manifest.media_reference_ids);
    write_id_array(writer, "media_reference_version_ids", manifest.media_reference_version_ids);
    write_id_array(writer, "media_source_ids", manifest.media_source_ids);
    write_id_array(writer, "media_source_version_ids", manifest.media_source_version_ids);
}

void write_timeline_binding(JsonWriter& writer, const AudioTimelineBinding& binding) {
    writer.begin_object();
    write_id(writer, "timeline_object_id", binding.timeline_object_id);
    writer.write("timeline_kind", static_cast<i64>(binding.timeline_kind));
    writer.end_object();
}

void write_lifecycle(JsonWriter& writer, const AudioLifecycleState& lifecycle) {
    writer.begin_object();
    write_id(writer, "head_version_id", lifecycle.head_version_id);
    writer.write("approval_state", static_cast<i64>(lifecycle.approval_state));
    writer.write("delivery_state", static_cast<i64>(lifecycle.delivery_state));
    writer.write("created_at_us", lifecycle.created_at_us);
    writer.write("updated_at_us", lifecycle.updated_at_us);
    writer.end_object();
}

void write_object_handle(JsonWriter& writer, const AudioObjectHandle& subject) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(subject.kind));
    write_id(writer, "id", subject.id);
    writer.end_object();
}

void write_identity_ref(JsonWriter& writer, const AudioIdentityRef& ref) {
    writer.begin_object();
    write_id(writer, "database_id", ref.database_id);
    write_id(writer, "project_id", ref.project_id);
    writer.key("object");
    write_object_handle(writer, ref.object);
    write_id(writer, "version_id", ref.version_id);
    writer.key("timeline_binding");
    write_timeline_binding(writer, ref.timeline_binding);
    writer.write("approval_state", static_cast<i64>(ref.approval_state));
    writer.write("delivery_state", static_cast<i64>(ref.delivery_state));
    writer.write("display_name", ref.display_name);
    writer.write("interface_name", ref.interface_name);
    writer.end_object();
}

void write_import_receipt_payload(JsonWriter& writer, const AudioImportReceipt& receipt) {
    writer.begin_object();
    writer.key("media_source");
    write_identity_ref(writer, receipt.media_source);
    write_id(writer, "project_asset_id", receipt.project_asset_id);
    writer.write("display_name", receipt.display_name);
    writer.write("source_path", receipt.source_path);
    writer.write("conformed_path", receipt.conformed_path);
    writer.write("checksum", receipt.checksum);
    writer.write("codec", receipt.codec);
    writer.write("origin", static_cast<i64>(receipt.origin));
    writer.write("sample_rate", static_cast<i64>(receipt.sample_rate));
    writer.write("channel_count", static_cast<i64>(receipt.channel_count));
    writer.write("total_samples", receipt.total_samples);
    writer.write("sample_format", static_cast<i64>(receipt.sample_format));
    writer.write("channel_layout", static_cast<i64>(receipt.channel_layout));
    writer.write("imported_at_us", receipt.imported_at_us);
    writer.write("policy", static_cast<i64>(receipt.policy));
    writer.end_object();
}

void write_session_settings(JsonWriter& writer, const AudioSessionSettings& settings) {
    writer.begin_object();
    writer.write("name", settings.name);
    writer.write("sample_rate", static_cast<i64>(settings.sample_rate));
    writer.write("channel_count", static_cast<i64>(settings.channel_count));
    writer.write("sample_format", static_cast<i64>(settings.sample_format));
    writer.write("channel_layout", static_cast<i64>(settings.channel_layout));
    write_rational(writer, "frame_rate", settings.frame_rate);
    writer.write("start_sample", settings.start_sample);
    writer.write("tempo_milli_bpm", static_cast<i64>(settings.tempo_milli_bpm));
    writer.end_object();
}

void write_versioned_link(JsonWriter& writer, const AudioVersionedObjectLink& link) {
    writer.begin_object();
    writer.key("object");
    write_object_handle(writer, link.object);
    write_id(writer, "version_id", link.version_id);
    writer.key("timeline_binding");
    write_timeline_binding(writer, link.timeline_binding);
    writer.write("display_name", link.display_name);
    writer.end_object();
}

void write_snapshot_links(JsonWriter& writer,
                          std::string_view key,
                          const std::vector<AudioVersionedObjectLink>& links) {
    writer.key(key);
    writer.begin_array();
    for (const auto& link : links) {
        write_versioned_link(writer, link);
    }
    writer.end_array();
}

void write_rules(JsonWriter& writer, const AudioGovernanceRules& rules);

void write_project_version_snapshot(JsonWriter& writer, const AudioProjectVersionSnapshot& snapshot) {
    writer.begin_object();
    writer.write("name", snapshot.name);
    writer.write("owner", snapshot.owner);
    writer.write("notes", snapshot.notes);
    writer.key("governance");
    write_rules(writer, snapshot.governance);
    write_id(writer, "active_session_id", snapshot.active_session_id);
    write_snapshot_links(writer, "sessions", snapshot.sessions);
    writer.end_object();
}

void write_session_version_snapshot(JsonWriter& writer, const AudioSessionVersionSnapshot& snapshot) {
    writer.begin_object();
    writer.key("settings");
    write_session_settings(writer, snapshot.settings);
    writer.write("owner", snapshot.owner);
    writer.write("notes", snapshot.notes);
    write_snapshot_links(writer, "tracks", snapshot.tracks);
    writer.end_object();
}

void write_track_version_snapshot(JsonWriter& writer, const AudioTrackVersionSnapshot& snapshot) {
    writer.begin_object();
    writer.write("name", snapshot.name);
    writer.write("role", static_cast<i64>(snapshot.role));
    writer.write("channel_count", static_cast<i64>(snapshot.channel_count));
    writer.write("order", static_cast<i64>(snapshot.order));
    writer.write("muted", snapshot.muted);
    writer.write("solo", snapshot.solo);
    writer.write("record_enabled", snapshot.record_enabled);
    writer.write("locked", snapshot.locked);
    write_snapshot_links(writer, "clips", snapshot.clips);
    writer.end_object();
}

void write_clip_version_snapshot(JsonWriter& writer, const AudioClipVersionSnapshot& snapshot) {
    writer.begin_object();
    writer.write("name", snapshot.name);
    writer.write("timeline_start_samples", snapshot.timeline_start_samples);
    writer.write("duration_samples", snapshot.duration_samples);
    writer.write("locked_to_picture", snapshot.locked_to_picture);
    writer.key("primary_media_reference");
    write_versioned_link(writer, snapshot.primary_media_reference);
    write_snapshot_links(writer, "media_references", snapshot.media_references);
    writer.end_object();
}

void write_media_source_version_snapshot(JsonWriter& writer,
                                         const AudioMediaSourceVersionSnapshot& snapshot) {
    writer.begin_object();
    write_id(writer, "project_asset_id", snapshot.project_asset_id);
    writer.write("display_name", snapshot.display_name);
    writer.write("source_path", snapshot.source_path);
    writer.write("conformed_path", snapshot.conformed_path);
    writer.write("checksum", snapshot.checksum);
    writer.write("codec", snapshot.codec);
    writer.write("origin", static_cast<i64>(snapshot.origin));
    writer.write("sample_rate", static_cast<i64>(snapshot.sample_rate));
    writer.write("channel_count", static_cast<i64>(snapshot.channel_count));
    writer.write("total_samples", snapshot.total_samples);
    writer.write("sample_format", static_cast<i64>(snapshot.sample_format));
    writer.write("channel_layout", static_cast<i64>(snapshot.channel_layout));
    writer.write("imported_at_us", snapshot.imported_at_us);
    write_snapshot_links(writer, "references", snapshot.references);
    writer.end_object();
}

void write_media_reference_version_snapshot(JsonWriter& writer,
                                            const AudioMediaReferenceVersionSnapshot& snapshot) {
    writer.begin_object();
    writer.key("session");
    write_versioned_link(writer, snapshot.session);
    writer.key("track");
    write_versioned_link(writer, snapshot.track);
    writer.key("clip");
    write_versioned_link(writer, snapshot.clip);
    writer.key("media_source");
    write_versioned_link(writer, snapshot.media_source);
    writer.write("role", snapshot.role);
    writer.write("source_in_samples", snapshot.source_in_samples);
    writer.write("source_duration_samples", snapshot.source_duration_samples);
    writer.write("rate_scalar", snapshot.rate_scalar);
    writer.write("preserve_pitch", snapshot.preserve_pitch);
    writer.end_object();
}

void write_rules(JsonWriter& writer, const AudioGovernanceRules& rules) {
    writer.begin_object();
    writer.write("require_project_database_identity", rules.require_project_database_identity);
    writer.write("require_unique_timeline_binding", rules.require_unique_timeline_binding);
    writer.write("require_formal_object_import", rules.require_formal_object_import);
    writer.write("require_formal_object_export", rules.require_formal_object_export);
    writer.write("require_version_head_for_objects", rules.require_version_head_for_objects);
    writer.write("require_formal_state_transitions", rules.require_formal_state_transitions);
    writer.write("require_approved_delivery", rules.require_approved_delivery);
    writer.end_object();
}

Status snapshot_parse_error(std::string_view message) {
    return Status::parse_error(std::string(message), std::string(kSnapshotDomain));
}

Status snapshot_field_error(std::string_view field, std::string_view message) {
    return Status::parse_error("Audio snapshot field '" + std::string(field) + "' " +
                                   std::string(message),
                               std::string(kSnapshotDomain));
}

template <typename Fn>
Result<void> read_object_fields(JsonReader& reader, Fn&& on_field) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ObjectEnd) {
            return {};
        }
        if (token != Token::Key) {
            return snapshot_parse_error("expected object key");
        }
        const std::string key(reader.string_value());
        HOLA_TRY(on_field(key, reader));
    }
}

template <typename Fn>
Result<void> read_array_items(JsonReader& reader, Fn&& on_item) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ArrayEnd) {
            return {};
        }
        HOLA_TRY(on_item(token, reader));
    }
}

Result<void> skip_value_if_needed(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value();
    }
    return {};
}

template <typename Id>
Result<Id> parse_typed_id_text(std::string_view text, std::string_view field) {
    auto id_res = Id::parse(text);
    if (!id_res.ok()) {
        return snapshot_field_error(field, "contains an invalid identifier");
    }
    return id_res.value();
}

Result<StableId> parse_stable_id_text(std::string_view text, std::string_view field) {
    auto id_res = StableId::parse(text);
    if (!id_res.ok()) {
        return snapshot_field_error(field, "contains an invalid stable identifier");
    }
    return id_res.value();
}

template <typename Enum>
Result<Enum> parse_enum_token(Token token, const JsonReader& reader, std::string_view field) {
    if (token != Token::Number) {
        return snapshot_field_error(field, "must be a numeric enum value");
    }
    return static_cast<Enum>(static_cast<i32>(reader.integer_value()));
}

Result<Rational> parse_rational_array(JsonReader& reader, std::string_view field) {
    i64 num = 0;
    i64 den = 1;
    bool have_num = false;
    bool have_den = false;
    HOLA_TRY(read_array_items(reader, [&](Token token, JsonReader& array_reader) -> Result<void> {
        if (token != Token::Number) {
            return snapshot_field_error(field, "must contain numeric rational components");
        }
        if (!have_num) {
            num = array_reader.integer_value();
            have_num = true;
            return {};
        }
        if (!have_den) {
            den = array_reader.integer_value();
            have_den = true;
            return {};
        }
        return snapshot_field_error(field, "contains too many rational components");
    }));
    if (!have_num || !have_den || den == 0) {
        return snapshot_field_error(field, "must contain a valid numerator and denominator");
    }
    return Rational(num, den);
}

template <typename Id>
Result<std::vector<Id>> parse_id_array(JsonReader& reader, std::string_view field) {
    std::vector<Id> ids;
    HOLA_TRY(read_array_items(reader, [&](Token token, JsonReader& array_reader) -> Result<void> {
        if (token != Token::String) {
            return snapshot_field_error(field, "must contain string identifiers");
        }
        auto id_res = parse_typed_id_text<Id>(array_reader.string_value(), field);
        if (!id_res.ok()) {
            return id_res.error();
        }
        ids.push_back(id_res.value());
        return {};
    }));
    return ids;
}

template <typename Id, typename Hash>
Result<void> validate_id_version_pairs(const std::vector<Id>& ids,
                                       const std::vector<AudioVersionId>& versions,
                                       std::string_view label) {
    if (ids.size() != versions.size()) {
        return Status::invalid_argument(std::string(label) + " ids and versions must match in size",
                                        "audio_project_database");
    }

    std::unordered_set<Id, Hash> seen_ids;
    seen_ids.reserve(ids.size());
    for (size_t index = 0; index < ids.size(); ++index) {
        if (ids[index].is_nil() || versions[index].is_nil()) {
            return Status::invalid_argument(std::string(label) + " contains a nil identifier",
                                            "audio_project_database");
        }
        if (!seen_ids.insert(ids[index]).second) {
            return Status::already_exists(std::string(label) + " contains duplicate identifiers",
                                          "audio_project_database");
        }
    }
    return {};
}

Result<void> validate_export_manifest_shape(const AudioExportManifest& manifest) {
    auto manifest_validate_res = manifest.validate();
    if (!manifest_validate_res.ok()) {
        return Status(manifest_validate_res.error().code(),
                      manifest_validate_res.error().message(),
                      "audio_project_database");
    }
    if (manifest.approval_state != AudioApprovalState::Approved ||
        !is_formal_delivery_state(manifest.delivery_state)) {
        return Status::failed_precondition(
            "Audio export manifest must reference an approved formal deliverable session",
            "audio_project_database");
    }
    return {};
}

Result<void> parse_export_manifest_object(JsonReader& reader, AudioExportManifest& manifest) {
    i64 schema_version = 0;
    bool saw_policy = false;
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "schema") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (object_reader.string_value() != kExportManifestSchema) {
                return snapshot_field_error(key, "has an unsupported schema");
            }
            return {};
        }
        if (key == "version") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            schema_version = object_reader.integer_value();
            return {};
        }
        if (key == "export_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioExportId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            manifest.request.id = id_res.value();
            return {};
        }
        if (key == "database_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioDatabaseId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            manifest.database_id = id_res.value();
            return {};
        }
        if (key == "project_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<ProjectId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            manifest.project_id = id_res.value();
            return {};
        }
        if (key == "project_version_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            manifest.request.project_version_id = id_res.value();
            manifest.project_version_id = id_res.value();
            return {};
        }
        if (key == "project_name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            manifest.project_name = std::string(object_reader.string_value());
            return {};
        }
        if (key == "session_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            manifest.request.session_id = id_res.value();
            manifest.session_id = id_res.value();
            return {};
        }
        if (key == "session_version_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            manifest.request.version_id = id_res.value();
            manifest.session_version_id = id_res.value();
            return {};
        }
        if (key == "session_format") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            HOLA_TRY(read_object_fields(object_reader, [&](std::string_view format_key,
                                                           JsonReader& format_reader) -> Result<void> {
                const Token format_token = format_reader.next();
                if (format_key == "sample_rate" || format_key == "channel_count") {
                    if (format_token != Token::Number) {
                        return snapshot_field_error(format_key, "must be a number");
                    }
                    if (format_key == "sample_rate") {
                        manifest.session_format.sample_rate = static_cast<i32>(format_reader.integer_value());
                    } else {
                        manifest.session_format.channel_count = static_cast<i32>(format_reader.integer_value());
                    }
                    return {};
                }
                if (format_key == "sample_format") {
                    auto value = parse_enum_token<SampleFormat>(format_token, format_reader, format_key);
                    if (!value.ok()) {
                        return value.error();
                    }
                    manifest.session_format.sample_format = value.value();
                    return {};
                }
                if (format_key == "channel_layout") {
                    auto value =
                        parse_enum_token<AudioChannelLayout>(format_token, format_reader, format_key);
                    if (!value.ok()) {
                        return value.error();
                    }
                    manifest.session_format.channel_layout = value.value();
                    return {};
                }
                return skip_value_if_needed(format_reader, format_token);
            }));
            return {};
        }
        if (key == "session_time_context") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            HOLA_TRY(read_object_fields(object_reader, [&](std::string_view context_key,
                                                           JsonReader& context_reader) -> Result<void> {
                const Token context_token = context_reader.next();
                if (context_key == "sample_rate" || context_key == "session_start_sample") {
                    if (context_token != Token::Number) {
                        return snapshot_field_error(context_key, "must be a number");
                    }
                    if (context_key == "sample_rate") {
                        manifest.session_time_context.sample_rate =
                            static_cast<i32>(context_reader.integer_value());
                    } else {
                        manifest.session_time_context.session_start_sample =
                            context_reader.integer_value();
                    }
                    return {};
                }
                if (context_key == "frame_rate") {
                    if (context_token != Token::ArrayBegin) {
                        return snapshot_field_error(context_key, "must be a rational array");
                    }
                    auto rational_res = parse_rational_array(context_reader, context_key);
                    if (!rational_res.ok()) {
                        return rational_res.error();
                    }
                    manifest.session_time_context.frame_rate = rational_res.value();
                    return {};
                }
                return skip_value_if_needed(context_reader, context_token);
            }));
            return {};
        }
        if (key == "destination_path") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            manifest.request.destination_path = std::string(object_reader.string_value());
            return {};
        }
        if (key == "container") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            manifest.request.container = std::string(object_reader.string_value());
            return {};
        }
        if (key == "include_all_media_references") {
            if (token != Token::Bool) {
                return snapshot_field_error(key, "must be a boolean");
            }
            manifest.request.include_all_media_references = object_reader.bool_value();
            return {};
        }
        if (key == "policy") {
            auto policy = parse_enum_token<AudioTransferPolicy>(token, object_reader, key);
            if (!policy.ok()) {
                return policy.error();
            }
            manifest.request.policy = policy.value();
            saw_policy = true;
            return {};
        }
        if (key == "approval_state") {
            auto state = parse_enum_token<AudioApprovalState>(token, object_reader, key);
            if (!state.ok()) {
                return state.error();
            }
            manifest.approval_state = state.value();
            return {};
        }
        if (key == "delivery_state") {
            auto state = parse_enum_token<AudioDeliveryState>(token, object_reader, key);
            if (!state.ok()) {
                return state.error();
            }
            manifest.delivery_state = state.value();
            return {};
        }
        if (key == "generated_at_us") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            manifest.generated_at_us = object_reader.integer_value();
            return {};
        }
        if (key == "track_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioTrackId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.track_ids = std::move(ids).value();
            return {};
        }
        if (key == "track_version_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioVersionId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.track_version_ids = std::move(ids).value();
            return {};
        }
        if (key == "clip_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioClipId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.clip_ids = std::move(ids).value();
            return {};
        }
        if (key == "clip_version_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioVersionId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.clip_version_ids = std::move(ids).value();
            return {};
        }
        if (key == "media_reference_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioMediaReferenceId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.media_reference_ids = std::move(ids).value();
            return {};
        }
        if (key == "media_reference_version_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioVersionId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.media_reference_version_ids = std::move(ids).value();
            return {};
        }
        if (key == "media_source_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioMediaSourceId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.media_source_ids = std::move(ids).value();
            return {};
        }
        if (key == "media_source_version_ids") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto ids = parse_id_array<AudioVersionId>(object_reader, key);
            if (!ids.ok()) {
                return ids.error();
            }
            manifest.media_source_version_ids = std::move(ids).value();
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    if (schema_version != 0 && schema_version != 3 && schema_version != 4 && schema_version != 5 &&
        schema_version != 6) {
        return snapshot_field_error("version", "has an unsupported export manifest version");
    }
    if (schema_version >= 4 && !saw_policy) {
        return snapshot_field_error("policy", "is required for export manifest schema version 4");
    }
    if (schema_version >= 5 && manifest.database_id.is_nil()) {
        return snapshot_field_error("database_id",
                                    "is required for export manifest schema version 5");
    }
    if (schema_version >= 6 && manifest.project_version_id.is_nil()) {
        return snapshot_field_error("project_version_id",
                                    "is required for export manifest schema version 6");
    }
    return validate_export_manifest_shape(manifest);
}

Result<void> parse_timeline_binding_object(JsonReader& reader, AudioTimelineBinding& binding) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "timeline_object_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_stable_id_text(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            binding.timeline_object_id = id_res.value();
            return {};
        }
        if (key == "timeline_kind") {
            auto kind_res = parse_enum_token<AudioTimelineObjectKind>(token, object_reader, key);
            if (!kind_res.ok()) {
                return kind_res.error();
            }
            binding.timeline_kind = kind_res.value();
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_lifecycle_object(JsonReader& reader, AudioLifecycleState& lifecycle) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "head_version_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            lifecycle.head_version_id = id_res.value();
            return {};
        }
        if (key == "approval_state") {
            auto state_res = parse_enum_token<AudioApprovalState>(token, object_reader, key);
            if (!state_res.ok()) {
                return state_res.error();
            }
            lifecycle.approval_state = state_res.value();
            return {};
        }
        if (key == "delivery_state") {
            auto state_res = parse_enum_token<AudioDeliveryState>(token, object_reader, key);
            if (!state_res.ok()) {
                return state_res.error();
            }
            lifecycle.delivery_state = state_res.value();
            return {};
        }
        if (key == "created_at_us" || key == "updated_at_us") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "created_at_us") {
                lifecycle.created_at_us = object_reader.integer_value();
            } else {
                lifecycle.updated_at_us = object_reader.integer_value();
            }
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_object_handle_object(JsonReader& reader, AudioObjectHandle& handle) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "kind") {
            auto kind_res = parse_enum_token<AudioProjectObjectKind>(token, object_reader, key);
            if (!kind_res.ok()) {
                return kind_res.error();
            }
            handle.kind = kind_res.value();
            return {};
        }
        if (key == "id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_stable_id_text(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            handle.id = id_res.value();
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_identity_ref_object(JsonReader& reader, AudioIdentityRef& ref) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "database_id" || key == "project_id" || key == "version_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            if (key == "database_id") {
                auto id_res = parse_typed_id_text<AudioDatabaseId>(object_reader.string_value(), key);
                if (!id_res.ok()) {
                    return id_res.error();
                }
                ref.database_id = id_res.value();
            } else if (key == "project_id") {
                auto id_res = parse_typed_id_text<ProjectId>(object_reader.string_value(), key);
                if (!id_res.ok()) {
                    return id_res.error();
                }
                ref.project_id = id_res.value();
            } else {
                auto id_res = parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
                if (!id_res.ok()) {
                    return id_res.error();
                }
                ref.version_id = id_res.value();
            }
            return {};
        }
        if (key == "object") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_object_handle_object(object_reader, ref.object);
        }
        if (key == "timeline_binding") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_timeline_binding_object(object_reader, ref.timeline_binding);
        }
        if (key == "approval_state") {
            auto state_res = parse_enum_token<AudioApprovalState>(token, object_reader, key);
            if (!state_res.ok()) {
                return state_res.error();
            }
            ref.approval_state = state_res.value();
            return {};
        }
        if (key == "delivery_state") {
            auto state_res = parse_enum_token<AudioDeliveryState>(token, object_reader, key);
            if (!state_res.ok()) {
                return state_res.error();
            }
            ref.delivery_state = state_res.value();
            return {};
        }
        if (key == "display_name" || key == "interface_name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (key == "display_name") {
                ref.display_name = std::string(object_reader.string_value());
            } else {
                ref.interface_name = std::string(object_reader.string_value());
            }
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_session_settings_object(JsonReader& reader, AudioSessionSettings& settings) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            settings.name = std::string(object_reader.string_value());
            return {};
        }
        if (key == "sample_rate" || key == "channel_count" || key == "start_sample" ||
            key == "tempo_milli_bpm") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "sample_rate") {
                settings.sample_rate = static_cast<i32>(object_reader.integer_value());
            } else if (key == "channel_count") {
                settings.channel_count = static_cast<i32>(object_reader.integer_value());
            } else if (key == "start_sample") {
                settings.start_sample = object_reader.integer_value();
            } else {
                settings.tempo_milli_bpm = static_cast<i32>(object_reader.integer_value());
            }
            return {};
        }
        if (key == "sample_format") {
            auto value_res = parse_enum_token<SampleFormat>(token, object_reader, key);
            if (!value_res.ok()) {
                return value_res.error();
            }
            settings.sample_format = value_res.value();
            return {};
        }
        if (key == "channel_layout") {
            auto value_res = parse_enum_token<AudioChannelLayout>(token, object_reader, key);
            if (!value_res.ok()) {
                return value_res.error();
            }
            settings.channel_layout = value_res.value();
            return {};
        }
        if (key == "frame_rate") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            auto rational_res = parse_rational_array(object_reader, key);
            if (!rational_res.ok()) {
                return rational_res.error();
            }
            settings.frame_rate = rational_res.value();
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_import_receipt_object(JsonReader& reader, AudioImportReceipt& receipt) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "media_source") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_identity_ref_object(object_reader, receipt.media_source);
        }
        if (key == "project_asset_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_stable_id_text(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            receipt.project_asset_id = id_res.value();
            return {};
        }
        if (key == "display_name" || key == "source_path" || key == "conformed_path" ||
            key == "checksum" || key == "codec") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (key == "display_name") {
                receipt.display_name = std::string(object_reader.string_value());
            } else if (key == "source_path") {
                receipt.source_path = std::string(object_reader.string_value());
            } else if (key == "conformed_path") {
                receipt.conformed_path = std::string(object_reader.string_value());
            } else if (key == "checksum") {
                receipt.checksum = std::string(object_reader.string_value());
            } else {
                receipt.codec = std::string(object_reader.string_value());
            }
            return {};
        }
        if (key == "origin") {
            auto origin_res = parse_enum_token<AudioMediaOrigin>(token, object_reader, key);
            if (!origin_res.ok()) {
                return origin_res.error();
            }
            receipt.origin = origin_res.value();
            return {};
        }
        if (key == "policy") {
            auto policy_res = parse_enum_token<AudioTransferPolicy>(token, object_reader, key);
            if (!policy_res.ok()) {
                return policy_res.error();
            }
            receipt.policy = policy_res.value();
            return {};
        }
        if (key == "sample_format") {
            auto format_res = parse_enum_token<SampleFormat>(token, object_reader, key);
            if (!format_res.ok()) {
                return format_res.error();
            }
            receipt.sample_format = format_res.value();
            return {};
        }
        if (key == "channel_layout") {
            auto layout_res = parse_enum_token<AudioChannelLayout>(token, object_reader, key);
            if (!layout_res.ok()) {
                return layout_res.error();
            }
            receipt.channel_layout = layout_res.value();
            return {};
        }
        if (key == "sample_rate" || key == "channel_count" || key == "total_samples" ||
            key == "imported_at_us") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "sample_rate") {
                receipt.sample_rate = static_cast<i32>(object_reader.integer_value());
            } else if (key == "channel_count") {
                receipt.channel_count = static_cast<i32>(object_reader.integer_value());
            } else if (key == "total_samples") {
                receipt.total_samples = object_reader.integer_value();
            } else {
                receipt.imported_at_us = object_reader.integer_value();
            }
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_versioned_link_object(JsonReader& reader, AudioVersionedObjectLink& link) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "object") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_object_handle_object(object_reader, link.object);
        }
        if (key == "version_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            link.version_id = id_res.value();
            return {};
        }
        if (key == "timeline_binding") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_timeline_binding_object(object_reader, link.timeline_binding);
        }
        if (key == "display_name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            link.display_name = std::string(object_reader.string_value());
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

template <typename Fn>
Result<void> parse_versioned_link_array(JsonReader& reader,
                                        std::string_view field,
                                        Fn&& on_link) {
    return read_array_items(reader, [&](Token token, JsonReader& array_reader) -> Result<void> {
        if (token != Token::ObjectBegin) {
            return snapshot_field_error(field, "must contain objects");
        }
        AudioVersionedObjectLink link;
        HOLA_TRY(parse_versioned_link_object(array_reader, link));
        return on_link(std::move(link));
    });
}

Result<void> parse_rules_object(JsonReader& reader, AudioGovernanceRules& rules);

Result<void> parse_project_version_snapshot_object(JsonReader& reader,
                                                   AudioProjectVersionSnapshot& snapshot) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            snapshot.name = std::string(object_reader.string_value());
            return {};
        }
        if (key == "owner" || key == "notes") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (key == "owner") {
                snapshot.owner = std::string(object_reader.string_value());
            } else {
                snapshot.notes = std::string(object_reader.string_value());
            }
            return {};
        }
        if (key == "governance") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_rules_object(object_reader, snapshot.governance);
        }
        if (key == "active_session_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            snapshot.active_session_id = id_res.value();
            return {};
        }
        if (key == "sessions") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return parse_versioned_link_array(object_reader, key, [&](AudioVersionedObjectLink link) {
                snapshot.sessions.push_back(std::move(link));
                return Result<void>{};
            });
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_session_version_snapshot_object(JsonReader& reader,
                                                   AudioSessionVersionSnapshot& snapshot) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "settings") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_session_settings_object(object_reader, snapshot.settings);
        }
        if (key == "owner" || key == "notes") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (key == "owner") {
                snapshot.owner = std::string(object_reader.string_value());
            } else {
                snapshot.notes = std::string(object_reader.string_value());
            }
            return {};
        }
        if (key == "tracks") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return parse_versioned_link_array(object_reader, key, [&](AudioVersionedObjectLink link) {
                snapshot.tracks.push_back(std::move(link));
                return Result<void>{};
            });
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_track_version_snapshot_object(JsonReader& reader,
                                                 AudioTrackVersionSnapshot& snapshot) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            snapshot.name = std::string(object_reader.string_value());
            return {};
        }
        if (key == "role") {
            auto value_res = parse_enum_token<AudioTrackRole>(token, object_reader, key);
            if (!value_res.ok()) {
                return value_res.error();
            }
            snapshot.role = value_res.value();
            return {};
        }
        if (key == "channel_count" || key == "order") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "channel_count") {
                snapshot.channel_count = static_cast<i32>(object_reader.integer_value());
            } else {
                snapshot.order = static_cast<i32>(object_reader.integer_value());
            }
            return {};
        }
        if (key == "muted" || key == "solo" || key == "record_enabled" || key == "locked") {
            if (token != Token::Bool) {
                return snapshot_field_error(key, "must be a boolean");
            }
            if (key == "muted") {
                snapshot.muted = object_reader.bool_value();
            } else if (key == "solo") {
                snapshot.solo = object_reader.bool_value();
            } else if (key == "record_enabled") {
                snapshot.record_enabled = object_reader.bool_value();
            } else {
                snapshot.locked = object_reader.bool_value();
            }
            return {};
        }
        if (key == "clips") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return parse_versioned_link_array(object_reader, key, [&](AudioVersionedObjectLink link) {
                snapshot.clips.push_back(std::move(link));
                return Result<void>{};
            });
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_clip_version_snapshot_object(JsonReader& reader,
                                                AudioClipVersionSnapshot& snapshot) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "name") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            snapshot.name = std::string(object_reader.string_value());
            return {};
        }
        if (key == "timeline_start_samples" || key == "duration_samples") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "timeline_start_samples") {
                snapshot.timeline_start_samples = object_reader.integer_value();
            } else {
                snapshot.duration_samples = object_reader.integer_value();
            }
            return {};
        }
        if (key == "locked_to_picture") {
            if (token != Token::Bool) {
                return snapshot_field_error(key, "must be a boolean");
            }
            snapshot.locked_to_picture = object_reader.bool_value();
            return {};
        }
        if (key == "primary_media_reference") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            return parse_versioned_link_object(object_reader, snapshot.primary_media_reference);
        }
        if (key == "media_references") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return parse_versioned_link_array(object_reader, key, [&](AudioVersionedObjectLink link) {
                snapshot.media_references.push_back(std::move(link));
                return Result<void>{};
            });
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_media_source_version_snapshot_object(JsonReader& reader,
                                                        AudioMediaSourceVersionSnapshot& snapshot) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "project_asset_id") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string identifier");
            }
            auto id_res = parse_stable_id_text(object_reader.string_value(), key);
            if (!id_res.ok()) {
                return id_res.error();
            }
            snapshot.project_asset_id = id_res.value();
            return {};
        }
        if (key == "display_name" || key == "source_path" || key == "conformed_path" ||
            key == "checksum" || key == "codec") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (key == "display_name") {
                snapshot.display_name = std::string(object_reader.string_value());
            } else if (key == "source_path") {
                snapshot.source_path = std::string(object_reader.string_value());
            } else if (key == "conformed_path") {
                snapshot.conformed_path = std::string(object_reader.string_value());
            } else if (key == "checksum") {
                snapshot.checksum = std::string(object_reader.string_value());
            } else {
                snapshot.codec = std::string(object_reader.string_value());
            }
            return {};
        }
        if (key == "origin") {
            auto value_res = parse_enum_token<AudioMediaOrigin>(token, object_reader, key);
            if (!value_res.ok()) {
                return value_res.error();
            }
            snapshot.origin = value_res.value();
            return {};
        }
        if (key == "sample_rate" || key == "channel_count" || key == "total_samples" ||
            key == "imported_at_us") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "sample_rate") {
                snapshot.sample_rate = static_cast<i32>(object_reader.integer_value());
            } else if (key == "channel_count") {
                snapshot.channel_count = static_cast<i32>(object_reader.integer_value());
            } else if (key == "total_samples") {
                snapshot.total_samples = object_reader.integer_value();
            } else {
                snapshot.imported_at_us = object_reader.integer_value();
            }
            return {};
        }
        if (key == "sample_format") {
            auto value_res = parse_enum_token<SampleFormat>(token, object_reader, key);
            if (!value_res.ok()) {
                return value_res.error();
            }
            snapshot.sample_format = value_res.value();
            return {};
        }
        if (key == "channel_layout") {
            auto value_res = parse_enum_token<AudioChannelLayout>(token, object_reader, key);
            if (!value_res.ok()) {
                return value_res.error();
            }
            snapshot.channel_layout = value_res.value();
            return {};
        }
        if (key == "references") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return parse_versioned_link_array(object_reader, key, [&](AudioVersionedObjectLink link) {
                snapshot.references.push_back(std::move(link));
                return Result<void>{};
            });
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_media_reference_version_snapshot_object(
    JsonReader& reader,
    AudioMediaReferenceVersionSnapshot& snapshot) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (key == "session" || key == "track" || key == "clip" || key == "media_source") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            if (key == "session") {
                return parse_versioned_link_object(object_reader, snapshot.session);
            }
            if (key == "track") {
                return parse_versioned_link_object(object_reader, snapshot.track);
            }
            if (key == "clip") {
                return parse_versioned_link_object(object_reader, snapshot.clip);
            }
            return parse_versioned_link_object(object_reader, snapshot.media_source);
        }
        if (key == "role") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            snapshot.role = std::string(object_reader.string_value());
            return {};
        }
        if (key == "source_in_samples" || key == "source_duration_samples") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            if (key == "source_in_samples") {
                snapshot.source_in_samples = object_reader.integer_value();
            } else {
                snapshot.source_duration_samples = object_reader.integer_value();
            }
            return {};
        }
        if (key == "rate_scalar") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            snapshot.rate_scalar = object_reader.number_value();
            return {};
        }
        if (key == "preserve_pitch") {
            if (token != Token::Bool) {
                return snapshot_field_error(key, "must be a boolean");
            }
            snapshot.preserve_pitch = object_reader.bool_value();
            return {};
        }
        return skip_value_if_needed(object_reader, token);
    }));
    return {};
}

Result<void> parse_rules_object(JsonReader& reader, AudioGovernanceRules& rules) {
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
        const Token token = object_reader.next();
        if (token != Token::Bool) {
            return snapshot_field_error(key, "must be a boolean");
        }
        const bool value = object_reader.bool_value();
        if (key == "require_project_database_identity") {
            rules.require_project_database_identity = value;
        } else if (key == "require_unique_timeline_binding") {
            rules.require_unique_timeline_binding = value;
        } else if (key == "require_formal_object_import") {
            rules.require_formal_object_import = value;
        } else if (key == "require_formal_object_export") {
            rules.require_formal_object_export = value;
        } else if (key == "require_version_head_for_objects") {
            rules.require_version_head_for_objects = value;
        } else if (key == "require_formal_state_transitions") {
            rules.require_formal_state_transitions = value;
        } else if (key == "require_approved_delivery") {
            rules.require_approved_delivery = value;
        }
        return {};
    }));
    return {};
}

} // namespace

void AudioProjectDatabase::clear() {
    project_ = {};
    version_order_.clear();
    sessions_.clear();
    tracks_.clear();
    clips_.clear();
    media_sources_.clear();
    media_references_.clear();
    versions_.clear();
    project_version_snapshots_.clear();
    session_version_snapshots_.clear();
    track_version_snapshots_.clear();
    clip_version_snapshots_.clear();
    media_source_version_snapshots_.clear();
    media_reference_version_snapshots_.clear();
    export_manifests_.clear();
    timeline_bindings_.clear();
    project_asset_sources_.clear();
}

Result<void> AudioProjectDatabase::initialize_project(const AudioProjectCreateInfo& info) {
    const StableId previous_project_raw = project_.project_id.raw();
    const std::string previous_name = project_.name;
    const std::string previous_owner = project_.owner;
    const std::string previous_notes = project_.notes;
    const AudioGovernanceRules previous_rules = project_.governance;
    const bool had_head_version = !project_.lifecycle.head_version_id.is_nil();
    if ((!sessions_.empty() || !tracks_.empty() || !clips_.empty() || !media_sources_.empty() ||
         !media_references_.empty()) &&
        !project_.project_id.is_nil() && !info.project_id.is_nil() && project_.project_id != info.project_id) {
        return Status::failed_precondition("Audio project identity cannot change after objects exist",
                                           "audio_project_database");
    }

    if (!info.project_id.is_nil()) {
        project_.project_id = info.project_id;
    }
    project_.name = info.name.empty() ? "Audio Project" : info.name;
    project_.owner = info.owner;
    project_.notes = info.notes;
    project_.governance = info.rules;
    ensure_project_identity();
    if (!previous_project_raw.is_nil() && previous_project_raw != project_.project_id.raw()) {
        for (auto& [version_id, version] : versions_) {
            (void)version_id;
            if (version.subject.kind == AudioProjectObjectKind::Project &&
                version.subject.id == previous_project_raw) {
                version.subject.id = project_.project_id.raw();
            }
        }
    }
    synchronize_project_references();
    const bool project_changed =
        previous_name != project_.name || previous_owner != project_.owner ||
        previous_notes != project_.notes || !same_rules(previous_rules, project_.governance) ||
        (!previous_project_raw.is_nil() && previous_project_raw != project_.project_id.raw());
    if (!had_head_version) {
        AudioVersionCreateInfo version_info;
        version_info.subject = {AudioProjectObjectKind::Project, project_.project_id.raw()};
        version_info.label = "initial";
        version_info.author = project_.owner;
        version_info.note = "project created";
        HOLA_TRY(append_version(version_info));
    } else if (project_changed) {
        HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                            "project_update",
                                            "project metadata updated",
                                            project_.owner));
    }
    return {};
}

Result<AudioVersionId> AudioProjectDatabase::update_project(const AudioProjectUpdateInfo& info) {
    ensure_project_identity();
    const auto* head = find_version(project_.lifecycle.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition("Audio project update target does not have a head version",
                                           "audio_project_database");
    }

    const std::string resolved_name =
        info.name.has_value() ? (info.name->empty() ? "Audio Project" : *info.name) : project_.name;
    const std::string resolved_owner = info.owner.value_or(project_.owner);
    const std::string resolved_notes = info.notes.value_or(project_.notes);
    const AudioGovernanceRules resolved_rules = info.rules.value_or(project_.governance);
    const AudioSessionId resolved_active_session =
        info.active_session_id.value_or(project_.active_session_id);

    if (!resolved_active_session.is_nil() && !sessions_.contains(resolved_active_session)) {
        return Status::not_found("Audio session was not found", "audio_project_database");
    }
    if (resolved_active_session.is_nil() && !sessions_.empty()) {
        return Status::failed_precondition(
            "Audio project with sessions must keep an active session",
            "audio_project_database");
    }

    const bool name_changed = project_.name != resolved_name;
    const bool owner_changed = project_.owner != resolved_owner;
    const bool notes_changed = project_.notes != resolved_notes;
    const bool rules_changed = !same_rules(project_.governance, resolved_rules);
    const bool active_session_changed = project_.active_session_id != resolved_active_session;
    if (!name_changed && !owner_changed && !notes_changed && !rules_changed && !active_session_changed) {
        return head->id;
    }

    const std::string previous_name = project_.name;
    const std::string previous_owner = project_.owner;
    const std::string previous_notes = project_.notes;
    const AudioGovernanceRules previous_rules = project_.governance;
    const AudioSessionId previous_active_session = project_.active_session_id;

    project_.name = resolved_name;
    project_.owner = resolved_owner;
    project_.notes = resolved_notes;
    project_.governance = resolved_rules;
    project_.active_session_id = resolved_active_session;

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::Project, project_.project_id.raw()};
    version_info.parent_id = head->id;
    version_info.label = info.label.empty() ? "project_update" : info.label;
    version_info.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    version_info.author = info.author.empty() ? project_.owner : info.author;
    version_info.note = info.note.empty() ? "project metadata updated" : info.note;
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    version_info.approval_state = revision_state.approval_state;
    version_info.delivery_state = revision_state.delivery_state;

    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        project_.name = previous_name;
        project_.owner = previous_owner;
        project_.notes = previous_notes;
        project_.governance = previous_rules;
        project_.active_session_id = previous_active_session;
        return version_res.error();
    }
    return version_res.value();
}

void AudioProjectDatabase::set_project_identity(ProjectId project_id, std::string project_name) {
    const StableId previous_project_raw = project_.project_id.raw();
    const std::string previous_name = project_.name;
    const bool contains_formal_objects =
        !sessions_.empty() || !tracks_.empty() || !clips_.empty() || !media_sources_.empty() ||
        !media_references_.empty();
    if (!project_id.is_nil() &&
        (project_.project_id.is_nil() || project_.project_id == project_id || !contains_formal_objects)) {
        project_.project_id = project_id;
    }
    if (!project_name.empty()) {
        project_.name = std::move(project_name);
    }
    ensure_project_identity();
    if (!previous_project_raw.is_nil() && previous_project_raw != project_.project_id.raw()) {
        for (auto& [version_id, version] : versions_) {
            (void)version_id;
            if (version.subject.kind == AudioProjectObjectKind::Project &&
                version.subject.id == previous_project_raw) {
                version.subject.id = project_.project_id.raw();
            }
        }
    }
    synchronize_project_references();
    if (!project_.lifecycle.head_version_id.is_nil() &&
        (previous_project_raw != project_.project_id.raw() || previous_name != project_.name)) {
        (void)append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                         "project_identity_update",
                                         "project identity updated",
                                         project_.owner);
    }
}

void AudioProjectDatabase::set_rules(const AudioGovernanceRules& rules) {
    if (same_rules(project_.governance, rules)) {
        return;
    }

    AudioProjectUpdateInfo update_info;
    update_info.rules = rules;
    update_info.label = "project_governance_update";
    update_info.note = "project governance updated";
    (void)update_project(update_info);
}

void AudioProjectDatabase::ensure_project_identity() {
    if (project_.database_id.is_nil()) {
        project_.database_id = AudioDatabaseId::generate();
    }
    if (project_.project_id.is_nil()) {
        project_.project_id = ProjectId::generate();
    }
    if (project_.name.empty()) {
        project_.name = "Audio Project";
    }
    const i64 timestamp_us = now_utc_us();
    if (project_.lifecycle.created_at_us == 0) {
        project_.lifecycle.created_at_us = timestamp_us;
        project_.lifecycle.updated_at_us = timestamp_us;
    }
    if (project_.lifecycle.head_version_id.is_nil()) {
        AudioVersionNode node;
        node.id = AudioVersionId::generate();
        node.subject = {AudioProjectObjectKind::Project, project_.project_id.raw()};
        node.label = "initial";
        node.branch_name = "main";
        node.author = project_.owner;
        node.note = "project initialized";
        node.approval_state = project_.lifecycle.approval_state;
        node.delivery_state = project_.lifecycle.delivery_state;
        node.created_at_us = timestamp_us;
        node.updated_at_us = timestamp_us;
        auto snapshot_res = capture_project_version_snapshot();
        if (!snapshot_res.ok()) {
            return;
        }
        versions_.emplace(node.id, node);
        project_version_snapshots_.emplace(node.id, std::move(snapshot_res.value()));
        version_order_.push_back(node.id);
        project_.lifecycle.head_version_id = node.id;
        project_.lifecycle.approval_state = node.approval_state;
        project_.lifecycle.delivery_state = node.delivery_state;
        project_.lifecycle.updated_at_us = timestamp_us;
    }
}

void AudioProjectDatabase::synchronize_project_references() {
    if (project_.project_id.is_nil()) {
        return;
    }
    for (auto& [session_id, session] : sessions_) {
        (void)session_id;
        session.project_id = project_.project_id;
    }
    for (auto& [source_id, source] : media_sources_) {
        (void)source_id;
        source.project_id = project_.project_id;
    }
    for (auto& [reference_id, reference] : media_references_) {
        (void)reference_id;
        reference.project_id = project_.project_id;
    }
}

Result<void> AudioProjectDatabase::register_timeline_binding(const AudioTimelineBinding& binding,
                                                             const AudioObjectHandle& owner) {
    if (!binding.is_valid()) {
        return Status::invalid_argument("Audio timeline binding must be valid", "audio_project_database");
    }
    auto it = timeline_bindings_.find(binding.timeline_object_id);
    if (it != timeline_bindings_.end()) {
        if (it->second.kind != owner.kind || it->second.id != owner.id) {
            return Status(StatusCode::AlreadyExists,
                          "Timeline object is already bound to another audio object",
                          "audio_project_database");
        }
        return {};
    }
    timeline_bindings_.emplace(binding.timeline_object_id, owner);
    return {};
}

Result<void> AudioProjectDatabase::validate_subject(const AudioObjectHandle& subject) const {
    if (!subject.is_valid()) {
        return Status::invalid_argument("Audio subject handle is invalid", "audio_project_database");
    }
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        if (project_.project_id.is_nil() || subject.id != project_.project_id.raw()) {
            return Status::not_found("Audio project subject was not found", "audio_project_database");
        }
        break;
    case AudioProjectObjectKind::Session:
        if (!sessions_.contains(AudioSessionId(subject.id))) {
            return Status::not_found("Audio session subject was not found", "audio_project_database");
        }
        break;
    case AudioProjectObjectKind::Track:
        if (!tracks_.contains(AudioTrackId(subject.id))) {
            return Status::not_found("Audio track subject was not found", "audio_project_database");
        }
        break;
    case AudioProjectObjectKind::Clip:
        if (!clips_.contains(AudioClipId(subject.id))) {
            return Status::not_found("Audio clip subject was not found", "audio_project_database");
        }
        break;
    case AudioProjectObjectKind::MediaSource:
        if (!media_sources_.contains(AudioMediaSourceId(subject.id))) {
            return Status::not_found("Audio media source subject was not found", "audio_project_database");
        }
        break;
    case AudioProjectObjectKind::MediaReference:
        if (!media_references_.contains(AudioMediaReferenceId(subject.id))) {
            return Status::not_found("Audio media reference subject was not found", "audio_project_database");
        }
        break;
    default:
        return Status::invalid_argument("Unsupported audio subject kind", "audio_project_database");
    }
    return {};
}

Result<void> AudioProjectDatabase::validate_version_state(AudioApprovalState approval_state,
                                                          AudioDeliveryState delivery_state) const {
    if (project_.governance.require_approved_delivery) {
        const bool requires_approval =
            delivery_state == AudioDeliveryState::ReadyForDelivery ||
            delivery_state == AudioDeliveryState::Delivered ||
            delivery_state == AudioDeliveryState::Published ||
            delivery_state == AudioDeliveryState::Archived;
        if (requires_approval && approval_state != AudioApprovalState::Approved) {
            return Status::failed_precondition("Audio delivery states require approved versions",
                                               "audio_project_database");
        }
    }
    if (approval_state == AudioApprovalState::Superseded &&
        delivery_state != AudioDeliveryState::Archived &&
        delivery_state != AudioDeliveryState::Working) {
        return Status::failed_precondition("Superseded audio versions may only remain working or archived",
                                           "audio_project_database");
    }
    return {};
}

Result<void> AudioProjectDatabase::validate_version_transition(
    AudioApprovalState current_approval_state,
    AudioDeliveryState current_delivery_state,
    AudioApprovalState next_approval_state,
    AudioDeliveryState next_delivery_state) const {
    HOLA_TRY(validate_version_state(next_approval_state, next_delivery_state));
    if (!project_.governance.require_formal_state_transitions) {
        return {};
    }

    const auto approval_allowed = [&](AudioApprovalState from, AudioApprovalState to) -> bool {
        if (from == to) {
            return true;
        }
        switch (from) {
        case AudioApprovalState::Draft:
            return to == AudioApprovalState::InReview || to == AudioApprovalState::Rejected;
        case AudioApprovalState::InReview:
            return to == AudioApprovalState::ChangesRequested || to == AudioApprovalState::Approved ||
                   to == AudioApprovalState::Rejected || to == AudioApprovalState::Superseded;
        case AudioApprovalState::ChangesRequested:
            return to == AudioApprovalState::Draft || to == AudioApprovalState::InReview ||
                   to == AudioApprovalState::Rejected;
        case AudioApprovalState::Approved:
            return to == AudioApprovalState::ChangesRequested || to == AudioApprovalState::Superseded;
        case AudioApprovalState::Rejected:
            return to == AudioApprovalState::Draft || to == AudioApprovalState::InReview;
        case AudioApprovalState::Superseded:
            return false;
        }
        return false;
    };

    const auto delivery_allowed = [&](AudioDeliveryState from, AudioDeliveryState to) -> bool {
        if (from == to) {
            return true;
        }
        switch (from) {
        case AudioDeliveryState::Working:
            return to == AudioDeliveryState::ReadyForDelivery;
        case AudioDeliveryState::ReadyForDelivery:
            return to == AudioDeliveryState::Delivered || to == AudioDeliveryState::Working;
        case AudioDeliveryState::Delivered:
            return to == AudioDeliveryState::Published || to == AudioDeliveryState::Recalled ||
                   to == AudioDeliveryState::Archived;
        case AudioDeliveryState::Published:
            return to == AudioDeliveryState::Recalled || to == AudioDeliveryState::Archived;
        case AudioDeliveryState::Archived:
            return false;
        case AudioDeliveryState::Recalled:
            return to == AudioDeliveryState::Working || to == AudioDeliveryState::ReadyForDelivery;
        }
        return false;
    };

    if (!approval_allowed(current_approval_state, next_approval_state)) {
        return Status::failed_precondition("Audio approval state transition is not permitted",
                                           "audio_project_database");
    }
    if (!delivery_allowed(current_delivery_state, next_delivery_state)) {
        return Status::failed_precondition("Audio delivery state transition is not permitted",
                                           "audio_project_database");
    }
    return {};
}

Result<AudioVersionId> AudioProjectDatabase::append_structural_revision(
    const AudioObjectHandle& subject,
    std::string_view label,
    std::string_view note,
    std::string_view author) {
    HOLA_TRY(validate_subject(subject));
    const auto* object_lifecycle = lifecycle(subject);
    if (object_lifecycle == nullptr || object_lifecycle->head_version_id.is_nil()) {
        return Status::failed_precondition("Audio structural revision target does not have a head version",
                                           "audio_project_database");
    }
    const auto* head = find_version(object_lifecycle->head_version_id);
    if (head == nullptr) {
        return Status::not_found("Audio structural revision head version was not found",
                                 "audio_project_database");
    }

    AudioVersionCreateInfo revision;
    revision.subject = subject;
    revision.parent_id = head->id;
    revision.label = label.empty() ? "structure_update" : std::string(label);
    revision.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    revision.author =
        author.empty() ? default_author_for(subject) : std::string(author);
    revision.note = std::string(note);
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    revision.approval_state = revision_state.approval_state;
    revision.delivery_state = revision_state.delivery_state;
    return append_version_internal(revision, false);
}

Result<void> AudioProjectDatabase::propagate_subject_change(
    const AudioObjectHandle& subject,
    bool head_switch,
    std::vector<AudioVersionId>& propagated_revision_ids) {
    const auto append_propagated_revision =
        [&](const AudioObjectHandle& target,
            std::string_view head_switch_label,
            std::string_view head_switch_note,
            std::string_view revision_label,
            std::string_view revision_note) -> Result<void> {
        auto revision_res = append_structural_revision(target,
                                                       head_switch ? head_switch_label : revision_label,
                                                       head_switch ? head_switch_note : revision_note);
        if (!revision_res.ok()) {
            return revision_res.error();
        }
        propagated_revision_ids.push_back(revision_res.value());
        return {};
    };

    Result<void> propagate = {};
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        break;
    case AudioProjectObjectKind::Session:
        propagate = append_propagated_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                               "project_session_head_switch",
                                               "session head version selected",
                                               "project_session_revision_update",
                                               "session graph updated by session revision");
        break;
    case AudioProjectObjectKind::Track: {
        const auto* track = find_track(AudioTrackId(subject.id));
        if (track == nullptr) {
            return Status::not_found("Audio track was not found for ancestor propagation",
                                     "audio_project_database");
        }
        propagate = append_propagated_revision({AudioProjectObjectKind::Session, track->session_id.raw()},
                                               "session_track_head_switch",
                                               "track head version selected",
                                               "session_track_revision_update",
                                               "track graph updated by track revision");
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                                   "project_session_head_switch",
                                                   "session graph updated by track head switch",
                                                   "project_session_revision_update",
                                                   "session graph updated by track revision");
        }
        break;
    }
    case AudioProjectObjectKind::Clip: {
        const auto* clip = find_clip(AudioClipId(subject.id));
        if (clip == nullptr) {
            return Status::not_found("Audio clip was not found for ancestor propagation",
                                     "audio_project_database");
        }
        const auto* track = find_track(clip->track_id);
        if (track == nullptr) {
            return Status::not_found("Audio clip track was not found for ancestor propagation",
                                     "audio_project_database");
        }
        propagate = append_propagated_revision({AudioProjectObjectKind::Track, track->id.raw()},
                                               "track_clip_head_switch",
                                               "clip head version selected",
                                               "track_clip_revision_update",
                                               "clip graph updated by clip revision");
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Session, track->session_id.raw()},
                                                   "session_track_head_switch",
                                                   "track graph updated by clip head switch",
                                                   "session_track_revision_update",
                                                   "track graph updated by clip revision");
        }
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                                   "project_session_head_switch",
                                                   "session graph updated by clip head switch",
                                                   "project_session_revision_update",
                                                   "session graph updated by clip revision");
        }
        break;
    }
    case AudioProjectObjectKind::MediaSource: {
        const auto* source = find_media_source(AudioMediaSourceId(subject.id));
        if (source == nullptr) {
            return Status::not_found("Audio media source was not found for ancestor propagation",
                                     "audio_project_database");
        }

        std::vector<AudioMediaReferenceId> affected_reference_ids;
        std::vector<AudioClipId> affected_clip_ids;
        std::vector<AudioTrackId> affected_track_ids;
        std::vector<AudioSessionId> affected_session_ids;
        affected_reference_ids.reserve(source->reference_ids.size());
        affected_clip_ids.reserve(source->reference_ids.size());
        affected_track_ids.reserve(source->reference_ids.size());
        affected_session_ids.reserve(source->reference_ids.size());

        for (const auto ref_id : source->reference_ids) {
            const auto* reference = find_media_reference(ref_id);
            if (reference == nullptr) {
                return Status::not_found("Audio media reference was not found for ancestor propagation",
                                         "audio_project_database");
            }

            if (std::find(affected_reference_ids.begin(), affected_reference_ids.end(), reference->id) ==
                affected_reference_ids.end()) {
                affected_reference_ids.push_back(reference->id);
            }
            if (std::find(affected_clip_ids.begin(), affected_clip_ids.end(), reference->clip_id) ==
                affected_clip_ids.end()) {
                affected_clip_ids.push_back(reference->clip_id);
            }
            if (std::find(affected_track_ids.begin(), affected_track_ids.end(), reference->track_id) ==
                affected_track_ids.end()) {
                affected_track_ids.push_back(reference->track_id);
            }
            if (std::find(affected_session_ids.begin(), affected_session_ids.end(), reference->session_id) ==
                affected_session_ids.end()) {
                affected_session_ids.push_back(reference->session_id);
            }
        }

        for (const auto reference_id : affected_reference_ids) {
            propagate = append_propagated_revision({AudioProjectObjectKind::MediaReference,
                                                    reference_id.raw()},
                                                   "media_reference_source_head_switch",
                                                   "media source head version selected",
                                                   "media_reference_source_revision_update",
                                                   "media source graph updated by media source revision");
            if (!propagate.ok()) {
                break;
            }
        }
        for (const auto clip_id : affected_clip_ids) {
            if (!propagate.ok()) {
                break;
            }
            propagate = append_propagated_revision({AudioProjectObjectKind::Clip, clip_id.raw()},
                                                   "clip_reference_head_switch",
                                                   "media reference graph updated by media source head switch",
                                                   "clip_reference_revision_update",
                                                   "media reference graph updated by media source revision");
        }
        for (const auto track_id : affected_track_ids) {
            if (!propagate.ok()) {
                break;
            }
            propagate = append_propagated_revision({AudioProjectObjectKind::Track, track_id.raw()},
                                                   "track_clip_head_switch",
                                                   "clip graph updated by media source head switch",
                                                   "track_clip_revision_update",
                                                   "clip graph updated by media source revision");
        }
        for (const auto session_id : affected_session_ids) {
            if (!propagate.ok()) {
                break;
            }
            propagate = append_propagated_revision({AudioProjectObjectKind::Session, session_id.raw()},
                                                   "session_track_head_switch",
                                                   "track graph updated by media source head switch",
                                                   "session_track_revision_update",
                                                   "track graph updated by media source revision");
        }
        if (propagate.ok() && !affected_session_ids.empty()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Project,
                                                    project_.project_id.raw()},
                                                   "project_session_head_switch",
                                                   "session graph updated by media source head switch",
                                                   "project_session_revision_update",
                                                   "session graph updated by media source revision");
        }
        break;
    }
    case AudioProjectObjectKind::MediaReference: {
        const auto* reference = find_media_reference(AudioMediaReferenceId(subject.id));
        if (reference == nullptr) {
            return Status::not_found("Audio media reference was not found for ancestor propagation",
                                     "audio_project_database");
        }
        propagate = append_propagated_revision({AudioProjectObjectKind::Clip, reference->clip_id.raw()},
                                               "clip_reference_head_switch",
                                               "media reference head version selected",
                                               "clip_reference_revision_update",
                                               "media reference graph updated by media reference revision");
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::MediaSource,
                                                    reference->media_source_id.raw()},
                                                   "media_source_reference_head_switch",
                                                   "media reference graph updated by head switch",
                                                   "media_source_reference_revision_update",
                                                   "media source graph updated by media reference revision");
        }
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Track, reference->track_id.raw()},
                                                   "track_clip_head_switch",
                                                   "clip graph updated by media reference head switch",
                                                   "track_clip_revision_update",
                                                   "clip graph updated by media reference revision");
        }
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Session,
                                                    reference->session_id.raw()},
                                                   "session_track_head_switch",
                                                   "track graph updated by media reference head switch",
                                                   "session_track_revision_update",
                                                   "track graph updated by media reference revision");
        }
        if (propagate.ok()) {
            propagate = append_propagated_revision({AudioProjectObjectKind::Project,
                                                    project_.project_id.raw()},
                                                   "project_session_head_switch",
                                                   "session graph updated by media reference head switch",
                                                   "project_session_revision_update",
                                                   "session graph updated by media reference revision");
        }
        break;
    }
    default:
        return Status::invalid_argument("Unsupported audio subject kind for ancestor propagation",
                                        "audio_project_database");
    }

    return propagate;
}

Result<void> AudioProjectDatabase::validate_head_version(const AudioObjectHandle& subject,
                                                         const AudioLifecycleState& lifecycle_state,
                                                         std::string_view object_name) const {
    if (lifecycle_state.head_version_id.is_nil()) {
        return {};
    }
    const auto* head = find_version(lifecycle_state.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition(std::string(object_name) + " head version is missing",
                                           "audio_project_database");
    }
    if (head->subject.kind != subject.kind || head->subject.id != subject.id) {
        return Status::failed_precondition(std::string(object_name) +
                                               " head version does not point back to the formal object",
                                           "audio_project_database");
    }
    if (!head->child_ids.empty()) {
        return Status::failed_precondition(std::string(object_name) +
                                               " head version is not a branch head",
                                           "audio_project_database");
    }
    if (lifecycle_state.approval_state != head->approval_state ||
        lifecycle_state.delivery_state != head->delivery_state) {
        return Status::failed_precondition(std::string(object_name) +
                                               " lifecycle state does not match the head version",
                                           "audio_project_database");
    }
    return {};
}

AudioLifecycleState* AudioProjectDatabase::mutable_lifecycle(const AudioObjectHandle& subject) {
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        return subject.id == project_.project_id.raw() ? &project_.lifecycle : nullptr;
    case AudioProjectObjectKind::Session: {
        auto it = sessions_.find(AudioSessionId(subject.id));
        return it == sessions_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::Track: {
        auto it = tracks_.find(AudioTrackId(subject.id));
        return it == tracks_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::Clip: {
        auto it = clips_.find(AudioClipId(subject.id));
        return it == clips_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::MediaSource: {
        auto it = media_sources_.find(AudioMediaSourceId(subject.id));
        return it == media_sources_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::MediaReference: {
        auto it = media_references_.find(AudioMediaReferenceId(subject.id));
        return it == media_references_.end() ? nullptr : &it->second.lifecycle;
    }
    default:
        return nullptr;
    }
}

const AudioLifecycleState* AudioProjectDatabase::lifecycle(const AudioObjectHandle& subject) const {
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        return subject.id == project_.project_id.raw() ? &project_.lifecycle : nullptr;
    case AudioProjectObjectKind::Session: {
        auto it = sessions_.find(AudioSessionId(subject.id));
        return it == sessions_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::Track: {
        auto it = tracks_.find(AudioTrackId(subject.id));
        return it == tracks_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::Clip: {
        auto it = clips_.find(AudioClipId(subject.id));
        return it == clips_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::MediaSource: {
        auto it = media_sources_.find(AudioMediaSourceId(subject.id));
        return it == media_sources_.end() ? nullptr : &it->second.lifecycle;
    }
    case AudioProjectObjectKind::MediaReference: {
        auto it = media_references_.find(AudioMediaReferenceId(subject.id));
        return it == media_references_.end() ? nullptr : &it->second.lifecycle;
    }
    default:
        return nullptr;
    }
}

Result<AudioVersionId> AudioProjectDatabase::resolve_project_version_for_session(
    AudioSessionId session_id,
    AudioVersionId session_version_id,
    AudioVersionId project_version_id) const {
    auto resolved_session_version_res =
        resolve_reference_version({AudioProjectObjectKind::Session, session_id.raw()},
                                  session_version_id,
                                  false);
    if (!resolved_session_version_res.ok()) {
        return resolved_session_version_res.error();
    }
    const AudioVersionId resolved_session_version = resolved_session_version_res.value();

    const auto snapshot_contains_session =
        [&](const AudioProjectVersionSnapshot& snapshot) -> bool {
        const auto matching_session = std::find_if(
            snapshot.sessions.begin(),
            snapshot.sessions.end(),
            [&](const AudioVersionedObjectLink& link) {
                return link.object.id == session_id.raw() && link.version_id == resolved_session_version;
            });
        return matching_session != snapshot.sessions.end();
    };

    if (!project_version_id.is_nil()) {
        const auto* version = find_version(project_version_id);
        if (version == nullptr) {
            return Status::not_found("Audio requested project version was not found",
                                     "audio_project_database");
        }
        if (version->subject.kind != AudioProjectObjectKind::Project ||
            version->subject.id != project_.project_id.raw()) {
            return Status::failed_precondition(
                "Audio requested project version does not belong to this project database",
                "audio_project_database");
        }
        const auto snapshot_it = project_version_snapshots_.find(version->id);
        if (snapshot_it == project_version_snapshots_.end()) {
            return Status::failed_precondition("Audio project version snapshot is missing",
                                               "audio_project_database");
        }
        if (!snapshot_contains_session(snapshot_it->second)) {
            return Status::failed_precondition(
                "Audio requested project version does not contain the session version",
                "audio_project_database");
        }
        return version->id;
    }

    for (auto it = version_order_.rbegin(); it != version_order_.rend(); ++it) {
        const auto* version = find_version(*it);
        if (version == nullptr || version->subject.kind != AudioProjectObjectKind::Project ||
            version->subject.id != project_.project_id.raw()) {
            continue;
        }
        const auto snapshot_it = project_version_snapshots_.find(version->id);
        if (snapshot_it == project_version_snapshots_.end()) {
            return Status::failed_precondition("Audio project version snapshot is missing",
                                               "audio_project_database");
        }
        if (snapshot_contains_session(snapshot_it->second)) {
            return version->id;
        }
    }
    return Status::not_found("Audio project version was not found for the requested session version",
                             "audio_project_database");
}

Result<AudioSessionId> AudioProjectDatabase::create_session(const AudioSessionCreateInfo& info) {
    ensure_project_identity();
    if (!info.timeline_binding.is_valid() ||
        info.timeline_binding.timeline_kind != AudioTimelineObjectKind::Session) {
        return Status::invalid_argument("Audio session requires a valid timeline session binding",
                                        "audio_project_database");
    }
    auto settings_res = normalize_session_settings(info.settings);
    if (!settings_res.ok()) {
        return settings_res.error();
    }
    const AudioSessionSettings settings = settings_res.value();

    AudioSessionObject session;
    session.id = AudioSessionId::generate();
    session.project_id = project_.project_id;
    session.timeline_binding = info.timeline_binding;
    session.settings = settings;
    session.owner = info.owner;
    session.notes = info.notes;
    session.lifecycle.created_at_us = now_utc_us();
    session.lifecycle.updated_at_us = session.lifecycle.created_at_us;

    HOLA_TRY(register_timeline_binding(session.timeline_binding,
                                       {AudioProjectObjectKind::Session, session.id.raw()}));
    sessions_.emplace(session.id, session);
    project_.session_ids.push_back(session.id);
    if (project_.active_session_id.is_nil()) {
        project_.active_session_id = session.id;
    }

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::Session, session.id.raw()};
    version_info.label = "initial";
    version_info.author = session.owner;
    version_info.note = "session created";
    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        sessions_.erase(session.id);
        project_.session_ids.pop_back();
        timeline_bindings_.erase(session.timeline_binding.timeline_object_id);
        if (project_.active_session_id == session.id) {
            project_.active_session_id = {};
        }
        return version_res.error();
    }
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                        "project_session_attach",
                                        "session attached to project",
                                        session.owner));
    return session.id;
}

Result<AudioVersionId> AudioProjectDatabase::update_session(AudioSessionId id,
                                                            const AudioSessionUpdateInfo& info) {
    ensure_project_identity();
    auto* session = find_session_mutable(id);
    if (session == nullptr) {
        return Status::not_found("Audio session was not found for update", "audio_project_database");
    }

    auto settings_res = normalize_session_settings(info.settings);
    if (!settings_res.ok()) {
        return settings_res.error();
    }
    const AudioSessionSettings normalized_settings = settings_res.value();
    const auto* head = find_version(session->lifecycle.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition("Audio session update target does not have a head version",
                                           "audio_project_database");
    }

    const bool settings_changed = !same_session_settings(session->settings, normalized_settings);
    const bool owner_changed = session->owner != info.owner;
    const bool notes_changed = session->notes != info.notes;
    if (!settings_changed && !owner_changed && !notes_changed) {
        return head->id;
    }

    const AudioSessionSettings previous_settings = session->settings;
    const std::string previous_owner = session->owner;
    const std::string previous_notes = session->notes;
    session->settings = normalized_settings;
    session->owner = info.owner;
    session->notes = info.notes;

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::Session, session->id.raw()};
    version_info.parent_id = head->id;
    version_info.label = info.label.empty() ? "session_update" : info.label;
    version_info.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    version_info.author = info.author.empty() ? session->owner : info.author;
    version_info.note = info.note.empty() ? "session metadata updated" : info.note;
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    version_info.approval_state = revision_state.approval_state;
    version_info.delivery_state = revision_state.delivery_state;

    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        session->settings = previous_settings;
        session->owner = previous_owner;
        session->notes = previous_notes;
        return version_res.error();
    }
    return version_res.value();
}

Result<AudioTrackId> AudioProjectDatabase::create_track(const AudioTrackCreateInfo& info) {
    ensure_project_identity();
    auto* session = find_session_mutable(info.session_id);
    if (session == nullptr) {
        return Status::not_found("Audio session was not found for track", "audio_project_database");
    }
    if (!info.timeline_binding.is_valid() ||
        info.timeline_binding.timeline_kind != AudioTimelineObjectKind::Track) {
        return Status::invalid_argument("Audio track requires a valid timeline track binding",
                                        "audio_project_database");
    }
    if (info.channel_count <= 0) {
        return Status::invalid_argument("Audio track channel count must be positive",
                                        "audio_project_database");
    }
    if (info.order > static_cast<i32>(session->track_ids.size())) {
        return Status::invalid_argument("Audio track order is out of range", "audio_project_database");
    }

    AudioTrackObject track;
    track.id = AudioTrackId::generate();
    track.session_id = info.session_id;
    track.timeline_binding = info.timeline_binding;
    track.name = info.name.empty() ? "Track" : info.name;
    track.role = info.role;
    track.channel_count = info.channel_count;
    track.record_enabled = info.record_enabled;
    track.lifecycle.created_at_us = now_utc_us();
    track.lifecycle.updated_at_us = track.lifecycle.created_at_us;

    HOLA_TRY(register_timeline_binding(track.timeline_binding,
                                       {AudioProjectObjectKind::Track, track.id.raw()}));
    tracks_.emplace(track.id, track);

    size_t insert_index = session->track_ids.size();
    if (info.order >= 0) {
        insert_index = static_cast<size_t>(info.order);
    }
    session->track_ids.insert(session->track_ids.begin() + static_cast<std::ptrdiff_t>(insert_index),
                              track.id);
    renumber_tracks(*this, *session);

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::Track, track.id.raw()};
    version_info.label = "initial";
    version_info.author = session->owner;
    version_info.note = "track created";
    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        tracks_.erase(track.id);
        session->track_ids.erase(std::remove(session->track_ids.begin(), session->track_ids.end(), track.id),
                                 session->track_ids.end());
        timeline_bindings_.erase(track.timeline_binding.timeline_object_id);
        renumber_tracks(*this, *session);
        return version_res.error();
    }
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Session, session->id.raw()},
                                        "session_track_attach",
                                        "track attached to session",
                                        session->owner));
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                        "project_session_revision_update",
                                        "session graph updated",
                                        session->owner));
    return track.id;
}

Result<AudioVersionId> AudioProjectDatabase::update_track(AudioTrackId id,
                                                          const AudioTrackUpdateInfo& info) {
    ensure_project_identity();
    auto* track = find_track_mutable(id);
    if (track == nullptr) {
        return Status::not_found("Audio track was not found for update", "audio_project_database");
    }
    auto* session = find_session_mutable(track->session_id);
    if (session == nullptr) {
        return Status::failed_precondition("Audio track update target lost its owning session",
                                           "audio_project_database");
    }

    const auto current_order_it =
        std::find(session->track_ids.begin(), session->track_ids.end(), track->id);
    if (current_order_it == session->track_ids.end()) {
        return Status::failed_precondition("Audio track update target is missing from the session ordering",
                                           "audio_project_database");
    }
    const i32 current_order =
        static_cast<i32>(std::distance(session->track_ids.begin(), current_order_it));
    const std::string resolved_name =
        info.name.has_value() ? (info.name->empty() ? "Track" : *info.name) : track->name;
    const AudioTrackRole resolved_role = info.role.value_or(track->role);
    const i32 resolved_channel_count = info.channel_count.value_or(track->channel_count);
    const i32 resolved_order = info.order.value_or(current_order);
    const bool resolved_muted = info.muted.value_or(track->muted);
    const bool resolved_solo = info.solo.value_or(track->solo);
    const bool resolved_record_enabled = info.record_enabled.value_or(track->record_enabled);
    const bool resolved_locked = info.locked.value_or(track->locked);
    if (resolved_channel_count <= 0) {
        return Status::invalid_argument("Audio track channel count must be positive",
                                        "audio_project_database");
    }
    if (resolved_order < 0 || resolved_order >= static_cast<i32>(session->track_ids.size())) {
        return Status::invalid_argument("Audio track order is out of range", "audio_project_database");
    }

    const auto* head = find_version(track->lifecycle.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition("Audio track update target does not have a head version",
                                           "audio_project_database");
    }
    if (same_track_state(*track,
                         resolved_name,
                         resolved_role,
                         resolved_channel_count,
                         resolved_order,
                         resolved_muted,
                         resolved_solo,
                         resolved_record_enabled,
                         resolved_locked)) {
        return head->id;
    }

    const AudioTrackObject previous_track = *track;
    const std::vector<AudioTrackId> previous_track_ids = session->track_ids;
    std::unordered_map<AudioTrackId, i32, TypedIdHash<AudioTrackIdTag>> previous_orders;
    previous_orders.reserve(previous_track_ids.size());
    for (size_t index = 0; index < previous_track_ids.size(); ++index) {
        previous_orders.emplace(previous_track_ids[index], static_cast<i32>(index));
    }
    if (resolved_order != current_order) {
        session->track_ids.erase(current_order_it);
        session->track_ids.insert(
            session->track_ids.begin() + static_cast<std::ptrdiff_t>(resolved_order),
            track->id);
    }

    track->name = resolved_name;
    track->role = resolved_role;
    track->channel_count = resolved_channel_count;
    track->muted = resolved_muted;
    track->solo = resolved_solo;
    track->record_enabled = resolved_record_enabled;
    track->locked = resolved_locked;
    renumber_tracks(*this, *session);

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::Track, track->id.raw()};
    version_info.parent_id = head->id;
    version_info.label = info.label.empty() ? "track_update" : info.label;
    version_info.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    version_info.author =
        info.author.empty() ? default_author_for(version_info.subject) : info.author;
    version_info.note = info.note.empty() ? "track metadata updated" : info.note;
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    version_info.approval_state = revision_state.approval_state;
    version_info.delivery_state = revision_state.delivery_state;

    const size_t previous_version_count = version_order_.size();
    const auto rollback = [&]() {
        while (version_order_.size() > previous_version_count) {
            erase_version(version_order_.back());
        }
        *track = previous_track;
        session->track_ids = previous_track_ids;
        renumber_tracks(*this, *session);
    };
    if (resolved_order == current_order) {
        auto version_res = append_version(version_info);
        if (!version_res.ok()) {
            rollback();
            return version_res.error();
        }
        return version_res.value();
    }

    auto moved_track_version_res = append_version_internal(version_info, false);
    if (!moved_track_version_res.ok()) {
        rollback();
        return moved_track_version_res.error();
    }

    std::vector<AudioTrackId> sibling_track_ids;
    sibling_track_ids.reserve(session->track_ids.size());
    for (size_t index = 0; index < session->track_ids.size(); ++index) {
        const AudioTrackId sibling_id = session->track_ids[index];
        if (sibling_id == track->id) {
            continue;
        }
        const auto previous_order_it = previous_orders.find(sibling_id);
        if (previous_order_it != previous_orders.end() &&
            previous_order_it->second != static_cast<i32>(index)) {
            sibling_track_ids.push_back(sibling_id);
        }
    }

    for (const AudioTrackId sibling_id : sibling_track_ids) {
        auto sibling_revision_res =
            append_structural_revision({AudioProjectObjectKind::Track, sibling_id.raw()},
                                       "track_reorder",
                                       "track order updated by sibling reorder",
                                       version_info.author);
        if (!sibling_revision_res.ok()) {
            rollback();
            return sibling_revision_res.error();
        }
    }

    auto session_revision_res =
        append_structural_revision({AudioProjectObjectKind::Session, session->id.raw()},
                                   "session_track_revision_update",
                                   "track graph updated by track reorder",
                                   version_info.author);
    if (!session_revision_res.ok()) {
        rollback();
        return session_revision_res.error();
    }
    auto project_revision_res =
        append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                   "project_session_revision_update",
                                   "session graph updated by track reorder",
                                   version_info.author);
    if (!project_revision_res.ok()) {
        rollback();
        return project_revision_res.error();
    }
    return moved_track_version_res.value();
}

Result<AudioMediaSourceId> AudioProjectDatabase::import_media(const AudioMediaImportSpec& spec) {
    ensure_project_identity();
    if (project_.governance.require_formal_object_import &&
        spec.policy != AudioTransferPolicy::FormalObjectsOnly) {
        return Status::failed_precondition("Audio media import must use formal objects only",
                                           "audio_project_database");
    }
    if (spec.source_path.empty() && spec.project_asset_id.is_nil()) {
        return Status::invalid_argument("Audio media import requires a source path or project asset id",
                                        "audio_project_database");
    }
    AudioChannelLayout channel_layout = spec.channel_layout;
    if (channel_layout == AudioChannelLayout::Unknown) {
        channel_layout = infer_channel_layout(spec.channel_count);
    }
    if (spec.total_samples < 0) {
        return Status::invalid_argument("Audio media import spec is invalid", "audio_project_database");
    }
    auto format_res = validate_audio_format(
        {spec.sample_rate, spec.channel_count, spec.sample_format, channel_layout});
    if (!format_res.ok()) {
        return Status::invalid_argument("Audio media import format is invalid",
                                        "audio_project_database");
    }
    if (!spec.project_asset_id.is_nil() && project_asset_sources_.contains(spec.project_asset_id)) {
        return Status::already_exists(
            "Audio project asset already resolves to a formal media source",
            "audio_project_database");
    }

    AudioMediaSource source;
    source.id = AudioMediaSourceId::generate();
    source.project_id = project_.project_id;
    source.project_asset_id = spec.project_asset_id;
    source.display_name = spec.display_name.empty()
                              ? std::string(path::filename(spec.source_path))
                              : spec.display_name;
    if (source.display_name.empty()) {
        source.display_name = "Audio Media";
    }
    source.source_path = path::normalize(spec.source_path);
    source.conformed_path = path::normalize(spec.conformed_path);
    source.checksum = spec.checksum;
    source.codec = spec.codec;
    source.origin = spec.origin;
    source.sample_rate = spec.sample_rate;
    source.channel_count = spec.channel_count;
    source.total_samples = spec.total_samples;
    source.sample_format = spec.sample_format;
    source.channel_layout = channel_layout;
    source.imported_at_us = now_utc_us();
    source.lifecycle.created_at_us = source.imported_at_us;
    source.lifecycle.updated_at_us = source.imported_at_us;
    project_.lifecycle.updated_at_us = source.imported_at_us;

    media_sources_.emplace(source.id, source);
    if (!source.project_asset_id.is_nil()) {
        project_asset_sources_.emplace(source.project_asset_id, source.id);
    }

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::MediaSource, source.id.raw()};
    version_info.label = "initial";
    version_info.note = "media imported";
    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        media_sources_.erase(source.id);
        if (!source.project_asset_id.is_nil()) {
            project_asset_sources_.erase(source.project_asset_id);
        }
        return version_res.error();
    }
    return source.id;
}

Result<AudioVersionId> AudioProjectDatabase::update_media_source(AudioMediaSourceId id,
                                                                 const AudioMediaSourceUpdateInfo& info) {
    ensure_project_identity();
    auto* source = find_media_source_mutable(id);
    if (source == nullptr) {
        return Status::not_found("Audio media source was not found for update",
                                 "audio_project_database");
    }

    const std::string resolved_source_path =
        info.source_path.has_value() ? path::normalize(*info.source_path) : source->source_path;
    if (resolved_source_path.empty() && source->project_asset_id.is_nil()) {
        return Status::invalid_argument("Audio media source requires a source path or project asset id",
                                        "audio_project_database");
    }
    const std::string resolved_conformed_path =
        info.conformed_path.has_value() ? path::normalize(*info.conformed_path)
                                        : source->conformed_path;

    std::string resolved_display_name =
        info.display_name.has_value() ? *info.display_name : source->display_name;
    if (resolved_display_name.empty()) {
        resolved_display_name = std::string(path::filename(resolved_source_path));
    }
    if (resolved_display_name.empty()) {
        resolved_display_name = "Audio Media";
    }

    const std::string resolved_checksum = info.checksum.value_or(source->checksum);
    const std::string resolved_codec = info.codec.value_or(source->codec);
    const AudioMediaOrigin resolved_origin = info.origin.value_or(source->origin);
    const i32 resolved_sample_rate = info.sample_rate.value_or(source->sample_rate);
    const i32 resolved_channel_count = info.channel_count.value_or(source->channel_count);
    const i64 resolved_total_samples = info.total_samples.value_or(source->total_samples);
    const SampleFormat resolved_sample_format =
        info.sample_format.value_or(source->sample_format);
    AudioChannelLayout resolved_channel_layout =
        info.channel_layout.value_or(source->channel_layout);
    if (resolved_channel_layout == AudioChannelLayout::Unknown ||
        (info.channel_count.has_value() && !info.channel_layout.has_value())) {
        resolved_channel_layout = infer_channel_layout(resolved_channel_count);
    }

    if (resolved_total_samples < 0) {
        return Status::invalid_argument("Audio media source sample count is invalid",
                                        "audio_project_database");
    }
    auto format_res = validate_audio_format({resolved_sample_rate,
                                             resolved_channel_count,
                                             resolved_sample_format,
                                             resolved_channel_layout});
    if (!format_res.ok()) {
        return Status::invalid_argument("Audio media source format is invalid",
                                        "audio_project_database");
    }
    if (resolved_total_samples > 0) {
        for (const auto ref_id : source->reference_ids) {
            const auto* reference = find_media_reference(ref_id);
            if (reference == nullptr) {
                return Status::failed_precondition(
                    "Audio media source update target lost a media reference relationship",
                    "audio_project_database");
            }
            if (reference->source_in_samples + reference->source_duration_samples >
                resolved_total_samples) {
                return Status::failed_precondition(
                    "Audio media source update would invalidate referenced source timing",
                    "audio_project_database");
            }
        }
    }

    const auto* head = find_version(source->lifecycle.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition(
            "Audio media source update target does not have a head version",
            "audio_project_database");
    }
    if (same_media_source_state(*source,
                                resolved_display_name,
                                resolved_source_path,
                                resolved_conformed_path,
                                resolved_checksum,
                                resolved_codec,
                                resolved_origin,
                                resolved_sample_rate,
                                resolved_channel_count,
                                resolved_total_samples,
                                resolved_sample_format,
                                resolved_channel_layout)) {
        return head->id;
    }

    const AudioMediaSource previous_source = *source;
    source->display_name = resolved_display_name;
    source->source_path = resolved_source_path;
    source->conformed_path = resolved_conformed_path;
    source->checksum = resolved_checksum;
    source->codec = resolved_codec;
    source->origin = resolved_origin;
    source->sample_rate = resolved_sample_rate;
    source->channel_count = resolved_channel_count;
    source->total_samples = resolved_total_samples;
    source->sample_format = resolved_sample_format;
    source->channel_layout = resolved_channel_layout;

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::MediaSource, source->id.raw()};
    version_info.parent_id = head->id;
    version_info.label = info.label.empty() ? "media_source_update" : info.label;
    version_info.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    version_info.author =
        info.author.empty() ? default_author_for(version_info.subject) : info.author;
    version_info.note = info.note.empty() ? "media source updated" : info.note;
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    version_info.approval_state = revision_state.approval_state;
    version_info.delivery_state = revision_state.delivery_state;

    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        *source = previous_source;
        return version_res.error();
    }
    return version_res.value();
}

Result<AudioMediaReferenceId> AudioProjectDatabase::create_media_reference(
    const AudioMediaReferenceCreateInfo& info) {
    ensure_project_identity();
    const auto* session = find_session(info.session_id);
    const auto* track = find_track(info.track_id);
    auto* clip = find_clip_mutable(info.clip_id);
    auto resolved_source_res = resolve_media_source_binding(*this,
                                                            info.media_source_id,
                                                            info.media_source_receipt,
                                                            "Audio media reference");
    if (!resolved_source_res.ok()) {
        return resolved_source_res.error();
    }
    const ResolvedMediaSourceBinding resolved_source = resolved_source_res.value();
    auto* source = find_media_source_mutable(resolved_source.source_id);
    if (session == nullptr || track == nullptr || clip == nullptr || source == nullptr) {
        return Status::not_found("Audio media reference dependencies were not found",
                                 "audio_project_database");
    }
    if (track->session_id != info.session_id || clip->session_id != info.session_id ||
        clip->track_id != info.track_id) {
        return Status::failed_precondition("Audio media reference relationships are inconsistent",
                                           "audio_project_database");
    }
    if (!info.timeline_binding.is_valid() ||
        info.timeline_binding.timeline_kind != AudioTimelineObjectKind::MediaReference) {
        return Status::invalid_argument(
            "Audio media reference requires a valid timeline media reference binding",
            "audio_project_database");
    }
    if (info.source_in_samples < 0 || info.source_duration_samples < 0 || info.rate_scalar <= 0.0) {
        return Status::invalid_argument("Audio media reference timing is invalid",
                                        "audio_project_database");
    }
    const i64 resolved_duration =
        info.source_duration_samples > 0 ? info.source_duration_samples : clip->duration_samples;
    if (resolved_source.receipt.total_samples > 0 &&
        info.source_in_samples + resolved_duration > resolved_source.receipt.total_samples) {
        return Status::invalid_argument("Audio media reference exceeds the imported media source range",
                                        "audio_project_database");
    }

    AudioMediaReference reference;
    reference.id = AudioMediaReferenceId::generate();
    reference.project_id = project_.project_id;
    reference.session_id = info.session_id;
    reference.track_id = info.track_id;
    reference.clip_id = info.clip_id;
    reference.media_source_id = resolved_source.source_id;
    reference.media_source_version_id = resolved_source.version_id;
    reference.timeline_binding = info.timeline_binding;
    reference.role = info.role.empty() ? "source" : info.role;
    reference.source_in_samples = info.source_in_samples;
    reference.source_duration_samples = resolved_duration;
    reference.rate_scalar = info.rate_scalar;
    reference.preserve_pitch = info.preserve_pitch;
    reference.lifecycle.created_at_us = now_utc_us();
    reference.lifecycle.updated_at_us = reference.lifecycle.created_at_us;

    HOLA_TRY(register_timeline_binding(reference.timeline_binding,
                                       {AudioProjectObjectKind::MediaReference, reference.id.raw()}));
    media_references_.emplace(reference.id, reference);
    clip->media_reference_ids.push_back(reference.id);
    if (clip->primary_media_reference_id.is_nil()) {
        clip->primary_media_reference_id = reference.id;
    }
    source->reference_ids.push_back(reference.id);

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::MediaReference, reference.id.raw()};
    version_info.label = "initial";
    version_info.note = "media reference created";
    auto version_res = append_version(version_info);
    if (!version_res.ok()) {
        timeline_bindings_.erase(reference.timeline_binding.timeline_object_id);
        media_references_.erase(reference.id);
        clip->media_reference_ids.erase(
            std::remove(clip->media_reference_ids.begin(), clip->media_reference_ids.end(), reference.id),
            clip->media_reference_ids.end());
        source->reference_ids.erase(
            std::remove(source->reference_ids.begin(), source->reference_ids.end(), reference.id),
            source->reference_ids.end());
        if (clip->primary_media_reference_id == reference.id) {
            clip->primary_media_reference_id = {};
        }
        return version_res.error();
    }
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Clip, clip->id.raw()},
                                        "clip_reference_attach",
                                        "media reference attached to clip"));
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::MediaSource, source->id.raw()},
                                        "media_source_reference_attach",
                                        "media reference attached to media source"));
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Track, track->id.raw()},
                                        "track_clip_revision_update",
                                        "clip graph updated by media reference attach"));
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Session, session->id.raw()},
                                        "session_track_revision_update",
                                        "track graph updated by media reference attach"));
    HOLA_TRY(append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                        "project_session_revision_update",
                                        "session graph updated by media reference attach"));
    const auto* stored_reference = find_media_reference(reference.id);
    if (stored_reference != nullptr) {
        auto snapshot_it = media_reference_version_snapshots_.find(stored_reference->lifecycle.head_version_id);
        if (snapshot_it != media_reference_version_snapshots_.end()) {
            auto session_link_res =
                make_versioned_link({AudioProjectObjectKind::Session, stored_reference->session_id.raw()});
            if (!session_link_res.ok()) {
                return session_link_res.error();
            }
            snapshot_it->second.session = session_link_res.value();

            auto track_link_res =
                make_versioned_link({AudioProjectObjectKind::Track, stored_reference->track_id.raw()});
            if (!track_link_res.ok()) {
                return track_link_res.error();
            }
            snapshot_it->second.track = track_link_res.value();

            auto clip_link_res =
                make_versioned_link({AudioProjectObjectKind::Clip, stored_reference->clip_id.raw()});
            if (!clip_link_res.ok()) {
                return clip_link_res.error();
            }
            snapshot_it->second.clip = clip_link_res.value();

            auto source_link_res =
                make_versioned_link(
                    {AudioProjectObjectKind::MediaSource, stored_reference->media_source_id.raw()},
                    stored_reference->media_source_version_id);
            if (!source_link_res.ok()) {
                return source_link_res.error();
            }
            snapshot_it->second.media_source = source_link_res.value();
            HOLA_TRY(snapshot_it->second.validate());
        }
    }
    return reference.id;
}

Result<AudioVersionId> AudioProjectDatabase::update_media_reference(
    AudioMediaReferenceId id,
    const AudioMediaReferenceUpdateInfo& info) {
    ensure_project_identity();
    auto* reference = find_media_reference_mutable(id);
    if (reference == nullptr) {
        return Status::not_found("Audio media reference was not found for update",
                                 "audio_project_database");
    }
    const auto* clip = find_clip(reference->clip_id);
    if (clip == nullptr) {
        return Status::failed_precondition(
            "Audio media reference update target lost its clip relationship",
            "audio_project_database");
    }
    auto resolved_source_res =
        resolve_media_source_binding(*this,
                                     info.media_source_id.value_or(reference->media_source_id),
                                     info.media_source_receipt,
                                     "Audio media reference");
    if (!resolved_source_res.ok()) {
        return resolved_source_res.error();
    }
    const ResolvedMediaSourceBinding resolved_source = resolved_source_res.value();
    auto* current_source = find_media_source_mutable(reference->media_source_id);
    auto* target_source = find_media_source_mutable(resolved_source.source_id);
    if (current_source == nullptr || target_source == nullptr) {
        return Status::failed_precondition(
            "Audio media reference update target lost its media source relationship",
            "audio_project_database");
    }

    const std::string resolved_role =
        info.role.has_value() ? (info.role->empty() ? "source" : *info.role) : reference->role;
    const i64 resolved_source_in = info.source_in_samples.value_or(reference->source_in_samples);
    i64 resolved_source_duration = reference->source_duration_samples;
    if (info.source_duration_samples.has_value()) {
        resolved_source_duration =
            *info.source_duration_samples == 0 ? clip->duration_samples : *info.source_duration_samples;
    }
    const f64 resolved_rate_scalar = info.rate_scalar.value_or(reference->rate_scalar);
    const bool resolved_preserve_pitch =
        info.preserve_pitch.value_or(reference->preserve_pitch);
    if (resolved_source_in < 0 || resolved_source_duration < 0 || resolved_rate_scalar <= 0.0) {
        return Status::invalid_argument("Audio media reference timing is invalid",
                                        "audio_project_database");
    }
    if (resolved_source.receipt.total_samples > 0 &&
        resolved_source_in + resolved_source_duration > resolved_source.receipt.total_samples) {
        return Status::invalid_argument("Audio media reference exceeds the imported media source range",
                                        "audio_project_database");
    }

    const auto* head = find_version(reference->lifecycle.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition(
            "Audio media reference update target does not have a head version",
            "audio_project_database");
    }
    auto current_snapshot_res = media_reference_version_snapshot(reference->id, head->id);
    if (!current_snapshot_res.ok()) {
        return current_snapshot_res.error();
    }
    AudioVersionId resolved_source_version_id = reference->media_source_version_id;
    if (resolved_source_version_id.is_nil()) {
        resolved_source_version_id = current_snapshot_res.value().media_source.version_id;
    }
    if (resolved_source_version_id.is_nil()) {
        resolved_source_version_id = resolved_source.version_id;
    }
    if (has_import_receipt_payload(info.media_source_receipt) || info.media_source_id.has_value()) {
        resolved_source_version_id = resolved_source.version_id;
    }
    const bool source_binding_changed = reference->media_source_id != resolved_source.source_id;
    const bool source_version_pin_changed =
        current_snapshot_res.value().media_source.version_id != resolved_source_version_id;
    if (same_media_reference_state(*reference,
                                   resolved_source.source_id,
                                   resolved_source_version_id,
                                   resolved_role,
                                   resolved_source_in,
                                   resolved_source_duration,
                                   resolved_rate_scalar,
                                   resolved_preserve_pitch) &&
        !source_version_pin_changed) {
        return head->id;
    }

    const AudioMediaReference previous_reference = *reference;
    const std::vector<AudioMediaReferenceId> previous_current_source_reference_ids =
        current_source->reference_ids;
    const bool target_source_changed = current_source->id != target_source->id;
    const std::vector<AudioMediaReferenceId> previous_target_source_reference_ids =
        target_source_changed ? target_source->reference_ids : std::vector<AudioMediaReferenceId>{};

    if (source_binding_changed) {
        current_source->reference_ids.erase(
            std::remove(current_source->reference_ids.begin(),
                        current_source->reference_ids.end(),
                        reference->id),
            current_source->reference_ids.end());
        if (std::find(target_source->reference_ids.begin(),
                      target_source->reference_ids.end(),
                      reference->id) == target_source->reference_ids.end()) {
            target_source->reference_ids.push_back(reference->id);
        }
        reference->media_source_id = resolved_source.source_id;
    }
    reference->media_source_version_id = resolved_source_version_id;
    reference->role = resolved_role;
    reference->source_in_samples = resolved_source_in;
    reference->source_duration_samples = resolved_source_duration;
    reference->rate_scalar = resolved_rate_scalar;
    reference->preserve_pitch = resolved_preserve_pitch;

    AudioVersionCreateInfo version_info;
    version_info.subject = {AudioProjectObjectKind::MediaReference, reference->id.raw()};
    version_info.parent_id = head->id;
    version_info.label =
        info.label.empty() ? "media_reference_update" : info.label;
    version_info.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    version_info.author =
        info.author.empty() ? default_author_for(version_info.subject) : info.author;
    version_info.note = info.note.empty() ? "media reference updated" : info.note;
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    version_info.approval_state = revision_state.approval_state;
    version_info.delivery_state = revision_state.delivery_state;

    const size_t previous_version_count = version_order_.size();
    const auto rollback = [&]() {
        while (version_order_.size() > previous_version_count) {
            erase_version(version_order_.back());
        }
        *reference = previous_reference;
        current_source->reference_ids = previous_current_source_reference_ids;
        if (target_source_changed) {
            target_source->reference_ids = previous_target_source_reference_ids;
        }
    };

    auto version_res = append_version_internal(version_info, false);
    if (!version_res.ok()) {
        rollback();
        return version_res.error();
    }

    auto clip_revision_res =
        append_structural_revision({AudioProjectObjectKind::Clip, clip->id.raw()},
                                   "clip_reference_revision_update",
                                   "media reference graph updated by media reference revision",
                                   version_info.author);
    if (!clip_revision_res.ok()) {
        rollback();
        return clip_revision_res.error();
    }
    if (source_binding_changed) {
        auto old_source_revision_res =
            append_structural_revision({AudioProjectObjectKind::MediaSource, current_source->id.raw()},
                                       "media_source_reference_detach",
                                       "media reference detached from media source",
                                       version_info.author);
        if (!old_source_revision_res.ok()) {
            rollback();
            return old_source_revision_res.error();
        }
    }
    auto target_source_revision_res =
        append_structural_revision({AudioProjectObjectKind::MediaSource, target_source->id.raw()},
                                   source_binding_changed ? "media_source_reference_attach"
                                                          : "media_source_reference_revision_update",
                                   source_binding_changed ? "media reference attached to media source"
                                                          : "media source graph updated by media reference revision",
                                   version_info.author);
    if (!target_source_revision_res.ok()) {
        rollback();
        return target_source_revision_res.error();
    }
    auto track_revision_res =
        append_structural_revision({AudioProjectObjectKind::Track, reference->track_id.raw()},
                                   "track_clip_revision_update",
                                   "clip graph updated by media reference revision",
                                   version_info.author);
    if (!track_revision_res.ok()) {
        rollback();
        return track_revision_res.error();
    }
    auto session_revision_res =
        append_structural_revision({AudioProjectObjectKind::Session, reference->session_id.raw()},
                                   "session_track_revision_update",
                                   "track graph updated by media reference revision",
                                   version_info.author);
    if (!session_revision_res.ok()) {
        rollback();
        return session_revision_res.error();
    }
    auto project_revision_res =
        append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                   "project_session_revision_update",
                                   "session graph updated by media reference revision",
                                   version_info.author);
    if (!project_revision_res.ok()) {
        rollback();
        return project_revision_res.error();
    }

    const auto* stored_reference = find_media_reference(reference->id);
    if (stored_reference != nullptr) {
        auto snapshot_it = media_reference_version_snapshots_.find(stored_reference->lifecycle.head_version_id);
        if (snapshot_it != media_reference_version_snapshots_.end()) {
            auto source_link_res =
                make_versioned_link(
                    {AudioProjectObjectKind::MediaSource, stored_reference->media_source_id.raw()},
                    stored_reference->media_source_version_id);
            if (!source_link_res.ok()) {
                rollback();
                return source_link_res.error();
            }
            snapshot_it->second.media_source = source_link_res.value();
            auto snapshot_validate_res = snapshot_it->second.validate();
            if (!snapshot_validate_res.ok()) {
                rollback();
                return snapshot_validate_res.error();
            }
        }
    }
    return version_res.value();
}

Result<AudioClipId> AudioProjectDatabase::create_clip(const AudioClipCreateInfo& info) {
    ensure_project_identity();
    const auto* session = find_session(info.session_id);
    auto* track = find_track_mutable(info.track_id);
    auto resolved_source_res = resolve_media_source_binding(*this,
                                                            info.media_source_id,
                                                            info.media_source_receipt,
                                                            "Audio clip");
    if (!resolved_source_res.ok()) {
        return resolved_source_res.error();
    }
    const ResolvedMediaSourceBinding resolved_source = resolved_source_res.value();
    auto* source = find_media_source_mutable(resolved_source.source_id);
    if (session == nullptr || track == nullptr || source == nullptr) {
        return Status::not_found("Audio clip dependencies were not found", "audio_project_database");
    }
    if (track->session_id != info.session_id) {
        return Status::failed_precondition("Audio clip track does not belong to the session",
                                           "audio_project_database");
    }
    if (!info.timeline_binding.is_valid() ||
        info.timeline_binding.timeline_kind != AudioTimelineObjectKind::Clip) {
        return Status::invalid_argument("Audio clip requires a valid timeline clip binding",
                                        "audio_project_database");
    }
    if (!info.primary_media_reference_binding.is_valid() ||
        info.primary_media_reference_binding.timeline_kind !=
            AudioTimelineObjectKind::MediaReference) {
        return Status::invalid_argument(
            "Audio clip requires a valid primary media reference timeline binding",
            "audio_project_database");
    }
    if (info.timeline_start_samples < 0 || info.duration_samples <= 0 || info.source_in_samples < 0 ||
        info.rate_scalar <= 0.0) {
        return Status::invalid_argument("Audio clip timing is invalid", "audio_project_database");
    }
    if (resolved_source.receipt.total_samples > 0 &&
        info.source_in_samples + info.duration_samples > resolved_source.receipt.total_samples) {
        return Status::invalid_argument("Audio clip source range exceeds the imported media source",
                                        "audio_project_database");
    }

    AudioClipObject clip;
    clip.id = AudioClipId::generate();
    clip.session_id = info.session_id;
    clip.track_id = info.track_id;
    clip.timeline_binding = info.timeline_binding;
    clip.name = info.name.empty() ? "Clip" : info.name;
    clip.timeline_start_samples = info.timeline_start_samples;
    clip.duration_samples = info.duration_samples;
    clip.locked_to_picture = info.locked_to_picture;
    clip.lifecycle.created_at_us = now_utc_us();
    clip.lifecycle.updated_at_us = clip.lifecycle.created_at_us;

    HOLA_TRY(register_timeline_binding(clip.timeline_binding,
                                       {AudioProjectObjectKind::Clip, clip.id.raw()}));
    clips_.emplace(clip.id, clip);

    auto insert_it = track->clip_ids.end();
    for (auto it = track->clip_ids.begin(); it != track->clip_ids.end(); ++it) {
        const auto* existing = find_clip(*it);
        if (existing != nullptr && existing->timeline_start_samples > clip.timeline_start_samples) {
            insert_it = it;
            break;
        }
    }
    track->clip_ids.insert(insert_it, clip.id);

    AudioMediaReference reference;
    reference.id = AudioMediaReferenceId::generate();
    reference.project_id = project_.project_id;
    reference.session_id = info.session_id;
    reference.track_id = info.track_id;
    reference.clip_id = clip.id;
    reference.media_source_id = resolved_source.source_id;
    reference.media_source_version_id = resolved_source.version_id;
    reference.timeline_binding = info.primary_media_reference_binding;
    reference.role = "source";
    reference.source_in_samples = info.source_in_samples;
    reference.source_duration_samples = info.duration_samples;
    reference.rate_scalar = info.rate_scalar;
    reference.preserve_pitch = info.preserve_pitch;
    reference.lifecycle.created_at_us = now_utc_us();
    reference.lifecycle.updated_at_us = reference.lifecycle.created_at_us;

    AudioVersionId clip_version_id;
    AudioVersionId reference_version_id;
    std::vector<AudioVersionId> created_revision_ids;
    const auto rollback_create_clip = [&]() {
        for (auto it = created_revision_ids.rbegin(); it != created_revision_ids.rend(); ++it) {
            erase_version(*it);
        }
        if (!reference_version_id.is_nil()) {
            erase_version(reference_version_id);
        }
        if (!clip_version_id.is_nil()) {
            erase_version(clip_version_id);
        }
        source->reference_ids.erase(
            std::remove(source->reference_ids.begin(), source->reference_ids.end(), reference.id),
            source->reference_ids.end());
        if (auto* stored_clip = find_clip_mutable(clip.id); stored_clip != nullptr) {
            stored_clip->media_reference_ids.erase(
                std::remove(stored_clip->media_reference_ids.begin(),
                            stored_clip->media_reference_ids.end(),
                            reference.id),
                stored_clip->media_reference_ids.end());
            if (stored_clip->primary_media_reference_id == reference.id) {
                stored_clip->primary_media_reference_id = {};
            }
        }
        media_references_.erase(reference.id);
        timeline_bindings_.erase(reference.timeline_binding.timeline_object_id);
        clips_.erase(clip.id);
        track->clip_ids.erase(std::remove(track->clip_ids.begin(), track->clip_ids.end(), clip.id),
                              track->clip_ids.end());
        timeline_bindings_.erase(clip.timeline_binding.timeline_object_id);
    };

    auto register_reference_binding_res = register_timeline_binding(
        reference.timeline_binding,
        {AudioProjectObjectKind::MediaReference, reference.id.raw()});
    if (!register_reference_binding_res.ok()) {
        rollback_create_clip();
        return register_reference_binding_res.error();
    }
    media_references_.emplace(reference.id, reference);
    auto* stored_clip = find_clip_mutable(clip.id);
    if (stored_clip == nullptr) {
        rollback_create_clip();
        return Status::failed_precondition("Audio clip creation lost the inserted clip object",
                                           "audio_project_database");
    }
    stored_clip->media_reference_ids.push_back(reference.id);
    stored_clip->primary_media_reference_id = reference.id;
    source->reference_ids.push_back(reference.id);

    const AudioObjectHandle clip_subject{AudioProjectObjectKind::Clip, clip.id.raw()};
    const AudioObjectHandle reference_subject{AudioProjectObjectKind::MediaReference, reference.id.raw()};
    clip_version_id = AudioVersionId::generate();
    reference_version_id = AudioVersionId::generate();

    auto session_link_res = make_versioned_link({AudioProjectObjectKind::Session, info.session_id.raw()});
    if (!session_link_res.ok()) {
        rollback_create_clip();
        return session_link_res.error();
    }
    auto track_link_res = make_versioned_link({AudioProjectObjectKind::Track, info.track_id.raw()});
    if (!track_link_res.ok()) {
        rollback_create_clip();
        return track_link_res.error();
    }
    auto source_link_res =
        make_versioned_link({AudioProjectObjectKind::MediaSource, resolved_source.source_id.raw()},
                            resolved_source.version_id);
    if (!source_link_res.ok()) {
        rollback_create_clip();
        return source_link_res.error();
    }

    AudioVersionedObjectLink reference_link;
    reference_link.object = reference_subject;
    reference_link.version_id = reference_version_id;
    reference_link.timeline_binding = reference.timeline_binding;
    reference_link.display_name = reference.role;
    auto reference_link_validate_res = reference_link.validate();
    if (!reference_link_validate_res.ok()) {
        rollback_create_clip();
        return reference_link_validate_res.error();
    }

    AudioClipVersionSnapshot clip_snapshot;
    clip_snapshot.name = clip.name;
    clip_snapshot.timeline_start_samples = clip.timeline_start_samples;
    clip_snapshot.duration_samples = clip.duration_samples;
    clip_snapshot.locked_to_picture = clip.locked_to_picture;
    clip_snapshot.primary_media_reference = reference_link;
    clip_snapshot.media_references.push_back(reference_link);
    auto clip_snapshot_validate_res = clip_snapshot.validate();
    if (!clip_snapshot_validate_res.ok()) {
        rollback_create_clip();
        return clip_snapshot_validate_res.error();
    }

    AudioVersionedObjectLink clip_link;
    clip_link.object = clip_subject;
    clip_link.version_id = clip_version_id;
    clip_link.timeline_binding = clip.timeline_binding;
    clip_link.display_name = clip.name;
    auto clip_link_validate_res = clip_link.validate();
    if (!clip_link_validate_res.ok()) {
        rollback_create_clip();
        return clip_link_validate_res.error();
    }

    AudioMediaReferenceVersionSnapshot reference_snapshot;
    reference_snapshot.session = session_link_res.value();
    reference_snapshot.track = track_link_res.value();
    reference_snapshot.clip = clip_link;
    reference_snapshot.media_source = source_link_res.value();
    reference_snapshot.role = reference.role;
    reference_snapshot.source_in_samples = reference.source_in_samples;
    reference_snapshot.source_duration_samples = reference.source_duration_samples;
    reference_snapshot.rate_scalar = reference.rate_scalar;
    reference_snapshot.preserve_pitch = reference.preserve_pitch;
    auto reference_snapshot_validate_res = reference_snapshot.validate();
    if (!reference_snapshot_validate_res.ok()) {
        rollback_create_clip();
        return reference_snapshot_validate_res.error();
    }

    auto* clip_lifecycle = mutable_lifecycle(clip_subject);
    auto* reference_lifecycle = mutable_lifecycle(reference_subject);
    if (clip_lifecycle == nullptr || reference_lifecycle == nullptr) {
        rollback_create_clip();
        return Status::not_found("Audio subject lifecycle is missing", "audio_project_database");
    }

    const i64 clip_version_timestamp_us = now_utc_us();
    AudioVersionNode clip_version_node;
    clip_version_node.id = clip_version_id;
    clip_version_node.subject = clip_subject;
    clip_version_node.label = "initial";
    clip_version_node.branch_name = "main";
    clip_version_node.author = session->owner;
    clip_version_node.note = "clip created";
    clip_version_node.approval_state = AudioApprovalState::Draft;
    clip_version_node.delivery_state = AudioDeliveryState::Working;
    clip_version_node.created_at_us = clip_version_timestamp_us;
    clip_version_node.updated_at_us = clip_version_timestamp_us;
    versions_.emplace(clip_version_id, clip_version_node);
    clip_version_snapshots_.emplace(clip_version_id, std::move(clip_snapshot));
    version_order_.push_back(clip_version_id);
    clip_lifecycle->head_version_id = clip_version_id;
    clip_lifecycle->approval_state = clip_version_node.approval_state;
    clip_lifecycle->delivery_state = clip_version_node.delivery_state;
    if (clip_lifecycle->created_at_us == 0) {
        clip_lifecycle->created_at_us = clip_version_timestamp_us;
    }
    clip_lifecycle->updated_at_us = clip_version_timestamp_us;
    project_.lifecycle.updated_at_us = clip_version_timestamp_us;

    const i64 reference_version_timestamp_us = now_utc_us();
    AudioVersionNode reference_version_node;
    reference_version_node.id = reference_version_id;
    reference_version_node.subject = reference_subject;
    reference_version_node.label = "initial";
    reference_version_node.branch_name = "main";
    reference_version_node.note = "media reference created";
    reference_version_node.approval_state = AudioApprovalState::Draft;
    reference_version_node.delivery_state = AudioDeliveryState::Working;
    reference_version_node.created_at_us = reference_version_timestamp_us;
    reference_version_node.updated_at_us = reference_version_timestamp_us;
    versions_.emplace(reference_version_id, reference_version_node);
    media_reference_version_snapshots_.emplace(reference_version_id, std::move(reference_snapshot));
    version_order_.push_back(reference_version_id);
    reference_lifecycle->head_version_id = reference_version_id;
    reference_lifecycle->approval_state = reference_version_node.approval_state;
    reference_lifecycle->delivery_state = reference_version_node.delivery_state;
    if (reference_lifecycle->created_at_us == 0) {
        reference_lifecycle->created_at_us = reference_version_timestamp_us;
    }
    reference_lifecycle->updated_at_us = reference_version_timestamp_us;
    project_.lifecycle.updated_at_us = reference_version_timestamp_us;

    auto clip_revision_res = append_structural_revision({AudioProjectObjectKind::Clip, clip.id.raw()},
                                                        "clip_reference_attach",
                                                        "media reference attached to clip");
    if (!clip_revision_res.ok()) {
        rollback_create_clip();
        return clip_revision_res.error();
    }
    created_revision_ids.push_back(clip_revision_res.value());
    auto source_revision_res =
        append_structural_revision({AudioProjectObjectKind::MediaSource, source->id.raw()},
                                   "media_source_reference_attach",
                                   "media reference attached to media source");
    if (!source_revision_res.ok()) {
        rollback_create_clip();
        return source_revision_res.error();
    }
    created_revision_ids.push_back(source_revision_res.value());
    auto track_revision_res = append_structural_revision({AudioProjectObjectKind::Track, track->id.raw()},
                                                         "track_clip_revision_update",
                                                         "clip graph updated by media reference attach");
    if (!track_revision_res.ok()) {
        rollback_create_clip();
        return track_revision_res.error();
    }
    created_revision_ids.push_back(track_revision_res.value());
    auto session_revision_res =
        append_structural_revision({AudioProjectObjectKind::Session, session->id.raw()},
                                   "session_track_revision_update",
                                   "track graph updated by media reference attach");
    if (!session_revision_res.ok()) {
        rollback_create_clip();
        return session_revision_res.error();
    }
    created_revision_ids.push_back(session_revision_res.value());
    auto project_revision_res =
        append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                   "project_session_revision_update",
                                   "session graph updated by media reference attach");
    if (!project_revision_res.ok()) {
        rollback_create_clip();
        return project_revision_res.error();
    }
    created_revision_ids.push_back(project_revision_res.value());
    const auto* stored_reference = find_media_reference(reference.id);
    if (stored_reference != nullptr) {
        auto snapshot_it = media_reference_version_snapshots_.find(stored_reference->lifecycle.head_version_id);
        if (snapshot_it != media_reference_version_snapshots_.end()) {
            auto refreshed_session_link_res =
                make_versioned_link({AudioProjectObjectKind::Session, stored_reference->session_id.raw()});
            if (!refreshed_session_link_res.ok()) {
                rollback_create_clip();
                return refreshed_session_link_res.error();
            }
            snapshot_it->second.session = refreshed_session_link_res.value();

            auto refreshed_track_link_res =
                make_versioned_link({AudioProjectObjectKind::Track, stored_reference->track_id.raw()});
            if (!refreshed_track_link_res.ok()) {
                rollback_create_clip();
                return refreshed_track_link_res.error();
            }
            snapshot_it->second.track = refreshed_track_link_res.value();

            auto refreshed_clip_link_res =
                make_versioned_link({AudioProjectObjectKind::Clip, stored_reference->clip_id.raw()});
            if (!refreshed_clip_link_res.ok()) {
                rollback_create_clip();
                return refreshed_clip_link_res.error();
            }
            snapshot_it->second.clip = refreshed_clip_link_res.value();

            auto refreshed_source_link_res =
                make_versioned_link(
                    {AudioProjectObjectKind::MediaSource, stored_reference->media_source_id.raw()},
                    stored_reference->media_source_version_id);
            if (!refreshed_source_link_res.ok()) {
                rollback_create_clip();
                return refreshed_source_link_res.error();
            }
            snapshot_it->second.media_source = refreshed_source_link_res.value();
            auto refreshed_snapshot_validate_res = snapshot_it->second.validate();
            if (!refreshed_snapshot_validate_res.ok()) {
                rollback_create_clip();
                return refreshed_snapshot_validate_res.error();
            }
        }
    }

    return clip.id;
}

Result<AudioVersionId> AudioProjectDatabase::update_clip(AudioClipId id, const AudioClipUpdateInfo& info) {
    ensure_project_identity();
    auto* clip = find_clip_mutable(id);
    if (clip == nullptr) {
        return Status::not_found("Audio clip was not found for update", "audio_project_database");
    }
    auto* track = find_track_mutable(clip->track_id);
    if (track == nullptr || track->session_id != clip->session_id) {
        return Status::failed_precondition("Audio clip update target lost its owning track relationship",
                                           "audio_project_database");
    }
    const auto current_order_it = std::find(track->clip_ids.begin(), track->clip_ids.end(), clip->id);
    if (current_order_it == track->clip_ids.end()) {
        return Status::failed_precondition("Audio clip update target is missing from the track ordering",
                                           "audio_project_database");
    }

    const std::string resolved_name =
        info.name.has_value() ? (info.name->empty() ? "Clip" : *info.name) : clip->name;
    const i64 resolved_timeline_start =
        info.timeline_start_samples.value_or(clip->timeline_start_samples);
    const i64 resolved_duration = info.duration_samples.value_or(clip->duration_samples);
    const bool resolved_locked_to_picture =
        info.locked_to_picture.value_or(clip->locked_to_picture);
    const AudioMediaReferenceId resolved_primary_media_reference =
        info.primary_media_reference_id.value_or(clip->primary_media_reference_id);
    const bool primary_reference_patch_requested = clip_update_changes_primary_reference(info);
    if (resolved_timeline_start < 0 || resolved_duration <= 0) {
        return Status::invalid_argument("Audio clip timing is invalid", "audio_project_database");
    }
    if (resolved_primary_media_reference.is_nil()) {
        return Status::invalid_argument("Audio clip primary media reference must be valid",
                                        "audio_project_database");
    }
    if (std::find(clip->media_reference_ids.begin(),
                  clip->media_reference_ids.end(),
                  resolved_primary_media_reference) == clip->media_reference_ids.end()) {
        return Status::failed_precondition("Audio clip primary media reference must belong to the clip",
                                           "audio_project_database");
    }
    const auto* primary_reference = find_media_reference(resolved_primary_media_reference);
    if (primary_reference == nullptr) {
        return Status::not_found("Audio clip primary media reference was not found",
                                 "audio_project_database");
    }
    if (primary_reference->clip_id != clip->id || primary_reference->track_id != clip->track_id ||
        primary_reference->session_id != clip->session_id) {
        return Status::failed_precondition(
            "Audio clip primary media reference relationship is inconsistent",
            "audio_project_database");
    }
    auto* primary_reference_mutable = find_media_reference_mutable(resolved_primary_media_reference);
    if (primary_reference_mutable == nullptr) {
        return Status::not_found("Audio clip primary media reference was not found for update",
                                 "audio_project_database");
    }

    AudioMediaSourceId resolved_primary_source_id = primary_reference_mutable->media_source_id;
    AudioVersionId resolved_primary_source_version_id = primary_reference_mutable->media_source_version_id;
    std::string resolved_primary_role = primary_reference_mutable->role;
    i64 resolved_primary_source_in = primary_reference_mutable->source_in_samples;
    i64 resolved_primary_source_duration = primary_reference_mutable->source_duration_samples;
    f64 resolved_primary_rate_scalar = primary_reference_mutable->rate_scalar;
    bool resolved_primary_preserve_pitch = primary_reference_mutable->preserve_pitch;
    bool primary_source_binding_changed = false;
    bool primary_reference_changed = false;

    auto* current_primary_source = find_media_source_mutable(primary_reference_mutable->media_source_id);
    auto* target_primary_source = current_primary_source;
    std::vector<AudioMediaReferenceId> previous_current_source_reference_ids;
    std::vector<AudioMediaReferenceId> previous_target_source_reference_ids;
    bool target_primary_source_changed = false;

    if (primary_reference_patch_requested) {
        auto resolved_source_res =
            resolve_media_source_binding(*this,
                                         info.primary_media_source_id.value_or(
                                             primary_reference_mutable->media_source_id),
                                         info.primary_media_source_receipt,
                                         "Audio clip primary media reference");
        if (!resolved_source_res.ok()) {
            return resolved_source_res.error();
        }
        const ResolvedMediaSourceBinding resolved_source = resolved_source_res.value();
        target_primary_source = find_media_source_mutable(resolved_source.source_id);
        if (current_primary_source == nullptr || target_primary_source == nullptr) {
            return Status::failed_precondition(
                "Audio clip primary media reference lost its media source relationship",
                "audio_project_database");
        }

        const auto* primary_reference_head =
            find_version(primary_reference_mutable->lifecycle.head_version_id);
        if (primary_reference_head == nullptr) {
            return Status::failed_precondition(
                "Audio clip primary media reference does not have a head version",
                "audio_project_database");
        }
        auto current_reference_snapshot_res =
            media_reference_version_snapshot(primary_reference_mutable->id, primary_reference_head->id);
        if (!current_reference_snapshot_res.ok()) {
            return current_reference_snapshot_res.error();
        }

        resolved_primary_source_id = resolved_source.source_id;
        if (resolved_primary_source_version_id.is_nil()) {
            resolved_primary_source_version_id =
                current_reference_snapshot_res.value().media_source.version_id;
        }
        if (resolved_primary_source_version_id.is_nil()) {
            resolved_primary_source_version_id = resolved_source.version_id;
        }
        if (has_import_receipt_payload(info.primary_media_source_receipt) ||
            info.primary_media_source_id.has_value()) {
            resolved_primary_source_version_id = resolved_source.version_id;
        }
        resolved_primary_role =
            info.primary_media_reference_role.has_value()
                ? (info.primary_media_reference_role->empty() ? "source"
                                                              : *info.primary_media_reference_role)
                : primary_reference_mutable->role;
        resolved_primary_source_in =
            info.primary_source_in_samples.value_or(primary_reference_mutable->source_in_samples);
        if (info.primary_source_duration_samples.has_value()) {
            resolved_primary_source_duration =
                *info.primary_source_duration_samples == 0 ? resolved_duration
                                                           : *info.primary_source_duration_samples;
        }
        resolved_primary_rate_scalar =
            info.primary_rate_scalar.value_or(primary_reference_mutable->rate_scalar);
        resolved_primary_preserve_pitch =
            info.primary_preserve_pitch.value_or(primary_reference_mutable->preserve_pitch);
        if (resolved_primary_source_in < 0 || resolved_primary_source_duration < 0 ||
            resolved_primary_rate_scalar <= 0.0) {
            return Status::invalid_argument("Audio clip primary media reference timing is invalid",
                                            "audio_project_database");
        }
        if (resolved_source.receipt.total_samples > 0 &&
            resolved_primary_source_in + resolved_primary_source_duration >
                resolved_source.receipt.total_samples) {
            return Status::invalid_argument(
                "Audio clip primary media reference exceeds the imported media source range",
                "audio_project_database");
        }

        primary_source_binding_changed =
            primary_reference_mutable->media_source_id != resolved_primary_source_id;
        const bool source_version_pin_changed =
            current_reference_snapshot_res.value().media_source.version_id !=
            resolved_primary_source_version_id;
        primary_reference_changed =
            !same_media_reference_state(*primary_reference_mutable,
                                        resolved_primary_source_id,
                                        resolved_primary_source_version_id,
                                        resolved_primary_role,
                                        resolved_primary_source_in,
                                        resolved_primary_source_duration,
                                        resolved_primary_rate_scalar,
                                        resolved_primary_preserve_pitch) ||
            source_version_pin_changed;
        target_primary_source_changed =
            current_primary_source != nullptr && target_primary_source != nullptr &&
            current_primary_source->id != target_primary_source->id;
    }

    const auto* head = find_version(clip->lifecycle.head_version_id);
    if (head == nullptr) {
        return Status::failed_precondition("Audio clip update target does not have a head version",
                                           "audio_project_database");
    }
    const bool clip_changed = !same_clip_state(*clip,
                                               resolved_name,
                                               resolved_timeline_start,
                                               resolved_duration,
                                               resolved_locked_to_picture,
                                               resolved_primary_media_reference);
    if (!clip_changed && !primary_reference_changed) {
        return head->id;
    }

    const AudioClipObject previous_clip = *clip;
    const AudioMediaReference previous_primary_reference = *primary_reference_mutable;
    const std::vector<AudioClipId> previous_track_clip_ids = track->clip_ids;
    if (current_primary_source != nullptr) {
        previous_current_source_reference_ids = current_primary_source->reference_ids;
    }
    if (target_primary_source_changed && target_primary_source != nullptr) {
        previous_target_source_reference_ids = target_primary_source->reference_ids;
    }
    const size_t previous_version_count = version_order_.size();
    const AudioObjectHandle clip_subject{AudioProjectObjectKind::Clip, clip->id.raw()};
    const std::string mutation_author =
        info.author.empty() ? default_author_for(clip_subject) : info.author;

    if (resolved_timeline_start != clip->timeline_start_samples) {
        track->clip_ids.erase(current_order_it);
        auto insert_it = track->clip_ids.end();
        for (auto it = track->clip_ids.begin(); it != track->clip_ids.end(); ++it) {
            const auto* existing = find_clip(*it);
            if (existing != nullptr && existing->timeline_start_samples > resolved_timeline_start) {
                insert_it = it;
                break;
            }
        }
        track->clip_ids.insert(insert_it, clip->id);
    }
    if (primary_reference_changed) {
        if (primary_source_binding_changed) {
            current_primary_source->reference_ids.erase(
                std::remove(current_primary_source->reference_ids.begin(),
                            current_primary_source->reference_ids.end(),
                            primary_reference_mutable->id),
                current_primary_source->reference_ids.end());
            if (std::find(target_primary_source->reference_ids.begin(),
                          target_primary_source->reference_ids.end(),
                          primary_reference_mutable->id) == target_primary_source->reference_ids.end()) {
                target_primary_source->reference_ids.push_back(primary_reference_mutable->id);
            }
            primary_reference_mutable->media_source_id = resolved_primary_source_id;
        }
        primary_reference_mutable->media_source_version_id = resolved_primary_source_version_id;
        primary_reference_mutable->role = resolved_primary_role;
        primary_reference_mutable->source_in_samples = resolved_primary_source_in;
        primary_reference_mutable->source_duration_samples = resolved_primary_source_duration;
        primary_reference_mutable->rate_scalar = resolved_primary_rate_scalar;
        primary_reference_mutable->preserve_pitch = resolved_primary_preserve_pitch;
    }

    clip->name = resolved_name;
    clip->timeline_start_samples = resolved_timeline_start;
    clip->duration_samples = resolved_duration;
    clip->locked_to_picture = resolved_locked_to_picture;
    clip->primary_media_reference_id = resolved_primary_media_reference;

    const auto rollback = [&]() {
        while (version_order_.size() > previous_version_count) {
            erase_version(version_order_.back());
        }
        *clip = previous_clip;
        *primary_reference_mutable = previous_primary_reference;
        track->clip_ids = previous_track_clip_ids;
        if (current_primary_source != nullptr) {
            current_primary_source->reference_ids = previous_current_source_reference_ids;
        }
        if (target_primary_source_changed && target_primary_source != nullptr) {
            target_primary_source->reference_ids = previous_target_source_reference_ids;
        }
    };

    if (primary_reference_changed) {
        const auto* primary_reference_head =
            find_version(previous_primary_reference.lifecycle.head_version_id);
        if (primary_reference_head == nullptr) {
            rollback();
            return Status::failed_precondition(
                "Audio clip primary media reference update target does not have a head version",
                "audio_project_database");
        }

        AudioVersionCreateInfo reference_version_info;
        reference_version_info.subject = {AudioProjectObjectKind::MediaReference,
                                          primary_reference_mutable->id.raw()};
        reference_version_info.parent_id = primary_reference_head->id;
        reference_version_info.label =
            info.label.empty() ? "clip_primary_media_reference_update" : info.label;
        reference_version_info.branch_name =
            primary_reference_head->branch_name.empty() ? "main" : primary_reference_head->branch_name;
        reference_version_info.author = mutation_author;
        reference_version_info.note =
            info.note.empty() ? "clip primary media reference updated" : info.note;
        const AudioRevisionState reference_revision_state =
            mutation_revision_state(*primary_reference_head);
        reference_version_info.approval_state = reference_revision_state.approval_state;
        reference_version_info.delivery_state = reference_revision_state.delivery_state;

        auto reference_version_res = append_version_internal(reference_version_info, false);
        if (!reference_version_res.ok()) {
            rollback();
            return reference_version_res.error();
        }

        if (primary_source_binding_changed) {
            auto old_source_revision_res =
                append_structural_revision({AudioProjectObjectKind::MediaSource,
                                            previous_primary_reference.media_source_id.raw()},
                                           "media_source_reference_detach",
                                           "media reference detached from media source",
                                           mutation_author);
            if (!old_source_revision_res.ok()) {
                rollback();
                return old_source_revision_res.error();
            }
        }
        auto target_source_revision_res =
            append_structural_revision({AudioProjectObjectKind::MediaSource,
                                        primary_reference_mutable->media_source_id.raw()},
                                       primary_source_binding_changed ? "media_source_reference_attach"
                                                                     : "media_source_reference_revision_update",
                                       primary_source_binding_changed
                                           ? "media reference attached to media source"
                                           : "media source graph updated by media reference revision",
                                       mutation_author);
        if (!target_source_revision_res.ok()) {
            rollback();
            return target_source_revision_res.error();
        }
    }

    AudioVersionCreateInfo version_info;
    version_info.subject = clip_subject;
    version_info.parent_id = head->id;
    version_info.label = info.label.empty() ? "clip_update" : info.label;
    version_info.branch_name = head->branch_name.empty() ? "main" : head->branch_name;
    version_info.author = mutation_author;
    version_info.note = info.note.empty() ? "clip updated" : info.note;
    const AudioRevisionState revision_state = mutation_revision_state(*head);
    version_info.approval_state = revision_state.approval_state;
    version_info.delivery_state = revision_state.delivery_state;

    if (clip_changed) {
        auto version_res = append_version(version_info);
        if (!version_res.ok()) {
            rollback();
            return version_res.error();
        }
        if (primary_reference_changed) {
            auto snapshot_it = media_reference_version_snapshots_.find(
                primary_reference_mutable->lifecycle.head_version_id);
            if (snapshot_it != media_reference_version_snapshots_.end()) {
                auto session_link_res = make_versioned_link(
                    {AudioProjectObjectKind::Session, primary_reference_mutable->session_id.raw()});
                if (!session_link_res.ok()) {
                    rollback();
                    return session_link_res.error();
                }
                snapshot_it->second.session = session_link_res.value();

                auto track_link_res = make_versioned_link(
                    {AudioProjectObjectKind::Track, primary_reference_mutable->track_id.raw()});
                if (!track_link_res.ok()) {
                    rollback();
                    return track_link_res.error();
                }
                snapshot_it->second.track = track_link_res.value();

                auto clip_link_res =
                    make_versioned_link({AudioProjectObjectKind::Clip, primary_reference_mutable->clip_id.raw()});
                if (!clip_link_res.ok()) {
                    rollback();
                    return clip_link_res.error();
                }
                snapshot_it->second.clip = clip_link_res.value();

                auto source_link_res = make_versioned_link(
                    {AudioProjectObjectKind::MediaSource, primary_reference_mutable->media_source_id.raw()},
                    primary_reference_mutable->media_source_version_id);
                if (!source_link_res.ok()) {
                    rollback();
                    return source_link_res.error();
                }
                snapshot_it->second.media_source = source_link_res.value();
                auto snapshot_validate_res = snapshot_it->second.validate();
                if (!snapshot_validate_res.ok()) {
                    rollback();
                    return snapshot_validate_res.error();
                }
            }
        }
        return version_res.value();
    }

    auto clip_revision_res =
        append_structural_revision(clip_subject,
                                   "clip_reference_revision_update",
                                   "media reference graph updated by clip primary content revision",
                                   mutation_author);
    if (!clip_revision_res.ok()) {
        rollback();
        return clip_revision_res.error();
    }
    auto track_revision_res =
        append_structural_revision({AudioProjectObjectKind::Track, clip->track_id.raw()},
                                   "track_clip_revision_update",
                                   "clip graph updated by clip primary content revision",
                                   mutation_author);
    if (!track_revision_res.ok()) {
        rollback();
        return track_revision_res.error();
    }
    auto session_revision_res =
        append_structural_revision({AudioProjectObjectKind::Session, clip->session_id.raw()},
                                   "session_track_revision_update",
                                   "track graph updated by clip primary content revision",
                                   mutation_author);
    if (!session_revision_res.ok()) {
        rollback();
        return session_revision_res.error();
    }
    auto project_revision_res =
        append_structural_revision({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                   "project_session_revision_update",
                                   "session graph updated by clip primary content revision",
                                   mutation_author);
    if (!project_revision_res.ok()) {
        rollback();
        return project_revision_res.error();
    }

    auto snapshot_it =
        media_reference_version_snapshots_.find(primary_reference_mutable->lifecycle.head_version_id);
    if (snapshot_it != media_reference_version_snapshots_.end()) {
        auto session_link_res =
            make_versioned_link({AudioProjectObjectKind::Session, primary_reference_mutable->session_id.raw()});
        if (!session_link_res.ok()) {
            rollback();
            return session_link_res.error();
        }
        snapshot_it->second.session = session_link_res.value();

        auto track_link_res =
            make_versioned_link({AudioProjectObjectKind::Track, primary_reference_mutable->track_id.raw()});
        if (!track_link_res.ok()) {
            rollback();
            return track_link_res.error();
        }
        snapshot_it->second.track = track_link_res.value();

        auto clip_link_res =
            make_versioned_link({AudioProjectObjectKind::Clip, primary_reference_mutable->clip_id.raw()});
        if (!clip_link_res.ok()) {
            rollback();
            return clip_link_res.error();
        }
        snapshot_it->second.clip = clip_link_res.value();

        auto source_link_res = make_versioned_link(
            {AudioProjectObjectKind::MediaSource, primary_reference_mutable->media_source_id.raw()},
            primary_reference_mutable->media_source_version_id);
        if (!source_link_res.ok()) {
            rollback();
            return source_link_res.error();
        }
        snapshot_it->second.media_source = source_link_res.value();
        auto snapshot_validate_res = snapshot_it->second.validate();
        if (!snapshot_validate_res.ok()) {
            rollback();
            return snapshot_validate_res.error();
        }
    }
    return clip_revision_res.value();
}

Result<AudioVersionId> AudioProjectDatabase::append_version(const AudioVersionCreateInfo& info) {
    return append_version_internal(info, true);
}

Result<AudioVersionId> AudioProjectDatabase::append_version_internal(const AudioVersionCreateInfo& info,
                                                                     bool propagate_ancestors) {
    ensure_project_identity();
    HOLA_TRY(validate_subject(info.subject));
    HOLA_TRY(validate_version_state(info.approval_state, info.delivery_state));
    auto* object_lifecycle = mutable_lifecycle(info.subject);
    if (object_lifecycle == nullptr) {
        return Status::not_found("Audio subject lifecycle is missing", "audio_project_database");
    }
    const AudioLifecycleState previous_lifecycle = *object_lifecycle;
    const i64 previous_project_updated_at_us = project_.lifecycle.updated_at_us;
    const bool had_existing_head = !object_lifecycle->head_version_id.is_nil();

    AudioVersionId parent_id = info.parent_id;
    if (parent_id.is_nil() && !object_lifecycle->head_version_id.is_nil()) {
        parent_id = object_lifecycle->head_version_id;
    }
    const AudioVersionNode* transition_source = nullptr;
    if (!parent_id.is_nil()) {
        const auto* parent = find_version(parent_id);
        if (parent == nullptr) {
            return Status::not_found("Audio version parent was not found", "audio_project_database");
        }
        if (parent->subject.kind != info.subject.kind || parent->subject.id != info.subject.id) {
            return Status::failed_precondition("Audio version parent does not match the subject",
                                               "audio_project_database");
        }
        transition_source = parent;
    } else if (!object_lifecycle->head_version_id.is_nil()) {
        transition_source = find_version(object_lifecycle->head_version_id);
    }
    if (transition_source != nullptr) {
        HOLA_TRY(validate_version_transition(transition_source->approval_state,
                                             transition_source->delivery_state,
                                             info.approval_state,
                                             info.delivery_state));
    }

    const i64 timestamp_us = now_utc_us();
    AudioVersionNode node;
    node.id = AudioVersionId::generate();
    node.parent_id = parent_id;
    node.subject = info.subject;
    node.label = info.label.empty() ? "revision" : info.label;
    node.branch_name = info.branch_name.empty() ? "main" : info.branch_name;
    node.author = info.author;
    node.note = info.note;
    node.approval_state = info.approval_state;
    node.delivery_state = info.delivery_state;
    node.created_at_us = timestamp_us;
    node.updated_at_us = timestamp_us;

    AudioProjectVersionSnapshot project_snapshot;
    AudioSessionVersionSnapshot session_snapshot;
    AudioTrackVersionSnapshot track_snapshot;
    AudioClipVersionSnapshot clip_snapshot;
    AudioMediaSourceVersionSnapshot source_snapshot;
    AudioMediaReferenceVersionSnapshot reference_snapshot;
    switch (info.subject.kind) {
    case AudioProjectObjectKind::Project: {
        auto snapshot_res = capture_project_version_snapshot();
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        project_snapshot = snapshot_res.value();
        break;
    }
    case AudioProjectObjectKind::Session: {
        auto snapshot_res = capture_session_version_snapshot(AudioSessionId(info.subject.id));
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        session_snapshot = snapshot_res.value();
        break;
    }
    case AudioProjectObjectKind::Track: {
        auto snapshot_res = capture_track_version_snapshot(AudioTrackId(info.subject.id));
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        track_snapshot = snapshot_res.value();
        break;
    }
    case AudioProjectObjectKind::Clip: {
        auto snapshot_res = capture_clip_version_snapshot(AudioClipId(info.subject.id));
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        clip_snapshot = snapshot_res.value();
        break;
    }
    case AudioProjectObjectKind::MediaSource: {
        auto snapshot_res = capture_media_source_version_snapshot(AudioMediaSourceId(info.subject.id));
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        source_snapshot = snapshot_res.value();
        break;
    }
    case AudioProjectObjectKind::MediaReference: {
        auto snapshot_res =
            capture_media_reference_version_snapshot(AudioMediaReferenceId(info.subject.id));
        if (!snapshot_res.ok()) {
            return snapshot_res.error();
        }
        reference_snapshot = snapshot_res.value();
        break;
    }
    default:
        return Status::invalid_argument("Unsupported audio version subject kind",
                                        "audio_project_database");
    }

    versions_.emplace(node.id, node);
    switch (node.subject.kind) {
    case AudioProjectObjectKind::Project:
        project_version_snapshots_.emplace(node.id, std::move(project_snapshot));
        break;
    case AudioProjectObjectKind::Session:
        session_version_snapshots_.emplace(node.id, std::move(session_snapshot));
        break;
    case AudioProjectObjectKind::Track:
        track_version_snapshots_.emplace(node.id, std::move(track_snapshot));
        break;
    case AudioProjectObjectKind::Clip:
        clip_version_snapshots_.emplace(node.id, std::move(clip_snapshot));
        break;
    case AudioProjectObjectKind::MediaSource:
        media_source_version_snapshots_.emplace(node.id, std::move(source_snapshot));
        break;
    case AudioProjectObjectKind::MediaReference:
        media_reference_version_snapshots_.emplace(node.id, std::move(reference_snapshot));
        break;
    default:
        break;
    }
    version_order_.push_back(node.id);
    if (!parent_id.is_nil()) {
        auto* parent = find_version(parent_id);
        if (parent != nullptr) {
            auto* mutable_parent = find_version_mutable(parent_id);
            if (mutable_parent != nullptr) {
                mutable_parent->child_ids.push_back(node.id);
                mutable_parent->updated_at_us = timestamp_us;
            }
        }
    }

    object_lifecycle->head_version_id = node.id;
    object_lifecycle->approval_state = node.approval_state;
    object_lifecycle->delivery_state = node.delivery_state;
    if (object_lifecycle->created_at_us == 0) {
        object_lifecycle->created_at_us = timestamp_us;
    }
    object_lifecycle->updated_at_us = timestamp_us;
    project_.lifecycle.updated_at_us = timestamp_us;
    if (propagate_ancestors && had_existing_head) {
        std::vector<AudioVersionId> propagated_revision_ids;
        auto propagate_res = propagate_subject_change(info.subject, false, propagated_revision_ids);
        if (!propagate_res.ok()) {
            for (auto it = propagated_revision_ids.rbegin(); it != propagated_revision_ids.rend(); ++it) {
                erase_version(*it);
            }
            erase_version(node.id);
            *object_lifecycle = previous_lifecycle;
            project_.lifecycle.updated_at_us = previous_project_updated_at_us;
            return propagate_res.error();
        }
    }
    return node.id;
}

Result<void> AudioProjectDatabase::set_subject_head_version(const AudioObjectHandle& subject,
                                                            AudioVersionId version_id) {
    HOLA_TRY(validate_subject(subject));
    if (version_id.is_nil()) {
        return Status::invalid_argument("Audio head version selection requires a version id",
                                        "audio_project_database");
    }

    auto* object_lifecycle = mutable_lifecycle(subject);
    if (object_lifecycle == nullptr) {
        return Status::not_found("Audio subject lifecycle is missing", "audio_project_database");
    }

    const auto* selected = find_version(version_id);
    if (selected == nullptr) {
        return Status::not_found("Audio selected head version was not found", "audio_project_database");
    }
    if (selected->subject.kind != subject.kind || selected->subject.id != subject.id) {
        return Status::failed_precondition("Audio selected head version does not match the subject",
                                           "audio_project_database");
    }
    if (!selected->child_ids.empty()) {
        return Status::failed_precondition("Audio selected head version is not a branch head",
                                           "audio_project_database");
    }
    if (object_lifecycle->head_version_id == selected->id) {
        return {};
    }

    const AudioLifecycleState previous_lifecycle = *object_lifecycle;
    const i64 previous_project_updated_at_us = project_.lifecycle.updated_at_us;
    std::vector<std::pair<AudioMediaReferenceId, AudioVersionId>> previous_reference_source_versions;
    if (subject.kind == AudioProjectObjectKind::MediaSource) {
        const auto* source = find_media_source(AudioMediaSourceId(subject.id));
        if (source == nullptr) {
            return Status::not_found("Audio media source was not found for head selection",
                                     "audio_project_database");
        }
        previous_reference_source_versions.reserve(source->reference_ids.size());
        for (const auto ref_id : source->reference_ids) {
            auto* reference = find_media_reference_mutable(ref_id);
            if (reference == nullptr) {
                return Status::failed_precondition(
                    "Audio media source head selection lost a media reference relationship",
                    "audio_project_database");
            }
            previous_reference_source_versions.emplace_back(reference->id,
                                                            reference->media_source_version_id);
            reference->media_source_version_id = selected->id;
        }
    }
    const i64 timestamp_us = now_utc_us();
    object_lifecycle->head_version_id = selected->id;
    object_lifecycle->approval_state = selected->approval_state;
    object_lifecycle->delivery_state = selected->delivery_state;
    object_lifecycle->updated_at_us = timestamp_us;
    project_.lifecycle.updated_at_us = timestamp_us;

    std::vector<AudioVersionId> propagated_revision_ids;
    const auto rollback = [&]() {
        for (auto it = propagated_revision_ids.rbegin(); it != propagated_revision_ids.rend(); ++it) {
            erase_version(*it);
        }
        for (const auto& [reference_id, media_source_version_id] : previous_reference_source_versions) {
            auto* reference = find_media_reference_mutable(reference_id);
            if (reference != nullptr) {
                reference->media_source_version_id = media_source_version_id;
            }
        }
        *object_lifecycle = previous_lifecycle;
        project_.lifecycle.updated_at_us = previous_project_updated_at_us;
    };
    auto propagate = propagate_subject_change(subject, true, propagated_revision_ids);
    if (!propagate.ok()) {
        rollback();
        return propagate.error();
    }
    return {};
}

Result<void> AudioProjectDatabase::update_version_state(AudioVersionId id,
                                                        AudioApprovalState approval_state,
                                                        AudioDeliveryState delivery_state) {
    auto* version = find_version_mutable(id);
    if (version == nullptr) {
        return Status::not_found("Audio version was not found", "audio_project_database");
    }
    HOLA_TRY(validate_version_transition(version->approval_state,
                                         version->delivery_state,
                                         approval_state,
                                         delivery_state));
    version->approval_state = approval_state;
    version->delivery_state = delivery_state;
    version->updated_at_us = now_utc_us();

    auto* object_lifecycle = mutable_lifecycle(version->subject);
    if (object_lifecycle != nullptr && object_lifecycle->head_version_id == version->id) {
        object_lifecycle->approval_state = approval_state;
        object_lifecycle->delivery_state = delivery_state;
        object_lifecycle->updated_at_us = version->updated_at_us;
    }
    project_.lifecycle.updated_at_us = version->updated_at_us;
    return {};
}

Result<void> AudioProjectDatabase::update_subject_head_status(const AudioObjectHandle& subject,
                                                              AudioApprovalState approval_state,
                                                              AudioDeliveryState delivery_state) {
    HOLA_TRY(validate_subject(subject));
    const auto* object_lifecycle = lifecycle(subject);
    if (object_lifecycle == nullptr || object_lifecycle->head_version_id.is_nil()) {
        return Status::failed_precondition("Audio subject does not have a head version",
                                           "audio_project_database");
    }
    return update_version_state(object_lifecycle->head_version_id, approval_state, delivery_state);
}

Result<void> AudioProjectDatabase::set_active_session(AudioSessionId id) {
    if (!id.is_nil() && !sessions_.contains(id)) {
        return Status::not_found("Audio session was not found", "audio_project_database");
    }
    if (id.is_nil() && !sessions_.empty()) {
        return Status::failed_precondition(
            "Audio project with sessions must keep an active session",
            "audio_project_database");
    }
    if (project_.active_session_id == id) {
        return {};
    }

    AudioProjectUpdateInfo update_info;
    update_info.active_session_id = id;
    update_info.label = "project_active_session_update";
    update_info.note = "active session updated";
    HOLA_TRY(update_project(update_info));
    return {};
}

void AudioProjectDatabase::erase_version_snapshots(AudioVersionId id) {
    project_version_snapshots_.erase(id);
    session_version_snapshots_.erase(id);
    track_version_snapshots_.erase(id);
    clip_version_snapshots_.erase(id);
    media_source_version_snapshots_.erase(id);
    media_reference_version_snapshots_.erase(id);
}

void AudioProjectDatabase::erase_version(AudioVersionId id) {
    auto it = versions_.find(id);
    if (it == versions_.end()) {
        return;
    }

    const AudioVersionNode node = it->second;
    if (!node.parent_id.is_nil()) {
        auto* parent = find_version_mutable(node.parent_id);
        if (parent != nullptr) {
            parent->child_ids.erase(
                std::remove(parent->child_ids.begin(), parent->child_ids.end(), id),
                parent->child_ids.end());
        }
    }
    for (const auto& child_id : node.child_ids) {
        auto* child = find_version_mutable(child_id);
        if (child != nullptr) {
            child->parent_id = {};
        }
    }
    auto* object_lifecycle = mutable_lifecycle(node.subject);
    if (object_lifecycle != nullptr && object_lifecycle->head_version_id == id) {
        object_lifecycle->head_version_id = node.parent_id;
        if (!node.parent_id.is_nil()) {
            const auto* parent = find_version(node.parent_id);
            if (parent != nullptr) {
                object_lifecycle->approval_state = parent->approval_state;
                object_lifecycle->delivery_state = parent->delivery_state;
                object_lifecycle->updated_at_us = parent->updated_at_us;
            }
        } else {
            object_lifecycle->approval_state = AudioApprovalState::Draft;
            object_lifecycle->delivery_state = AudioDeliveryState::Working;
            object_lifecycle->updated_at_us = now_utc_us();
        }
    }
    versions_.erase(it);
    erase_version_snapshots(id);
    version_order_.erase(std::remove(version_order_.begin(), version_order_.end(), id), version_order_.end());
}

Result<void> AudioProjectDatabase::rebuild_version_snapshots_from_live_state() {
    project_version_snapshots_.clear();
    session_version_snapshots_.clear();
    track_version_snapshots_.clear();
    clip_version_snapshots_.clear();
    media_source_version_snapshots_.clear();
    media_reference_version_snapshots_.clear();

    for (const auto& version_id : version_order_) {
        const auto* version = find_version(version_id);
        if (version == nullptr) {
            return Status::failed_precondition("Audio version ordering contains a missing version",
                                               "audio_project_database");
        }
        switch (version->subject.kind) {
        case AudioProjectObjectKind::Project: {
            auto snapshot_res = capture_project_version_snapshot();
            if (!snapshot_res.ok()) {
                return snapshot_res.error();
            }
            project_version_snapshots_.emplace(version_id, snapshot_res.value());
            break;
        }
        case AudioProjectObjectKind::Session: {
            auto snapshot_res = capture_session_version_snapshot(AudioSessionId(version->subject.id));
            if (!snapshot_res.ok()) {
                return snapshot_res.error();
            }
            session_version_snapshots_.emplace(version_id, snapshot_res.value());
            break;
        }
        case AudioProjectObjectKind::Track: {
            auto snapshot_res = capture_track_version_snapshot(AudioTrackId(version->subject.id));
            if (!snapshot_res.ok()) {
                return snapshot_res.error();
            }
            track_version_snapshots_.emplace(version_id, snapshot_res.value());
            break;
        }
        case AudioProjectObjectKind::Clip: {
            auto snapshot_res = capture_clip_version_snapshot(AudioClipId(version->subject.id));
            if (!snapshot_res.ok()) {
                return snapshot_res.error();
            }
            clip_version_snapshots_.emplace(version_id, snapshot_res.value());
            break;
        }
        case AudioProjectObjectKind::MediaSource: {
            auto snapshot_res =
                capture_media_source_version_snapshot(AudioMediaSourceId(version->subject.id));
            if (!snapshot_res.ok()) {
                return snapshot_res.error();
            }
            media_source_version_snapshots_.emplace(version_id, snapshot_res.value());
            break;
        }
        case AudioProjectObjectKind::MediaReference: {
            auto snapshot_res = capture_media_reference_version_snapshot(
                AudioMediaReferenceId(version->subject.id));
            if (!snapshot_res.ok()) {
                return snapshot_res.error();
            }
            media_reference_version_snapshots_.emplace(version_id, snapshot_res.value());
            break;
        }
        default:
            return Status::invalid_argument("Unsupported audio version subject kind",
                                            "audio_project_database");
        }
    }
    return {};
}

AudioObjectHandle AudioProjectDatabase::find_timeline_owner(const StableId& timeline_object_id) const {
    auto it = timeline_bindings_.find(timeline_object_id);
    return it == timeline_bindings_.end() ? AudioObjectHandle{} : it->second;
}

Result<AudioIdentityRef> AudioProjectDatabase::timeline_owner_ref(const StableId& timeline_object_id,
                                                                  AudioVersionId version_id) const {
    const AudioObjectHandle owner = find_timeline_owner(timeline_object_id);
    if (!owner.is_valid()) {
        return Status::not_found("Audio timeline owner was not found", "audio_project_database");
    }
    return make_identity_ref(owner, version_id, false);
}

Result<AudioIdentityRef> AudioProjectDatabase::timeline_owner_ref_for_session(
    const StableId& timeline_object_id,
    AudioSessionId session_id,
    AudioVersionId session_version_id,
    AudioVersionId project_version_id) const {
    if (timeline_object_id.is_nil()) {
        return Status::invalid_argument("Audio timeline owner lookup requires a timeline object id",
                                        "audio_project_database");
    }
    if (session_id.is_nil()) {
        return Status::invalid_argument("Audio timeline owner lookup requires a session id",
                                        "audio_project_database");
    }

    auto graph_res =
        project_version_id.is_nil()
            ? build_session_identity_graph(session_id, session_version_id, true)
            : build_session_identity_graph_for_project(session_id,
                                                       session_version_id,
                                                       project_version_id,
                                                       true);
    if (!graph_res.ok()) {
        return graph_res.error();
    }
    const AudioIdentityRef* owner_ref =
        find_timeline_owner_ref_in_session_graph(graph_res.value(), timeline_object_id);
    if (owner_ref == nullptr) {
        return Status::not_found(
            "Audio timeline owner was not found in the requested formal session scope",
            "audio_project_database");
    }
    return *owner_ref;
}

Result<AudioIdentityRef> AudioProjectDatabase::timeline_owner_ref_for_project(
    const StableId& timeline_object_id,
    AudioVersionId project_version_id) const {
    if (timeline_object_id.is_nil()) {
        return Status::invalid_argument("Audio timeline owner lookup requires a timeline object id",
                                        "audio_project_database");
    }

    auto graph_res = build_project_identity_graph(project_version_id, true);
    if (!graph_res.ok()) {
        return graph_res.error();
    }
    const AudioIdentityRef* owner_ref =
        find_timeline_owner_ref_in_project_graph(graph_res.value(), timeline_object_id);
    if (owner_ref == nullptr) {
        return Status::not_found(
            "Audio timeline owner was not found in the requested formal project scope",
            "audio_project_database");
    }
    return *owner_ref;
}

Result<AudioFormatDescriptor> AudioProjectDatabase::session_format(AudioSessionId id) const {
    const auto* session = find_session(id);
    if (session == nullptr) {
        return Status::not_found("Audio session was not found", "audio_project_database");
    }
    AudioFormatDescriptor format;
    format.sample_rate = session->settings.sample_rate;
    format.channel_count = session->settings.channel_count;
    format.sample_format = session->settings.sample_format;
    format.channel_layout = session->settings.channel_layout;
    HOLA_TRY(validate_audio_format(format));
    return format;
}

Result<AudioTimeContext> AudioProjectDatabase::session_time_context(AudioSessionId id) const {
    const auto* session = find_session(id);
    if (session == nullptr) {
        return Status::not_found("Audio session was not found", "audio_project_database");
    }
    AudioTimeContext context;
    context.sample_rate = session->settings.sample_rate;
    context.frame_rate = session->settings.frame_rate;
    context.session_start_sample = session->settings.start_sample;
    HOLA_TRY(validate_audio_time_context(context));
    return context;
}

Result<AudioFormatDescriptor> AudioProjectDatabase::media_source_format(AudioMediaSourceId id) const {
    const auto* source = find_media_source(id);
    if (source == nullptr) {
        return Status::not_found("Audio media source was not found", "audio_project_database");
    }
    AudioFormatDescriptor format;
    format.sample_rate = source->sample_rate;
    format.channel_count = source->channel_count;
    format.sample_format = source->sample_format;
    format.channel_layout = source->channel_layout;
    HOLA_TRY(validate_audio_format(format));
    return format;
}

Result<AudioMediaSourceId> AudioProjectDatabase::media_source_for_project_asset(
    StableId project_asset_id) const {
    if (project_asset_id.is_nil()) {
        return Status::invalid_argument("Audio project asset lookup requires a project asset id",
                                        "audio_project_database");
    }
    const auto it = project_asset_sources_.find(project_asset_id);
    if (it == project_asset_sources_.end()) {
        return Status::not_found("Audio project asset does not have a formal media source",
                                 "audio_project_database");
    }
    return it->second;
}

Result<AudioImportReceipt> AudioProjectDatabase::build_import_receipt(AudioMediaSourceId id,
                                                                      AudioVersionId version_id) const {
    HOLA_TRY(validate());
    auto media_source_identity_res = media_source_ref(id, version_id);
    if (!media_source_identity_res.ok()) {
        return media_source_identity_res.error();
    }
    const AudioIdentityRef media_source_identity = media_source_identity_res.value();
    auto source_snapshot_res = media_source_version_snapshot(id, media_source_identity.version_id);
    if (!source_snapshot_res.ok()) {
        return source_snapshot_res.error();
    }
    const AudioMediaSourceVersionSnapshot source_snapshot = source_snapshot_res.value();

    AudioImportReceipt receipt;
    receipt.media_source = media_source_identity;
    receipt.media_source.display_name = source_snapshot.display_name;
    receipt.project_asset_id = source_snapshot.project_asset_id;
    receipt.display_name = source_snapshot.display_name;
    receipt.source_path = source_snapshot.source_path;
    receipt.conformed_path = source_snapshot.conformed_path;
    receipt.checksum = source_snapshot.checksum;
    receipt.codec = source_snapshot.codec;
    receipt.origin = source_snapshot.origin;
    receipt.sample_rate = source_snapshot.sample_rate;
    receipt.channel_count = source_snapshot.channel_count;
    receipt.total_samples = source_snapshot.total_samples;
    receipt.sample_format = source_snapshot.sample_format;
    receipt.channel_layout = source_snapshot.channel_layout;
    receipt.imported_at_us = source_snapshot.imported_at_us;
    HOLA_TRY(receipt.validate());
    return receipt;
}

Result<AudioImportReceipt> AudioProjectDatabase::build_import_receipt_for_project_asset(
    StableId project_asset_id,
    AudioVersionId version_id) const {
    auto source_id_res = media_source_for_project_asset(project_asset_id);
    if (!source_id_res.ok()) {
        return source_id_res.error();
    }
    return build_import_receipt(source_id_res.value(), version_id);
}

Result<void> AudioProjectDatabase::import_receipt_to_file(AudioMediaSourceId id,
                                                          std::string_view path_value,
                                                          AudioVersionId version_id) const {
    auto receipt_res = build_import_receipt(id, version_id);
    if (!receipt_res.ok()) {
        return receipt_res.error();
    }
    auto official_receipt_res = validate_formal_import_receipt(receipt_res.value());
    if (!official_receipt_res.ok()) {
        return official_receipt_res.error();
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema", kImportReceiptSchema);
    writer.write("version", kImportReceiptSchemaVersion);
    writer.key("receipt");
    write_import_receipt_payload(writer, official_receipt_res.value());
    writer.end_object();

    std::string normalized = path::normalize(path_value);
    std::string parent_dir(path::parent(normalized));
    if (!parent_dir.empty()) {
        HOLA_TRY(path::create_directories(parent_dir));
    }
    return io::write_text_file(normalized, writer.to_string());
}

Result<AudioIdentityRef> AudioProjectDatabase::project_ref(AudioVersionId version_id) const {
    return make_identity_ref({AudioProjectObjectKind::Project, project_.project_id.raw()},
                             version_id,
                             false);
}

Result<AudioIdentityRef> AudioProjectDatabase::session_ref(AudioSessionId id,
                                                           AudioVersionId version_id) const {
    return make_identity_ref({AudioProjectObjectKind::Session, id.raw()}, version_id, false);
}

Result<AudioIdentityRef> AudioProjectDatabase::track_ref(AudioTrackId id,
                                                         AudioVersionId version_id) const {
    return make_identity_ref({AudioProjectObjectKind::Track, id.raw()}, version_id, false);
}

Result<AudioIdentityRef> AudioProjectDatabase::clip_ref(AudioClipId id,
                                                        AudioVersionId version_id) const {
    return make_identity_ref({AudioProjectObjectKind::Clip, id.raw()}, version_id, false);
}

Result<AudioIdentityRef> AudioProjectDatabase::media_source_ref(AudioMediaSourceId id,
                                                                AudioVersionId version_id) const {
    return make_identity_ref({AudioProjectObjectKind::MediaSource, id.raw()}, version_id, false);
}

Result<AudioIdentityRef> AudioProjectDatabase::media_reference_ref(
    AudioMediaReferenceId id,
    AudioVersionId version_id) const {
    return make_identity_ref({AudioProjectObjectKind::MediaReference, id.raw()}, version_id, false);
}

Result<AudioIdentityRef> AudioProjectDatabase::object_ref(const AudioObjectHandle& subject,
                                                          AudioVersionId version_id) const {
    return make_identity_ref(subject, version_id, false);
}

Result<void> AudioProjectDatabase::validate_object_ref(const AudioIdentityRef& ref) const {
    HOLA_TRY(ref.validate());
    if (ref.database_id != project_.database_id) {
        return Status::failed_precondition("Audio identity reference database id does not match",
                                           "audio_project_database");
    }
    if (ref.project_id != project_.project_id) {
        return Status::failed_precondition("Audio identity reference project id does not match",
                                           "audio_project_database");
    }
    HOLA_TRY(validate_subject(ref.object));

    const AudioTimelineBinding expected_binding = timeline_binding_for(ref.object);
    if (expected_binding.is_valid() != ref.timeline_binding.is_valid()) {
        return Status::failed_precondition("Audio identity reference timeline binding presence mismatch",
                                           "audio_project_database");
    }
    if (expected_binding.is_valid() &&
        (expected_binding.timeline_kind != ref.timeline_binding.timeline_kind ||
         expected_binding.timeline_object_id != ref.timeline_binding.timeline_object_id)) {
        return Status::failed_precondition("Audio identity reference timeline binding mismatch",
                                           "audio_project_database");
    }

    const auto* version = find_version(ref.version_id);
    if (version == nullptr) {
        return Status::not_found("Audio identity reference version was not found",
                                 "audio_project_database");
    }
    if (version->subject.kind != ref.object.kind || version->subject.id != ref.object.id) {
        return Status::failed_precondition("Audio identity reference version does not match the subject",
                                           "audio_project_database");
    }
    if (version->approval_state != ref.approval_state ||
        version->delivery_state != ref.delivery_state) {
        return Status::failed_precondition("Audio identity reference state does not match the version",
                                           "audio_project_database");
    }
    auto expected_display_name_res = version_display_name_for_subject(*this, ref.object, ref.version_id);
    if (!expected_display_name_res.ok()) {
        return expected_display_name_res.error();
    }
    if (ref.display_name != expected_display_name_res.value()) {
        return Status::failed_precondition("Audio identity reference display name does not match the version",
                                           "audio_project_database");
    }
    return {};
}

Result<AudioSessionIdentityGraph> AudioProjectDatabase::build_session_identity_graph(
    AudioSessionId id,
    AudioVersionId version_id,
    bool include_all_media_references) const {
    auto session_ref_res = session_ref(id, version_id);
    if (!session_ref_res.ok()) {
        return session_ref_res.error();
    }
    auto project_version_res =
        resolve_project_version_for_session(id, session_ref_res.value().version_id);
    if (!project_version_res.ok()) {
        return project_version_res.error();
    }
    return build_session_identity_graph_for_project(id,
                                                    session_ref_res.value().version_id,
                                                    project_version_res.value(),
                                                    include_all_media_references);
}

Result<AudioSessionIdentityGraph> AudioProjectDatabase::build_session_identity_graph_for_project(
    AudioSessionId id,
    AudioVersionId session_version_id,
    AudioVersionId project_version_id,
    bool include_all_media_references) const {
    const auto* session = find_session(id);
    if (session == nullptr) {
        return Status::not_found("Audio session was not found", "audio_project_database");
    }
    if (project_version_id.is_nil()) {
        return Status::invalid_argument("Audio session identity graph requires a project version id",
                                        "audio_project_database");
    }

    AudioSessionIdentityGraph graph;
    auto session_ref_res = session_ref(id, session_version_id);
    if (!session_ref_res.ok()) {
        return session_ref_res.error();
    }
    graph.session = session_ref_res.value();
    auto project_version_res =
        resolve_project_version_for_session(id, graph.session.version_id, project_version_id);
    if (!project_version_res.ok()) {
        return project_version_res.error();
    }
    auto project_ref_res = project_ref(project_version_res.value());
    if (!project_ref_res.ok()) {
        return project_ref_res.error();
    }
    graph.project = project_ref_res.value();
    auto session_snapshot_res = session_version_snapshot(id, graph.session.version_id);
    if (!session_snapshot_res.ok()) {
        return session_snapshot_res.error();
    }
    const AudioSessionVersionSnapshot session_snapshot = session_snapshot_res.value();
    graph.session_format = {session_snapshot.settings.sample_rate,
                            session_snapshot.settings.channel_count,
                            session_snapshot.settings.sample_format,
                            session_snapshot.settings.channel_layout};
    graph.session_time_context = {session_snapshot.settings.sample_rate,
                                  session_snapshot.settings.frame_rate,
                                  session_snapshot.settings.start_sample};
    HOLA_TRY(validate_audio_format(graph.session_format));
    HOLA_TRY(validate_audio_time_context(graph.session_time_context));
    graph.includes_all_media_references = include_all_media_references;
    graph.tracks.reserve(session_snapshot.tracks.size());

    std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash> seen_sources;
    for (const auto& track_link : session_snapshot.tracks) {
        AudioTrackIdentityNode track_node;
        const AudioTrackId track_id(track_link.object.id);
        auto track_ref_res = track_ref(track_id, track_link.version_id);
        if (!track_ref_res.ok()) {
            return track_ref_res.error();
        }
        track_node.track = track_ref_res.value();
        auto track_snapshot_res = track_version_snapshot(track_id, track_link.version_id);
        if (!track_snapshot_res.ok()) {
            return track_snapshot_res.error();
        }
        const AudioTrackVersionSnapshot track_snapshot = track_snapshot_res.value();
        track_node.clips.reserve(track_snapshot.clips.size());
        for (const auto& clip_link : track_snapshot.clips) {
            AudioClipIdentityNode clip_node;
            const AudioClipId clip_id(clip_link.object.id);
            auto clip_ref_res = clip_ref(clip_id, clip_link.version_id);
            if (!clip_ref_res.ok()) {
                return clip_ref_res.error();
            }
            clip_node.clip = clip_ref_res.value();
            auto clip_snapshot_res = clip_version_snapshot(clip_id, clip_link.version_id);
            if (!clip_snapshot_res.ok()) {
                return clip_snapshot_res.error();
            }
            const AudioClipVersionSnapshot clip_snapshot = clip_snapshot_res.value();
            for (const auto& ref_link : clip_snapshot.media_references) {
                if (!include_all_media_references && clip_snapshot.primary_media_reference.is_valid() &&
                    ref_link.object.id != clip_snapshot.primary_media_reference.object.id) {
                    continue;
                }
                const AudioMediaReferenceId ref_id(ref_link.object.id);
                auto ref_res = media_reference_ref(ref_id, ref_link.version_id);
                if (!ref_res.ok()) {
                    return ref_res.error();
                }
                const AudioIdentityRef reference_ref = ref_res.value();
                clip_node.media_references.push_back(reference_ref);
                auto reference_snapshot_res = media_reference_version_snapshot(ref_id, ref_link.version_id);
                if (!reference_snapshot_res.ok()) {
                    return reference_snapshot_res.error();
                }
                const auto& source_link = reference_snapshot_res.value().media_source;
                const AudioMediaSourceId source_id(source_link.object.id);
                auto source_ref_res = media_source_ref(source_id, source_link.version_id);
                if (!source_ref_res.ok()) {
                    return source_ref_res.error();
                }
                const AudioIdentityRef source_ref = source_ref_res.value();
                clip_node.media_reference_source_bindings.push_back(
                    {reference_ref, source_ref});
                if (seen_sources.insert({source_id, source_ref.version_id}).second) {
                    graph.media_sources.push_back(source_ref);
                }
            }
            track_node.clips.push_back(std::move(clip_node));
        }
        graph.tracks.push_back(std::move(track_node));
    }

    HOLA_TRY(graph.validate());
    return graph;
}

Result<AudioProjectIdentityGraph> AudioProjectDatabase::build_project_identity_graph(
    AudioVersionId version_id,
    bool include_all_media_references) const {
    AudioProjectIdentityGraph graph;
    auto project_ref_res = project_ref(version_id);
    if (!project_ref_res.ok()) {
        return project_ref_res.error();
    }
    graph.project = project_ref_res.value();
    auto project_snapshot_res = project_version_snapshot(graph.project.version_id);
    if (!project_snapshot_res.ok()) {
        return project_snapshot_res.error();
    }
    const AudioProjectVersionSnapshot project_snapshot = project_snapshot_res.value();
    graph.active_session_id = project_snapshot.active_session_id;
    graph.includes_all_media_references = include_all_media_references;
    graph.sessions.reserve(project_snapshot.sessions.size());
    for (const auto& session_link : project_snapshot.sessions) {
        auto session_graph_res = build_session_identity_graph_for_project(
            AudioSessionId(session_link.object.id),
            session_link.version_id,
            graph.project.version_id,
            include_all_media_references);
        if (!session_graph_res.ok()) {
            return session_graph_res.error();
        }
        graph.sessions.push_back(std::move(session_graph_res.value()));
    }
    HOLA_TRY(graph.validate());
    return graph;
}

Result<AudioTimelineBindingCatalog> AudioProjectDatabase::build_session_timeline_binding_catalog(
    AudioSessionId id,
    AudioVersionId session_version_id,
    AudioVersionId project_version_id,
    bool include_all_media_references) const {
    auto graph_res =
        project_version_id.is_nil()
            ? build_session_identity_graph(id, session_version_id, include_all_media_references)
            : build_session_identity_graph_for_project(id,
                                                       session_version_id,
                                                       project_version_id,
                                                       include_all_media_references);
    if (!graph_res.ok()) {
        return graph_res.error();
    }

    AudioTimelineBindingCatalog catalog;
    catalog.project = graph_res.value().project;
    catalog.includes_all_media_references = include_all_media_references;
    append_timeline_binding_records_from_session_graph(graph_res.value(), catalog.records);
    HOLA_TRY(catalog.validate());
    return catalog;
}

Result<AudioTimelineBindingCatalog> AudioProjectDatabase::build_project_timeline_binding_catalog(
    AudioVersionId project_version_id,
    bool include_all_media_references) const {
    auto graph_res = build_project_identity_graph(project_version_id, include_all_media_references);
    if (!graph_res.ok()) {
        return graph_res.error();
    }

    AudioTimelineBindingCatalog catalog;
    catalog.project = graph_res.value().project;
    catalog.active_session_id = graph_res.value().active_session_id;
    catalog.includes_all_media_references = include_all_media_references;
    for (const auto& session_graph : graph_res.value().sessions) {
        append_timeline_binding_records_from_session_graph(session_graph, catalog.records);
    }
    HOLA_TRY(catalog.validate());
    return catalog;
}

Result<AudioFormalObjectCatalog> AudioProjectDatabase::build_session_formal_object_catalog(
    AudioSessionId id,
    AudioVersionId session_version_id,
    AudioVersionId project_version_id,
    bool include_all_media_references) const {
    auto graph_res =
        project_version_id.is_nil()
            ? build_session_identity_graph(id, session_version_id, include_all_media_references)
            : build_session_identity_graph_for_project(id,
                                                       session_version_id,
                                                       project_version_id,
                                                       include_all_media_references);
    if (!graph_res.ok()) {
        return graph_res.error();
    }

    AudioFormalObjectCatalog catalog;
    catalog.project = graph_res.value().project;
    catalog.includes_all_media_references = include_all_media_references;
    std::unordered_set<FormalObjectVersionKey, FormalObjectVersionKeyHash> seen_records;
    append_formal_object_record_once({catalog.project, {}, {}, {}}, seen_records, catalog.records);
    append_formal_object_records_from_session_graph(graph_res.value(), seen_records, catalog.records);
    HOLA_TRY(catalog.validate());
    return catalog;
}

Result<AudioFormalObjectCatalog> AudioProjectDatabase::build_project_formal_object_catalog(
    AudioVersionId project_version_id,
    bool include_all_media_references) const {
    auto graph_res = build_project_identity_graph(project_version_id, include_all_media_references);
    if (!graph_res.ok()) {
        return graph_res.error();
    }

    AudioFormalObjectCatalog catalog;
    catalog.project = graph_res.value().project;
    catalog.active_session_id = graph_res.value().active_session_id;
    catalog.includes_all_media_references = include_all_media_references;
    std::unordered_set<FormalObjectVersionKey, FormalObjectVersionKeyHash> seen_records;
    append_formal_object_record_once({catalog.project, {}, {}, {}}, seen_records, catalog.records);
    for (const auto& session_graph : graph_res.value().sessions) {
        append_formal_object_records_from_session_graph(session_graph, seen_records, catalog.records);
    }
    HOLA_TRY(catalog.validate());
    return catalog;
}

Result<AudioVersionId> AudioProjectDatabase::resolve_reference_version(
    const AudioObjectHandle& subject,
    AudioVersionId requested_version_id,
    bool require_delivery_ready) const {
    HOLA_TRY(validate_subject(subject));
    const auto* object_lifecycle = lifecycle(subject);
    if (object_lifecycle == nullptr || object_lifecycle->head_version_id.is_nil()) {
        return Status::failed_precondition("Audio subject does not have a formal version",
                                           "audio_project_database");
    }

    const AudioVersionId resolved_version_id =
        requested_version_id.is_nil() ? object_lifecycle->head_version_id : requested_version_id;
    const auto* version = find_version(resolved_version_id);
    if (version == nullptr) {
        return Status::not_found("Audio reference version was not found", "audio_project_database");
    }
    if (version->subject.kind != subject.kind || version->subject.id != subject.id) {
        return Status::failed_precondition("Audio reference version does not match the requested subject",
                                           "audio_project_database");
    }
    if (require_delivery_ready && project_.governance.require_approved_delivery &&
        (version->approval_state != AudioApprovalState::Approved ||
         !is_formal_delivery_state(version->delivery_state))) {
        return Status::failed_precondition(
            "Audio reference version is not approved for delivery: " +
                std::string(audio_project_object_kind_name(subject.kind)) + " " + subject.id.to_string(),
            "audio_project_database");
    }
    return resolved_version_id;
}

Result<AudioIdentityRef> AudioProjectDatabase::make_identity_ref(
    const AudioObjectHandle& subject,
    AudioVersionId requested_version_id,
    bool require_delivery_ready) const {
    auto version_id_res =
        resolve_reference_version(subject, requested_version_id, require_delivery_ready);
    if (!version_id_res.ok()) {
        return version_id_res.error();
    }
    const AudioVersionId version_id = version_id_res.value();
    const auto* version = find_version(version_id);
    if (version == nullptr) {
        return Status::not_found("Audio identity version was not found", "audio_project_database");
    }

    AudioIdentityRef ref;
    ref.database_id = project_.database_id;
    ref.project_id = project_.project_id;
    ref.object = subject;
    ref.version_id = version_id;
    ref.timeline_binding = timeline_binding_for(subject);
    ref.approval_state = version->approval_state;
    ref.delivery_state = version->delivery_state;
    auto display_name_res = version_display_name_for_subject(*this, subject, version_id);
    if (!display_name_res.ok()) {
        return display_name_res.error();
    }
    ref.display_name = display_name_res.value();
    HOLA_TRY(ref.validate());
    return ref;
}

Result<AudioVersionedObjectLink> AudioProjectDatabase::make_versioned_link(
    const AudioObjectHandle& subject,
    AudioVersionId requested_version_id) const {
    auto version_id_res = resolve_reference_version(subject, requested_version_id, false);
    if (!version_id_res.ok()) {
        return version_id_res.error();
    }

    AudioVersionedObjectLink link;
    link.object = subject;
    link.version_id = version_id_res.value();
    link.timeline_binding = timeline_binding_for(subject);
    auto display_name_res = version_display_name_for_subject(*this, subject, link.version_id);
    if (!display_name_res.ok()) {
        return display_name_res.error();
    }
    link.display_name = display_name_res.value();
    HOLA_TRY(link.validate());
    return link;
}

Result<void> AudioProjectDatabase::validate_versioned_link_target(
    const AudioVersionedObjectLink& link,
    std::string_view link_name) const {
    HOLA_TRY(link.validate());
    HOLA_TRY(validate_subject(link.object));
    const auto* version = find_version(link.version_id);
    if (version == nullptr) {
        return Status::failed_precondition(std::string(link_name) + " version target is missing",
                                           "audio_project_database");
    }
    if (version->subject.kind != link.object.kind || version->subject.id != link.object.id) {
        return Status::failed_precondition(std::string(link_name) +
                                               " version id does not belong to the linked audio object",
                                           "audio_project_database");
    }

    const AudioTimelineBinding expected_binding = timeline_binding_for(link.object);
    if (expected_binding.is_valid() != link.timeline_binding.is_valid()) {
        return Status::failed_precondition(std::string(link_name) +
                                               " timeline binding presence does not match the formal object",
                                           "audio_project_database");
    }
    if (expected_binding.is_valid() &&
        (expected_binding.timeline_kind != link.timeline_binding.timeline_kind ||
         expected_binding.timeline_object_id != link.timeline_binding.timeline_object_id)) {
        return Status::failed_precondition(std::string(link_name) +
                                               " timeline binding does not match the formal object",
                                           "audio_project_database");
    }
    auto expected_display_name_res =
        version_display_name_for_subject(*this, link.object, link.version_id);
    if (!expected_display_name_res.ok()) {
        return expected_display_name_res.error();
    }
    if (link.display_name != expected_display_name_res.value()) {
        return Status::failed_precondition(std::string(link_name) +
                                               " display name does not match the formal version",
                                           "audio_project_database");
    }
    return {};
}

Result<void> AudioProjectDatabase::validate_version_snapshot_links(const AudioVersionNode& version) const {
    switch (version.subject.kind) {
    case AudioProjectObjectKind::Project: {
        const auto snapshot_it = project_version_snapshots_.find(version.id);
        if (snapshot_it == project_version_snapshots_.end()) {
            return Status::failed_precondition("Audio project version snapshot is missing",
                                               "audio_project_database");
        }
        for (const auto& session_link : snapshot_it->second.sessions) {
            HOLA_TRY(validate_versioned_link_target(session_link, "Audio project version session"));
            const auto* session = find_session(AudioSessionId(session_link.object.id));
            if (session == nullptr || session->project_id != project_.project_id) {
                return Status::failed_precondition(
                    "Audio project version snapshot session relationship is inconsistent",
                    "audio_project_database");
            }
        }
        return {};
    }
    case AudioProjectObjectKind::Session: {
        const AudioSessionId session_id(version.subject.id);
        const auto snapshot_it = session_version_snapshots_.find(version.id);
        if (snapshot_it == session_version_snapshots_.end()) {
            return Status::failed_precondition("Audio session version snapshot is missing",
                                               "audio_project_database");
        }
        for (const auto& track_link : snapshot_it->second.tracks) {
            HOLA_TRY(validate_versioned_link_target(track_link, "Audio session version track"));
            const auto* track = find_track(AudioTrackId(track_link.object.id));
            if (track == nullptr || track->session_id != session_id) {
                return Status::failed_precondition(
                    "Audio session version snapshot track relationship is inconsistent",
                    "audio_project_database");
            }
        }
        return {};
    }
    case AudioProjectObjectKind::Track: {
        const AudioTrackId track_id(version.subject.id);
        const auto* track = find_track(track_id);
        const auto snapshot_it = track_version_snapshots_.find(version.id);
        if (track == nullptr || snapshot_it == track_version_snapshots_.end()) {
            return Status::failed_precondition("Audio track version snapshot is missing",
                                               "audio_project_database");
        }
        for (const auto& clip_link : snapshot_it->second.clips) {
            HOLA_TRY(validate_versioned_link_target(clip_link, "Audio track version clip"));
            const auto* clip = find_clip(AudioClipId(clip_link.object.id));
            if (clip == nullptr || clip->track_id != track_id || clip->session_id != track->session_id) {
                return Status::failed_precondition(
                    "Audio track version snapshot clip relationship is inconsistent",
                    "audio_project_database");
            }
        }
        return {};
    }
    case AudioProjectObjectKind::Clip: {
        const AudioClipId clip_id(version.subject.id);
        const auto* clip = find_clip(clip_id);
        const auto snapshot_it = clip_version_snapshots_.find(version.id);
        if (clip == nullptr || snapshot_it == clip_version_snapshots_.end()) {
            return Status::failed_precondition("Audio clip version snapshot is missing",
                                               "audio_project_database");
        }
        if (snapshot_it->second.primary_media_reference.is_valid()) {
            HOLA_TRY(validate_versioned_link_target(snapshot_it->second.primary_media_reference,
                                                    "Audio clip version primary media reference"));
        }
        for (const auto& ref_link : snapshot_it->second.media_references) {
            HOLA_TRY(validate_versioned_link_target(ref_link, "Audio clip version media reference"));
            const auto* reference = find_media_reference(AudioMediaReferenceId(ref_link.object.id));
            if (reference == nullptr || reference->clip_id != clip_id || reference->track_id != clip->track_id ||
                reference->session_id != clip->session_id) {
                return Status::failed_precondition(
                    "Audio clip version snapshot media reference relationship is inconsistent",
                    "audio_project_database");
            }
        }
        return {};
    }
    case AudioProjectObjectKind::MediaSource: {
        const AudioMediaSourceId source_id(version.subject.id);
        const auto snapshot_it = media_source_version_snapshots_.find(version.id);
        if (snapshot_it == media_source_version_snapshots_.end()) {
            return Status::failed_precondition("Audio media source version snapshot is missing",
                                               "audio_project_database");
        }
        for (const auto& ref_link : snapshot_it->second.references) {
            HOLA_TRY(validate_versioned_link_target(ref_link, "Audio media source version reference"));
            const auto* reference = find_media_reference(AudioMediaReferenceId(ref_link.object.id));
            if (reference == nullptr || reference->media_source_id != source_id) {
                return Status::failed_precondition(
                    "Audio media source version snapshot reference relationship is inconsistent",
                    "audio_project_database");
            }
        }
        return {};
    }
    case AudioProjectObjectKind::MediaReference: {
        const AudioMediaReferenceId reference_id(version.subject.id);
        const auto* reference = find_media_reference(reference_id);
        const auto snapshot_it = media_reference_version_snapshots_.find(version.id);
        if (reference == nullptr || snapshot_it == media_reference_version_snapshots_.end()) {
            return Status::failed_precondition("Audio media reference version snapshot is missing",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_versioned_link_target(snapshot_it->second.session,
                                                "Audio media reference version session"));
        HOLA_TRY(validate_versioned_link_target(snapshot_it->second.track,
                                                "Audio media reference version track"));
        HOLA_TRY(validate_versioned_link_target(snapshot_it->second.clip,
                                                "Audio media reference version clip"));
        HOLA_TRY(validate_versioned_link_target(snapshot_it->second.media_source,
                                                "Audio media reference version media source"));
        if (snapshot_it->second.session.object.id != reference->session_id.raw() ||
            snapshot_it->second.track.object.id != reference->track_id.raw() ||
            snapshot_it->second.clip.object.id != reference->clip_id.raw() ||
            snapshot_it->second.media_source.object.id != reference->media_source_id.raw()) {
            return Status::failed_precondition(
                "Audio media reference version snapshot object relationships are inconsistent",
                "audio_project_database");
        }
        return {};
    }
    default:
        return Status::failed_precondition("Audio version subject kind is unsupported",
                                           "audio_project_database");
    }
}

Result<void> AudioProjectDatabase::validate_export_manifest_membership(
    const AudioExportManifest& manifest) const {
    HOLA_TRY(validate_export_manifest_shape(manifest));
    if (!manifest.database_id.is_nil() && manifest.database_id != project_.database_id) {
        return Status::failed_precondition(
            "Audio export manifest database id does not match the project database",
            "audio_project_database");
    }
    if (manifest.project_id != project_.project_id) {
        return Status::failed_precondition(
            "Audio export manifest project id does not match the project database",
            "audio_project_database");
    }
    auto resolved_project_version_res =
        resolve_project_version_for_session(manifest.session_id,
                                            manifest.session_version_id,
                                            manifest.project_version_id);
    if (!resolved_project_version_res.ok()) {
        return resolved_project_version_res.error();
    }
    const AudioVersionId resolved_project_version = resolved_project_version_res.value();
    if (!manifest.project_version_id.is_nil() && manifest.project_version_id != resolved_project_version) {
        return Status::failed_precondition(
            "Audio export manifest project version does not match the requested session scope",
            "audio_project_database");
    }
    if (!manifest.request.project_version_id.is_nil() &&
        manifest.request.project_version_id != resolved_project_version) {
        return Status::failed_precondition(
            "Audio export manifest request project version does not match the requested session scope",
            "audio_project_database");
    }
    auto project_ref_res =
        make_identity_ref({AudioProjectObjectKind::Project, project_.project_id.raw()},
                          resolved_project_version,
                          true);
    if (!project_ref_res.ok()) {
        return project_ref_res.error();
    }
    if (manifest.project_name != project_ref_res.value().display_name) {
        return Status::failed_precondition(
            "Audio export manifest project name does not match the formal project version",
            "audio_project_database");
    }

    std::unordered_map<AudioClipId, AudioVersionId, TypedIdHash<AudioClipIdTag>> clip_versions;
    clip_versions.reserve(manifest.clip_ids.size());
    for (size_t index = 0; index < manifest.clip_ids.size(); ++index) {
        clip_versions.emplace(manifest.clip_ids[index], manifest.clip_version_ids[index]);
    }

    std::unordered_map<AudioMediaReferenceId,
                       AudioVersionId,
                       TypedIdHash<AudioMediaReferenceIdTag>>
        reference_versions;
    reference_versions.reserve(manifest.media_reference_ids.size());
    for (size_t index = 0; index < manifest.media_reference_ids.size(); ++index) {
        reference_versions.emplace(manifest.media_reference_ids[index],
                                   manifest.media_reference_version_ids[index]);
    }

    std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash> source_versions;
    source_versions.reserve(manifest.media_source_ids.size());
    for (size_t index = 0; index < manifest.media_source_ids.size(); ++index) {
        source_versions.insert(
            {manifest.media_source_ids[index], manifest.media_source_version_ids[index]});
    }

    auto session_ref_res = make_identity_ref({AudioProjectObjectKind::Session, manifest.session_id.raw()},
                                             manifest.session_version_id,
                                             true);
    if (!session_ref_res.ok()) {
        return session_ref_res.error();
    }
    const AudioIdentityRef session_identity = session_ref_res.value();
    if (session_identity.approval_state != manifest.approval_state ||
        session_identity.delivery_state != manifest.delivery_state) {
        return Status::failed_precondition(
            "Audio export manifest session lifecycle does not match the formal session version",
            "audio_project_database");
    }

    auto session_snapshot_res =
        session_version_snapshot(manifest.session_id, manifest.session_version_id);
    if (!session_snapshot_res.ok()) {
        return session_snapshot_res.error();
    }
    const AudioSessionVersionSnapshot session_snapshot = session_snapshot_res.value();
    const AudioFormatDescriptor expected_format{session_snapshot.settings.sample_rate,
                                               session_snapshot.settings.channel_count,
                                               session_snapshot.settings.sample_format,
                                               session_snapshot.settings.channel_layout};
    const AudioTimeContext expected_time_context{session_snapshot.settings.sample_rate,
                                                 session_snapshot.settings.frame_rate,
                                                 session_snapshot.settings.start_sample};
    if (!same_audio_format(expected_format, manifest.session_format) ||
        !same_audio_time_context(expected_time_context, manifest.session_time_context)) {
        return Status::failed_precondition(
            "Audio export manifest session format or time context does not match the formal session version",
            "audio_project_database");
    }
    if (session_snapshot.tracks.size() != manifest.track_ids.size()) {
        return Status::failed_precondition(
            "Audio export manifest track membership does not match the formal session version",
            "audio_project_database");
    }

    std::unordered_set<AudioClipId, TypedIdHash<AudioClipIdTag>> used_clips;
    std::unordered_set<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>> used_references;
    std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash> used_sources;

    for (size_t track_index = 0; track_index < manifest.track_ids.size(); ++track_index) {
        const AudioTrackId track_id = manifest.track_ids[track_index];
        const AudioVersionId track_version_id = manifest.track_version_ids[track_index];
        const auto& track_link = session_snapshot.tracks[track_index];
        HOLA_TRY(validate_versioned_link_target(track_link, "Audio export manifest session track"));
        if (track_link.object.id != track_id.raw() || track_link.version_id != track_version_id) {
            return Status::failed_precondition(
                "Audio export manifest track order does not match the formal session version",
                "audio_project_database");
        }
        if (auto track_ref_res =
                make_identity_ref({AudioProjectObjectKind::Track, track_id.raw()},
                                  track_version_id,
                                  true);
            !track_ref_res.ok()) {
            return track_ref_res.error();
        }

        auto track_snapshot_res = track_version_snapshot(track_id, track_version_id);
        if (!track_snapshot_res.ok()) {
            return track_snapshot_res.error();
        }
        const AudioTrackVersionSnapshot track_snapshot = track_snapshot_res.value();
        for (const auto& clip_link : track_snapshot.clips) {
            HOLA_TRY(validate_versioned_link_target(clip_link, "Audio export manifest track clip"));
            const AudioClipId clip_id(clip_link.object.id);
            const auto clip_it = clip_versions.find(clip_id);
            if (clip_it == clip_versions.end() || clip_it->second != clip_link.version_id) {
                return Status::failed_precondition(
                    "Audio export manifest clip membership does not match the formal track version",
                    "audio_project_database");
            }
            if (auto clip_ref_res = make_identity_ref({AudioProjectObjectKind::Clip, clip_id.raw()},
                                                      clip_link.version_id,
                                                      true);
                !clip_ref_res.ok()) {
                return clip_ref_res.error();
            }

            auto clip_snapshot_res = clip_version_snapshot(clip_id, clip_link.version_id);
            if (!clip_snapshot_res.ok()) {
                return clip_snapshot_res.error();
            }
            const AudioClipVersionSnapshot clip_snapshot = clip_snapshot_res.value();
            if (!clip_snapshot.primary_media_reference.is_valid()) {
                return Status::failed_precondition(
                    "Audio export manifest clip is missing a primary media reference",
                    "audio_project_database");
            }
            HOLA_TRY(validate_versioned_link_target(clip_snapshot.primary_media_reference,
                                                    "Audio export manifest clip primary media reference"));

            const AudioMediaReferenceId primary_reference_id(
                clip_snapshot.primary_media_reference.object.id);
            bool clip_has_selected_reference = false;
            for (const auto& reference_link : clip_snapshot.media_references) {
                HOLA_TRY(validate_versioned_link_target(reference_link,
                                                        "Audio export manifest clip media reference"));
                const AudioMediaReferenceId reference_id(reference_link.object.id);
                const bool selected =
                    manifest.request.include_all_media_references || reference_id == primary_reference_id;
                const auto reference_it = reference_versions.find(reference_id);
                if (!selected) {
                    if (reference_it != reference_versions.end()) {
                        return Status::failed_precondition(
                            "Audio export manifest contains a media reference that is not selected by the clip policy",
                            "audio_project_database");
                    }
                    continue;
                }
                if (reference_it == reference_versions.end() ||
                    reference_it->second != reference_link.version_id) {
                    return Status::failed_precondition(
                        "Audio export manifest media reference membership does not match the formal clip version",
                        "audio_project_database");
                }

                if (auto reference_ref_res = make_identity_ref(
                        {AudioProjectObjectKind::MediaReference, reference_id.raw()},
                        reference_link.version_id,
                        true);
                    !reference_ref_res.ok()) {
                    return reference_ref_res.error();
                }

                auto reference_snapshot_res =
                    media_reference_version_snapshot(reference_id, reference_link.version_id);
                if (!reference_snapshot_res.ok()) {
                    return reference_snapshot_res.error();
                }
                const AudioMediaReferenceVersionSnapshot reference_snapshot =
                    reference_snapshot_res.value();
                HOLA_TRY(validate_versioned_link_target(reference_snapshot.session,
                                                        "Audio export manifest media reference session"));
                HOLA_TRY(validate_versioned_link_target(reference_snapshot.track,
                                                        "Audio export manifest media reference track"));
                HOLA_TRY(validate_versioned_link_target(reference_snapshot.clip,
                                                        "Audio export manifest media reference clip"));
                HOLA_TRY(validate_versioned_link_target(reference_snapshot.media_source,
                                                        "Audio export manifest media reference media source"));
                if (reference_snapshot.session.object.id != manifest.session_id.raw() ||
                    reference_snapshot.track.object.id != track_id.raw() ||
                    reference_snapshot.clip.object.id != clip_id.raw()) {
                    return Status::failed_precondition(
                        "Audio export manifest media reference links do not match the formal clip context",
                        "audio_project_database");
                }

                const AudioMediaSourceId source_id(reference_snapshot.media_source.object.id);
                const MediaSourceVersionKey source_key{source_id,
                                                       reference_snapshot.media_source.version_id};
                if (!source_versions.contains(source_key)) {
                    return Status::failed_precondition(
                        "Audio export manifest media source membership does not match the formal media reference version",
                        "audio_project_database");
                }
                if (auto source_ref_res = make_identity_ref(
                        {AudioProjectObjectKind::MediaSource, source_id.raw()},
                        reference_snapshot.media_source.version_id,
                        true);
                    !source_ref_res.ok()) {
                    return source_ref_res.error();
                }

                used_references.insert(reference_id);
                used_sources.insert(source_key);
                clip_has_selected_reference = true;
            }

            if (!clip_has_selected_reference) {
                return Status::failed_precondition(
                    "Audio export manifest clip has no selected formal media references",
                    "audio_project_database");
            }
            used_clips.insert(clip_id);
        }
    }

    if (used_clips.size() != manifest.clip_ids.size() ||
        used_references.size() != manifest.media_reference_ids.size() ||
        used_sources.size() != manifest.media_source_ids.size()) {
        return Status::failed_precondition(
            "Audio export manifest membership does not match the formal audio object graph",
            "audio_project_database");
    }
    return {};
}

Result<AudioProjectVersionSnapshot> AudioProjectDatabase::capture_project_version_snapshot() const {
    AudioProjectVersionSnapshot snapshot;
    snapshot.name = project_.name.empty() ? "Audio Project" : project_.name;
    snapshot.owner = project_.owner;
    snapshot.notes = project_.notes;
    snapshot.governance = project_.governance;
    snapshot.active_session_id = project_.active_session_id;
    snapshot.sessions.reserve(project_.session_ids.size());
    for (const auto& session_id : project_.session_ids) {
        auto link_res = make_versioned_link({AudioProjectObjectKind::Session, session_id.raw()});
        if (!link_res.ok()) {
            return link_res.error();
        }
        snapshot.sessions.push_back(link_res.value());
    }
    HOLA_TRY(snapshot.validate());
    return snapshot;
}

Result<AudioSessionVersionSnapshot> AudioProjectDatabase::capture_session_version_snapshot(
    AudioSessionId id) const {
    const auto* session = find_session(id);
    if (session == nullptr) {
        return Status::not_found("Audio session version snapshot target was not found",
                                 "audio_project_database");
    }

    AudioSessionVersionSnapshot snapshot;
    snapshot.settings = session->settings;
    snapshot.owner = session->owner;
    snapshot.notes = session->notes;
    snapshot.tracks.reserve(session->track_ids.size());
    for (const auto& track_id : session->track_ids) {
        auto link_res = make_versioned_link({AudioProjectObjectKind::Track, track_id.raw()});
        if (!link_res.ok()) {
            return link_res.error();
        }
        snapshot.tracks.push_back(link_res.value());
    }
    HOLA_TRY(snapshot.validate());
    return snapshot;
}

Result<AudioTrackVersionSnapshot> AudioProjectDatabase::capture_track_version_snapshot(AudioTrackId id) const {
    const auto* track = find_track(id);
    if (track == nullptr) {
        return Status::not_found("Audio track version snapshot target was not found",
                                 "audio_project_database");
    }

    AudioTrackVersionSnapshot snapshot;
    snapshot.name = track->name;
    snapshot.role = track->role;
    snapshot.channel_count = track->channel_count;
    snapshot.order = track->order;
    snapshot.muted = track->muted;
    snapshot.solo = track->solo;
    snapshot.record_enabled = track->record_enabled;
    snapshot.locked = track->locked;
    snapshot.clips.reserve(track->clip_ids.size());
    for (const auto& clip_id : track->clip_ids) {
        auto link_res = make_versioned_link({AudioProjectObjectKind::Clip, clip_id.raw()});
        if (!link_res.ok()) {
            return link_res.error();
        }
        snapshot.clips.push_back(link_res.value());
    }
    HOLA_TRY(snapshot.validate());
    return snapshot;
}

Result<AudioClipVersionSnapshot> AudioProjectDatabase::capture_clip_version_snapshot(AudioClipId id) const {
    const auto* clip = find_clip(id);
    if (clip == nullptr) {
        return Status::not_found("Audio clip version snapshot target was not found",
                                 "audio_project_database");
    }

    AudioClipVersionSnapshot snapshot;
    snapshot.name = clip->name;
    snapshot.timeline_start_samples = clip->timeline_start_samples;
    snapshot.duration_samples = clip->duration_samples;
    snapshot.locked_to_picture = clip->locked_to_picture;
    snapshot.media_references.reserve(clip->media_reference_ids.size());
    for (const auto& ref_id : clip->media_reference_ids) {
        auto link_res = make_versioned_link({AudioProjectObjectKind::MediaReference, ref_id.raw()});
        if (!link_res.ok()) {
            return link_res.error();
        }
        if (ref_id == clip->primary_media_reference_id) {
            snapshot.primary_media_reference = link_res.value();
        }
        snapshot.media_references.push_back(link_res.value());
    }
    HOLA_TRY(snapshot.validate());
    return snapshot;
}

Result<AudioMediaSourceVersionSnapshot>
AudioProjectDatabase::capture_media_source_version_snapshot(AudioMediaSourceId id) const {
    const auto* source = find_media_source(id);
    if (source == nullptr) {
        return Status::not_found("Audio media source version snapshot target was not found",
                                 "audio_project_database");
    }

    AudioMediaSourceVersionSnapshot snapshot;
    snapshot.project_asset_id = source->project_asset_id;
    snapshot.display_name = source->display_name;
    snapshot.source_path = source->source_path;
    snapshot.conformed_path = source->conformed_path;
    snapshot.checksum = source->checksum;
    snapshot.codec = source->codec;
    snapshot.origin = source->origin;
    snapshot.sample_rate = source->sample_rate;
    snapshot.channel_count = source->channel_count;
    snapshot.total_samples = source->total_samples;
    snapshot.sample_format = source->sample_format;
    snapshot.channel_layout = source->channel_layout;
    snapshot.imported_at_us = source->imported_at_us;
    snapshot.references.reserve(source->reference_ids.size());
    for (const auto& ref_id : source->reference_ids) {
        auto link_res = make_versioned_link({AudioProjectObjectKind::MediaReference, ref_id.raw()});
        if (!link_res.ok()) {
            return link_res.error();
        }
        snapshot.references.push_back(link_res.value());
    }
    HOLA_TRY(snapshot.validate());
    return snapshot;
}

Result<AudioMediaReferenceVersionSnapshot>
AudioProjectDatabase::capture_media_reference_version_snapshot(AudioMediaReferenceId id) const {
    const auto* reference = find_media_reference(id);
    if (reference == nullptr) {
        return Status::not_found("Audio media reference version snapshot target was not found",
                                 "audio_project_database");
    }
    const auto* source = find_media_source(reference->media_source_id);
    if (source == nullptr) {
        return Status::not_found("Audio media reference source was not found for version snapshot",
                                 "audio_project_database");
    }

    AudioMediaReferenceVersionSnapshot snapshot;
    auto session_link_res =
        make_versioned_link({AudioProjectObjectKind::Session, reference->session_id.raw()});
    if (!session_link_res.ok()) {
        return session_link_res.error();
    }
    snapshot.session = session_link_res.value();

    auto track_link_res =
        make_versioned_link({AudioProjectObjectKind::Track, reference->track_id.raw()});
    if (!track_link_res.ok()) {
        return track_link_res.error();
    }
    snapshot.track = track_link_res.value();

    auto clip_link_res =
        make_versioned_link({AudioProjectObjectKind::Clip, reference->clip_id.raw()});
    if (!clip_link_res.ok()) {
        return clip_link_res.error();
    }
    snapshot.clip = clip_link_res.value();

    const AudioVersionId source_version_id =
        reference->media_source_version_id.is_nil() ? source->lifecycle.head_version_id
                                                    : reference->media_source_version_id;
    auto source_link_res =
        make_versioned_link({AudioProjectObjectKind::MediaSource, reference->media_source_id.raw()},
                            source_version_id);
    if (!source_link_res.ok()) {
        return source_link_res.error();
    }
    snapshot.media_source = source_link_res.value();

    snapshot.role = reference->role;
    snapshot.source_in_samples = reference->source_in_samples;
    snapshot.source_duration_samples = reference->source_duration_samples;
    snapshot.rate_scalar = reference->rate_scalar;
    snapshot.preserve_pitch = reference->preserve_pitch;
    HOLA_TRY(snapshot.validate());
    return snapshot;
}

Result<AudioProjectVersionSnapshot> AudioProjectDatabase::project_version_snapshot(
    AudioVersionId version_id) const {
    auto resolved_id_res =
        resolve_reference_version({AudioProjectObjectKind::Project, project_.project_id.raw()}, version_id, false);
    if (!resolved_id_res.ok()) {
        return resolved_id_res.error();
    }
    auto it = project_version_snapshots_.find(resolved_id_res.value());
    if (it == project_version_snapshots_.end()) {
        return Status::failed_precondition("Audio project version snapshot is missing",
                                           "audio_project_database");
    }
    HOLA_TRY(it->second.validate());
    return it->second;
}

Result<AudioSessionVersionSnapshot> AudioProjectDatabase::session_version_snapshot(
    AudioSessionId id,
    AudioVersionId version_id) const {
    auto resolved_id_res =
        resolve_reference_version({AudioProjectObjectKind::Session, id.raw()}, version_id, false);
    if (!resolved_id_res.ok()) {
        return resolved_id_res.error();
    }
    auto it = session_version_snapshots_.find(resolved_id_res.value());
    if (it == session_version_snapshots_.end()) {
        return Status::failed_precondition("Audio session version snapshot is missing",
                                           "audio_project_database");
    }
    HOLA_TRY(it->second.validate());
    return it->second;
}

Result<AudioTrackVersionSnapshot> AudioProjectDatabase::track_version_snapshot(
    AudioTrackId id,
    AudioVersionId version_id) const {
    auto resolved_id_res =
        resolve_reference_version({AudioProjectObjectKind::Track, id.raw()}, version_id, false);
    if (!resolved_id_res.ok()) {
        return resolved_id_res.error();
    }
    auto it = track_version_snapshots_.find(resolved_id_res.value());
    if (it == track_version_snapshots_.end()) {
        return Status::failed_precondition("Audio track version snapshot is missing",
                                           "audio_project_database");
    }
    HOLA_TRY(it->second.validate());
    return it->second;
}

Result<AudioClipVersionSnapshot> AudioProjectDatabase::clip_version_snapshot(
    AudioClipId id,
    AudioVersionId version_id) const {
    auto resolved_id_res =
        resolve_reference_version({AudioProjectObjectKind::Clip, id.raw()}, version_id, false);
    if (!resolved_id_res.ok()) {
        return resolved_id_res.error();
    }
    auto it = clip_version_snapshots_.find(resolved_id_res.value());
    if (it == clip_version_snapshots_.end()) {
        return Status::failed_precondition("Audio clip version snapshot is missing",
                                           "audio_project_database");
    }
    HOLA_TRY(it->second.validate());
    return it->second;
}

Result<AudioMediaSourceVersionSnapshot> AudioProjectDatabase::media_source_version_snapshot(
    AudioMediaSourceId id,
    AudioVersionId version_id) const {
    auto resolved_id_res =
        resolve_reference_version({AudioProjectObjectKind::MediaSource, id.raw()}, version_id, false);
    if (!resolved_id_res.ok()) {
        return resolved_id_res.error();
    }
    auto it = media_source_version_snapshots_.find(resolved_id_res.value());
    if (it == media_source_version_snapshots_.end()) {
        return Status::failed_precondition("Audio media source version snapshot is missing",
                                           "audio_project_database");
    }
    HOLA_TRY(it->second.validate());
    return it->second;
}

Result<AudioMediaReferenceVersionSnapshot>
AudioProjectDatabase::media_reference_version_snapshot(AudioMediaReferenceId id,
                                                       AudioVersionId version_id) const {
    auto resolved_id_res =
        resolve_reference_version({AudioProjectObjectKind::MediaReference, id.raw()}, version_id, false);
    if (!resolved_id_res.ok()) {
        return resolved_id_res.error();
    }
    auto it = media_reference_version_snapshots_.find(resolved_id_res.value());
    if (it == media_reference_version_snapshots_.end()) {
        return Status::failed_precondition("Audio media reference version snapshot is missing",
                                           "audio_project_database");
    }
    HOLA_TRY(it->second.validate());
    return it->second;
}

AudioTimelineBinding AudioProjectDatabase::timeline_binding_for(const AudioObjectHandle& subject) const {
    switch (subject.kind) {
    case AudioProjectObjectKind::Session: {
        const auto* session = find_session(AudioSessionId(subject.id));
        return session == nullptr ? AudioTimelineBinding{} : session->timeline_binding;
    }
    case AudioProjectObjectKind::Track: {
        const auto* track = find_track(AudioTrackId(subject.id));
        return track == nullptr ? AudioTimelineBinding{} : track->timeline_binding;
    }
    case AudioProjectObjectKind::Clip: {
        const auto* clip = find_clip(AudioClipId(subject.id));
        return clip == nullptr ? AudioTimelineBinding{} : clip->timeline_binding;
    }
    case AudioProjectObjectKind::MediaReference: {
        const auto* reference = find_media_reference(AudioMediaReferenceId(subject.id));
        return reference == nullptr ? AudioTimelineBinding{} : reference->timeline_binding;
    }
    default:
        return {};
    }
}

std::string AudioProjectDatabase::default_author_for(const AudioObjectHandle& subject) const {
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        return project_.owner;
    case AudioProjectObjectKind::Session: {
        const auto* session = find_session(AudioSessionId(subject.id));
        return session == nullptr ? project_.owner : session->owner;
    }
    case AudioProjectObjectKind::Track: {
        const auto* track = find_track(AudioTrackId(subject.id));
        if (track == nullptr) {
            return project_.owner;
        }
        const auto* session = find_session(track->session_id);
        return session == nullptr ? project_.owner : session->owner;
    }
    case AudioProjectObjectKind::Clip: {
        const auto* clip = find_clip(AudioClipId(subject.id));
        if (clip == nullptr) {
            return project_.owner;
        }
        const auto* session = find_session(clip->session_id);
        return session == nullptr ? project_.owner : session->owner;
    }
    case AudioProjectObjectKind::MediaSource:
    case AudioProjectObjectKind::MediaReference:
        return project_.owner;
    default:
        return {};
    }
}

std::string AudioProjectDatabase::display_name_for(const AudioObjectHandle& subject) const {
    switch (subject.kind) {
    case AudioProjectObjectKind::Project:
        return project_.name;
    case AudioProjectObjectKind::Session: {
        const auto* session = find_session(AudioSessionId(subject.id));
        return session == nullptr ? std::string{} : session->settings.name;
    }
    case AudioProjectObjectKind::Track: {
        const auto* track = find_track(AudioTrackId(subject.id));
        return track == nullptr ? std::string{} : track->name;
    }
    case AudioProjectObjectKind::Clip: {
        const auto* clip = find_clip(AudioClipId(subject.id));
        return clip == nullptr ? std::string{} : clip->name;
    }
    case AudioProjectObjectKind::MediaSource: {
        const auto* source = find_media_source(AudioMediaSourceId(subject.id));
        return source == nullptr ? std::string{} : source->display_name;
    }
    case AudioProjectObjectKind::MediaReference: {
        const auto* reference = find_media_reference(AudioMediaReferenceId(subject.id));
        return reference == nullptr ? std::string{} : reference->role;
    }
    default:
        return {};
    }
}

AudioSessionObject* AudioProjectDatabase::find_session_mutable(AudioSessionId id) {
    auto it = sessions_.find(id);
    return it == sessions_.end() ? nullptr : &it->second;
}

const AudioSessionObject* AudioProjectDatabase::find_session(AudioSessionId id) const {
    auto it = sessions_.find(id);
    return it == sessions_.end() ? nullptr : &it->second;
}

AudioTrackObject* AudioProjectDatabase::find_track_mutable(AudioTrackId id) {
    auto it = tracks_.find(id);
    return it == tracks_.end() ? nullptr : &it->second;
}

const AudioTrackObject* AudioProjectDatabase::find_track(AudioTrackId id) const {
    auto it = tracks_.find(id);
    return it == tracks_.end() ? nullptr : &it->second;
}

AudioClipObject* AudioProjectDatabase::find_clip_mutable(AudioClipId id) {
    auto it = clips_.find(id);
    return it == clips_.end() ? nullptr : &it->second;
}

const AudioClipObject* AudioProjectDatabase::find_clip(AudioClipId id) const {
    auto it = clips_.find(id);
    return it == clips_.end() ? nullptr : &it->second;
}

AudioMediaSource* AudioProjectDatabase::find_media_source_mutable(AudioMediaSourceId id) {
    auto it = media_sources_.find(id);
    return it == media_sources_.end() ? nullptr : &it->second;
}

const AudioMediaSource* AudioProjectDatabase::find_media_source(AudioMediaSourceId id) const {
    auto it = media_sources_.find(id);
    return it == media_sources_.end() ? nullptr : &it->second;
}

AudioMediaReference* AudioProjectDatabase::find_media_reference_mutable(AudioMediaReferenceId id) {
    auto it = media_references_.find(id);
    return it == media_references_.end() ? nullptr : &it->second;
}

const AudioMediaReference* AudioProjectDatabase::find_media_reference(AudioMediaReferenceId id) const {
    auto it = media_references_.find(id);
    return it == media_references_.end() ? nullptr : &it->second;
}

AudioVersionNode* AudioProjectDatabase::find_version_mutable(AudioVersionId id) {
    auto it = versions_.find(id);
    return it == versions_.end() ? nullptr : &it->second;
}

const AudioVersionNode* AudioProjectDatabase::find_version(AudioVersionId id) const {
    auto it = versions_.find(id);
    return it == versions_.end() ? nullptr : &it->second;
}

std::vector<const AudioVersionNode*> AudioProjectDatabase::versions_for_subject(
    const AudioObjectHandle& subject) const {
    std::vector<const AudioVersionNode*> result;
    for (const auto& version_id : version_order_) {
        auto it = versions_.find(version_id);
        if (it != versions_.end() && it->second.subject.kind == subject.kind &&
            it->second.subject.id == subject.id) {
            result.push_back(&it->second);
        }
    }
    return result;
}

std::vector<AudioVersionId> AudioProjectDatabase::version_lineage(AudioVersionId id) const {
    std::vector<AudioVersionId> lineage;
    const AudioVersionNode* current = find_version(id);
    while (current != nullptr) {
        lineage.push_back(current->id);
        current = current->parent_id.is_nil() ? nullptr : find_version(current->parent_id);
    }
    std::reverse(lineage.begin(), lineage.end());
    return lineage;
}

std::vector<const AudioVersionNode*> AudioProjectDatabase::branch_heads_for_subject(
    const AudioObjectHandle& subject) const {
    std::vector<const AudioVersionNode*> heads;
    if (!subject.is_valid()) {
        return heads;
    }
    for (const auto& version_id : version_order_) {
        const auto* version = find_version(version_id);
        if (version != nullptr && version->subject.kind == subject.kind &&
            version->subject.id == subject.id && version->child_ids.empty()) {
            heads.push_back(version);
        }
    }
    return heads;
}

Result<AudioVersionId> AudioProjectDatabase::latest_approved_version(
    const AudioObjectHandle& subject) const {
    HOLA_TRY(validate_subject(subject));
    for (auto it = version_order_.rbegin(); it != version_order_.rend(); ++it) {
        const auto* version = find_version(*it);
        if (version != nullptr && version->subject.kind == subject.kind &&
            version->subject.id == subject.id &&
            version->approval_state == AudioApprovalState::Approved) {
            return version->id;
        }
    }
    return Status::not_found("No approved audio version was found for the subject",
                             "audio_project_database");
}

Result<AudioVersionId> AudioProjectDatabase::latest_deliverable_version(
    const AudioObjectHandle& subject) const {
    HOLA_TRY(validate_subject(subject));
    for (auto it = version_order_.rbegin(); it != version_order_.rend(); ++it) {
        const auto* version = find_version(*it);
        if (version == nullptr || version->subject.kind != subject.kind ||
            version->subject.id != subject.id ||
            version->approval_state != AudioApprovalState::Approved) {
            continue;
        }
        if (version->delivery_state == AudioDeliveryState::ReadyForDelivery ||
            version->delivery_state == AudioDeliveryState::Delivered ||
            version->delivery_state == AudioDeliveryState::Published ||
            version->delivery_state == AudioDeliveryState::Archived) {
            return version->id;
        }
    }
    return Status::not_found("No deliverable audio version was found for the subject",
                             "audio_project_database");
}

Result<AudioVersionTree> AudioProjectDatabase::build_version_tree(
    const AudioObjectHandle& subject) const {
    HOLA_TRY(validate_subject(subject));
    const auto* object_lifecycle = lifecycle(subject);
    if (object_lifecycle == nullptr || object_lifecycle->head_version_id.is_nil()) {
        return Status::failed_precondition("Audio subject does not have a formal version tree",
                                           "audio_project_database");
    }

    const auto subject_versions = versions_for_subject(subject);
    if (subject_versions.empty()) {
        return Status::failed_precondition("Audio version tree is missing formal versions",
                                           "audio_project_database");
    }

    AudioVersionTree tree;
    tree.subject = subject;
    tree.head_version_id = object_lifecycle->head_version_id;

    auto latest_approved_res = latest_approved_version(subject);
    if (latest_approved_res.ok()) {
        tree.latest_approved_version_id = latest_approved_res.value();
    } else if (latest_approved_res.error().code() != StatusCode::NotFound) {
        return latest_approved_res.error();
    }

    auto latest_deliverable_res = latest_deliverable_version(subject);
    if (latest_deliverable_res.ok()) {
        tree.latest_deliverable_version_id = latest_deliverable_res.value();
    } else if (latest_deliverable_res.error().code() != StatusCode::NotFound) {
        return latest_deliverable_res.error();
    }

    tree.nodes.reserve(subject_versions.size());
    tree.branch_head_ids.reserve(subject_versions.size());
    size_t root_count = 0;
    for (const auto* version : subject_versions) {
        if (version == nullptr) {
            return Status::failed_precondition("Audio version tree encountered a missing version",
                                               "audio_project_database");
        }

        auto ref_res = make_identity_ref(subject, version->id, false);
        if (!ref_res.ok()) {
            return ref_res.error();
        }

        AudioVersionTreeNode node;
        node.version = ref_res.value();
        node.parent_id = version->parent_id;
        node.child_ids = version->child_ids;
        node.label = version->label;
        node.branch_name = version->branch_name;
        node.author = version->author;
        node.note = version->note;
        node.created_at_us = version->created_at_us;
        node.updated_at_us = version->updated_at_us;
        node.is_branch_head = version->child_ids.empty();
        node.is_head_version = version->id == tree.head_version_id;
        node.is_latest_approved =
            !tree.latest_approved_version_id.is_nil() && version->id == tree.latest_approved_version_id;
        node.is_latest_deliverable = !tree.latest_deliverable_version_id.is_nil() &&
                                     version->id == tree.latest_deliverable_version_id;
        if (node.parent_id.is_nil()) {
            tree.root_version_id = version->id;
            ++root_count;
        }
        if (node.is_branch_head) {
            tree.branch_head_ids.push_back(version->id);
        }
        tree.nodes.push_back(std::move(node));
    }

    if (root_count != 1) {
        return Status::failed_precondition(
            "Audio subject formal version history must contain exactly one root",
            "audio_project_database");
    }

    HOLA_TRY(tree.validate());
    return tree;
}

Result<void> AudioProjectDatabase::validate() const {
    const auto validate_binding_owner =
        [&](const AudioTimelineBinding& binding,
            AudioProjectObjectKind kind,
            const StableId& owner_id,
            std::string_view object_name) -> Result<void> {
        auto it = timeline_bindings_.find(binding.timeline_object_id);
        if (it == timeline_bindings_.end()) {
            return Status::failed_precondition(std::string(object_name) +
                                                   " timeline binding is missing from the binding index",
                                               "audio_project_database");
        }
        if (it->second.kind != kind || it->second.id != owner_id) {
            return Status::failed_precondition(std::string(object_name) +
                                                   " timeline binding points to the wrong formal object",
                                               "audio_project_database");
        }
        return {};
    };

    if (project_.governance.require_project_database_identity) {
        if (project_.database_id.is_nil() || project_.project_id.is_nil()) {
            return Status::failed_precondition("Audio project database identity is incomplete",
                                               "audio_project_database");
        }
    }
    HOLA_TRY(validate_version_state(project_.lifecycle.approval_state, project_.lifecycle.delivery_state));
    if (project_.governance.require_version_head_for_objects && project_.lifecycle.head_version_id.is_nil()) {
        return Status::failed_precondition("Audio project object is missing a head version",
                                           "audio_project_database");
    }
    if (!sessions_.empty() && project_.active_session_id.is_nil()) {
        return Status::failed_precondition("Audio project with sessions must name an active session",
                                           "audio_project_database");
    }
    if (!project_.active_session_id.is_nil() && !sessions_.contains(project_.active_session_id)) {
        return Status::failed_precondition("Audio active session does not exist",
                                           "audio_project_database");
    }
    if (project_.session_ids.size() != sessions_.size()) {
        return Status::failed_precondition("Audio session order does not match storage",
                                           "audio_project_database");
    }
    if (version_order_.size() != versions_.size()) {
        return Status::failed_precondition("Audio version order does not match storage",
                                           "audio_project_database");
    }
    const size_t version_snapshot_count = project_version_snapshots_.size() +
                                          session_version_snapshots_.size() +
                                          track_version_snapshots_.size() +
                                          clip_version_snapshots_.size() +
                                          media_source_version_snapshots_.size() +
                                          media_reference_version_snapshots_.size();
    if (version_snapshot_count != versions_.size()) {
        return Status::failed_precondition("Audio version snapshot storage does not match version storage",
                                           "audio_project_database");
    }
    std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>> ordered_version_ids;
    for (const auto& version_id : version_order_) {
        if (!versions_.contains(version_id) || !ordered_version_ids.insert(version_id).second) {
            return Status::failed_precondition("Audio version ordering is inconsistent",
                                               "audio_project_database");
        }
    }
    HOLA_TRY(validate_head_version({AudioProjectObjectKind::Project, project_.project_id.raw()},
                                   project_.lifecycle,
                                   "Audio project"));

    std::unordered_set<AudioSessionId, TypedIdHash<AudioSessionIdTag>> seen_session_ids;
    for (const auto& session_id : project_.session_ids) {
        if (!sessions_.contains(session_id) || !seen_session_ids.insert(session_id).second) {
            return Status::failed_precondition("Audio project session ordering is inconsistent",
                                               "audio_project_database");
        }
    }
    if (!project_.active_session_id.is_nil() && !seen_session_ids.contains(project_.active_session_id)) {
        return Status::failed_precondition("Audio active session is not present in the project session list",
                                           "audio_project_database");
    }

    if (project_.governance.require_unique_timeline_binding) {
        std::unordered_set<StableId, StableIdHash> seen_timeline_binding_ids;
        const auto register_unique_timeline_binding =
            [&](const AudioTimelineBinding& binding,
                std::string_view object_name) -> Result<void> {
            if (!binding.is_valid()) {
                return {};
            }
            if (!seen_timeline_binding_ids.insert(binding.timeline_object_id).second) {
                return Status::failed_precondition(std::string(object_name) +
                                                       " reuses a formal timeline object binding",
                                                   "audio_project_database");
            }
            return {};
        };

        for (const auto& [session_id, session] : sessions_) {
            (void)session_id;
            HOLA_TRY(register_unique_timeline_binding(session.timeline_binding, "Audio session"));
        }
        for (const auto& [track_id, track] : tracks_) {
            (void)track_id;
            HOLA_TRY(register_unique_timeline_binding(track.timeline_binding, "Audio track"));
        }
        for (const auto& [clip_id, clip] : clips_) {
            (void)clip_id;
            HOLA_TRY(register_unique_timeline_binding(clip.timeline_binding, "Audio clip"));
        }
        for (const auto& [reference_id, reference] : media_references_) {
            (void)reference_id;
            HOLA_TRY(register_unique_timeline_binding(reference.timeline_binding,
                                                      "Audio media reference"));
        }
    }

    std::unordered_set<StableId, StableIdHash> seen_project_asset_ids;
    for (const auto& [source_id, source] : media_sources_) {
        (void)source_id;
        if (!source.project_asset_id.is_nil() &&
            !seen_project_asset_ids.insert(source.project_asset_id).second) {
            return Status::failed_precondition(
                "Audio project asset id is bound to multiple formal media sources",
                "audio_project_database");
        }
    }

    std::unordered_set<StableId, StableIdHash> binding_ids;
    size_t indexed_project_asset_count = 0;
    for (const auto& [session_id, session] : sessions_) {
        (void)session_id;
        if (session.project_id != project_.project_id) {
            return Status::failed_precondition("Audio session project id mismatch",
                                               "audio_project_database");
        }
        if (!session.timeline_binding.is_valid() ||
            session.timeline_binding.timeline_kind != AudioTimelineObjectKind::Session) {
            return Status::failed_precondition("Audio session timeline binding is invalid",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_binding_owner(session.timeline_binding,
                                        AudioProjectObjectKind::Session,
                                        session.id.raw(),
                                        "Audio session"));
        binding_ids.insert(session.timeline_binding.timeline_object_id);
        HOLA_TRY(validate_audio_format({session.settings.sample_rate,
                                        session.settings.channel_count,
                                        session.settings.sample_format,
                                        session.settings.channel_layout}));
        HOLA_TRY(validate_audio_time_context(
            {session.settings.sample_rate, session.settings.frame_rate, session.settings.start_sample}));
        HOLA_TRY(validate_version_state(session.lifecycle.approval_state, session.lifecycle.delivery_state));
        if (project_.governance.require_version_head_for_objects && session.lifecycle.head_version_id.is_nil()) {
            return Status::failed_precondition("Audio session is missing a head version",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_head_version({AudioProjectObjectKind::Session, session.id.raw()},
                                       session.lifecycle,
                                       "Audio session"));
        std::unordered_set<AudioTrackId, TypedIdHash<AudioTrackIdTag>> session_track_ids;
        for (size_t track_index = 0; track_index < session.track_ids.size(); ++track_index) {
            const auto& track_id = session.track_ids[track_index];
            if (!session_track_ids.insert(track_id).second) {
                return Status::failed_precondition("Audio session track ordering contains duplicates",
                                                   "audio_project_database");
            }
            const auto* track = find_track(track_id);
            if (track == nullptr || track->session_id != session.id) {
                return Status::failed_precondition("Audio session track list is inconsistent",
                                                   "audio_project_database");
            }
            if (track->order != static_cast<i32>(track_index)) {
                return Status::failed_precondition("Audio track order does not match the session ordering",
                                                   "audio_project_database");
            }
        }
    }

    for (const auto& [track_id, track] : tracks_) {
        (void)track_id;
        const auto* session = find_session(track.session_id);
        if (session == nullptr) {
            return Status::failed_precondition("Audio track session reference is missing",
                                               "audio_project_database");
        }
        if (!track.timeline_binding.is_valid() ||
            track.timeline_binding.timeline_kind != AudioTimelineObjectKind::Track) {
            return Status::failed_precondition("Audio track timeline binding is invalid",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_binding_owner(track.timeline_binding,
                                        AudioProjectObjectKind::Track,
                                        track.id.raw(),
                                        "Audio track"));
        binding_ids.insert(track.timeline_binding.timeline_object_id);
        HOLA_TRY(validate_version_state(track.lifecycle.approval_state, track.lifecycle.delivery_state));
        if (project_.governance.require_version_head_for_objects && track.lifecycle.head_version_id.is_nil()) {
            return Status::failed_precondition("Audio track is missing a head version",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_head_version({AudioProjectObjectKind::Track, track.id.raw()},
                                       track.lifecycle,
                                       "Audio track"));
        if (track.order < 0 || static_cast<size_t>(track.order) >= session->track_ids.size() ||
            session->track_ids[static_cast<size_t>(track.order)] != track.id) {
            return Status::failed_precondition("Audio track order is out of sync with its session ordering",
                                               "audio_project_database");
        }
        std::unordered_set<AudioClipId, TypedIdHash<AudioClipIdTag>> track_clip_ids;
        bool have_clip_order = false;
        i64 previous_clip_start = 0;
        for (const auto& clip_id : track.clip_ids) {
            if (!track_clip_ids.insert(clip_id).second) {
                return Status::failed_precondition("Audio track clip ordering contains duplicates",
                                                   "audio_project_database");
            }
            const auto* clip = find_clip(clip_id);
            if (clip == nullptr || clip->track_id != track.id || clip->session_id != track.session_id) {
                return Status::failed_precondition("Audio track clip list is inconsistent",
                                                   "audio_project_database");
            }
            if (have_clip_order && clip->timeline_start_samples < previous_clip_start) {
                return Status::failed_precondition("Audio track clips are not ordered by timeline position",
                                                   "audio_project_database");
            }
            previous_clip_start = clip->timeline_start_samples;
            have_clip_order = true;
        }
    }

    for (const auto& [clip_id, clip] : clips_) {
        (void)clip_id;
        const auto* track = find_track(clip.track_id);
        if (track == nullptr || track->session_id != clip.session_id) {
            return Status::failed_precondition("Audio clip track relationship is inconsistent",
                                               "audio_project_database");
        }
        if (!clip.timeline_binding.is_valid() ||
            clip.timeline_binding.timeline_kind != AudioTimelineObjectKind::Clip) {
            return Status::failed_precondition("Audio clip timeline binding is invalid",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_binding_owner(clip.timeline_binding,
                                        AudioProjectObjectKind::Clip,
                                        clip.id.raw(),
                                        "Audio clip"));
        binding_ids.insert(clip.timeline_binding.timeline_object_id);
        if (clip.duration_samples <= 0) {
            return Status::failed_precondition("Audio clip duration must be positive",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_version_state(clip.lifecycle.approval_state, clip.lifecycle.delivery_state));
        if (project_.governance.require_version_head_for_objects && clip.lifecycle.head_version_id.is_nil()) {
            return Status::failed_precondition("Audio clip is missing a head version",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_head_version({AudioProjectObjectKind::Clip, clip.id.raw()},
                                       clip.lifecycle,
                                       "Audio clip"));
        if (clip.primary_media_reference_id.is_nil() || clip.media_reference_ids.empty()) {
            return Status::failed_precondition("Audio clip must own at least one media reference",
                                               "audio_project_database");
        }
        if (std::find(track->clip_ids.begin(), track->clip_ids.end(), clip.id) == track->clip_ids.end()) {
            return Status::failed_precondition("Audio clip is missing from its parent track ordering",
                                               "audio_project_database");
        }
        bool saw_primary_reference = false;
        std::unordered_set<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>>
            clip_media_reference_ids;
        for (const auto& ref_id : clip.media_reference_ids) {
            if (!clip_media_reference_ids.insert(ref_id).second) {
                return Status::failed_precondition("Audio clip media references contain duplicates",
                                                   "audio_project_database");
            }
            const auto* ref = find_media_reference(ref_id);
            if (ref == nullptr || ref->clip_id != clip.id || ref->track_id != clip.track_id ||
                ref->session_id != clip.session_id) {
                return Status::failed_precondition("Audio clip media references are inconsistent",
                                                   "audio_project_database");
            }
            if (ref_id == clip.primary_media_reference_id) {
                saw_primary_reference = true;
            }
        }
        if (!saw_primary_reference) {
            return Status::failed_precondition("Audio clip primary media reference is not part of the clip",
                                               "audio_project_database");
        }
    }

    for (const auto& [source_id, source] : media_sources_) {
        (void)source_id;
        if (source.project_id != project_.project_id) {
            return Status::failed_precondition("Audio media source project id mismatch",
                                               "audio_project_database");
        }
        if (source.total_samples < 0) {
            return Status::failed_precondition("Audio media source metadata is invalid",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_audio_format(
            {source.sample_rate, source.channel_count, source.sample_format, source.channel_layout}));
        HOLA_TRY(validate_version_state(source.lifecycle.approval_state, source.lifecycle.delivery_state));
        if (project_.governance.require_version_head_for_objects && source.lifecycle.head_version_id.is_nil()) {
            return Status::failed_precondition("Audio media source is missing a head version",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_head_version({AudioProjectObjectKind::MediaSource, source.id.raw()},
                                       source.lifecycle,
                                       "Audio media source"));
        if (!source.project_asset_id.is_nil()) {
            ++indexed_project_asset_count;
            const auto index_it = project_asset_sources_.find(source.project_asset_id);
            if (index_it == project_asset_sources_.end() || index_it->second != source.id) {
                return Status::failed_precondition(
                    "Audio project asset media source index is inconsistent",
                    "audio_project_database");
            }
        }
        std::unordered_set<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>>
            source_reference_ids;
        for (const auto& ref_id : source.reference_ids) {
            if (!source_reference_ids.insert(ref_id).second) {
                return Status::failed_precondition("Audio media source reference list contains duplicates",
                                                   "audio_project_database");
            }
            const auto* ref = find_media_reference(ref_id);
            if (ref == nullptr || ref->media_source_id != source.id) {
                return Status::failed_precondition("Audio media source reference list is inconsistent",
                                                   "audio_project_database");
            }
        }
    }

    for (const auto& [ref_id, reference] : media_references_) {
        (void)ref_id;
        const auto* clip = find_clip(reference.clip_id);
        const auto* source = find_media_source(reference.media_source_id);
        if (clip == nullptr || source == nullptr) {
            return Status::failed_precondition("Audio media reference dependencies are missing",
                                               "audio_project_database");
        }
        if (reference.project_id != project_.project_id) {
            return Status::failed_precondition("Audio media reference project id mismatch",
                                               "audio_project_database");
        }
        if (!reference.timeline_binding.is_valid() ||
            reference.timeline_binding.timeline_kind != AudioTimelineObjectKind::MediaReference) {
            return Status::failed_precondition("Audio media reference timeline binding is invalid",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_binding_owner(reference.timeline_binding,
                                        AudioProjectObjectKind::MediaReference,
                                        reference.id.raw(),
                                        "Audio media reference"));
        binding_ids.insert(reference.timeline_binding.timeline_object_id);
        if (reference.track_id != clip->track_id || reference.session_id != clip->session_id) {
            return Status::failed_precondition("Audio media reference track or session link is inconsistent",
                                               "audio_project_database");
        }
        if (reference.media_source_version_id.is_nil()) {
            return Status::failed_precondition(
                "Audio media reference is missing its pinned media source version",
                "audio_project_database");
        }
        const auto* source_version = find_version(reference.media_source_version_id);
        if (source_version == nullptr ||
            source_version->subject.kind != AudioProjectObjectKind::MediaSource ||
            source_version->subject.id != source->id.raw()) {
            return Status::failed_precondition(
                "Audio media reference pinned media source version does not match its media source",
                "audio_project_database");
        }
        const auto source_snapshot_it = media_source_version_snapshots_.find(reference.media_source_version_id);
        if (source_snapshot_it == media_source_version_snapshots_.end()) {
            return Status::failed_precondition(
                "Audio media reference pinned media source version snapshot is missing",
                "audio_project_database");
        }
        if (reference.source_in_samples < 0 || reference.source_duration_samples < 0 ||
            reference.rate_scalar <= 0.0) {
            return Status::failed_precondition("Audio media reference timing is invalid",
                                               "audio_project_database");
        }
        if (source_snapshot_it->second.total_samples > 0 &&
            reference.source_in_samples + reference.source_duration_samples >
                source_snapshot_it->second.total_samples) {
            return Status::failed_precondition("Audio media reference exceeds its media source range",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_version_state(reference.lifecycle.approval_state,
                                        reference.lifecycle.delivery_state));
        if (project_.governance.require_version_head_for_objects &&
            reference.lifecycle.head_version_id.is_nil()) {
            return Status::failed_precondition("Audio media reference is missing a head version",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_head_version({AudioProjectObjectKind::MediaReference, reference.id.raw()},
                                       reference.lifecycle,
                                       "Audio media reference"));
        if (std::find(clip->media_reference_ids.begin(), clip->media_reference_ids.end(), reference.id) ==
            clip->media_reference_ids.end()) {
            return Status::failed_precondition("Audio media reference is missing from its parent clip",
                                               "audio_project_database");
        }
        if (std::find(source->reference_ids.begin(), source->reference_ids.end(), reference.id) ==
            source->reference_ids.end()) {
            return Status::failed_precondition("Audio media reference is missing from its media source",
                                               "audio_project_database");
        }
    }

    for (const auto& [version_id, version] : versions_) {
        (void)version_id;
        HOLA_TRY(validate_subject(version.subject));
        if (!version.parent_id.is_nil()) {
            const auto* parent = find_version(version.parent_id);
            if (parent == nullptr) {
                return Status::failed_precondition("Audio version parent is missing",
                                                   "audio_project_database");
            }
            if (parent->subject.kind != version.subject.kind || parent->subject.id != version.subject.id) {
                return Status::failed_precondition("Audio version parent subject mismatch",
                                                   "audio_project_database");
            }
        }
        std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>> lineage_ids;
        const AudioVersionNode* lineage = &version;
        while (lineage != nullptr) {
            if (!lineage_ids.insert(lineage->id).second) {
                return Status::failed_precondition("Audio version tree contains a cycle",
                                                   "audio_project_database");
            }
            if (lineage->parent_id.is_nil()) {
                break;
            }
            lineage = find_version(lineage->parent_id);
        }
        HOLA_TRY(validate_version_state(version.approval_state, version.delivery_state));
        std::unordered_set<AudioVersionId, TypedIdHash<AudioVersionIdTag>> child_ids;
        for (const auto& child_id : version.child_ids) {
            if (!child_ids.insert(child_id).second) {
                return Status::failed_precondition("Audio version child list contains duplicates",
                                                   "audio_project_database");
            }
            const auto* child = find_version(child_id);
            if (child == nullptr || child->parent_id != version.id) {
                return Status::failed_precondition("Audio version child relationship is inconsistent",
                                                   "audio_project_database");
            }
        }
        const auto* object_lifecycle = lifecycle(version.subject);
        if (object_lifecycle != nullptr && object_lifecycle->head_version_id == version.id) {
            if (object_lifecycle->approval_state != version.approval_state ||
                object_lifecycle->delivery_state != version.delivery_state) {
                return Status::failed_precondition("Audio object lifecycle does not match head version",
                                                   "audio_project_database");
            }
        }
        switch (version.subject.kind) {
        case AudioProjectObjectKind::Project: {
            auto snapshot_it = project_version_snapshots_.find(version.id);
            if (snapshot_it == project_version_snapshots_.end()) {
                return Status::failed_precondition("Audio project version snapshot is missing",
                                                   "audio_project_database");
            }
            HOLA_TRY(snapshot_it->second.validate());
            break;
        }
        case AudioProjectObjectKind::Session: {
            auto snapshot_it = session_version_snapshots_.find(version.id);
            if (snapshot_it == session_version_snapshots_.end()) {
                return Status::failed_precondition("Audio session version snapshot is missing",
                                                   "audio_project_database");
            }
            HOLA_TRY(snapshot_it->second.validate());
            break;
        }
        case AudioProjectObjectKind::Track: {
            auto snapshot_it = track_version_snapshots_.find(version.id);
            if (snapshot_it == track_version_snapshots_.end()) {
                return Status::failed_precondition("Audio track version snapshot is missing",
                                                   "audio_project_database");
            }
            HOLA_TRY(snapshot_it->second.validate());
            break;
        }
        case AudioProjectObjectKind::Clip: {
            auto snapshot_it = clip_version_snapshots_.find(version.id);
            if (snapshot_it == clip_version_snapshots_.end()) {
                return Status::failed_precondition("Audio clip version snapshot is missing",
                                                   "audio_project_database");
            }
            HOLA_TRY(snapshot_it->second.validate());
            break;
        }
        case AudioProjectObjectKind::MediaSource: {
            auto snapshot_it = media_source_version_snapshots_.find(version.id);
            if (snapshot_it == media_source_version_snapshots_.end()) {
                return Status::failed_precondition("Audio media source version snapshot is missing",
                                                   "audio_project_database");
            }
            HOLA_TRY(snapshot_it->second.validate());
            break;
        }
        case AudioProjectObjectKind::MediaReference: {
            auto snapshot_it = media_reference_version_snapshots_.find(version.id);
            if (snapshot_it == media_reference_version_snapshots_.end()) {
                return Status::failed_precondition("Audio media reference version snapshot is missing",
                                                   "audio_project_database");
            }
            HOLA_TRY(snapshot_it->second.validate());
            break;
        }
        default:
            return Status::failed_precondition("Audio version subject kind is unsupported",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_version_snapshot_links(version));
    }

    for (const auto& [export_id, manifest] : export_manifests_) {
        if (export_id != manifest.request.id) {
            return Status::failed_precondition("Audio export manifest registry key does not match the manifest id",
                                               "audio_project_database");
        }
        HOLA_TRY(validate_export_manifest_membership(manifest));
    }

    if (project_asset_sources_.size() != indexed_project_asset_count) {
        return Status::failed_precondition("Audio project asset media source index is not one-to-one",
                                           "audio_project_database");
    }
    if (project_.governance.require_unique_timeline_binding) {
        const size_t expected = sessions_.size() + tracks_.size() + clips_.size() +
                                media_references_.size();
        if (binding_ids.size() != expected || timeline_bindings_.size() != expected) {
            return Status::failed_precondition("Audio timeline binding index is not one-to-one",
                                               "audio_project_database");
        }
    }
    return {};
}

Result<std::string> AudioProjectDatabase::serialize_snapshot() const {
    HOLA_TRY(validate());

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema", std::string_view("hola.audio.project_database"));
    writer.write("version", kSnapshotVersion);

    writer.key("project");
    writer.begin_object();
    write_id(writer, "database_id", project_.database_id);
    write_id(writer, "project_id", project_.project_id);
    writer.write("name", project_.name);
    writer.write("owner", project_.owner);
    writer.write("notes", project_.notes);
    writer.key("lifecycle");
    write_lifecycle(writer, project_.lifecycle);
    writer.key("rules");
    write_rules(writer, project_.governance);
    write_id(writer, "active_session_id", project_.active_session_id);
    write_id_array(writer, "session_ids", project_.session_ids);
    writer.end_object();

    writer.key("sessions");
    writer.begin_array();
    for (const auto& session_id : project_.session_ids) {
        const auto* session = find_session(session_id);
        if (session == nullptr) {
            return Status::failed_precondition("Audio project session ordering contains a missing session",
                                               "audio_project_database");
        }
        writer.begin_object();
        write_id(writer, "id", session->id);
        write_id(writer, "project_id", session->project_id);
        writer.key("timeline_binding");
        write_timeline_binding(writer, session->timeline_binding);
        writer.key("lifecycle");
        write_lifecycle(writer, session->lifecycle);
        writer.key("settings");
        write_session_settings(writer, session->settings);
        writer.write("owner", session->owner);
        writer.write("notes", session->notes);
        write_id_array(writer, "track_ids", session->track_ids);
        writer.end_object();
    }
    writer.end_array();

    writer.key("tracks");
    writer.begin_array();
    for (const auto& session_id : project_.session_ids) {
        const auto* session = find_session(session_id);
        if (session == nullptr) {
            continue;
        }
        for (const auto& track_id : session->track_ids) {
            const auto* track = find_track(track_id);
            if (track == nullptr) {
                return Status::failed_precondition("Audio session track ordering contains a missing track",
                                                   "audio_project_database");
            }
            writer.begin_object();
            write_id(writer, "id", track->id);
            write_id(writer, "session_id", track->session_id);
            writer.key("timeline_binding");
            write_timeline_binding(writer, track->timeline_binding);
            writer.key("lifecycle");
            write_lifecycle(writer, track->lifecycle);
            writer.write("name", track->name);
            writer.write("role", static_cast<i64>(track->role));
            writer.write("channel_count", static_cast<i64>(track->channel_count));
            writer.write("order", static_cast<i64>(track->order));
            writer.write("muted", track->muted);
            writer.write("solo", track->solo);
            writer.write("record_enabled", track->record_enabled);
            writer.write("locked", track->locked);
            write_id_array(writer, "clip_ids", track->clip_ids);
            writer.end_object();
        }
    }
    writer.end_array();

    writer.key("clips");
    writer.begin_array();
    for (const auto& session_id : project_.session_ids) {
        const auto* session = find_session(session_id);
        if (session == nullptr) {
            continue;
        }
        for (const auto& track_id : session->track_ids) {
            const auto* track = find_track(track_id);
            if (track == nullptr) {
                continue;
            }
            for (const auto& clip_id : track->clip_ids) {
                const auto* clip = find_clip(clip_id);
                if (clip == nullptr) {
                    return Status::failed_precondition("Audio track clip ordering contains a missing clip",
                                                       "audio_project_database");
                }
                writer.begin_object();
                write_id(writer, "id", clip->id);
                write_id(writer, "session_id", clip->session_id);
                write_id(writer, "track_id", clip->track_id);
                writer.key("timeline_binding");
                write_timeline_binding(writer, clip->timeline_binding);
                writer.key("lifecycle");
                write_lifecycle(writer, clip->lifecycle);
                writer.write("name", clip->name);
                writer.write("timeline_start_samples", clip->timeline_start_samples);
                writer.write("duration_samples", clip->duration_samples);
                writer.write("locked_to_picture", clip->locked_to_picture);
                write_id(writer, "primary_media_reference_id", clip->primary_media_reference_id);
                write_id_array(writer, "media_reference_ids", clip->media_reference_ids);
                writer.end_object();
            }
        }
    }
    writer.end_array();

    std::vector<AudioMediaSourceId> media_source_ids;
    media_source_ids.reserve(media_sources_.size());
    for (const auto& [source_id, source] : media_sources_) {
        (void)source;
        media_source_ids.push_back(source_id);
    }
    std::sort(media_source_ids.begin(), media_source_ids.end());

    writer.key("media_sources");
    writer.begin_array();
    for (const auto& source_id : media_source_ids) {
        const auto* source = find_media_source(source_id);
        if (source == nullptr) {
            continue;
        }
        writer.begin_object();
        write_id(writer, "id", source->id);
        write_id(writer, "project_id", source->project_id);
        writer.key("lifecycle");
        write_lifecycle(writer, source->lifecycle);
        write_id(writer, "project_asset_id", source->project_asset_id);
        writer.write("display_name", source->display_name);
        writer.write("source_path", source->source_path);
        writer.write("conformed_path", source->conformed_path);
        writer.write("checksum", source->checksum);
        writer.write("codec", source->codec);
        writer.write("origin", static_cast<i64>(source->origin));
        writer.write("sample_rate", static_cast<i64>(source->sample_rate));
        writer.write("channel_count", static_cast<i64>(source->channel_count));
        writer.write("total_samples", source->total_samples);
        writer.write("sample_format", static_cast<i64>(source->sample_format));
        writer.write("channel_layout", static_cast<i64>(source->channel_layout));
        writer.write("imported_at_us", source->imported_at_us);
        write_id_array(writer, "reference_ids", source->reference_ids);
        writer.end_object();
    }
    writer.end_array();

    std::vector<AudioMediaReferenceId> media_reference_ids;
    media_reference_ids.reserve(media_references_.size());
    for (const auto& [reference_id, reference] : media_references_) {
        (void)reference;
        media_reference_ids.push_back(reference_id);
    }
    std::sort(media_reference_ids.begin(), media_reference_ids.end());

    writer.key("media_references");
    writer.begin_array();
    for (const auto& reference_id : media_reference_ids) {
        const auto* reference = find_media_reference(reference_id);
        if (reference == nullptr) {
            continue;
        }
        writer.begin_object();
        write_id(writer, "id", reference->id);
        write_id(writer, "project_id", reference->project_id);
        write_id(writer, "session_id", reference->session_id);
        write_id(writer, "track_id", reference->track_id);
        write_id(writer, "clip_id", reference->clip_id);
        write_id(writer, "media_source_id", reference->media_source_id);
        write_id(writer, "media_source_version_id", reference->media_source_version_id);
        writer.key("timeline_binding");
        write_timeline_binding(writer, reference->timeline_binding);
        writer.key("lifecycle");
        write_lifecycle(writer, reference->lifecycle);
        writer.write("role", reference->role);
        writer.write("source_in_samples", reference->source_in_samples);
        writer.write("source_duration_samples", reference->source_duration_samples);
        writer.write("rate_scalar", reference->rate_scalar);
        writer.write("preserve_pitch", reference->preserve_pitch);
        writer.end_object();
    }
    writer.end_array();

    writer.key("versions");
    writer.begin_array();
    for (const auto& version_id : version_order_) {
        const auto* version = find_version(version_id);
        if (version == nullptr) {
            return Status::failed_precondition("Audio version ordering contains a missing version",
                                               "audio_project_database");
        }
        writer.begin_object();
        write_id(writer, "id", version->id);
        write_id(writer, "parent_id", version->parent_id);
        writer.key("subject");
        write_object_handle(writer, version->subject);
        writer.write("label", version->label);
        writer.write("branch_name", version->branch_name);
        writer.write("author", version->author);
        writer.write("note", version->note);
        writer.write("approval_state", static_cast<i64>(version->approval_state));
        writer.write("delivery_state", static_cast<i64>(version->delivery_state));
        writer.write("created_at_us", version->created_at_us);
        writer.write("updated_at_us", version->updated_at_us);
        write_id_array(writer, "child_ids", version->child_ids);
        switch (version->subject.kind) {
        case AudioProjectObjectKind::Project: {
            auto snapshot_it = project_version_snapshots_.find(version->id);
            if (snapshot_it == project_version_snapshots_.end()) {
                return Status::failed_precondition("Audio project version snapshot is missing",
                                                   "audio_project_database");
            }
            writer.key("project_snapshot");
            write_project_version_snapshot(writer, snapshot_it->second);
            break;
        }
        case AudioProjectObjectKind::Session: {
            auto snapshot_it = session_version_snapshots_.find(version->id);
            if (snapshot_it == session_version_snapshots_.end()) {
                return Status::failed_precondition("Audio session version snapshot is missing",
                                                   "audio_project_database");
            }
            writer.key("session_snapshot");
            write_session_version_snapshot(writer, snapshot_it->second);
            break;
        }
        case AudioProjectObjectKind::Track: {
            auto snapshot_it = track_version_snapshots_.find(version->id);
            if (snapshot_it == track_version_snapshots_.end()) {
                return Status::failed_precondition("Audio track version snapshot is missing",
                                                   "audio_project_database");
            }
            writer.key("track_snapshot");
            write_track_version_snapshot(writer, snapshot_it->second);
            break;
        }
        case AudioProjectObjectKind::Clip: {
            auto snapshot_it = clip_version_snapshots_.find(version->id);
            if (snapshot_it == clip_version_snapshots_.end()) {
                return Status::failed_precondition("Audio clip version snapshot is missing",
                                                   "audio_project_database");
            }
            writer.key("clip_snapshot");
            write_clip_version_snapshot(writer, snapshot_it->second);
            break;
        }
        case AudioProjectObjectKind::MediaSource: {
            auto snapshot_it = media_source_version_snapshots_.find(version->id);
            if (snapshot_it == media_source_version_snapshots_.end()) {
                return Status::failed_precondition("Audio media source version snapshot is missing",
                                                   "audio_project_database");
            }
            writer.key("media_source_snapshot");
            write_media_source_version_snapshot(writer, snapshot_it->second);
            break;
        }
        case AudioProjectObjectKind::MediaReference: {
            auto snapshot_it = media_reference_version_snapshots_.find(version->id);
            if (snapshot_it == media_reference_version_snapshots_.end()) {
                return Status::failed_precondition("Audio media reference version snapshot is missing",
                                                   "audio_project_database");
            }
            writer.key("media_reference_snapshot");
            write_media_reference_version_snapshot(writer, snapshot_it->second);
            break;
        }
        default:
            return Status::failed_precondition("Audio version subject kind is unsupported",
                                               "audio_project_database");
        }
        writer.end_object();
    }
    writer.end_array();

    writer.key("export_manifests");
    writer.begin_array();
    for (const auto& export_id : export_manifest_ids()) {
        const auto manifest_it = export_manifests_.find(export_id);
        if (manifest_it == export_manifests_.end()) {
            continue;
        }
        writer.begin_object();
        write_export_manifest_payload(writer, manifest_it->second);
        writer.end_object();
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<void> AudioProjectDatabase::deserialize_snapshot(std::string_view json) {
    AudioProjectDatabase parsed;
    HOLA_TRY(parsed.deserialize_snapshot_impl(json));
    *this = std::move(parsed);
    return {};
}

Result<void> AudioProjectDatabase::save_snapshot(std::string_view path_value) const {
    auto snapshot_res = serialize_snapshot();
    if (!snapshot_res.ok()) {
        return snapshot_res.error();
    }
    std::string normalized = path::normalize(path_value);
    const std::string parent_dir(path::parent(normalized));
    if (!parent_dir.empty()) {
        HOLA_TRY(path::create_directories(parent_dir));
    }
    return io::write_text_file(normalized, snapshot_res.value());
}

Result<void> AudioProjectDatabase::load_snapshot(std::string_view path_value) {
    auto text_res = io::read_text_file(path_value);
    if (!text_res.ok()) {
        return text_res.error();
    }
    return deserialize_snapshot(text_res.value());
}

Result<AudioImportReceipt> AudioProjectDatabase::validate_formal_import_receipt(
    const AudioImportReceipt& receipt) const {
    HOLA_TRY(validate());
    HOLA_TRY(receipt.validate());
    HOLA_TRY(validate_object_ref(receipt.media_source));
    if (receipt.media_source.object.kind != AudioProjectObjectKind::MediaSource) {
        return Status::failed_precondition("Audio import receipt does not target a media source",
                                           "audio_project_database");
    }

    const AudioMediaSourceId source_id(receipt.media_source.object.id);
    auto source_snapshot_res = media_source_version_snapshot(source_id, receipt.media_source.version_id);
    if (!source_snapshot_res.ok()) {
        return source_snapshot_res.error();
    }
    const AudioMediaSourceVersionSnapshot source_snapshot = source_snapshot_res.value();
    auto canonical_receipt_res = build_import_receipt(source_id, receipt.media_source.version_id);
    if (!canonical_receipt_res.ok()) {
        return canonical_receipt_res.error();
    }
    const AudioImportReceipt canonical_receipt = canonical_receipt_res.value();

    if (receipt.media_source.database_id != project_.database_id ||
        receipt.media_source.project_id != project_.project_id) {
        return Status::failed_precondition(
            "Audio import receipt identity does not match the project database",
            "audio_project_database");
    }
    if (receipt.project_asset_id != source_snapshot.project_asset_id ||
        receipt.display_name != source_snapshot.display_name ||
        receipt.source_path != source_snapshot.source_path ||
        receipt.conformed_path != source_snapshot.conformed_path ||
        receipt.checksum != source_snapshot.checksum ||
        receipt.codec != source_snapshot.codec ||
        receipt.origin != source_snapshot.origin ||
        receipt.sample_rate != source_snapshot.sample_rate ||
        receipt.channel_count != source_snapshot.channel_count ||
        receipt.total_samples != source_snapshot.total_samples ||
        receipt.sample_format != source_snapshot.sample_format ||
        receipt.channel_layout != source_snapshot.channel_layout ||
        receipt.imported_at_us != source_snapshot.imported_at_us) {
        return Status::failed_precondition(
            "Audio import receipt does not match the formal media source version",
            "audio_project_database");
    }
    if (receipt.media_source.display_name != canonical_receipt.media_source.display_name) {
        return Status::failed_precondition(
            "Audio import receipt media source identity display name does not match the formal version",
            "audio_project_database");
    }
    return canonical_receipt;
}

Result<AudioImportReceipt> AudioProjectDatabase::validate_formal_import_receipt_file(
    std::string_view path_value) const {
    auto text_res = io::read_text_file(path_value);
    if (!text_res.ok()) {
        return text_res.error();
    }

    JsonReader reader(text_res.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Audio import receipt file must contain a top-level object",
                                   "audio_project_database");
    }

    bool saw_schema = false;
    bool saw_version = false;
    bool saw_receipt = false;
    i64 schema_version = 0;
    AudioImportReceipt receipt;

    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& root_reader) -> Result<void> {
        const Token token = root_reader.next();
        if (key == "schema") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (root_reader.string_value() != kImportReceiptSchema) {
                return snapshot_field_error(key, "has an unsupported schema");
            }
            saw_schema = true;
            return {};
        }
        if (key == "version") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            schema_version = root_reader.integer_value();
            saw_version = true;
            return {};
        }
        if (key == "receipt") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            saw_receipt = true;
            return parse_import_receipt_object(root_reader, receipt);
        }
        return skip_value_if_needed(root_reader, token);
    }));

    if (!saw_schema) {
        return Status::parse_error("Audio import receipt schema field is required",
                                   "audio_project_database");
    }
    if (!saw_version || schema_version != kImportReceiptSchemaVersion) {
        return Status::parse_error("Audio import receipt version is unsupported",
                                   "audio_project_database");
    }
    if (!saw_receipt) {
        return Status::parse_error("Audio import receipt payload is required",
                                   "audio_project_database");
    }

    return validate_formal_import_receipt(receipt);
}

std::vector<AudioExportId> AudioProjectDatabase::export_manifest_ids() const {
    std::vector<AudioExportId> ids;
    ids.reserve(export_manifests_.size());
    for (const auto& [export_id, manifest] : export_manifests_) {
        (void)manifest;
        ids.push_back(export_id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

Result<AudioExportManifest> AudioProjectDatabase::registered_export_manifest(AudioExportId id) const {
    HOLA_TRY(validate());
    if (id.is_nil()) {
        return Status::invalid_argument("Audio export id is required", "audio_project_database");
    }

    const auto manifest_it = export_manifests_.find(id);
    if (manifest_it == export_manifests_.end()) {
        return Status::not_found("Audio export manifest was not found", "audio_project_database");
    }

    HOLA_TRY(validate_export_manifest_membership(manifest_it->second));
    return manifest_it->second;
}

Result<void> AudioProjectDatabase::deserialize_snapshot_impl(std::string_view json) {
    clear();

    auto parse_session_settings = [&](JsonReader& reader, AudioSessionSettings& settings) -> Result<void> {
        bool saw_channel_layout = false;
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "name") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                settings.name = std::string(object_reader.string_value());
                return {};
            }
            if (key == "sample_rate" || key == "channel_count" || key == "start_sample" ||
                key == "tempo_milli_bpm") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                if (key == "sample_rate") {
                    settings.sample_rate = static_cast<i32>(object_reader.integer_value());
                } else if (key == "channel_count") {
                    settings.channel_count = static_cast<i32>(object_reader.integer_value());
                } else if (key == "start_sample") {
                    settings.start_sample = object_reader.integer_value();
                } else {
                    settings.tempo_milli_bpm = static_cast<i32>(object_reader.integer_value());
                }
                return {};
            }
            if (key == "sample_format") {
                auto format_res = parse_enum_token<SampleFormat>(token, object_reader, key);
                if (!format_res.ok()) {
                    return format_res.error();
                }
                settings.sample_format = format_res.value();
                return {};
            }
            if (key == "channel_layout") {
                auto layout_res = parse_enum_token<AudioChannelLayout>(token, object_reader, key);
                if (!layout_res.ok()) {
                    return layout_res.error();
                }
                settings.channel_layout = layout_res.value();
                saw_channel_layout = true;
                return {};
            }
            if (key == "frame_rate") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be a rational array");
                }
                auto rate_res = parse_rational_array(object_reader, key);
                if (!rate_res.ok()) {
                    return rate_res.error();
                }
                settings.frame_rate = rate_res.value();
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        if (!saw_channel_layout) {
            settings.channel_layout = infer_channel_layout(settings.channel_count);
        }
        auto frame_rate_res = normalize_frame_rate(settings.frame_rate);
        if (!frame_rate_res.ok()) {
            return snapshot_field_error("frame_rate", "must be a valid positive frame rate");
        }
        settings.frame_rate = frame_rate_res.value();
        return {};
    };

    auto parse_project_object = [&](JsonReader& reader, AudioProjectObject& project) -> Result<void> {
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "database_id" || key == "project_id" || key == "active_session_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                if (key == "database_id") {
                    auto id_res = parse_typed_id_text<AudioDatabaseId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    project.database_id = id_res.value();
                } else if (key == "project_id") {
                    auto id_res = parse_typed_id_text<ProjectId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    project.project_id = id_res.value();
                } else {
                    auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    project.active_session_id = id_res.value();
                }
                return {};
            }
            if (key == "name" || key == "owner" || key == "notes") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                if (key == "name") {
                    project.name = std::string(object_reader.string_value());
                } else if (key == "owner") {
                    project.owner = std::string(object_reader.string_value());
                } else {
                    project.notes = std::string(object_reader.string_value());
                }
                return {};
            }
            if (key == "lifecycle") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_lifecycle_object(object_reader, project.lifecycle);
            }
            if (key == "rules") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_rules_object(object_reader, project.governance);
            }
            if (key == "session_ids") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be an array");
                }
                auto ids_res = parse_id_array<AudioSessionId>(object_reader, key);
                if (!ids_res.ok()) {
                    return ids_res.error();
                }
                project.session_ids = std::move(ids_res.value());
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        return {};
    };

    auto parse_session_object = [&](JsonReader& reader, AudioSessionObject& session) -> Result<void> {
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "id" || key == "project_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                if (key == "id") {
                    auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    session.id = id_res.value();
                } else {
                    auto id_res = parse_typed_id_text<ProjectId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    session.project_id = id_res.value();
                }
                return {};
            }
            if (key == "timeline_binding") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_timeline_binding_object(object_reader, session.timeline_binding);
            }
            if (key == "lifecycle") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_lifecycle_object(object_reader, session.lifecycle);
            }
            if (key == "settings") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_session_settings(object_reader, session.settings);
            }
            if (key == "owner" || key == "notes") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                if (key == "owner") {
                    session.owner = std::string(object_reader.string_value());
                } else {
                    session.notes = std::string(object_reader.string_value());
                }
                return {};
            }
            if (key == "track_ids") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be an array");
                }
                auto ids_res = parse_id_array<AudioTrackId>(object_reader, key);
                if (!ids_res.ok()) {
                    return ids_res.error();
                }
                session.track_ids = std::move(ids_res.value());
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        return {};
    };

    auto parse_track_object = [&](JsonReader& reader, AudioTrackObject& track) -> Result<void> {
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "id" || key == "session_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                if (key == "id") {
                    auto id_res = parse_typed_id_text<AudioTrackId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    track.id = id_res.value();
                } else {
                    auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    track.session_id = id_res.value();
                }
                return {};
            }
            if (key == "timeline_binding") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_timeline_binding_object(object_reader, track.timeline_binding);
            }
            if (key == "lifecycle") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_lifecycle_object(object_reader, track.lifecycle);
            }
            if (key == "name") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                track.name = std::string(object_reader.string_value());
                return {};
            }
            if (key == "role") {
                auto role_res = parse_enum_token<AudioTrackRole>(token, object_reader, key);
                if (!role_res.ok()) {
                    return role_res.error();
                }
                track.role = role_res.value();
                return {};
            }
            if (key == "channel_count" || key == "order") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                if (key == "channel_count") {
                    track.channel_count = static_cast<i32>(object_reader.integer_value());
                } else {
                    track.order = static_cast<i32>(object_reader.integer_value());
                }
                return {};
            }
            if (key == "muted" || key == "solo" || key == "record_enabled" || key == "locked") {
                if (token != Token::Bool) {
                    return snapshot_field_error(key, "must be a boolean");
                }
                const bool value = object_reader.bool_value();
                if (key == "muted") {
                    track.muted = value;
                } else if (key == "solo") {
                    track.solo = value;
                } else if (key == "record_enabled") {
                    track.record_enabled = value;
                } else {
                    track.locked = value;
                }
                return {};
            }
            if (key == "clip_ids") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be an array");
                }
                auto ids_res = parse_id_array<AudioClipId>(object_reader, key);
                if (!ids_res.ok()) {
                    return ids_res.error();
                }
                track.clip_ids = std::move(ids_res.value());
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        return {};
    };

    auto parse_clip_object = [&](JsonReader& reader, AudioClipObject& clip) -> Result<void> {
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "id" || key == "session_id" || key == "track_id" ||
                key == "primary_media_reference_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                if (key == "id") {
                    auto id_res = parse_typed_id_text<AudioClipId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    clip.id = id_res.value();
                } else if (key == "session_id") {
                    auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    clip.session_id = id_res.value();
                } else if (key == "track_id") {
                    auto id_res = parse_typed_id_text<AudioTrackId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    clip.track_id = id_res.value();
                } else {
                    auto id_res =
                        parse_typed_id_text<AudioMediaReferenceId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    clip.primary_media_reference_id = id_res.value();
                }
                return {};
            }
            if (key == "timeline_binding") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_timeline_binding_object(object_reader, clip.timeline_binding);
            }
            if (key == "lifecycle") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_lifecycle_object(object_reader, clip.lifecycle);
            }
            if (key == "name") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                clip.name = std::string(object_reader.string_value());
                return {};
            }
            if (key == "timeline_start_samples" || key == "duration_samples") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                if (key == "timeline_start_samples") {
                    clip.timeline_start_samples = object_reader.integer_value();
                } else {
                    clip.duration_samples = object_reader.integer_value();
                }
                return {};
            }
            if (key == "locked_to_picture") {
                if (token != Token::Bool) {
                    return snapshot_field_error(key, "must be a boolean");
                }
                clip.locked_to_picture = object_reader.bool_value();
                return {};
            }
            if (key == "media_reference_ids") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be an array");
                }
                auto ids_res = parse_id_array<AudioMediaReferenceId>(object_reader, key);
                if (!ids_res.ok()) {
                    return ids_res.error();
                }
                clip.media_reference_ids = std::move(ids_res.value());
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        return {};
    };

    auto parse_media_source_object = [&](JsonReader& reader, AudioMediaSource& source) -> Result<void> {
        bool saw_channel_layout = false;
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "id" || key == "project_id" || key == "project_asset_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                if (key == "id") {
                    auto id_res = parse_typed_id_text<AudioMediaSourceId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    source.id = id_res.value();
                } else if (key == "project_id") {
                    auto id_res = parse_typed_id_text<ProjectId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    source.project_id = id_res.value();
                } else {
                    auto id_res = parse_stable_id_text(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    source.project_asset_id = id_res.value();
                }
                return {};
            }
            if (key == "lifecycle") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_lifecycle_object(object_reader, source.lifecycle);
            }
            if (key == "display_name" || key == "source_path" || key == "conformed_path" ||
                key == "checksum" || key == "codec") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                if (key == "display_name") {
                    source.display_name = std::string(object_reader.string_value());
                } else if (key == "source_path") {
                    source.source_path = std::string(object_reader.string_value());
                } else if (key == "conformed_path") {
                    source.conformed_path = std::string(object_reader.string_value());
                } else if (key == "checksum") {
                    source.checksum = std::string(object_reader.string_value());
                } else {
                    source.codec = std::string(object_reader.string_value());
                }
                return {};
            }
            if (key == "origin") {
                auto origin_res = parse_enum_token<AudioMediaOrigin>(token, object_reader, key);
                if (!origin_res.ok()) {
                    return origin_res.error();
                }
                source.origin = origin_res.value();
                return {};
            }
            if (key == "sample_rate" || key == "channel_count" || key == "total_samples" ||
                key == "imported_at_us") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                if (key == "sample_rate") {
                    source.sample_rate = static_cast<i32>(object_reader.integer_value());
                } else if (key == "channel_count") {
                    source.channel_count = static_cast<i32>(object_reader.integer_value());
                } else if (key == "total_samples") {
                    source.total_samples = object_reader.integer_value();
                } else {
                    source.imported_at_us = object_reader.integer_value();
                }
                return {};
            }
            if (key == "sample_format") {
                auto format_res = parse_enum_token<SampleFormat>(token, object_reader, key);
                if (!format_res.ok()) {
                    return format_res.error();
                }
                source.sample_format = format_res.value();
                return {};
            }
            if (key == "channel_layout") {
                auto layout_res = parse_enum_token<AudioChannelLayout>(token, object_reader, key);
                if (!layout_res.ok()) {
                    return layout_res.error();
                }
                source.channel_layout = layout_res.value();
                saw_channel_layout = true;
                return {};
            }
            if (key == "reference_ids") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be an array");
                }
                auto ids_res = parse_id_array<AudioMediaReferenceId>(object_reader, key);
                if (!ids_res.ok()) {
                    return ids_res.error();
                }
                source.reference_ids = std::move(ids_res.value());
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        if (!saw_channel_layout) {
            source.channel_layout = infer_channel_layout(source.channel_count);
        }
        return {};
    };

    auto parse_media_reference_object =
        [&](JsonReader& reader, AudioMediaReference& reference) -> Result<void> {
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "id" || key == "project_id" || key == "session_id" || key == "track_id" ||
                key == "clip_id" || key == "media_source_id" || key == "media_source_version_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                if (key == "id") {
                    auto id_res =
                        parse_typed_id_text<AudioMediaReferenceId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.id = id_res.value();
                } else if (key == "project_id") {
                    auto id_res = parse_typed_id_text<ProjectId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.project_id = id_res.value();
                } else if (key == "session_id") {
                    auto id_res = parse_typed_id_text<AudioSessionId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.session_id = id_res.value();
                } else if (key == "track_id") {
                    auto id_res = parse_typed_id_text<AudioTrackId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.track_id = id_res.value();
                } else if (key == "clip_id") {
                    auto id_res = parse_typed_id_text<AudioClipId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.clip_id = id_res.value();
                } else if (key == "media_source_version_id") {
                    auto id_res =
                        parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.media_source_version_id = id_res.value();
                } else {
                    auto id_res =
                        parse_typed_id_text<AudioMediaSourceId>(object_reader.string_value(), key);
                    if (!id_res.ok()) {
                        return id_res.error();
                    }
                    reference.media_source_id = id_res.value();
                }
                return {};
            }
            if (key == "lifecycle") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_lifecycle_object(object_reader, reference.lifecycle);
            }
            if (key == "timeline_binding") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_timeline_binding_object(object_reader, reference.timeline_binding);
            }
            if (key == "role") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                reference.role = std::string(object_reader.string_value());
                return {};
            }
            if (key == "source_in_samples" || key == "source_duration_samples") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                if (key == "source_in_samples") {
                    reference.source_in_samples = object_reader.integer_value();
                } else {
                    reference.source_duration_samples = object_reader.integer_value();
                }
                return {};
            }
            if (key == "rate_scalar") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                reference.rate_scalar = object_reader.number_value();
                return {};
            }
            if (key == "preserve_pitch") {
                if (token != Token::Bool) {
                    return snapshot_field_error(key, "must be a boolean");
                }
                reference.preserve_pitch = object_reader.bool_value();
                return {};
            }
            return skip_value_if_needed(object_reader, token);
        }));
        return {};
    };

    struct ParsedVersionRecord {
        AudioVersionNode version;
        bool has_project_snapshot = false;
        bool has_session_snapshot = false;
        bool has_track_snapshot = false;
        bool has_clip_snapshot = false;
        bool has_media_source_snapshot = false;
        bool has_media_reference_snapshot = false;
        AudioProjectVersionSnapshot project_snapshot;
        AudioSessionVersionSnapshot session_snapshot;
        AudioTrackVersionSnapshot track_snapshot;
        AudioClipVersionSnapshot clip_snapshot;
        AudioMediaSourceVersionSnapshot media_source_snapshot;
        AudioMediaReferenceVersionSnapshot media_reference_snapshot;
    };

    auto parse_version_object = [&](JsonReader& reader, ParsedVersionRecord& record) -> Result<void> {
        HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& object_reader) -> Result<void> {
            const Token token = object_reader.next();
            if (key == "id" || key == "parent_id") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string identifier");
                }
                auto id_res = parse_typed_id_text<AudioVersionId>(object_reader.string_value(), key);
                if (!id_res.ok()) {
                    return id_res.error();
                }
                if (key == "id") {
                    record.version.id = id_res.value();
                } else {
                    record.version.parent_id = id_res.value();
                }
                return {};
            }
            if (key == "subject") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                return parse_object_handle_object(object_reader, record.version.subject);
            }
            if (key == "label" || key == "branch_name" || key == "author" || key == "note") {
                if (token != Token::String) {
                    return snapshot_field_error(key, "must be a string");
                }
                if (key == "label") {
                    record.version.label = std::string(object_reader.string_value());
                } else if (key == "branch_name") {
                    record.version.branch_name = std::string(object_reader.string_value());
                } else if (key == "author") {
                    record.version.author = std::string(object_reader.string_value());
                } else {
                    record.version.note = std::string(object_reader.string_value());
                }
                return {};
            }
            if (key == "approval_state") {
                auto state_res = parse_enum_token<AudioApprovalState>(token, object_reader, key);
                if (!state_res.ok()) {
                    return state_res.error();
                }
                record.version.approval_state = state_res.value();
                return {};
            }
            if (key == "delivery_state") {
                auto state_res = parse_enum_token<AudioDeliveryState>(token, object_reader, key);
                if (!state_res.ok()) {
                    return state_res.error();
                }
                record.version.delivery_state = state_res.value();
                return {};
            }
            if (key == "created_at_us" || key == "updated_at_us") {
                if (token != Token::Number) {
                    return snapshot_field_error(key, "must be a number");
                }
                if (key == "created_at_us") {
                    record.version.created_at_us = object_reader.integer_value();
                } else {
                    record.version.updated_at_us = object_reader.integer_value();
                }
                return {};
            }
            if (key == "child_ids") {
                if (token != Token::ArrayBegin) {
                    return snapshot_field_error(key, "must be an array");
                }
                auto ids_res = parse_id_array<AudioVersionId>(object_reader, key);
                if (!ids_res.ok()) {
                    return ids_res.error();
                }
                record.version.child_ids = std::move(ids_res.value());
                return {};
            }
            if (key == "project_snapshot" || key == "session_snapshot" || key == "track_snapshot" ||
                key == "clip_snapshot" || key == "media_source_snapshot" ||
                key == "media_reference_snapshot") {
                if (token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must be an object");
                }
                if (key == "project_snapshot") {
                    record.has_project_snapshot = true;
                    return parse_project_version_snapshot_object(object_reader, record.project_snapshot);
                }
                if (key == "session_snapshot") {
                    record.has_session_snapshot = true;
                    return parse_session_version_snapshot_object(object_reader, record.session_snapshot);
                }
                if (key == "track_snapshot") {
                    record.has_track_snapshot = true;
                    return parse_track_version_snapshot_object(object_reader, record.track_snapshot);
                }
                if (key == "clip_snapshot") {
                    record.has_clip_snapshot = true;
                    return parse_clip_version_snapshot_object(object_reader, record.clip_snapshot);
                }
                if (key == "media_source_snapshot") {
                    record.has_media_source_snapshot = true;
                    return parse_media_source_version_snapshot_object(object_reader,
                                                                     record.media_source_snapshot);
                }
                record.has_media_reference_snapshot = true;
                return parse_media_reference_version_snapshot_object(object_reader,
                                                                    record.media_reference_snapshot);
            }
            return skip_value_if_needed(object_reader, token);
        }));
        return {};
    };

    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return snapshot_parse_error("expected a top-level JSON object");
    }

    bool saw_schema = false;
    bool saw_project = false;
    i64 snapshot_version = 0;
    HOLA_TRY(read_object_fields(reader, [&](std::string_view key, JsonReader& root_reader) -> Result<void> {
        const Token token = root_reader.next();
        if (key == "schema") {
            if (token != Token::String) {
                return snapshot_field_error(key, "must be a string");
            }
            if (root_reader.string_value() != "hola.audio.project_database") {
                return snapshot_field_error(key, "has an unsupported schema");
            }
            saw_schema = true;
            return {};
        }
        if (key == "version") {
            if (token != Token::Number) {
                return snapshot_field_error(key, "must be a number");
            }
            snapshot_version = root_reader.integer_value();
            return {};
        }
        if (key == "project") {
            if (token != Token::ObjectBegin) {
                return snapshot_field_error(key, "must be an object");
            }
            saw_project = true;
            return parse_project_object(root_reader, project_);
        }
        if (key == "sessions") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                AudioSessionObject session;
                HOLA_TRY(parse_session_object(array_reader, session));
                const AudioSessionId session_id = session.id;
                if (!sessions_.emplace(session_id, std::move(session)).second) {
                    return snapshot_field_error(key, "contains duplicate session identifiers");
                }
                return {};
            });
        }
        if (key == "tracks") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                AudioTrackObject track;
                HOLA_TRY(parse_track_object(array_reader, track));
                const AudioTrackId track_id = track.id;
                if (!tracks_.emplace(track_id, std::move(track)).second) {
                    return snapshot_field_error(key, "contains duplicate track identifiers");
                }
                return {};
            });
        }
        if (key == "clips") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                AudioClipObject clip;
                HOLA_TRY(parse_clip_object(array_reader, clip));
                const AudioClipId clip_id = clip.id;
                if (!clips_.emplace(clip_id, std::move(clip)).second) {
                    return snapshot_field_error(key, "contains duplicate clip identifiers");
                }
                return {};
            });
        }
        if (key == "media_sources") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                AudioMediaSource source;
                HOLA_TRY(parse_media_source_object(array_reader, source));
                const AudioMediaSourceId source_id = source.id;
                if (!media_sources_.emplace(source_id, std::move(source)).second) {
                    return snapshot_field_error(key, "contains duplicate media source identifiers");
                }
                return {};
            });
        }
        if (key == "media_references") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                AudioMediaReference reference;
                HOLA_TRY(parse_media_reference_object(array_reader, reference));
                const AudioMediaReferenceId reference_id = reference.id;
                if (!media_references_.emplace(reference_id, std::move(reference)).second) {
                    return snapshot_field_error(key, "contains duplicate media reference identifiers");
                }
                return {};
            });
        }
        if (key == "versions") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                ParsedVersionRecord record;
                HOLA_TRY(parse_version_object(array_reader, record));
                const AudioVersionId version_id = record.version.id;
                version_order_.push_back(version_id);
                if (!versions_.emplace(version_id, std::move(record.version)).second) {
                    return Status::parse_error("Audio snapshot version array contains a duplicate id: " +
                                                   version_id.to_string(),
                                               std::string(kSnapshotDomain));
                }
                if (record.has_project_snapshot) {
                    project_version_snapshots_.emplace(version_id, std::move(record.project_snapshot));
                }
                if (record.has_session_snapshot) {
                    session_version_snapshots_.emplace(version_id, std::move(record.session_snapshot));
                }
                if (record.has_track_snapshot) {
                    track_version_snapshots_.emplace(version_id, std::move(record.track_snapshot));
                }
                if (record.has_clip_snapshot) {
                    clip_version_snapshots_.emplace(version_id, std::move(record.clip_snapshot));
                }
                if (record.has_media_source_snapshot) {
                    media_source_version_snapshots_.emplace(version_id,
                                                           std::move(record.media_source_snapshot));
                }
                if (record.has_media_reference_snapshot) {
                    media_reference_version_snapshots_.emplace(
                        version_id,
                        std::move(record.media_reference_snapshot));
                }
                return {};
            });
        }
        if (key == "export_manifests") {
            if (token != Token::ArrayBegin) {
                return snapshot_field_error(key, "must be an array");
            }
            return read_array_items(root_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return snapshot_field_error(key, "must contain objects");
                }
                AudioExportManifest manifest;
                HOLA_TRY(parse_export_manifest_object(array_reader, manifest));
                if (!export_manifests_.emplace(manifest.request.id, std::move(manifest)).second) {
                    return snapshot_field_error(key, "contains duplicate export identifiers");
                }
                return {};
            });
        }
        return skip_value_if_needed(root_reader, token);
    }));

    if (!saw_schema) {
        return snapshot_parse_error("audio snapshot schema field is required");
    }
    if (!saw_project) {
        return snapshot_parse_error("audio snapshot project object is required");
    }
    if (snapshot_version <= 0 || snapshot_version > kSnapshotVersion) {
        return snapshot_parse_error("audio snapshot version is unsupported");
    }

    synchronize_project_references();
    if (snapshot_version < 6) {
        upgrade_legacy_media_reference_bindings();
        upgrade_legacy_media_reference_snapshot_links();
    }
    if (snapshot_version < 9) {
        upgrade_legacy_media_reference_source_versions();
    }
    rebuild_indexes();
    if (snapshot_version < 4) {
        HOLA_TRY(rebuild_version_snapshots_from_live_state());
    }
    if (snapshot_version < 7) {
        const std::string fallback_project_name = project_.name.empty() ? "Audio Project" : project_.name;
        for (auto& [version_id, project_snapshot] : project_version_snapshots_) {
            (void)version_id;
            if (project_snapshot.name.empty()) {
                project_snapshot.name = fallback_project_name;
            }
        }
    }
    if (snapshot_version < 8) {
        for (auto& [version_id, project_snapshot] : project_version_snapshots_) {
            (void)version_id;
            project_snapshot.owner = project_.owner;
            project_snapshot.notes = project_.notes;
            project_snapshot.governance = project_.governance;
        }
        for (auto& [version_id, session_snapshot] : session_version_snapshots_) {
            const auto* version = find_version(version_id);
            if (version == nullptr || version->subject.kind != AudioProjectObjectKind::Session) {
                continue;
            }
            const auto* session = find_session(AudioSessionId(version->subject.id));
            if (session == nullptr) {
                continue;
            }
            session_snapshot.owner = session->owner;
            session_snapshot.notes = session->notes;
        }
    }
    if (!export_manifests_.empty()) {
        std::vector<AudioExportManifest> restored_manifests;
        restored_manifests.reserve(export_manifests_.size());
        for (const auto export_id : export_manifest_ids()) {
            const auto manifest_it = export_manifests_.find(export_id);
            if (manifest_it != export_manifests_.end()) {
                restored_manifests.push_back(manifest_it->second);
            }
        }

        export_manifests_.clear();
        for (const auto& restored_manifest : restored_manifests) {
            HOLA_TRY(validate_export_manifest_membership(restored_manifest));
            auto canonical_manifest_res = build_export_manifest(restored_manifest.request);
            if (!canonical_manifest_res.ok()) {
                return canonical_manifest_res.error();
            }

            const AudioExportManifest canonical_manifest = canonical_manifest_res.value();
            const auto manifest_it = export_manifests_.find(restored_manifest.request.id);
            if (manifest_it == export_manifests_.end()) {
                return Status::failed_precondition(
                    "Audio export manifest registry replay did not restore the requested export id",
                    "audio_project_database");
            }

            manifest_it->second = restored_manifest;
            manifest_it->second.database_id = canonical_manifest.database_id;
            manifest_it->second.request.project_version_id =
                canonical_manifest.request.project_version_id;
            manifest_it->second.project_version_id = canonical_manifest.project_version_id;
            manifest_it->second.project_name = canonical_manifest.project_name;
            manifest_it->second.track_ids = canonical_manifest.track_ids;
            manifest_it->second.track_version_ids = canonical_manifest.track_version_ids;
            manifest_it->second.clip_ids = canonical_manifest.clip_ids;
            manifest_it->second.clip_version_ids = canonical_manifest.clip_version_ids;
            manifest_it->second.media_reference_ids = canonical_manifest.media_reference_ids;
            manifest_it->second.media_reference_version_ids =
                canonical_manifest.media_reference_version_ids;
            manifest_it->second.media_source_ids = canonical_manifest.media_source_ids;
            manifest_it->second.media_source_version_ids = canonical_manifest.media_source_version_ids;
        }
    }
    return validate();
}

Result<AudioExportManifest> AudioProjectDatabase::build_export_manifest(
    const AudioExportRequest& request) const {
    HOLA_TRY(validate());
    if (project_.governance.require_formal_object_export &&
        request.policy != AudioTransferPolicy::FormalObjectsOnly) {
        return Status::failed_precondition("Audio export must use formal objects only",
                                           "audio_project_database");
    }
    if (request.destination_path.empty()) {
        return Status::invalid_argument("Audio export destination path is required",
                                        "audio_project_database");
    }
    if (request.container.empty()) {
        return Status::invalid_argument("Audio export container is required",
                                        "audio_project_database");
    }
    const auto* session = find_session(request.session_id);
    if (session == nullptr) {
        return Status::not_found("Audio export session was not found", "audio_project_database");
    }

    auto session_ref_res = make_identity_ref({AudioProjectObjectKind::Session, session->id.raw()},
                                             request.version_id,
                                             true);
    if (!session_ref_res.ok()) {
        return session_ref_res.error();
    }
    const AudioIdentityRef session_identity = session_ref_res.value();
    auto project_version_res = resolve_project_version_for_session(session->id,
                                                                   session_identity.version_id,
                                                                   request.project_version_id);
    if (!project_version_res.ok()) {
        return project_version_res.error();
    }
    auto session_snapshot_res = session_version_snapshot(session->id, session_identity.version_id);
    if (!session_snapshot_res.ok()) {
        return session_snapshot_res.error();
    }
    const AudioSessionVersionSnapshot session_snapshot = session_snapshot_res.value();

    AudioExportRequest normalized_request = request;
    normalized_request.version_id = session_identity.version_id;
    normalized_request.project_version_id = project_version_res.value();
    auto project_ref_res =
        make_identity_ref({AudioProjectObjectKind::Project, project_.project_id.raw()},
                          normalized_request.project_version_id,
                          true);
    if (!project_ref_res.ok()) {
        return project_ref_res.error();
    }

    const AudioExportManifest* semantic_match = nullptr;
    for (const auto export_id : export_manifest_ids()) {
        const auto existing_manifest = export_manifests_.find(export_id);
        if (existing_manifest != export_manifests_.end() &&
            same_export_request_semantics(normalized_request,
                                          existing_manifest->second.request)) {
            semantic_match = &existing_manifest->second;
            break;
        }
    }

    if (!normalized_request.id.is_nil()) {
        const auto existing_manifest = export_manifests_.find(normalized_request.id);
        if (existing_manifest != export_manifests_.end()) {
            if (!same_export_request(normalized_request, existing_manifest->second.request)) {
                return Status::failed_precondition(
                    "Audio export id does not match the registered formal export request",
                    "audio_project_database");
            }
            return existing_manifest->second;
        }
        if (semantic_match != nullptr) {
            return Status::failed_precondition(
                "Audio export request semantics are already registered with a different export id",
                "audio_project_database");
        }
    } else if (semantic_match != nullptr) {
        return *semantic_match;
    }

    AudioExportManifest manifest;
    manifest.request = normalized_request;
    if (manifest.request.id.is_nil()) {
        manifest.request.id = AudioExportId::generate();
    }
    manifest.database_id = project_.database_id;
    manifest.project_id = project_.project_id;
    manifest.project_version_id = normalized_request.project_version_id;
    manifest.project_name = project_ref_res.value().display_name;
    manifest.session_id = session->id;
    manifest.session_version_id = session_identity.version_id;
    manifest.session_format.sample_rate = session_snapshot.settings.sample_rate;
    manifest.session_format.channel_count = session_snapshot.settings.channel_count;
    manifest.session_format.sample_format = session_snapshot.settings.sample_format;
    manifest.session_format.channel_layout = session_snapshot.settings.channel_layout;
    manifest.session_time_context.sample_rate = session_snapshot.settings.sample_rate;
    manifest.session_time_context.frame_rate = session_snapshot.settings.frame_rate;
    manifest.session_time_context.session_start_sample = session_snapshot.settings.start_sample;
    HOLA_TRY(validate_audio_format(manifest.session_format));
    HOLA_TRY(validate_audio_time_context(manifest.session_time_context));
    manifest.approval_state = session_identity.approval_state;
    manifest.delivery_state = session_identity.delivery_state;
    manifest.generated_at_us = now_utc_us();
    manifest.track_ids.reserve(session_snapshot.tracks.size());
    manifest.track_version_ids.reserve(session_snapshot.tracks.size());

    std::unordered_set<AudioMediaReferenceId, TypedIdHash<AudioMediaReferenceIdTag>> seen_refs;
    std::unordered_set<MediaSourceVersionKey, MediaSourceVersionKeyHash> seen_sources;
    for (const auto& track_link : session_snapshot.tracks) {
        const AudioTrackId track_id(track_link.object.id);
        auto track_ref_res =
            make_identity_ref({AudioProjectObjectKind::Track, track_id.raw()}, track_link.version_id, true);
        if (!track_ref_res.ok()) {
            return track_ref_res.error();
        }
        manifest.track_ids.push_back(track_id);
        manifest.track_version_ids.push_back(track_ref_res.value().version_id);
        auto track_snapshot_res = track_version_snapshot(track_id, track_link.version_id);
        if (!track_snapshot_res.ok()) {
            return track_snapshot_res.error();
        }
        for (const auto& clip_link : track_snapshot_res.value().clips) {
            const AudioClipId clip_id(clip_link.object.id);
            auto clip_ref_res =
                make_identity_ref({AudioProjectObjectKind::Clip, clip_id.raw()}, clip_link.version_id, true);
            if (!clip_ref_res.ok()) {
                return clip_ref_res.error();
            }
            manifest.clip_ids.push_back(clip_id);
            manifest.clip_version_ids.push_back(clip_ref_res.value().version_id);
            auto clip_snapshot_res = clip_version_snapshot(clip_id, clip_link.version_id);
            if (!clip_snapshot_res.ok()) {
                return clip_snapshot_res.error();
            }
            for (const auto& ref_link : clip_snapshot_res.value().media_references) {
                const AudioMediaReferenceId ref_id(ref_link.object.id);
                if (!request.include_all_media_references &&
                    clip_snapshot_res.value().primary_media_reference.is_valid() &&
                    ref_id.raw() != clip_snapshot_res.value().primary_media_reference.object.id) {
                    continue;
                }
                if (seen_refs.insert(ref_id).second) {
                    auto ref_identity_res = make_identity_ref(
                        {AudioProjectObjectKind::MediaReference, ref_id.raw()}, ref_link.version_id, true);
                    if (!ref_identity_res.ok()) {
                        return ref_identity_res.error();
                    }
                    manifest.media_reference_ids.push_back(ref_id);
                    manifest.media_reference_version_ids.push_back(ref_identity_res.value().version_id);
                }
                auto reference_snapshot_res =
                    media_reference_version_snapshot(ref_id, ref_link.version_id);
                if (!reference_snapshot_res.ok()) {
                    return reference_snapshot_res.error();
                }
                const auto& source_link = reference_snapshot_res.value().media_source;
                const AudioMediaSourceId source_id(source_link.object.id);
                const MediaSourceVersionKey source_key{source_id, source_link.version_id};
                if (seen_sources.insert(source_key).second) {
                    auto source_identity_res = make_identity_ref(
                        {AudioProjectObjectKind::MediaSource, source_id.raw()},
                        source_link.version_id,
                        true);
                    if (!source_identity_res.ok()) {
                        return source_identity_res.error();
                    }
                    manifest.media_source_ids.push_back(source_id);
                    manifest.media_source_version_ids.push_back(source_identity_res.value().version_id);
                }
            }
        }
    }
    HOLA_TRY(validate_export_manifest_shape(manifest));
    auto [manifest_it, inserted] = export_manifests_.emplace(manifest.request.id, manifest);
    if (!inserted) {
        if (!same_export_manifest(manifest_it->second, manifest)) {
            return Status::failed_precondition("Audio export id was already issued for a different manifest",
                                               "audio_project_database");
        }
    } else {
        manifest_it->second = std::move(manifest);
    }
    return manifest_it->second;
}

Result<AudioExportManifest> AudioProjectDatabase::validate_formal_export_manifest(
    const AudioExportManifest& manifest) const {
    HOLA_TRY(validate());
    HOLA_TRY(validate_export_manifest_shape(manifest));

    const auto manifest_it = export_manifests_.find(manifest.request.id);
    if (manifest_it == export_manifests_.end()) {
        return Status::failed_precondition("Audio export id is not registered in the formal project database",
                                           "audio_project_database");
    }
    if (!same_export_manifest(manifest, manifest_it->second)) {
        return Status::failed_precondition("Audio export manifest does not match the registered formal manifest",
                                           "audio_project_database");
    }
    HOLA_TRY(validate_export_manifest_membership(manifest_it->second));
    return manifest_it->second;
}

Result<AudioExportManifest> AudioProjectDatabase::validate_formal_export_manifest_file(
    std::string_view path_value) const {
    auto text_res = io::read_text_file(path_value);
    if (!text_res.ok()) {
        return text_res.error();
    }

    JsonReader reader(text_res.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Audio export manifest file must contain a top-level object",
                                   "audio_project_database");
    }

    AudioExportManifest manifest;
    HOLA_TRY(parse_export_manifest_object(reader, manifest));
    return validate_formal_export_manifest(manifest);
}

Result<AudioSessionDeliveryReadiness> AudioProjectDatabase::session_delivery_readiness(
    AudioSessionId id,
    AudioVersionId version_id,
    bool include_all_media_references) const {
    auto session_ref_res = session_ref(id, version_id);
    if (!session_ref_res.ok()) {
        return session_ref_res.error();
    }
    auto project_version_res =
        resolve_project_version_for_session(id, session_ref_res.value().version_id);
    if (!project_version_res.ok()) {
        return project_version_res.error();
    }
    return session_delivery_readiness_for_project(id,
                                                  session_ref_res.value().version_id,
                                                  project_version_res.value(),
                                                  include_all_media_references);
}

Result<AudioSessionDeliveryReadiness> AudioProjectDatabase::session_delivery_readiness_for_project(
    AudioSessionId id,
    AudioVersionId session_version_id,
    AudioVersionId project_version_id,
    bool include_all_media_references) const {
    auto graph_res = build_session_identity_graph_for_project(
        id, session_version_id, project_version_id, include_all_media_references);
    if (!graph_res.ok()) {
        return graph_res.error();
    }
    const AudioSessionIdentityGraph graph = std::move(graph_res).value();

    AudioSessionDeliveryReadiness readiness;
    readiness.project = graph.project;
    readiness.session = graph.session;
    readiness.project_version_id = graph.project.version_id;
    readiness.session_version_id = graph.session.version_id;
    readiness.policy = AudioTransferPolicy::FormalObjectsOnly;
    readiness.session_format = graph.session_format;
    readiness.session_time_context = graph.session_time_context;
    readiness.includes_all_media_references = graph.includes_all_media_references;

    if (project_.governance.require_approved_delivery) {
        append_delivery_blocker(readiness.blockers, graph.project);
        append_delivery_blocker(readiness.blockers, graph.session);
        for (const auto& track_node : graph.tracks) {
            append_delivery_blocker(readiness.blockers, track_node.track);
            for (const auto& clip_node : track_node.clips) {
                append_delivery_blocker(readiness.blockers, clip_node.clip);
                for (const auto& media_reference : clip_node.media_references) {
                    append_delivery_blocker(readiness.blockers, media_reference);
                }
            }
        }
        for (const auto& media_source : graph.media_sources) {
            append_delivery_blocker(readiness.blockers, media_source);
        }
    }

    readiness.export_ready = readiness.blockers.empty();
    HOLA_TRY(readiness.validate());
    return readiness;
}

Result<void> AudioProjectDatabase::export_manifest_to_file(const AudioExportRequest& request,
                                                           std::string_view path_value) const {
    auto manifest_res = build_export_manifest(request);
    if (!manifest_res.ok()) {
        return manifest_res.error();
    }
    auto official_manifest_res = validate_formal_export_manifest(manifest_res.value());
    if (!official_manifest_res.ok()) {
        return official_manifest_res.error();
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema", kExportManifestSchema);
    writer.write("version", kExportManifestSchemaVersion);
    write_export_manifest_payload(writer, official_manifest_res.value());
    writer.end_object();

    std::string normalized = path::normalize(path_value);
    std::string parent_dir(path::parent(normalized));
    if (!parent_dir.empty()) {
        HOLA_TRY(path::create_directories(parent_dir));
    }
    return io::write_text_file(normalized, writer.to_string());
}

void AudioProjectDatabase::rebuild_indexes() {
    timeline_bindings_.clear();
    project_asset_sources_.clear();
    synchronize_project_references();
    for (const auto& [session_id, session] : sessions_) {
        (void)session_id;
        if (session.timeline_binding.is_valid()) {
            timeline_bindings_[session.timeline_binding.timeline_object_id] =
                {AudioProjectObjectKind::Session, session.id.raw()};
        }
    }
    for (const auto& [track_id, track] : tracks_) {
        (void)track_id;
        if (track.timeline_binding.is_valid()) {
            timeline_bindings_[track.timeline_binding.timeline_object_id] =
                {AudioProjectObjectKind::Track, track.id.raw()};
        }
    }
    for (const auto& [clip_id, clip] : clips_) {
        (void)clip_id;
        if (clip.timeline_binding.is_valid()) {
            timeline_bindings_[clip.timeline_binding.timeline_object_id] =
                {AudioProjectObjectKind::Clip, clip.id.raw()};
        }
    }
    for (const auto& [reference_id, reference] : media_references_) {
        (void)reference_id;
        if (reference.timeline_binding.is_valid()) {
            timeline_bindings_[reference.timeline_binding.timeline_object_id] =
                {AudioProjectObjectKind::MediaReference, reference.id.raw()};
        }
    }
    for (const auto& [source_id, source] : media_sources_) {
        (void)source_id;
        if (!source.project_asset_id.is_nil()) {
            project_asset_sources_[source.project_asset_id] = source.id;
        }
    }
}

void AudioProjectDatabase::upgrade_legacy_media_reference_bindings() {
    for (auto& [reference_id, reference] : media_references_) {
        (void)reference_id;
        if (reference.timeline_binding.is_valid()) {
            continue;
        }
        reference.timeline_binding.timeline_kind = AudioTimelineObjectKind::MediaReference;
        reference.timeline_binding.timeline_object_id = StableId::generate();
    }
}

void AudioProjectDatabase::upgrade_legacy_media_reference_source_versions() {
    for (auto& [reference_id, reference] : media_references_) {
        (void)reference_id;
        if (!reference.media_source_version_id.is_nil()) {
            continue;
        }
        const auto snapshot_it = media_reference_version_snapshots_.find(reference.lifecycle.head_version_id);
        if (snapshot_it != media_reference_version_snapshots_.end() &&
            snapshot_it->second.media_source.object.kind == AudioProjectObjectKind::MediaSource &&
            snapshot_it->second.media_source.object.id == reference.media_source_id.raw() &&
            !snapshot_it->second.media_source.version_id.is_nil()) {
            reference.media_source_version_id = snapshot_it->second.media_source.version_id;
            continue;
        }
        const auto* source = find_media_source(reference.media_source_id);
        if (source != nullptr) {
            reference.media_source_version_id = source->lifecycle.head_version_id;
        }
    }
}

void AudioProjectDatabase::upgrade_legacy_media_reference_snapshot_links() {
    const auto patch_link = [&](AudioVersionedObjectLink& link) {
        if (link.object.kind != AudioProjectObjectKind::MediaReference || link.timeline_binding.is_valid()) {
            return;
        }
        link.timeline_binding = timeline_binding_for(link.object);
    };

    for (auto& [version_id, clip_snapshot] : clip_version_snapshots_) {
        (void)version_id;
        patch_link(clip_snapshot.primary_media_reference);
        for (auto& link : clip_snapshot.media_references) {
            patch_link(link);
        }
    }

    for (auto& [version_id, media_source_snapshot] : media_source_version_snapshots_) {
        (void)version_id;
        for (auto& link : media_source_snapshot.references) {
            patch_link(link);
        }
    }
}

} // namespace hola::audio
