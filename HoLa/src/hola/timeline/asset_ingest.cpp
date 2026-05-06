#include "hola/timeline/asset_ingest.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <string_view>
#include <unordered_set>

namespace hola::timeline {

std::vector<std::string> canonicalize_collection_tags(std::vector<std::string> tags) {
    tags.erase(std::remove_if(tags.begin(),
                              tags.end(),
                              [](const std::string& tag) { return tag.empty(); }),
               tags.end());
    std::sort(tags.begin(), tags.end());
    tags.erase(std::unique(tags.begin(), tags.end()), tags.end());
    return tags;
}

std::string canonical_tag_collection_key(const std::vector<std::string>& tags) {
    std::string joined;
    for (const auto& tag : tags) {
        if (tag.empty()) {
            continue;
        }
        if (!joined.empty()) {
            joined += ",";
        }
        joined += tag;
    }
    return joined;
}

namespace {

using TrackResolution = std::pair<::hola::TrackNode*, i32>;

Rational zero_time() {
    return Rational(0);
}

Rational frame_duration(const ::hola::Sequence& sequence) {
    const Rational fps = sequence.settings().frame_rate;
    if (fps.num() <= 0 || fps.den() <= 0) {
        return Rational(1, 24);
    }
    return Rational(fps.den(), fps.num());
}

bool is_sequence_item(const PlacementItem& item) {
    return item.content_kind == PlacementContentKind::NestedSequence;
}

bool content_uses_media_link(PlacementContentKind kind) {
    return kind != PlacementContentKind::NestedSequence;
}

TrackDomain natural_track_domain(PlacementContentKind kind) {
    switch (kind) {
    case PlacementContentKind::AudioClip:
        return TrackDomain::Audio;
    case PlacementContentKind::NestedSequence:
    case PlacementContentKind::VideoClip:
    default:
        return TrackDomain::Video;
    }
}

TrackDomain natural_track_domain(const PlacementItem& item) {
    return natural_track_domain(item.content_kind);
}

TrackDomain derive_track_domain(const BatchPlacementRequest& request,
                                const PlacementItem& item) {
    if (request.target.track_domain != TrackDomain::Auto) {
        return request.target.track_domain;
    }
    return natural_track_domain(item);
}

bool track_domain_matches_content(TrackDomain domain, PlacementContentKind kind) {
    return domain == natural_track_domain(kind);
}

Rational positive_duration_or_default(const PlacementItem& item,
                                      const ::hola::Sequence& sequence) {
    if (item.preferred_duration > zero_time()) {
        return item.preferred_duration;
    }
    if (item.source_out > item.source_in) {
        return item.source_out - item.source_in;
    }
    if (is_sequence_item(item) && item.nested_sequence
        && item.nested_sequence->duration() > zero_time()) {
        return item.nested_sequence->duration();
    }
    return frame_duration(sequence);
}

void push_issue(ValidationResult& result,
                ValidationSeverity severity,
                ValidationCode code,
                std::string field,
                std::string message) {
    result.issues.push_back({severity, code, std::move(field), std::move(message)});
    if (severity == ValidationSeverity::Error) {
        result.accepted = false;
    }
}

void append_nested_sequence_cycle_issue(ValidationResult& result,
                                        const PlacementItem& item,
                                        const ::hola::Sequence& parent_sequence) {
    if (!is_sequence_item(item) || !item.nested_sequence
        || !would_create_nested_sequence_cycle(parent_sequence, *item.nested_sequence)) {
        return;
    }

    const bool already_reported = std::any_of(result.issues.begin(),
                                              result.issues.end(),
                                              [](const ValidationIssue& issue) {
                                                  return issue.code
                                                      == ValidationCode::NestedSequenceCycle;
                                              });
    if (already_reported) {
        return;
    }

    const std::string message = item.nested_sequence->uid() == parent_sequence.uid()
        ? "Sequence cannot nest itself"
        : "Nested sequence would create a circular reference";
    push_issue(result,
               ValidationSeverity::Error,
               ValidationCode::NestedSequenceCycle,
               "nested_sequence",
               message);
}

i64 now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

bool path_exists(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::path(path), ec) && !ec;
}

std::string lane_prefix(TimelineLane lane) {
    return lane == TimelineLane::Candidate ? "Candidate" : "Adopted";
}

std::string_view strip_lane_prefix(std::string_view name) {
    constexpr std::string_view candidate_prefix = "Candidate ";
    constexpr std::string_view adopted_prefix = "Adopted ";
    if (name.starts_with(candidate_prefix)) {
        return name.substr(candidate_prefix.size());
    }
    if (name.starts_with(adopted_prefix)) {
        return name.substr(adopted_prefix.size());
    }
    return name;
}

bool has_lane_prefix(std::string_view name) {
    return strip_lane_prefix(name).size() != name.size();
}

enum class TrackLaneBinding : i32 {
    Unassigned = 0,
    Candidate,
    Adopted,
    Mixed,
};

std::string content_kind_token(PlacementContentKind kind) {
    switch (kind) {
    case PlacementContentKind::VideoClip:
        return "video";
    case PlacementContentKind::AudioClip:
        return "audio";
    case PlacementContentKind::NestedSequence:
        return "sequence";
    }
    return "clip";
}

std::string collection_kind_token(CollectionKind kind) {
    switch (kind) {
    case CollectionKind::Bin:
        return "bin";
    case CollectionKind::BinGroup:
        return "bin_group";
    case CollectionKind::CandidateSet:
        return "candidate_set";
    case CollectionKind::ShootingDay:
        return "shooting_day";
    case CollectionKind::CameraAngle:
        return "camera_angle";
    case CollectionKind::Character:
        return "character";
    case CollectionKind::VersionSet:
        return "version_set";
    case CollectionKind::TagSet:
        return "tag_set";
    case CollectionKind::ReviewRound:
        return "review_round";
    case CollectionKind::Reflux:
        return "reflux";
    }
    return "collection";
}

std::string join_tags(const std::vector<std::string>& tags) {
    std::string joined;
    for (size_t index = 0; index < tags.size(); ++index) {
        if (tags[index].empty()) {
            continue;
        }
        if (!joined.empty()) {
            joined += ",";
        }
        joined += tags[index];
    }
    return joined;
}

std::vector<std::string> split_tag_collection_key(std::string_view collection_key) {
    std::vector<std::string> tags;
    if (collection_key.empty()) {
        return tags;
    }

    size_t offset = 0;
    while (offset <= collection_key.size()) {
        const size_t separator = collection_key.find(',', offset);
        if (separator == std::string_view::npos) {
            tags.emplace_back(collection_key.substr(offset));
            break;
        }

        tags.emplace_back(collection_key.substr(offset, separator - offset));
        offset = separator + 1;
    }

    return tags;
}

std::string normalized_tag_set_collection_key(
    std::string_view collection_key,
    const std::vector<std::string>& tags) {
    std::vector<std::string> normalized_tags =
        canonicalize_collection_tags(tags);
    if (normalized_tags.empty()) {
        normalized_tags =
            canonicalize_collection_tags(split_tag_collection_key(collection_key));
    }
    return canonical_tag_collection_key(normalized_tags);
}

std::vector<std::string> normalized_query_tags(
    const CollectionReferenceQuery& query) {
    std::vector<std::string> tags = query.tags;
    if (!query.tag.empty()) {
        tags.push_back(query.tag);
    }
    return canonicalize_collection_tags(std::move(tags));
}

std::string normalized_query_collection_key(const CollectionReferenceQuery& query) {
    if (query.kind != CollectionKind::TagSet || query.collection_key.empty()) {
        const auto tags = normalized_query_tags(query);
        if (query.kind == CollectionKind::TagSet && query.collection_key.empty()
            && !tags.empty()) {
            return canonical_tag_collection_key(tags);
        }
        return query.collection_key;
    }
    return normalized_tag_set_collection_key(query.collection_key, {});
}

bool matches_query_tags(const std::vector<std::string>& source_tags,
                        const CollectionReferenceQuery& query) {
    const std::vector<std::string> query_tags = normalized_query_tags(query);
    if (query_tags.empty()) {
        return true;
    }

    const std::vector<std::string> normalized_source_tags =
        canonicalize_collection_tags(source_tags);
    return std::all_of(query_tags.begin(),
                       query_tags.end(),
                       [&](const std::string& tag) {
                           return std::find(normalized_source_tags.begin(),
                                            normalized_source_tags.end(),
                                            tag)
                               != normalized_source_tags.end();
                       });
}

u64 parse_sequence_reference_uid(std::string_view value,
                                 std::string_view prefix) {
    if (!value.starts_with(prefix)) {
        return 0;
    }

    value.remove_prefix(prefix.size());
    if (value.empty()) {
        return 0;
    }

    std::string token(value);
    char* end = nullptr;
    const auto parsed = std::strtoull(token.c_str(), &end, 10);
    if (end != token.c_str() + token.size()) {
        return 0;
    }
    return static_cast<u64>(parsed);
}

u64 referenced_sequence_uid(const PlacementItem& item) {
    if (item.nested_sequence) {
        return item.nested_sequence->uid();
    }

    const u64 source_path_uid =
        parse_sequence_reference_uid(item.identity.source_path, "sequence://");
    if (source_path_uid != 0) {
        return source_path_uid;
    }

    return parse_sequence_reference_uid(item.identity.asset_key, "sequence:");
}

std::string requested_name(const PlacementItem& item) {
    if (!item.identity.display_name.empty()) {
        return item.identity.display_name;
    }
    if (!item.identity.asset_key.empty()) {
        return item.identity.asset_key;
    }
    if (is_sequence_item(item) && item.nested_sequence) {
        return item.nested_sequence->name();
    }
    return "Clip";
}

bool clip_in_conflict_scope(const ::hola::ClipNode& clip,
                            TimelineLane lane,
                            bool keep_lane_separation) {
    if (!keep_lane_separation) {
        return true;
    }

    const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip);
    if (asset_clip) {
        return asset_clip->lane() == lane;
    }
    const auto* sequence_clip = dynamic_cast<const SequenceEntryClipNode*>(&clip);
    if (sequence_clip) {
        return sequence_clip->lane() == lane;
    }
    return true;
}

std::string build_ingress_route(const PlacementItem& item, TimelineLane lane) {
    std::string route = lane == TimelineLane::Candidate ? "candidate" : "adopted";
    route += "/";
    route += collection_kind_token(item.grouping.collection.kind);

    std::string collection_token;
    if (item.grouping.collection.kind == CollectionKind::Bin
        && !item.grouping.collection.source_bin_id.empty()) {
        collection_token = item.grouping.collection.source_bin_id;
    } else if (!item.grouping.collection.collection_key.empty()) {
        collection_token = item.grouping.collection.collection_key;
    } else if (!item.grouping.collection.label.empty()) {
        collection_token = item.grouping.collection.label;
    } else if (!item.grouping.collection.source_bin_id.empty()) {
        collection_token = item.grouping.collection.source_bin_id;
    } else if (!item.grouping.collection.collection_id.is_nil()) {
        collection_token = item.grouping.collection.collection_id.to_string();
    }

    if (!collection_token.empty()) {
        route += ":";
        route += collection_token;
    }

    if (item.grouping.collection.kind != CollectionKind::Bin
        && !item.grouping.collection.source_bin_id.empty()) {
        route += "/bin:";
        route += item.grouping.collection.source_bin_id;
    }

    if (!item.grouping.origin_group_id.empty()) {
        route += "/group:";
        route += item.grouping.origin_group_id;
    }
    if (!item.grouping.candidate_set_id.empty()) {
        route += "/candidate_set:";
        route += item.grouping.candidate_set_id;
    }
    if (!item.grouping.shooting_day_id.empty()) {
        route += "/day:";
        route += item.grouping.shooting_day_id;
    }
    if (!item.grouping.camera_angle_id.empty()) {
        route += "/camera:";
        route += item.grouping.camera_angle_id;
    }
    if (!item.grouping.character_id.empty()) {
        route += "/character:";
        route += item.grouping.character_id;
    }
    if (!item.grouping.version_id.empty()) {
        route += "/version:";
        route += item.grouping.version_id;
    }
    if (!item.grouping.review_round_id.empty()) {
        route += "/review:";
        route += item.grouping.review_round_id;
    }
    const std::string tag_list = join_tags(item.grouping.tags);
    if (!tag_list.empty()) {
        route += "/tags:";
        route += tag_list;
    }
    route += "/content:";
    route += content_kind_token(item.content_kind);
    if (item.is_reflux) {
        route += "/reflux";
    }
    return route;
}

Rational track_end(const ::hola::TrackNode& track) {
    Rational end = zero_time();
    for (const auto& clip : track.clips()) {
        if (clip->out_point() > end) {
            end = clip->out_point();
        }
    }
    return end;
}

std::shared_ptr<::hola::ClipNode> clone_clip_segment(const ::hola::ClipNode& clip,
                                                     const Rational& new_in,
                                                     const Rational& new_out,
                                                     const Rational& new_media_in);

void insert_range(::hola::TrackNode& track, const std::shared_ptr<::hola::ClipNode>& incoming) {
    const Rational insert_time = incoming->in_point();
    const Rational delta = incoming->duration();
    if (delta <= zero_time()) {
        track.add_clip(incoming);
        return;
    }

    std::vector<std::shared_ptr<::hola::ClipNode>> to_add;
    for (const auto& clip : track.clips()) {
        if (clip->in_point() >= insert_time) {
            clip->set_in_point(clip->in_point() + delta);
            clip->set_out_point(clip->out_point() + delta);
            continue;
        }

        if (clip->in_point() < insert_time && clip->out_point() > insert_time) {
            const Rational original_in = clip->in_point();
            const Rational original_out = clip->out_point();
            const Rational original_media_in = clip->media_in();

            clip->set_out_point(insert_time);

            auto right = clone_clip_segment(
                *clip,
                insert_time + delta,
                original_out + delta,
                original_media_in + (insert_time - original_in));
            if (right) {
                to_add.push_back(std::move(right));
            }
        }
    }

    for (auto& clip : to_add) {
        track.add_clip(clip);
    }
    track.add_clip(incoming);
}

std::shared_ptr<::hola::ClipNode> clone_clip_segment(const ::hola::ClipNode& clip,
                                                     const Rational& new_in,
                                                     const Rational& new_out,
                                                     const Rational& new_media_in) {
    auto clone = std::dynamic_pointer_cast<::hola::ClipNode>(clip.copy());
    if (!clone) {
        return nullptr;
    }
    clone->set_in_point(new_in);
    clone->set_out_point(new_out);
    clone->set_media_in(new_media_in);
    return clone;
}

void overwrite_range(::hola::TrackNode& track, const std::shared_ptr<::hola::ClipNode>& incoming) {
    const Rational ow_in = incoming->in_point();
    const Rational ow_out = incoming->out_point();

    std::vector<::hola::ClipNode*> to_remove;
    std::vector<std::shared_ptr<::hola::ClipNode>> to_add;

    struct ClipState {
        ::hola::ClipNode* clip = nullptr;
        Rational in;
        Rational out;
        Rational media_in;
    };
    std::vector<ClipState> overlaps;

    for (const auto& clip : track.clips()) {
        if (clip->in_point() >= ow_in && clip->out_point() <= ow_out) {
            to_remove.push_back(clip.get());
            continue;
        }
        if (clip->in_point() < ow_out && clip->out_point() > ow_in) {
            overlaps.push_back({clip.get(), clip->in_point(), clip->out_point(), clip->media_in()});
        }
    }

    for (auto* clip : to_remove) {
        track.remove_clip(clip);
    }

    for (const ClipState& state : overlaps) {
        bool clip_still_exists = false;
        for (const auto& existing : track.clips()) {
            if (existing.get() == state.clip) {
                clip_still_exists = true;
                break;
            }
        }
        if (!clip_still_exists) {
            continue;
        }

        if (state.in < ow_in && state.out > ow_out) {
            state.clip->set_out_point(ow_in);
            auto right = clone_clip_segment(*state.clip, ow_out, state.out,
                                            state.media_in + (ow_out - state.in));
            if (right) {
                to_add.push_back(std::move(right));
            }
            continue;
        }

        if (state.in < ow_in) {
            state.clip->set_out_point(ow_in);
            continue;
        }

        if (state.out > ow_out) {
            const Rational delta = ow_out - state.in;
            state.clip->set_media_in(state.media_in + delta);
            state.clip->set_in_point(ow_out);
        }
    }

    for (auto& clip : to_add) {
        track.add_clip(clip);
    }

    track.add_clip(incoming);
}

std::string asset_identity_key(const PlacementItem& item);
std::string asset_identity_key(const AssetEntryClipNode& clip);
std::string asset_identity_key(const SequenceEntryClipNode& clip);
std::string clip_identity_key(const ::hola::ClipNode& clip);
bool same_identity(const ::hola::ClipNode& clip, const PlacementItem& item);
bool matches_query(const AssetReferenceQuery& query, const AssetEntryClipNode& clip);
bool matches_collection_query(const CollectionReferenceQuery& query,
                              const AssetEntryClipNode& clip);
bool matches_collection_query(const CollectionReferenceQuery& query,
                              const PlacementLogEntry& entry);
bool matches_lane_scope(CollectionLaneScope scope, bool candidate, bool adopted);

struct ClipIngressInfo {
    StableId clip_id;
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    std::string source_path;
    std::string proxy_path;
    std::string resolved_media_path;
    Rational source_in;
    Rational source_out;
    Rational preferred_duration;
    CollectionRef collection;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string candidate_set_id;
    std::string candidate_set_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string sequence_version_id;
    std::string version_id;
    i32 version_order = 0;
    std::string review_round_id;
    std::vector<std::string> tags;
    std::string ingress_route;
    TimelineLane lane = TimelineLane::Adopted;
    bool used_proxy = false;
    bool offline_placeholder = false;
    bool candidate = false;
    bool adopted = false;
    bool is_reflux = false;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    TrackDomain track_domain = TrackDomain::Video;
    EditabilitySpec editability_spec;
    u64 source_sequence_uid = 0;
};

struct TrackIngressSnapshotEntry {
    StableId clip_id;
    ClipIngressInfo info;
    Rational timeline_in;
    Rational timeline_out;
    Rational media_in;
};

std::string asset_identity_key(const ClipIngressInfo& info);
bool matches_query(const AssetReferenceQuery& query, const ClipIngressInfo& info);
bool matches_collection_query(const CollectionReferenceQuery& query,
                              const ClipIngressInfo& info,
                              std::string_view sequence_version_id = {},
                              std::string_view review_round_id = {});
bool describe_clip(const ::hola::TrackNode& track,
                   const ::hola::ClipNode& clip,
                   ClipIngressInfo& info);
std::vector<TrackIngressSnapshotEntry> snapshot_track_ingress(
    const ::hola::TrackNode& track);
bool same_track_snapshot_geometry(const TrackIngressSnapshotEntry& lhs,
                                  const TrackIngressSnapshotEntry& rhs);
PlacementLogEntry make_track_impact_log(const BatchPlacementRequest& request,
                                        StableId batch_id,
                                        const ::hola::TrackNode& track,
                                        const TrackIngressSnapshotEntry& snapshot,
                                        PlacementMode mode,
                                        std::string action,
                                        std::string note);
std::vector<PlacementLogEntry> collect_track_impact_logs(
    const BatchPlacementRequest& request,
    StableId batch_id,
    const ::hola::TrackNode& track,
    const std::vector<TrackIngressSnapshotEntry>& before,
    const std::vector<TrackIngressSnapshotEntry>& after,
    const StableId& incoming_clip_id);
std::unique_ptr<::hola::Sequence> clone_sequence_state(const ::hola::Sequence& source);
Rational resolve_base_position(
    const BatchPlacementRequest& request,
    ::hola::TrackNode& track,
    const std::unordered_map<::hola::TrackNode*, Rational>& next_position_by_track);
struct MediaResolution;
Result<std::shared_ptr<::hola::ClipNode>> build_placement_clip(
    const PlacementItem& item,
    TimelineLane lane,
    TrackDomain track_domain,
    const std::string& resolved_name,
    const MediaResolution& media_resolution,
    const Rational& timeline_in,
    const Rational& duration);
void apply_placement_mode(::hola::TrackNode& track,
                          const std::shared_ptr<::hola::ClipNode>& clip,
                          PlacementMode mode);
ValidationCode track_resolution_issue_code(const Status& status);

template <typename Fn>
void for_each_clip(const ::hola::Sequence& sequence, Fn&& fn);

bool sequence_name_exists(const ::hola::Sequence& sequence,
                          std::string_view name,
                          TimelineLane lane,
                          bool keep_lane_separation);
bool track_name_exists(const ::hola::Sequence& sequence,
                       TrackDomain domain,
                       std::string_view name);
std::string resolve_track_name(const ::hola::Sequence& sequence,
                               TrackDomain domain,
                               std::string base_name);
std::string resolve_name(const BatchPlacementRequest& request, const PlacementItem& item,
                         const ::hola::Sequence& sequence, TimelineLane lane, bool& rejected);
TimelineLane derive_lane(const BatchPlacementRequest& request, const PlacementItem& item);
std::string derive_track_name(const BatchPlacementRequest& request, const PlacementItem& item,
                              TimelineLane lane,
                              TrackDomain track_domain);
TrackLaneBinding infer_track_lane_binding(const ::hola::TrackNode& track);
bool track_accepts_lane(const ::hola::TrackNode& track,
                        TimelineLane lane,
                        bool keep_lane_separation);
TrackResolution find_track_by_name(::hola::Sequence& sequence,
                                   TrackDomain domain,
                                   std::string_view name);
Result<TrackResolution> resolve_track(::hola::Sequence& sequence,
                                      const BatchPlacementRequest& request,
                                      const PlacementItem& item,
                                      TimelineLane lane);

struct MediaResolution {
    std::string resolved_path;
    bool used_proxy = false;
    bool offline_placeholder = false;
    std::vector<ValidationIssue> issues;
};

Result<MediaResolution> resolve_media_path(const BatchPlacementRequest& request,
                                           const PlacementItem& item,
                                           const ValidationResult& validation);
bool has_duplicate_asset_without_version(const ::hola::Sequence& sequence,
                                         const PlacementItem& item,
                                         TimelineLane lane,
                                         bool keep_lane_separation);

struct VersionPresence {
    bool same_version = false;
    i32 highest_version_order = std::numeric_limits<i32>::min();
};

VersionPresence sequence_version_presence(const ::hola::Sequence& sequence,
                                          const PlacementItem& item,
                                          TimelineLane lane,
                                          bool keep_lane_separation);
PlacementIssue make_skip_issue(size_t item_index, const PlacementItem& item,
                               ValidationCode code, std::string message);
Result<void> enforce_duplicate_policies(const BatchPlacementRequest& request,
                                        const PlacementItem& item,
                                        TimelineLane lane,
                                        const ::hola::Sequence& sequence);
bool has_error_issue(const ValidationResult& result);

} // namespace

AssetIngressValidator::AssetIngressValidator(AssetIngressValidationProfile profile)
    : profile_(profile) {}

void AssetIngressValidator::set_profile(AssetIngressValidationProfile profile) {
    profile_ = profile;
}

ValidationResult AssetIngressValidator::validate(
    const PlacementItem& item,
    const ::hola::Sequence& sequence) const {
    ValidationResult result;
    const bool requires_media_link = content_uses_media_link(item.content_kind);

    if (is_sequence_item(item) && !item.nested_sequence) {
        push_issue(result, ValidationSeverity::Error, ValidationCode::MissingSequenceSource,
                   "nested_sequence", "Nested sequence entry is missing its source sequence");
    }

    append_nested_sequence_cycle_issue(result, item, sequence);

    if (requires_media_link
        && item.identity.asset_id.is_nil()
        && item.identity.asset_key.empty()
        && item.identity.source_path.empty()
        && item.identity.proxy_path.empty()) {
        push_issue(result, ValidationSeverity::Error, ValidationCode::MissingIdentity,
                   "identity", "Timeline entry is missing asset identity");
    }

    if (requires_media_link
        && item.identity.source_path.empty() && item.identity.proxy_path.empty()) {
        push_issue(result, ValidationSeverity::Error, ValidationCode::MissingSourcePath,
                   "source_path", "Timeline entry is missing both source and proxy paths");
    }

    if (item.source_out < item.source_in) {
        push_issue(result, ValidationSeverity::Error, ValidationCode::InvalidSourceRange,
                   "source_range", "Source out point must be after source in point");
    }

    if (positive_duration_or_default(item, sequence) <= zero_time()) {
        push_issue(result, ValidationSeverity::Error, ValidationCode::InvalidDuration,
                   "duration", "Timeline entry has no positive duration");
    }

    if (!item.spec.allow_timeline_edit || !item.spec.editable
        || (profile_.reject_locked_items && item.spec.locked)) {
        result.editable = false;
        push_issue(result, ValidationSeverity::Error, ValidationCode::NotEditable,
                   "editability", "Timeline entry is not editable");
    }

    if (profile_.reject_candidate_adopted_mix && item.candidate_only && item.adopted) {
        push_issue(result, ValidationSeverity::Error,
                   ValidationCode::CandidateFormalConflict,
                   "lane", "Candidate and adopted flags cannot be enabled together");
    }

    if (item.is_reflux && profile_.require_spec_for_reflux
        && (item.spec.spec_name.empty() || item.spec.spec_revision.empty())) {
        push_issue(result, ValidationSeverity::Error, ValidationCode::SpecMismatch,
                   "spec", "Reflux object must provide spec name and revision before re-entry");
    }

    if (item.content_kind != PlacementContentKind::AudioClip
        && item.spec.width > 0 && item.spec.height > 0) {
        const bool raster_matches = item.spec.width == sequence.settings().width
            && item.spec.height == sequence.settings().height;
        if (!raster_matches && profile_.require_matching_raster) {
            push_issue(result, ValidationSeverity::Error, ValidationCode::SpecMismatch,
                       "raster", "Incoming raster does not match sequence raster");
        } else if (!raster_matches) {
            push_issue(result, ValidationSeverity::Warning, ValidationCode::SpecMismatch,
                       "raster", "Incoming raster differs from sequence raster");
        }
    }

    if (item.content_kind != PlacementContentKind::AudioClip
        && !item.spec.frame_rate.is_zero()) {
        const bool fps_matches = item.spec.frame_rate == sequence.settings().frame_rate;
        if (!fps_matches && profile_.require_matching_frame_rate) {
            push_issue(result, ValidationSeverity::Error, ValidationCode::SpecMismatch,
                       "frame_rate", "Incoming frame rate does not match sequence frame rate");
        } else if (!fps_matches) {
            push_issue(result, ValidationSeverity::Warning, ValidationCode::SpecMismatch,
                       "frame_rate", "Incoming frame rate differs from sequence frame rate");
        }
    }

    const bool source_exists = requires_media_link && path_exists(item.identity.source_path);
    const bool proxy_exists = requires_media_link && path_exists(item.identity.proxy_path);

    if (requires_media_link && !item.identity.source_path.empty() && !source_exists) {
        if (proxy_exists && profile_.prefer_proxy_when_source_missing) {
            result.prefer_proxy = true;
            push_issue(result, ValidationSeverity::Warning, ValidationCode::BrokenSourceLink,
                       "source_path", "Primary media is offline; proxy branch should be used");
        } else if (profile_.require_existing_media && !proxy_exists) {
            push_issue(result, ValidationSeverity::Error, ValidationCode::BrokenSourceLink,
                       "source_path", "Primary media is offline and no usable proxy exists");
        } else {
            push_issue(result, ValidationSeverity::Warning, ValidationCode::BrokenSourceLink,
                       "source_path", "Primary media is offline");
        }
    }

    if (requires_media_link && !item.identity.proxy_path.empty() && !proxy_exists) {
        if (profile_.require_existing_media && !source_exists) {
            push_issue(result, ValidationSeverity::Error, ValidationCode::BrokenProxyLink,
                       "proxy_path", "Proxy branch is offline and no usable source exists");
        } else {
            push_issue(result, ValidationSeverity::Warning, ValidationCode::BrokenProxyLink,
                       "proxy_path", "Proxy branch is offline");
        }
    }

    return result;
}

AssetEntryClipNode::AssetEntryClipNode() = default;

std::string AssetEntryClipNode::name() const {
    return ::hola::ClipNode::name();
}

::hola::NodePtr AssetEntryClipNode::copy() const {
    auto clone = std::make_shared<AssetEntryClipNode>();
    const std::string resolved_name = ::hola::ClipNode::name();
    clone->set_in_point(in_point());
    clone->set_out_point(out_point());
    clone->set_media_in(media_in());
    clone->set_media_path(media_path());
    clone->set_asset_identity({asset_id_, asset_key_, display_name_, source_path_, proxy_path_, checksum_});
    clone->set_grouping({collection_,
                         origin_group_id_,
                         origin_group_label_,
                         shooting_day_id_,
                         camera_angle_id_,
                         character_id_,
                         version_id_,
                         version_order_,
                         review_round_id_,
                         tags_,
                         candidate_set_id_,
                         candidate_set_label_});
    clone->set_sequence_version_id(sequence_version_id_);
    clone->set_editability_spec(editability_spec_);
    clone->set_content_kind(content_kind_);
    clone->set_track_domain(track_domain_);
    clone->set_label(resolved_name);
    clone->set_speed(speed());
    clone->set_lane(lane_);
    clone->set_candidate_only(candidate_only_);
    clone->set_adopted(adopted_);
    clone->set_reflux(is_reflux_);
    clone->set_used_proxy(used_proxy_);
    clone->set_offline_placeholder(offline_placeholder_);
    clone->set_resolved_media_path(resolved_media_path_);
    clone->set_ingress_route(ingress_route_);
    return clone;
}

void AssetEntryClipNode::set_asset_identity(const MaterialIdentity& identity) {
    asset_id_ = identity.asset_id;
    asset_key_ = identity.asset_key;
    display_name_ = identity.display_name;
    source_path_ = identity.source_path;
    proxy_path_ = identity.proxy_path;
    checksum_ = identity.checksum;
}

void AssetEntryClipNode::set_grouping(const MaterialGrouping& grouping) {
    collection_ = grouping.collection;
    origin_group_id_ = grouping.origin_group_id;
    origin_group_label_ = grouping.origin_group_label;
    candidate_set_id_ = grouping.candidate_set_id;
    candidate_set_label_ = grouping.candidate_set_label;
    shooting_day_id_ = grouping.shooting_day_id;
    camera_angle_id_ = grouping.camera_angle_id;
    character_id_ = grouping.character_id;
    version_id_ = grouping.version_id;
    version_order_ = grouping.version_order;
    review_round_id_ = grouping.review_round_id;
    tags_ = grouping.tags;
}

void AssetEntryClipNode::set_editability_spec(const EditabilitySpec& spec) {
    editability_spec_ = spec;
}

void AssetEntryClipNode::set_resolved_media_path(std::string path) {
    resolved_media_path_ = std::move(path);
    set_media_path(resolved_media_path_);
}

SequenceEntryClipNode::SequenceEntryClipNode() = default;

std::string SequenceEntryClipNode::name() const {
    return ::hola::ClipNode::name();
}

::hola::NodePtr SequenceEntryClipNode::copy() const {
    auto clone = std::make_shared<SequenceEntryClipNode>();
    clone->set_source_sequence(source_sequence());
    clone->set_in_point(in_point());
    clone->set_out_point(out_point());
    clone->set_media_in(media_in());
    clone->set_label(::hola::ClipNode::name());
    clone->set_speed(speed());
    clone->set_asset_identity(identity_);
    clone->set_grouping(grouping_);
    clone->set_sequence_version_id(sequence_version_id_);
    clone->set_editability_spec(editability_spec_);
    clone->set_lane(lane_);
    clone->set_candidate_only(candidate_only_);
    clone->set_adopted(adopted_);
    clone->set_reflux(is_reflux_);
    clone->set_ingress_route(ingress_route_);
    return clone;
}

void SequenceEntryClipNode::set_asset_identity(const MaterialIdentity& identity) {
    identity_ = identity;
}

void SequenceEntryClipNode::set_grouping(const MaterialGrouping& grouping) {
    grouping_ = grouping;
}

void SequenceEntryClipNode::set_editability_spec(const EditabilitySpec& spec) {
    editability_spec_ = spec;
}

void SequenceEntryClipNode::set_source_sequence(::hola::Sequence* source_sequence) {
    set_sequence(source_sequence);
    source_sequence_uid_ = source_sequence ? source_sequence->uid() : 0;
}

namespace {

void set_sequence_version_id(::hola::ClipNode& clip, std::string_view sequence_version_id) {
    if (auto* asset_clip = dynamic_cast<AssetEntryClipNode*>(&clip)) {
        asset_clip->set_sequence_version_id(std::string(sequence_version_id));
        return;
    }
    if (auto* sequence_clip = dynamic_cast<SequenceEntryClipNode*>(&clip)) {
        sequence_clip->set_sequence_version_id(std::string(sequence_version_id));
    }
}

std::string asset_identity_key(const PlacementItem& item) {
    if (is_sequence_item(item) && item.nested_sequence) {
        return "sequence:" + std::to_string(item.nested_sequence->uid());
    }
    if (!item.identity.asset_id.is_nil()) {
        return item.identity.asset_id.to_string();
    }
    if (!item.identity.asset_key.empty()) {
        return item.identity.asset_key;
    }
    if (!item.identity.source_path.empty()) {
        return item.identity.source_path;
    }
    return item.identity.proxy_path;
}

std::string asset_identity_key(const AssetEntryClipNode& clip) {
    if (!clip.asset_id().is_nil()) {
        return clip.asset_id().to_string();
    }
    if (!clip.asset_key().empty()) {
        return clip.asset_key();
    }
    if (!clip.source_path().empty()) {
        return clip.source_path();
    }
    if (!clip.proxy_path().empty()) {
        return clip.proxy_path();
    }
    return clip.resolved_media_path();
}

std::string asset_identity_key(const SequenceEntryClipNode& clip) {
    if (clip.source_sequence_uid() != 0) {
        return "sequence:" + std::to_string(clip.source_sequence_uid());
    }
    if (!clip.asset_id().is_nil()) {
        return clip.asset_id().to_string();
    }
    return clip.asset_key();
}

std::string clip_identity_key(const ::hola::ClipNode& clip) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        return asset_identity_key(*asset_clip);
    }
    if (const auto* sequence_clip = dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        return asset_identity_key(*sequence_clip);
    }
    return {};
}

bool same_identity(const ::hola::ClipNode& clip, const PlacementItem& item) {
    const std::string lhs = clip_identity_key(clip);
    const std::string rhs = asset_identity_key(item);
    return !lhs.empty() && lhs == rhs;
}

bool matches_query(const AssetReferenceQuery& query, const AssetEntryClipNode& clip) {
    if (!query.asset_id.is_nil() && !clip.asset_id().is_nil() && query.asset_id == clip.asset_id()) {
        return true;
    }
    if (!query.asset_key.empty() && query.asset_key == clip.asset_key()) {
        return true;
    }
    if (!query.source_path.empty()) {
        return query.source_path == clip.source_path()
            || query.source_path == clip.proxy_path()
            || query.source_path == clip.resolved_media_path();
    }
    return false;
}

bool matches_lane_scope(CollectionLaneScope scope, bool candidate, bool adopted) {
    switch (scope) {
    case CollectionLaneScope::All:
        return true;
    case CollectionLaneScope::CandidateOnly:
        return candidate;
    case CollectionLaneScope::AdoptedOnly:
        return adopted;
    }
    return true;
}

bool matches_collection_query(const CollectionReferenceQuery& query,
                              const AssetEntryClipNode& clip) {
    bool has_selector = false;
    bool matched = true;

    if (!query.collection_id.is_nil()) {
        has_selector = true;
        matched = matched && clip.collection().collection_id == query.collection_id;
    }
    if (!query.collection_key.empty()) {
        has_selector = true;
        if (query.kind == CollectionKind::TagSet
            && clip.collection().kind == CollectionKind::TagSet) {
            matched = matched
                && normalized_tag_set_collection_key(
                       clip.collection().collection_key,
                       clip.tags())
                    == normalized_query_collection_key(query);
        } else {
            matched = matched && clip.collection().collection_key == query.collection_key;
        }
    }
    if (!query.collection_label.empty()) {
        has_selector = true;
        matched = matched && clip.collection().label == query.collection_label;
    }
    if (!query.source_bin_id.empty()) {
        has_selector = true;
        matched = matched && clip.collection().source_bin_id == query.source_bin_id;
    }
    if (!query.origin_group_id.empty()) {
        has_selector = true;
        matched = matched && clip.origin_group_id() == query.origin_group_id;
    }
    if (!query.origin_group_label.empty()) {
        has_selector = true;
        matched = matched && clip.origin_group_label() == query.origin_group_label;
    }
    if (!query.candidate_set_id.empty()) {
        has_selector = true;
        matched = matched && clip.candidate_set_id() == query.candidate_set_id;
    }
    if (!query.candidate_set_label.empty()) {
        has_selector = true;
        matched = matched && clip.candidate_set_label() == query.candidate_set_label;
    }
    if (!query.shooting_day_id.empty()) {
        has_selector = true;
        matched = matched && clip.shooting_day_id() == query.shooting_day_id;
    }
    if (!query.camera_angle_id.empty()) {
        has_selector = true;
        matched = matched && clip.camera_angle_id() == query.camera_angle_id;
    }
    if (!query.character_id.empty()) {
        has_selector = true;
        matched = matched && clip.character_id() == query.character_id;
    }
    if (!query.version_id.empty()) {
        has_selector = true;
        matched = matched && clip.version_id() == query.version_id;
    }
    if (!query.review_round_id.empty()) {
        has_selector = true;
        matched = matched && clip.review_round_id() == query.review_round_id;
    }
    if (!query.tag.empty() || !query.tags.empty()) {
        has_selector = true;
        matched = matched && matches_query_tags(clip.tags(), query);
    }
    matched = matched && matches_lane_scope(query.lane_scope,
                                            clip.candidate_only()
                                                || clip.lane() == TimelineLane::Candidate,
                                            clip.adopted()
                                                || clip.lane() == TimelineLane::Adopted);
    if (query.require_kind_match || !has_selector) {
        matched = matched && clip.collection().kind == query.kind;
    }

    return matched;
}

bool matches_collection_query(const CollectionReferenceQuery& query,
                              const PlacementLogEntry& entry) {
    bool has_selector = false;
    bool matched = true;

    if (!query.collection_id.is_nil()) {
        has_selector = true;
        matched = matched && entry.collection_id == query.collection_id;
    }
    if (!query.collection_key.empty()) {
        has_selector = true;
        if (query.kind == CollectionKind::TagSet
            && entry.collection_kind == CollectionKind::TagSet) {
            matched = matched
                && normalized_tag_set_collection_key(entry.collection_key, entry.tags)
                    == normalized_query_collection_key(query);
        } else {
            matched = matched && entry.collection_key == query.collection_key;
        }
    }
    if (!query.collection_label.empty()) {
        has_selector = true;
        matched = matched && entry.collection_label == query.collection_label;
    }
    if (!query.source_bin_id.empty()) {
        has_selector = true;
        matched = matched && entry.source_bin_id == query.source_bin_id;
    }
    if (!query.origin_group_id.empty()) {
        has_selector = true;
        matched = matched && entry.origin_group_id == query.origin_group_id;
    }
    if (!query.origin_group_label.empty()) {
        has_selector = true;
        matched = matched && entry.origin_group_label == query.origin_group_label;
    }
    if (!query.candidate_set_id.empty()) {
        has_selector = true;
        matched = matched && entry.candidate_set_id == query.candidate_set_id;
    }
    if (!query.candidate_set_label.empty()) {
        has_selector = true;
        matched = matched && entry.candidate_set_label == query.candidate_set_label;
    }
    if (!query.shooting_day_id.empty()) {
        has_selector = true;
        matched = matched && entry.shooting_day_id == query.shooting_day_id;
    }
    if (!query.camera_angle_id.empty()) {
        has_selector = true;
        matched = matched && entry.camera_angle_id == query.camera_angle_id;
    }
    if (!query.character_id.empty()) {
        has_selector = true;
        matched = matched && entry.character_id == query.character_id;
    }
    if (!query.version_id.empty()) {
        has_selector = true;
        matched = matched && (entry.version_id == query.version_id
                              || entry.sequence_version_id == query.version_id);
    }
    if (!query.review_round_id.empty()) {
        has_selector = true;
        matched = matched && entry.review_round_id == query.review_round_id;
    }
    if (!query.tag.empty() || !query.tags.empty()) {
        has_selector = true;
        matched = matched && matches_query_tags(entry.tags, query);
    }
    matched = matched && matches_lane_scope(query.lane_scope,
                                            entry.candidate,
                                            entry.adopted);
    if (query.require_kind_match || !has_selector) {
        matched = matched && entry.collection_kind == query.kind;
    }

    return matched;
}

std::string asset_identity_key(const ClipIngressInfo& info) {
    if (info.source_sequence_uid != 0) {
        return "sequence:" + std::to_string(info.source_sequence_uid);
    }
    if (!info.asset_id.is_nil()) {
        return info.asset_id.to_string();
    }
    if (!info.asset_key.empty()) {
        return info.asset_key;
    }
    if (!info.source_path.empty()) {
        return info.source_path;
    }
    if (!info.proxy_path.empty()) {
        return info.proxy_path;
    }
    if (!info.resolved_media_path.empty()) {
        return info.resolved_media_path;
    }
    return info.clip_id.to_string();
}

bool matches_query(const AssetReferenceQuery& query, const ClipIngressInfo& info) {
    if (!query.asset_id.is_nil() && !info.asset_id.is_nil() && query.asset_id == info.asset_id) {
        return true;
    }
    if (!query.asset_key.empty()) {
        const std::string identity_key = asset_identity_key(info);
        if (query.asset_key == info.asset_key || query.asset_key == identity_key) {
            return true;
        }
    }
    if (!query.source_path.empty()) {
        return query.source_path == info.source_path
            || query.source_path == info.proxy_path
            || query.source_path == info.resolved_media_path;
    }
    return false;
}

bool matches_collection_query(const CollectionReferenceQuery& query,
                              const ClipIngressInfo& info,
                              std::string_view sequence_version_id,
                              std::string_view review_round_id) {
    bool has_selector = false;
    bool matched = true;

    if (!query.collection_id.is_nil()) {
        has_selector = true;
        matched = matched && info.collection.collection_id == query.collection_id;
    }
    if (!query.collection_key.empty()) {
        has_selector = true;
        if (query.kind == CollectionKind::TagSet
            && info.collection.kind == CollectionKind::TagSet) {
            matched = matched
                && normalized_tag_set_collection_key(
                       info.collection.collection_key,
                       info.tags)
                    == normalized_query_collection_key(query);
        } else {
            matched = matched && info.collection.collection_key == query.collection_key;
        }
    }
    if (!query.collection_label.empty()) {
        has_selector = true;
        matched = matched && info.collection.label == query.collection_label;
    }
    if (!query.source_bin_id.empty()) {
        has_selector = true;
        matched = matched && info.collection.source_bin_id == query.source_bin_id;
    }
    if (!query.origin_group_id.empty()) {
        has_selector = true;
        matched = matched && info.origin_group_id == query.origin_group_id;
    }
    if (!query.origin_group_label.empty()) {
        has_selector = true;
        matched = matched && info.origin_group_label == query.origin_group_label;
    }
    if (!query.candidate_set_id.empty()) {
        has_selector = true;
        matched = matched && info.candidate_set_id == query.candidate_set_id;
    }
    if (!query.candidate_set_label.empty()) {
        has_selector = true;
        matched = matched && info.candidate_set_label == query.candidate_set_label;
    }
    if (!query.shooting_day_id.empty()) {
        has_selector = true;
        matched = matched && info.shooting_day_id == query.shooting_day_id;
    }
    if (!query.camera_angle_id.empty()) {
        has_selector = true;
        matched = matched && info.camera_angle_id == query.camera_angle_id;
    }
    if (!query.character_id.empty()) {
        has_selector = true;
        matched = matched && info.character_id == query.character_id;
    }
    if (!query.version_id.empty()) {
        has_selector = true;
        const std::string_view effective_sequence_version_id =
            info.sequence_version_id.empty() ? sequence_version_id
                                             : std::string_view(info.sequence_version_id);
        matched = matched && (info.version_id == query.version_id
                              || effective_sequence_version_id == query.version_id);
    }
    if (!query.review_round_id.empty()) {
        has_selector = true;
        const std::string_view effective_review_round_id =
            info.review_round_id.empty() ? review_round_id
                                         : std::string_view(info.review_round_id);
        matched = matched && effective_review_round_id == query.review_round_id;
    }
    if (!query.tag.empty() || !query.tags.empty()) {
        has_selector = true;
        matched = matched && matches_query_tags(info.tags, query);
    }
    matched = matched && matches_lane_scope(query.lane_scope,
                                            info.candidate,
                                            info.adopted);
    if (query.require_kind_match || !has_selector) {
        matched = matched && info.collection.kind == query.kind;
    }

    return matched;
}

std::string effective_sequence_version_binding(const ClipIngressInfo& info,
                                              std::string_view sequence_version_id) {
    if (!info.sequence_version_id.empty()) {
        return info.sequence_version_id;
    }
    return std::string(sequence_version_id);
}

std::string effective_version_binding(const ClipIngressInfo& info,
                                      std::string_view sequence_version_id) {
    if (!info.version_id.empty()) {
        return info.version_id;
    }
    return effective_sequence_version_binding(info, sequence_version_id);
}

std::string effective_review_round_binding(const ClipIngressInfo& info,
                                           std::string_view review_round_id) {
    if (!info.review_round_id.empty()) {
        return info.review_round_id;
    }
    return std::string(review_round_id);
}

bool describe_clip(const ::hola::TrackNode& track,
                   const ::hola::ClipNode& clip,
                   ClipIngressInfo& info) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        info.clip_id = asset_clip->stable_id();
        info.asset_id = asset_clip->asset_id();
        info.asset_key = asset_clip->asset_key();
        info.display_name = asset_clip->display_name().empty()
            ? clip.name()
            : asset_clip->display_name();
        info.source_path = asset_clip->source_path();
        info.proxy_path = asset_clip->proxy_path();
        info.resolved_media_path = asset_clip->resolved_media_path();
        info.source_in = asset_clip->media_in();
        info.source_out = asset_clip->media_in() + asset_clip->duration();
        info.preferred_duration = asset_clip->duration();
        info.collection = asset_clip->collection();
        info.origin_group_id = asset_clip->origin_group_id();
        info.origin_group_label = asset_clip->origin_group_label();
        info.candidate_set_id = asset_clip->candidate_set_id();
        info.candidate_set_label = asset_clip->candidate_set_label();
        info.shooting_day_id = asset_clip->shooting_day_id();
        info.camera_angle_id = asset_clip->camera_angle_id();
        info.character_id = asset_clip->character_id();
        info.sequence_version_id = asset_clip->sequence_version_id();
        info.version_id = asset_clip->version_id();
        info.version_order = asset_clip->version_order();
        info.review_round_id = asset_clip->review_round_id();
        info.tags = asset_clip->tags();
        info.ingress_route = asset_clip->ingress_route();
        info.lane = asset_clip->lane();
        info.used_proxy = asset_clip->used_proxy();
        info.offline_placeholder = asset_clip->offline_placeholder();
        info.candidate = asset_clip->candidate_only()
            || asset_clip->lane() == TimelineLane::Candidate;
        info.adopted = asset_clip->adopted()
            || asset_clip->lane() == TimelineLane::Adopted;
        info.is_reflux = asset_clip->is_reflux();
        info.content_kind = asset_clip->content_kind();
        info.track_domain = asset_clip->track_domain();
        info.editability_spec = asset_clip->editability_spec();
        return true;
    }

    if (const auto* sequence_clip = dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        info.clip_id = sequence_clip->stable_id();
        info.asset_id = sequence_clip->asset_id();
        info.asset_key = sequence_clip->asset_key();
        info.display_name = sequence_clip->display_name().empty()
            ? clip.name()
            : sequence_clip->display_name();
        info.source_path = sequence_clip->source_sequence()
            ? ("sequence://" + std::to_string(sequence_clip->source_sequence_uid()))
            : std::string();
        info.resolved_media_path = info.source_path;
        info.source_in = sequence_clip->media_in();
        info.source_out = sequence_clip->media_in() + sequence_clip->duration();
        info.preferred_duration = sequence_clip->duration();
        info.collection = sequence_clip->collection();
        info.origin_group_id = sequence_clip->origin_group_id();
        info.origin_group_label = sequence_clip->origin_group_label();
        info.candidate_set_id = sequence_clip->candidate_set_id();
        info.candidate_set_label = sequence_clip->candidate_set_label();
        info.shooting_day_id = sequence_clip->shooting_day_id();
        info.camera_angle_id = sequence_clip->camera_angle_id();
        info.character_id = sequence_clip->character_id();
        info.sequence_version_id = sequence_clip->sequence_version_id();
        info.version_id = sequence_clip->version_id();
        info.version_order = sequence_clip->version_order();
        info.review_round_id = sequence_clip->review_round_id();
        info.tags = sequence_clip->tags();
        info.ingress_route = sequence_clip->ingress_route();
        info.lane = sequence_clip->lane();
        info.candidate = sequence_clip->candidate_only()
            || sequence_clip->lane() == TimelineLane::Candidate;
        info.adopted = sequence_clip->adopted()
            || sequence_clip->lane() == TimelineLane::Adopted;
        info.is_reflux = sequence_clip->is_reflux();
        info.content_kind = PlacementContentKind::NestedSequence;
        info.track_domain = TrackDomain::Video;
        info.editability_spec = sequence_clip->editability_spec();
        info.source_sequence_uid = sequence_clip->source_sequence_uid();
        return true;
    }

    info = {};
    info.track_domain = track.track_type() == ::hola::TrackNode::Type::Audio
        ? TrackDomain::Audio
        : TrackDomain::Video;
    return false;
}

std::vector<TrackIngressSnapshotEntry> snapshot_track_ingress(
    const ::hola::TrackNode& track) {
    std::vector<TrackIngressSnapshotEntry> snapshots;
    snapshots.reserve(track.clips().size());

    for (const auto& clip : track.clips()) {
        if (!clip) {
            continue;
        }

        ClipIngressInfo info;
        if (!describe_clip(track, *clip, info)) {
            continue;
        }

        snapshots.push_back({info.clip_id,
                             std::move(info),
                             clip->in_point(),
                             clip->out_point(),
                             clip->media_in()});
    }

    return snapshots;
}

bool same_track_snapshot_geometry(const TrackIngressSnapshotEntry& lhs,
                                  const TrackIngressSnapshotEntry& rhs) {
    return lhs.timeline_in == rhs.timeline_in
        && lhs.timeline_out == rhs.timeline_out
        && lhs.media_in == rhs.media_in;
}

PlacementLogEntry make_track_impact_log(const BatchPlacementRequest& request,
                                        StableId batch_id,
                                        const ::hola::TrackNode& track,
                                        const TrackIngressSnapshotEntry& snapshot,
                                        PlacementMode mode,
                                        std::string action,
                                        std::string note) {
    PlacementLogEntry log;
    log.log_id = StableId::generate();
    log.batch_id = std::move(batch_id);
    log.clip_id = snapshot.clip_id;
    log.asset_id = snapshot.info.asset_id;
    log.asset_key = snapshot.info.asset_key.empty()
        ? asset_identity_key(snapshot.info)
        : snapshot.info.asset_key;
    log.collection_id = snapshot.info.collection.collection_id;
    log.sequence_uid = request.sequence ? request.sequence->uid() : 0;
    log.sequence_name = request.sequence ? request.sequence->name() : std::string();
    log.sequence_version_id = snapshot.info.sequence_version_id.empty()
        ? request.sequence_version_id
        : snapshot.info.sequence_version_id;
    log.review_round_id = snapshot.info.review_round_id;
    log.timestamp_ms = now_ms();
    log.mode = mode;
    log.lane = snapshot.info.lane;
    log.track_domain = snapshot.info.track_domain;
    log.content_kind = snapshot.info.content_kind;
    log.source_sequence_uid = snapshot.info.source_sequence_uid;
    log.resolved_name = snapshot.info.display_name.empty()
        ? asset_identity_key(snapshot.info)
        : snapshot.info.display_name;
    log.resolved_media_path = snapshot.info.resolved_media_path;
    log.track_name = track.name();
    log.ingress_route = snapshot.info.ingress_route;
    log.source_path = snapshot.info.source_path;
    log.proxy_path = snapshot.info.proxy_path;
    log.source_bin_id = snapshot.info.collection.source_bin_id;
    log.origin_group_id = snapshot.info.origin_group_id;
    log.candidate_set_id = snapshot.info.candidate_set_id;
    log.shooting_day_id = snapshot.info.shooting_day_id;
    log.camera_angle_id = snapshot.info.camera_angle_id;
    log.character_id = snapshot.info.character_id;
    log.collection_kind = snapshot.info.collection.kind;
    log.collection_key = snapshot.info.collection.collection_key;
    log.collection_label = snapshot.info.collection.label;
    log.version_order = snapshot.info.version_order;
    log.origin_group_label = snapshot.info.origin_group_label;
    log.candidate_set_label = snapshot.info.candidate_set_label;
    log.version_id = snapshot.info.version_id;
    log.tags = snapshot.info.tags;
    log.timeline_in = snapshot.timeline_in;
    log.timeline_out = snapshot.timeline_out;
    log.preferred_duration = snapshot.timeline_out - snapshot.timeline_in;
    log.used_proxy = snapshot.info.used_proxy;
    log.offline_placeholder = snapshot.info.offline_placeholder;
    log.candidate = snapshot.info.candidate;
    log.adopted = snapshot.info.adopted;
    log.is_reflux = snapshot.info.is_reflux;
    log.action = std::move(action);
    log.note = std::move(note);
    return log;
}

std::vector<PlacementLogEntry> collect_track_impact_logs(
    const BatchPlacementRequest& request,
    StableId batch_id,
    const ::hola::TrackNode& track,
    const std::vector<TrackIngressSnapshotEntry>& before,
    const std::vector<TrackIngressSnapshotEntry>& after,
    const StableId& incoming_clip_id) {
    if (request.mode != PlacementMode::Insert
        && request.mode != PlacementMode::Overwrite) {
        return {};
    }

    std::unordered_map<std::string, const TrackIngressSnapshotEntry*> after_by_id;
    after_by_id.reserve(after.size());
    for (const auto& entry : after) {
        after_by_id.emplace(entry.clip_id.to_string(), &entry);
    }

    std::vector<PlacementLogEntry> logs;
    logs.reserve(before.size() + after.size());

    for (const auto& before_entry : before) {
        const auto it = after_by_id.find(before_entry.clip_id.to_string());
        if (it == after_by_id.end()) {
            if (request.mode == PlacementMode::Overwrite) {
                logs.push_back(make_track_impact_log(request,
                                                     batch_id,
                                                     track,
                                                     before_entry,
                                                     request.mode,
                                                     "overwrite_remove_existing",
                                                     "existing_clip_removed"));
            }
            continue;
        }

        if (same_track_snapshot_geometry(before_entry, *it->second)) {
            continue;
        }

        logs.push_back(make_track_impact_log(request,
                                             batch_id,
                                             track,
                                             *it->second,
                                             request.mode,
                                             request.mode == PlacementMode::Insert
                                                 ? "insert_adjust_existing"
                                                 : "overwrite_adjust_existing",
                                             "existing_clip_adjusted"));
    }

    for (const auto& after_entry : after) {
        if (after_entry.clip_id == incoming_clip_id) {
            continue;
        }

        bool existed_before = false;
        for (const auto& before_entry : before) {
            if (before_entry.clip_id == after_entry.clip_id) {
                existed_before = true;
                break;
            }
        }
        if (existed_before) {
            continue;
        }

        logs.push_back(make_track_impact_log(request,
                                             batch_id,
                                             track,
                                             after_entry,
                                             request.mode,
                                             request.mode == PlacementMode::Insert
                                                 ? "insert_split_existing"
                                                 : "overwrite_split_existing",
                                             "existing_clip_split"));
    }

    return logs;
}

std::unique_ptr<::hola::Sequence> clone_sequence_state(const ::hola::Sequence& source) {
    auto clone = std::make_unique<::hola::Sequence>(source.settings());
    clone->set_playhead(source.playhead());
    if (source.has_work_area()) {
        clone->set_work_area(source.work_area_in(), source.work_area_out());
    }
    clone->set_zoom_level(source.zoom_level());
    clone->set_scroll_position(source.scroll_position());

    for (const auto& src_track : source.timeline()->video_tracks()) {
        ::hola::TrackNode* dst_track = clone->timeline()->add_video_track(src_track->name());
        dst_track->set_muted(src_track->is_muted());
        dst_track->set_locked(src_track->is_locked());
        for (const auto& src_clip : src_track->clips()) {
            auto clip_copy = std::dynamic_pointer_cast<::hola::ClipNode>(src_clip->copy());
            if (clip_copy) {
                dst_track->add_clip(clip_copy);
            }
        }
    }

    for (const auto& src_track : source.timeline()->audio_tracks()) {
        ::hola::TrackNode* dst_track = clone->timeline()->add_audio_track(src_track->name());
        dst_track->set_muted(src_track->is_muted());
        dst_track->set_locked(src_track->is_locked());
        for (const auto& src_clip : src_track->clips()) {
            auto clip_copy = std::dynamic_pointer_cast<::hola::ClipNode>(src_clip->copy());
            if (clip_copy) {
                dst_track->add_clip(clip_copy);
            }
        }
    }

    return clone;
}

Rational resolve_base_position(
    const BatchPlacementRequest& request,
    ::hola::TrackNode& track,
    const std::unordered_map<::hola::TrackNode*, Rational>& next_position_by_track) {
    Rational base_position = request.target.position;
    if (request.mode == PlacementMode::Append) {
        base_position = track_end(track);
        if (request.target.position > base_position) {
            base_position = request.target.position;
        }
    }

    auto next_it = next_position_by_track.find(&track);
    if (next_it != next_position_by_track.end()) {
        base_position = next_it->second;
    }

    return base_position;
}

Result<std::shared_ptr<::hola::ClipNode>> build_placement_clip(
    const PlacementItem& item,
    TimelineLane lane,
    TrackDomain track_domain,
    const std::string& resolved_name,
    const MediaResolution& media_resolution,
    const Rational& timeline_in,
    const Rational& duration) {
    const std::string ingress_route = build_ingress_route(item, lane);

    if (is_sequence_item(item)) {
        if (!item.nested_sequence) {
            return Status::invalid_argument("Nested sequence source is missing",
                                            "timeline.asset_ingest");
        }

        auto clip = std::make_shared<SequenceEntryClipNode>();
        clip->set_source_sequence(item.nested_sequence);
        clip->set_asset_identity(item.identity);
        clip->set_grouping(item.grouping);
        clip->set_editability_spec(item.spec);
        clip->set_lane(lane);
        clip->set_candidate_only(item.candidate_only);
        clip->set_adopted(item.adopted || lane == TimelineLane::Adopted);
        clip->set_reflux(item.is_reflux);
        clip->set_in_point(timeline_in);
        clip->set_out_point(timeline_in + duration);
        clip->set_media_in(item.source_in);
        clip->set_speed(1.0);
        clip->set_label(resolved_name);
        clip->set_ingress_route(ingress_route);
        return std::static_pointer_cast<::hola::ClipNode>(clip);
    }

    auto clip = std::make_shared<AssetEntryClipNode>();
    clip->set_asset_identity(item.identity);
    clip->set_grouping(item.grouping);
    clip->set_editability_spec(item.spec);
    clip->set_content_kind(item.content_kind);
    clip->set_track_domain(track_domain);
    clip->set_lane(lane);
    clip->set_candidate_only(item.candidate_only);
    clip->set_adopted(item.adopted || lane == TimelineLane::Adopted);
    clip->set_reflux(item.is_reflux);
    clip->set_used_proxy(media_resolution.used_proxy);
    clip->set_offline_placeholder(media_resolution.offline_placeholder);
    clip->set_in_point(timeline_in);
    clip->set_out_point(timeline_in + duration);
    clip->set_media_in(item.source_in);
    clip->set_speed(1.0);
    clip->set_label(resolved_name);
    clip->set_resolved_media_path(media_resolution.resolved_path);
    clip->set_ingress_route(ingress_route);
    return std::static_pointer_cast<::hola::ClipNode>(clip);
}

void apply_placement_mode(::hola::TrackNode& track,
                          const std::shared_ptr<::hola::ClipNode>& clip,
                          PlacementMode mode) {
    switch (mode) {
    case PlacementMode::Insert:
        insert_range(track, clip);
        break;
    case PlacementMode::Overwrite:
        overwrite_range(track, clip);
        break;
    case PlacementMode::Append:
    case PlacementMode::DragDrop:
    default:
        track.add_clip(clip);
        break;
    }
}

ValidationCode track_resolution_issue_code(const Status& status) {
    if (status.code() == StatusCode::InvalidArgument) {
        return ValidationCode::IncompatibleTrackDomain;
    }
    return ValidationCode::SequenceLocked;
}

TrackDomain track_domain_from_track(const ::hola::TrackNode& track) {
    return track.track_type() == ::hola::TrackNode::Type::Audio
        ? TrackDomain::Audio
        : TrackDomain::Video;
}

PlacementContentKind clip_content_kind(const ::hola::ClipNode& clip) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        return asset_clip->content_kind();
    }
    if (dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        return PlacementContentKind::NestedSequence;
    }
    return PlacementContentKind::VideoClip;
}

TrackDomain clip_track_domain(const ::hola::TrackNode& track,
                              const ::hola::ClipNode& clip) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        return asset_clip->track_domain();
    }
    if (dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        return TrackDomain::Video;
    }
    return track_domain_from_track(track);
}

bool clip_lane_traits(const ::hola::ClipNode& clip,
                      TimelineLane& lane,
                      bool& candidate_only,
                      bool& adopted) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        lane = asset_clip->lane();
        candidate_only = asset_clip->candidate_only();
        adopted = asset_clip->adopted();
        return true;
    }
    if (const auto* sequence_clip = dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        lane = sequence_clip->lane();
        candidate_only = sequence_clip->candidate_only();
        adopted = sequence_clip->adopted();
        return true;
    }
    return false;
}

std::string clip_version_id(const ::hola::ClipNode& clip) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        return asset_clip->version_id();
    }
    if (const auto* sequence_clip = dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        return sequence_clip->version_id();
    }
    return {};
}

i32 clip_version_order(const ::hola::ClipNode& clip) {
    if (const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(&clip)) {
        return asset_clip->version_order();
    }
    if (const auto* sequence_clip = dynamic_cast<const SequenceEntryClipNode*>(&clip)) {
        return sequence_clip->version_order();
    }
    return std::numeric_limits<i32>::min();
}

template <typename Fn>
void for_each_clip(const ::hola::Sequence& sequence, Fn&& fn) {
    for (const auto& track : sequence.timeline()->video_tracks()) {
        for (const auto& clip : track->clips()) {
            fn(*track, *clip);
        }
    }
    for (const auto& track : sequence.timeline()->audio_tracks()) {
        for (const auto& clip : track->clips()) {
            fn(*track, *clip);
        }
    }
}

bool sequence_name_exists(const ::hola::Sequence& sequence,
                          std::string_view name,
                          TimelineLane lane,
                          bool keep_lane_separation) {
    bool exists = false;
    for_each_clip(sequence, [&](const ::hola::TrackNode&, const ::hola::ClipNode& clip) {
        if (clip.name() == name && clip_in_conflict_scope(clip, lane, keep_lane_separation)) {
            exists = true;
        }
    });
    return exists;
}

bool track_name_exists(const ::hola::Sequence& sequence,
                       TrackDomain domain,
                       std::string_view name) {
    if (domain == TrackDomain::Audio) {
        for (const auto& track : sequence.timeline()->audio_tracks()) {
            if (track->name() == name) {
                return true;
            }
        }
        return false;
    }

    for (const auto& track : sequence.timeline()->video_tracks()) {
        if (track->name() == name) {
            return true;
        }
    }
    return false;
}

std::string resolve_track_name(const ::hola::Sequence& sequence,
                               TrackDomain domain,
                               std::string base_name) {
    if (base_name.empty()) {
        base_name = domain == TrackDomain::Audio ? "Audio" : "Timeline";
    }
    if (!track_name_exists(sequence, domain, base_name)) {
        return base_name;
    }

    for (i32 index = 2; index < std::numeric_limits<i32>::max(); ++index) {
        std::string candidate = base_name + " (" + std::to_string(index) + ")";
        if (!track_name_exists(sequence, domain, candidate)) {
            return candidate;
        }
    }
    return base_name;
}

std::string resolve_name(const BatchPlacementRequest& request,
                         const PlacementItem& item,
                         const ::hola::Sequence& sequence,
                         TimelineLane lane,
                         bool& rejected) {
    rejected = false;

    const std::string base_name = requested_name(item);

    if (!sequence_name_exists(sequence, base_name, lane, request.keep_lane_separation)) {
        return base_name;
    }

    switch (request.name_conflicts) {
    case NameConflictPolicy::KeepOriginal:
        return base_name;
    case NameConflictPolicy::RejectIncoming:
        rejected = true;
        return base_name;
    case NameConflictPolicy::RenameIncoming:
    default:
        break;
    }

    for (i32 index = 2; index < std::numeric_limits<i32>::max(); ++index) {
        std::string candidate = base_name + " (" + std::to_string(index) + ")";
        if (!sequence_name_exists(sequence, candidate, lane, request.keep_lane_separation)) {
            return candidate;
        }
    }

    rejected = true;
    return base_name;
}

TimelineLane derive_lane(const BatchPlacementRequest& request,
                         const PlacementItem& item) {
    if (item.adopted) {
        return TimelineLane::Adopted;
    }
    if (item.candidate_only || item.grouping.collection.kind == CollectionKind::CandidateSet) {
        return TimelineLane::Candidate;
    }
    return request.target.preferred_lane;
}

std::string derive_track_name(const BatchPlacementRequest& request,
                              const PlacementItem& item,
                              TimelineLane lane,
                              TrackDomain track_domain) {
    std::string base;
    if (!request.target.track_name.empty()) {
        base = request.target.track_name;
    } else if (!item.grouping.collection.label.empty()) {
        base = item.grouping.collection.label;
    } else if (!item.grouping.collection.collection_key.empty()) {
        base = item.grouping.collection.collection_key;
    } else if (!item.grouping.candidate_set_label.empty()) {
        base = item.grouping.candidate_set_label;
    } else if (!item.grouping.origin_group_label.empty()) {
        base = item.grouping.origin_group_label;
    } else if (item.grouping.collection.kind == CollectionKind::CandidateSet) {
        base = "Candidate Set";
    } else if (!item.grouping.camera_angle_id.empty()) {
        base = "Camera " + item.grouping.camera_angle_id;
    } else if (!item.grouping.shooting_day_id.empty()) {
        base = "Day " + item.grouping.shooting_day_id;
    } else if (!item.grouping.character_id.empty()) {
        base = "Character " + item.grouping.character_id;
    } else if (!item.grouping.version_id.empty()) {
        base = "Version " + item.grouping.version_id;
    } else if (item.grouping.collection.kind == CollectionKind::TagSet
               && !item.grouping.tags.empty()) {
        base = "Tag " + join_tags(item.grouping.tags);
    } else if (!item.grouping.review_round_id.empty()) {
        base = "Review " + item.grouping.review_round_id;
    } else if (item.grouping.collection.kind == CollectionKind::Reflux) {
        base = "Reflux";
    } else if (track_domain == TrackDomain::Audio) {
        base = "Audio";
    } else {
        base = "Timeline";
    }

    if (request.keep_lane_separation) {
        return lane_prefix(lane) + " " + std::string(strip_lane_prefix(base));
    }
    return has_lane_prefix(base) ? std::string(strip_lane_prefix(base)) : base;
}

TrackLaneBinding infer_track_lane_binding(const ::hola::TrackNode& track) {
    bool has_candidate = false;
    bool has_adopted = false;

    for (const auto& clip : track.clips()) {
        TimelineLane lane = TimelineLane::Adopted;
        bool candidate_only = false;
        bool adopted = false;
        if (!clip_lane_traits(*clip, lane, candidate_only, adopted)) {
            continue;
        }

        if (lane == TimelineLane::Candidate || candidate_only) {
            has_candidate = true;
        }
        if (lane == TimelineLane::Adopted || adopted) {
            has_adopted = true;
        }
    }

    if (has_candidate && has_adopted) {
        return TrackLaneBinding::Mixed;
    }
    if (has_candidate) {
        return TrackLaneBinding::Candidate;
    }
    if (has_adopted) {
        return TrackLaneBinding::Adopted;
    }

    if (track.name().starts_with("Candidate ")) {
        return TrackLaneBinding::Candidate;
    }
    if (track.name().starts_with("Adopted ")) {
        return TrackLaneBinding::Adopted;
    }
    return TrackLaneBinding::Unassigned;
}

bool track_accepts_lane(const ::hola::TrackNode& track,
                        TimelineLane lane,
                        bool keep_lane_separation) {
    if (!keep_lane_separation) {
        return true;
    }

    const TrackLaneBinding binding = infer_track_lane_binding(track);
    if (binding == TrackLaneBinding::Unassigned) {
        return true;
    }
    if (binding == TrackLaneBinding::Mixed) {
        return false;
    }
    return binding == (lane == TimelineLane::Candidate
        ? TrackLaneBinding::Candidate
        : TrackLaneBinding::Adopted);
}

i32 track_count(const ::hola::TimelineNode& timeline, TrackDomain domain) {
    return domain == TrackDomain::Audio
        ? static_cast<i32>(timeline.audio_tracks().size())
        : static_cast<i32>(timeline.video_tracks().size());
}

::hola::TrackNode* track_at(::hola::TimelineNode& timeline,
                            TrackDomain domain,
                            i32 index) {
    if (index < 0) {
        return nullptr;
    }
    if (domain == TrackDomain::Audio) {
        if (index >= static_cast<i32>(timeline.audio_tracks().size())) {
            return nullptr;
        }
        return timeline.audio_tracks()[static_cast<size_t>(index)].get();
    }
    if (index >= static_cast<i32>(timeline.video_tracks().size())) {
        return nullptr;
    }
    return timeline.video_tracks()[static_cast<size_t>(index)].get();
}

::hola::TrackNode* add_track(::hola::TimelineNode& timeline,
                             TrackDomain domain,
                             const std::string& name) {
    return domain == TrackDomain::Audio
        ? timeline.add_audio_track(name)
        : timeline.add_video_track(name);
}

TrackResolution find_track_by_name(::hola::Sequence& sequence,
                                   TrackDomain domain,
                                   std::string_view name) {
    auto& timeline = *sequence.timeline();
    const i32 count = track_count(timeline, domain);
    for (i32 index = 0; index < count; ++index) {
        auto* track = track_at(timeline, domain, index);
        if (track && track->name() == name) {
            return {track, index};
        }
    }
    return {nullptr, -1};
}

Result<TrackResolution> resolve_track(::hola::Sequence& sequence,
                                      const BatchPlacementRequest& request,
                                      const PlacementItem& item,
                                      TimelineLane lane) {
    const TrackDomain track_domain = derive_track_domain(request, item);
    if (!track_domain_matches_content(track_domain, item.content_kind)) {
        return Status::invalid_argument("Placement content kind is incompatible with the target track domain",
                                        "timeline.asset_ingest");
    }

    const std::string derived_name = derive_track_name(request, item, lane, track_domain);
    auto& timeline = *sequence.timeline();

    if (request.target.track_index >= 0) {
        while (request.target.create_track_if_missing
               && request.target.track_index > track_count(timeline, track_domain)) {
            add_track(timeline, track_domain, {});
        }

        if (request.target.create_track_if_missing
            && request.target.track_index == track_count(timeline, track_domain)) {
            auto* created = add_track(
                timeline,
                track_domain,
                resolve_track_name(sequence, track_domain, derived_name));
            return TrackResolution{created, request.target.track_index};
        }

        if (request.target.track_index >= track_count(timeline, track_domain)) {
            return Status::invalid_argument("Target track index is out of range",
                                            "timeline.asset_ingest");
        }

        auto* track = track_at(timeline, track_domain, request.target.track_index);
        if (!track_accepts_lane(*track, lane, request.keep_lane_separation)) {
            if (!request.target.create_track_if_missing) {
                return Status::failed_precondition(
                    "Target track is reserved for a different timeline lane",
                    "timeline.asset_ingest");
            }

            auto* created = add_track(
                timeline,
                track_domain,
                resolve_track_name(sequence, track_domain, derived_name));
            return TrackResolution{created, track_count(timeline, track_domain) - 1};
        }

        if (request.keep_lane_separation
            && infer_track_lane_binding(*track) == TrackLaneBinding::Unassigned
            && track->name() != derived_name) {
            track->set_track_name(derived_name);
        }
        return TrackResolution{track, request.target.track_index};
    }

    TrackResolution existing = find_track_by_name(sequence, track_domain, derived_name);
    if (existing.first && track_accepts_lane(*existing.first, lane, request.keep_lane_separation)) {
        return existing;
    }

    if (!request.target.create_track_if_missing && track_count(timeline, track_domain) > 0) {
        for (i32 index = 0; index < track_count(timeline, track_domain); ++index) {
            auto* track = track_at(timeline, track_domain, index);
            if (!track || !track_accepts_lane(*track, lane, request.keep_lane_separation)) {
                continue;
            }
            if (request.keep_lane_separation
                && infer_track_lane_binding(*track) == TrackLaneBinding::Unassigned
                && track->name() != derived_name) {
                track->set_track_name(derived_name);
            }
            return TrackResolution{track, index};
        }

        return Status::failed_precondition("No compatible target track is available",
                                           "timeline.asset_ingest");
    }

    auto* track = add_track(
        timeline,
        track_domain,
        resolve_track_name(sequence, track_domain, derived_name));
    for (i32 index = 0; index < track_count(timeline, track_domain); ++index) {
        if (track_at(timeline, track_domain, index) == track) {
            return TrackResolution{track, index};
        }
    }

    return Status::internal("Failed to resolve target track", "timeline.asset_ingest");
}

Result<MediaResolution> resolve_media_path(const BatchPlacementRequest& request,
                                           const PlacementItem& item,
                                           const ValidationResult& validation) {
    if (is_sequence_item(item)) {
        if (!item.nested_sequence) {
            return Status::invalid_argument("Nested sequence source is missing",
                                            "timeline.asset_ingest");
        }

        MediaResolution resolution;
        resolution.resolved_path = "sequence://" + std::to_string(item.nested_sequence->uid());
        return resolution;
    }

    const bool source_exists = path_exists(item.identity.source_path);
    const bool proxy_exists = path_exists(item.identity.proxy_path);
    const bool prefer_proxy = request.prefer_proxy || validation.prefer_proxy;

    MediaResolution resolution;

    if (source_exists && !prefer_proxy) {
        resolution.resolved_path = item.identity.source_path;
        return resolution;
    }

    if (source_exists && item.identity.proxy_path.empty()) {
        resolution.resolved_path = item.identity.source_path;
        return resolution;
    }

    if (prefer_proxy && proxy_exists) {
        resolution.resolved_path = item.identity.proxy_path;
        resolution.used_proxy = true;
        if (!source_exists && !item.identity.source_path.empty()) {
            resolution.issues.push_back(
                {ValidationSeverity::Warning, ValidationCode::BrokenSourceLink,
                 "source_path", "Primary media is offline, proxy branch was selected"});
        }
        return resolution;
    }

    if (source_exists) {
        resolution.resolved_path = item.identity.source_path;
        if (!item.identity.proxy_path.empty() && !proxy_exists) {
            resolution.issues.push_back(
                {ValidationSeverity::Warning, ValidationCode::BrokenProxyLink,
                 "proxy_path", "Proxy branch is offline, primary media was selected"});
        }
        return resolution;
    }

    if (proxy_exists && request.broken_links == LinkFailurePolicy::UseProxy) {
        resolution.resolved_path = item.identity.proxy_path;
        resolution.used_proxy = true;
        resolution.issues.push_back(
            {ValidationSeverity::Warning, ValidationCode::BrokenSourceLink,
             "source_path", "Primary media is offline, proxy branch was selected"});
        return resolution;
    }

    if (request.broken_links == LinkFailurePolicy::CreateOfflinePlaceholder) {
        std::string offline_key = !item.identity.asset_key.empty()
            ? item.identity.asset_key
            : (item.identity.asset_id.is_nil() ? std::string("unknown") : item.identity.asset_id.to_string());
        resolution.resolved_path = "offline://" + offline_key;
        resolution.offline_placeholder = true;
        resolution.issues.push_back(
            {ValidationSeverity::Warning, ValidationCode::BrokenSourceLink,
             "source_path", "Source link is offline, created placeholder entry"});
        return resolution;
    }

    return Status::not_found("Source media and proxy branch are both unavailable",
                             "timeline.asset_ingest");
}

bool has_duplicate_asset_without_version(const ::hola::Sequence& sequence,
                                         const PlacementItem& item,
                                         TimelineLane lane,
                                         bool keep_lane_separation) {
    bool duplicate = false;
    for_each_clip(sequence, [&](const ::hola::TrackNode&, const ::hola::ClipNode& clip) {
        if (!clip_in_conflict_scope(clip, lane, keep_lane_separation)) {
            return;
        }
        if (same_identity(clip, item)
            && clip_version_id(clip).empty()
            && item.grouping.version_id.empty()) {
            duplicate = true;
        }
    });
    return duplicate;
}

VersionPresence sequence_version_presence(const ::hola::Sequence& sequence,
                                          const PlacementItem& item,
                                          TimelineLane lane,
                                          bool keep_lane_separation) {
    VersionPresence presence;
    for_each_clip(sequence, [&](const ::hola::TrackNode&, const ::hola::ClipNode& clip) {
        if (!same_identity(clip, item)) {
            return;
        }
        if (!clip_in_conflict_scope(clip, lane, keep_lane_separation)) {
            return;
        }

        if (!item.grouping.version_id.empty()
            && clip_version_id(clip) == item.grouping.version_id) {
            presence.same_version = true;
        }
        presence.highest_version_order =
            std::max(presence.highest_version_order, clip_version_order(clip));
    });
    return presence;
}

PlacementIssue make_skip_issue(size_t item_index, const PlacementItem& item,
                               ValidationCode code, std::string message) {
    PlacementIssue issue;
    issue.item_index = item_index;
    issue.asset_id = item.identity.asset_id;
    issue.asset_key = item.identity.asset_key.empty()
        ? asset_identity_key(item)
        : item.identity.asset_key;
    issue.code = code;
    issue.message = std::move(message);
    return issue;
}

Result<void> enforce_duplicate_policies(const BatchPlacementRequest& request,
                                        const PlacementItem& item,
                                        TimelineLane lane,
                                        const ::hola::Sequence& sequence) {
    const VersionPresence presence = sequence_version_presence(sequence,
                                                               item,
                                                               lane,
                                                               request.keep_lane_separation);

    if (!item.grouping.version_id.empty()) {
        if (request.version_conflicts == VersionConflictPolicy::RejectDuplicate
            && presence.same_version) {
            return Status(StatusCode::AlreadyExists,
                          "Duplicate version already exists in sequence",
                          "timeline.asset_ingest");
        }
        if (request.version_conflicts == VersionConflictPolicy::PreferHighestOrder
            && presence.highest_version_order > item.grouping.version_order) {
            return Status(StatusCode::AlreadyExists,
                          "Higher version already exists in sequence",
                          "timeline.asset_ingest");
        }
        return {};
    }

    if (!has_duplicate_asset_without_version(sequence,
                                             item,
                                             lane,
                                             request.keep_lane_separation)) {
        return {};
    }

    if (request.duplicate_assets == DuplicateAssetPolicy::AllowDuplicate) {
        return {};
    }

    return Status(StatusCode::AlreadyExists,
                  "Duplicate asset already exists in sequence",
                  "timeline.asset_ingest");
}

bool has_error_issue(const ValidationResult& result) {
    if (!result.accepted || !result.editable) {
        return true;
    }
    for (const auto& issue : result.issues) {
        if (issue.severity == ValidationSeverity::Error) {
            return true;
        }
    }
    return false;
}

bool has_issue_code(const std::vector<ValidationIssue>& issues,
                    ValidationCode code) {
    return std::any_of(issues.begin(), issues.end(),
                       [code](const ValidationIssue& issue) {
                           return issue.code == code;
                       });
}

bool has_issue_code(const ValidationResult& result, ValidationCode code) {
    return has_issue_code(result.issues, code);
}

bool has_warning_issue(const ValidationResult& result) {
    return std::any_of(result.issues.begin(), result.issues.end(),
                       [](const ValidationIssue& issue) {
                           return issue.severity == ValidationSeverity::Warning;
                       });
}

void accumulate_preflight_summary(BatchPlacementPreflightSummary& summary,
                                  const BatchPlacementPreflightItem& item) {
    ++summary.total_count;
    if (item.lane == TimelineLane::Candidate) {
        ++summary.candidate_count;
    } else {
        ++summary.adopted_count;
    }
    if (item.is_reflux) {
        ++summary.reflux_count;
    }
    if (has_warning_issue(item.validation)) {
        ++summary.warning_count;
    }
    if (item.used_proxy) {
        ++summary.proxy_count;
    }
    if (item.offline_placeholder) {
        ++summary.offline_placeholder_count;
    }
    if (item.disposition == PlacementPreviewDisposition::Rejected) {
        ++summary.rejected_count;
    } else {
        ++summary.accepted_count;
    }
    if (has_issue_code(item.validation, ValidationCode::DuplicateName)) {
        ++summary.duplicate_name_count;
    }
    if (has_issue_code(item.validation, ValidationCode::DuplicateVersion)) {
        ++summary.duplicate_version_count;
    }
    if (has_issue_code(item.validation, ValidationCode::DuplicateAsset)) {
        ++summary.duplicate_asset_count;
    }
    if (has_issue_code(item.validation, ValidationCode::BrokenSourceLink)
        || has_issue_code(item.validation, ValidationCode::BrokenProxyLink)) {
        ++summary.broken_link_count;
    }
    if (has_issue_code(item.validation, ValidationCode::NestedSequenceCycle)) {
        ++summary.nested_sequence_cycle_count;
    }
    if (has_issue_code(item.validation, ValidationCode::SpecMismatch)) {
        ++summary.spec_mismatch_count;
    }
    if (has_issue_code(item.validation, ValidationCode::NotEditable)) {
        ++summary.not_editable_count;
    }
    if (has_issue_code(item.validation, ValidationCode::CandidateFormalConflict)) {
        ++summary.candidate_formal_conflict_count;
    }
}

} // namespace

Result<void> AssetIngress::register_sequence(::hola::Sequence& sequence,
                                             std::string sequence_version_id,
                                             std::string review_round_id) {
    SequenceRegistration registration;
    registration.sequence = &sequence;
    registration.sequence_version_id = std::move(sequence_version_id);
    registration.review_round_id = std::move(review_round_id);
    sequence_registry_[sequence.uid()] = std::move(registration);
    return {};
}

bool AssetIngress::is_sequence_registered(u64 sequence_uid) const {
    return sequence_registry_.find(sequence_uid) != sequence_registry_.end();
}

void AssetIngress::unregister_sequence(u64 sequence_uid) {
    sequence_registry_.erase(sequence_uid);
}

void AssetIngress::clear_registrations() {
    sequence_registry_.clear();
}

std::vector<u64> AssetIngress::registered_sequence_uids() const {
    std::vector<u64> uids;
    uids.reserve(sequence_registry_.size());
    for (const auto& entry : sequence_registry_) {
        uids.push_back(entry.first);
    }
    return uids;
}

Result<BatchPlacementPreflightReport> AssetIngress::preflight(
    const BatchPlacementRequest& request,
    const ReentryGate* gate) const {
    if (!request.sequence) {
        return Status::invalid_argument("Sequence is required", "timeline.asset_ingest");
    }

    const AssetIngressValidator default_gate;
    const ReentryGate& validation_gate = gate ? *gate : static_cast<const ReentryGate&>(default_gate);
    auto simulated_sequence = clone_sequence_state(*request.sequence);
    BatchPlacementRequest simulated_request = request;
    simulated_request.sequence = simulated_sequence.get();

    BatchPlacementPreflightReport report;
    report.items.reserve(request.items.size());
    std::unordered_map<::hola::TrackNode*, Rational> next_position_by_track;

    for (size_t item_index = 0; item_index < request.items.size(); ++item_index) {
        PlacementItem item = request.items[item_index];
        if (is_sequence_item(item) && !item.nested_sequence) {
            const u64 sequence_uid = referenced_sequence_uid(item);
            if (sequence_uid != 0) {
                const auto it = sequence_registry_.find(sequence_uid);
                if (it != sequence_registry_.end()) {
                    item.nested_sequence = it->second.sequence;
                }
            }
        }
        const TimelineLane lane = derive_lane(simulated_request, item);
        const TrackDomain track_domain = derive_track_domain(simulated_request, item);

        BatchPlacementPreflightItem preflight_item;
        preflight_item.item_index = item_index;
        preflight_item.asset_id = item.identity.asset_id;
        preflight_item.asset_key = item.identity.asset_key;
        preflight_item.display_name = requested_name(item);
        preflight_item.collection_id = item.grouping.collection.collection_id;
        preflight_item.collection_kind = item.grouping.collection.kind;
        preflight_item.collection_key = item.grouping.collection.collection_key;
        preflight_item.collection_label = item.grouping.collection.label;
        preflight_item.source_bin_id = item.grouping.collection.source_bin_id;
        preflight_item.origin_group_id = item.grouping.origin_group_id;
        preflight_item.origin_group_label = item.grouping.origin_group_label;
        preflight_item.candidate_set_id = item.grouping.candidate_set_id;
        preflight_item.candidate_set_label = item.grouping.candidate_set_label;
        preflight_item.shooting_day_id = item.grouping.shooting_day_id;
        preflight_item.camera_angle_id = item.grouping.camera_angle_id;
        preflight_item.character_id = item.grouping.character_id;
        preflight_item.version_id = item.grouping.version_id;
        preflight_item.version_order = item.grouping.version_order;
        preflight_item.review_round_id = item.grouping.review_round_id.empty()
            ? simulated_request.review_round_id
            : item.grouping.review_round_id;
        preflight_item.tags = item.grouping.tags;
        preflight_item.lane = lane;
        preflight_item.track_domain = track_domain;
        preflight_item.content_kind = item.content_kind;
        preflight_item.track_name = derive_track_name(simulated_request,
                                                      item,
                                                      lane,
                                                      track_domain);
        preflight_item.resolved_name = preflight_item.display_name;
        preflight_item.ingress_route = build_ingress_route(item, lane);
        preflight_item.source_path = item.identity.source_path;
        preflight_item.proxy_path = item.identity.proxy_path;
        preflight_item.candidate = lane == TimelineLane::Candidate;
        preflight_item.adopted = lane == TimelineLane::Adopted;
        preflight_item.is_reflux = item.is_reflux;
        preflight_item.validation = validation_gate.validate(item, *simulated_request.sequence);
        // The simulated clone gets a fresh uid, but cycle detection must preserve the
        // original parent sequence identity so preflight matches place(...).
        append_nested_sequence_cycle_issue(preflight_item.validation, item, *request.sequence);

        if (!has_error_issue(preflight_item.validation)) {
            const Rational duration = positive_duration_or_default(item, *simulated_request.sequence);
            if (duration <= zero_time()) {
                push_issue(preflight_item.validation,
                           ValidationSeverity::Error,
                           ValidationCode::InvalidDuration,
                           "duration",
                           "Placement item has no usable duration");
            }
        }

        if (!has_error_issue(preflight_item.validation)) {
            auto duplicate_result = enforce_duplicate_policies(simulated_request,
                                                              item,
                                                              preflight_item.lane,
                                                              *simulated_request.sequence);
            if (!duplicate_result.ok()) {
                push_issue(preflight_item.validation,
                           ValidationSeverity::Error,
                           item.grouping.version_id.empty()
                               ? ValidationCode::DuplicateAsset
                               : ValidationCode::DuplicateVersion,
                           "identity",
                           duplicate_result.error().message());
            }
        }

        std::string resolved_name;
        if (!has_error_issue(preflight_item.validation)) {
            bool name_rejected = false;
            resolved_name = resolve_name(simulated_request,
                                         item,
                                         *simulated_request.sequence,
                                         lane,
                                         name_rejected);
            preflight_item.resolved_name = resolved_name;
            if (name_rejected) {
                push_issue(preflight_item.validation,
                           ValidationSeverity::Error,
                           ValidationCode::DuplicateName,
                           "name",
                           "Incoming clip name already exists in sequence");
            }
        }

        MediaResolution media_resolution;
        if (!has_error_issue(preflight_item.validation)) {
            auto media_result = resolve_media_path(simulated_request, item, preflight_item.validation);
            if (!media_result.ok()) {
                push_issue(preflight_item.validation,
                           ValidationSeverity::Error,
                           ValidationCode::BrokenSourceLink,
                           "media",
                           media_result.error().message());
            } else {
                media_resolution = media_result.value();
                preflight_item.resolved_media_path = media_resolution.resolved_path;
                preflight_item.used_proxy = media_resolution.used_proxy;
                preflight_item.offline_placeholder = media_resolution.offline_placeholder;
                preflight_item.validation.issues.insert(preflight_item.validation.issues.end(),
                                                        media_resolution.issues.begin(),
                                                        media_resolution.issues.end());
            }
        }

        if (!has_error_issue(preflight_item.validation)) {
            auto track_result = resolve_track(*simulated_request.sequence,
                                              simulated_request,
                                              item,
                                              lane);
            if (!track_result.ok()) {
                push_issue(preflight_item.validation,
                           ValidationSeverity::Error,
                           track_resolution_issue_code(track_result.error()),
                           "track",
                           track_result.error().message());
            } else {
                auto [track, track_index] = track_result.value();
                preflight_item.track_index = track_index;
                if (!track || track->is_locked()) {
                    push_issue(preflight_item.validation,
                               ValidationSeverity::Error,
                               ValidationCode::SequenceLocked,
                               "track",
                               "Target track is locked or unavailable");
                } else {
                    preflight_item.track_name = track->name();
                    const Rational duration = positive_duration_or_default(item, *simulated_request.sequence);
                    const Rational base_position = resolve_base_position(simulated_request,
                                                                        *track,
                                                                        next_position_by_track);
                    auto clip_result = build_placement_clip(item,
                                                            lane,
                                                            track_domain,
                                                            resolved_name,
                                                            media_resolution,
                                                            base_position,
                                                            duration);
                    if (!clip_result.ok()) {
                        push_issue(preflight_item.validation,
                                   ValidationSeverity::Error,
                                   is_sequence_item(item)
                                       ? ValidationCode::MissingSequenceSource
                                       : ValidationCode::MissingIdentity,
                                   "clip",
                                    clip_result.error().message());
                    } else {
                        preflight_item.timeline_in = clip_result.value()->in_point();
                        preflight_item.timeline_out = clip_result.value()->out_point();
                        apply_placement_mode(*track, clip_result.value(), simulated_request.mode);
                        next_position_by_track[track] =
                            clip_result.value()->out_point() + simulated_request.target.gap_after;
                    }
                }
            }
        }

        if (has_error_issue(preflight_item.validation)) {
            preflight_item.disposition = PlacementPreviewDisposition::Rejected;
            report.accepted = false;
            ++report.rejected_count;
        } else {
            if (preflight_item.offline_placeholder) {
                preflight_item.disposition =
                    PlacementPreviewDisposition::CreateOfflinePlaceholder;
            } else if (preflight_item.used_proxy) {
                preflight_item.disposition = PlacementPreviewDisposition::UseProxyBranch;
            } else if (has_warning_issue(preflight_item.validation)) {
                preflight_item.disposition = PlacementPreviewDisposition::ReadyWithWarnings;
            }
            ++report.accepted_count;
        }

        accumulate_preflight_summary(report.summary, preflight_item);
        report.items.push_back(std::move(preflight_item));
    }

    report.summary.accepted_count = report.accepted_count;
    report.summary.rejected_count = report.rejected_count;
    return report;
}

Result<BatchPlacementResult> AssetIngress::place(const BatchPlacementRequest& request,
                                                 const ReentryGate* gate) {
    if (!request.sequence) {
        return Status::invalid_argument("Sequence is required", "timeline.asset_ingest");
    }
    if (request.items.empty()) {
        return Status::invalid_argument("No placement items were supplied", "timeline.asset_ingest");
    }

    HOLA_TRY(register_sequence(*request.sequence,
                               request.sequence_version_id,
                               request.review_round_id));
    const AssetIngressValidator default_gate;
    const ReentryGate& validation_gate = gate ? *gate : static_cast<const ReentryGate&>(default_gate);

    BatchPlacementResult result;
    result.batch_id = StableId::generate();
    std::unordered_map<::hola::TrackNode*, Rational> next_position_by_track;
    const auto make_log_seed =
        [&](const PlacementItem& item, TimelineLane lane) -> PlacementLogEntry {
            PlacementLogEntry log;
            log.log_id = StableId::generate();
            log.batch_id = result.batch_id;
            log.asset_id = item.identity.asset_id;
            log.asset_key = item.identity.asset_key.empty()
                ? asset_identity_key(item)
                : item.identity.asset_key;
            log.collection_id = item.grouping.collection.collection_id;
            log.sequence_uid = request.sequence->uid();
            log.sequence_name = request.sequence->name();
            log.sequence_version_id = request.sequence_version_id;
            log.review_round_id = item.grouping.review_round_id.empty()
                ? request.review_round_id
                : item.grouping.review_round_id;
            log.timestamp_ms = now_ms();
            log.mode = request.mode;
            log.lane = lane;
            log.track_domain = derive_track_domain(request, item);
            log.content_kind = item.content_kind;
            log.source_sequence_uid = item.nested_sequence ? item.nested_sequence->uid() : 0;
            log.resolved_name = requested_name(item);
            log.ingress_route = build_ingress_route(item, lane);
            log.source_path = item.identity.source_path;
            log.proxy_path = item.identity.proxy_path;
            log.source_bin_id = item.grouping.collection.source_bin_id;
            log.origin_group_id = item.grouping.origin_group_id;
            log.candidate_set_id = item.grouping.candidate_set_id;
            log.shooting_day_id = item.grouping.shooting_day_id;
            log.camera_angle_id = item.grouping.camera_angle_id;
            log.character_id = item.grouping.character_id;
            log.collection_kind = item.grouping.collection.kind;
            log.collection_key = item.grouping.collection.collection_key;
            log.collection_label = item.grouping.collection.label;
            log.version_order = item.grouping.version_order;
            log.origin_group_label = item.grouping.origin_group_label;
            log.candidate_set_label = item.grouping.candidate_set_label;
            log.version_id = item.grouping.version_id;
            log.tags = item.grouping.tags;
            log.candidate = item.candidate_only || lane == TimelineLane::Candidate;
            log.adopted = item.adopted || lane == TimelineLane::Adopted;
            log.is_reflux = item.is_reflux;

            const Rational duration = positive_duration_or_default(item, *request.sequence);
            if (duration > zero_time()) {
                log.preferred_duration = duration;
                log.timeline_in = request.target.position;
                log.timeline_out = request.target.position + duration;
            }
            return log;
        };
    const auto append_skip_log =
        [&](const PlacementItem& item,
            TimelineLane lane,
            ValidationCode code,
            std::string message,
            std::vector<ValidationIssue> issues = {},
            std::string track_name = {},
            std::string resolved_name = {}) {
            PlacementLogEntry log = make_log_seed(item, lane);
            log.skipped = true;
            log.action = "skip";
            log.note = message;
            log.track_name = track_name.empty()
                ? derive_track_name(request,
                                    item,
                                    lane,
                                    derive_track_domain(request, item))
                : std::move(track_name);
            if (!resolved_name.empty()) {
                log.resolved_name = std::move(resolved_name);
            }
            log.issues = std::move(issues);
            if (log.issues.empty()) {
                log.issues.push_back(
                    {ValidationSeverity::Error, code, "placement", message});
            }
            journal_.push_back(std::move(log));
            log_recorded.emit(journal_.back());
        };
    const auto append_journal_log =
        [&](PlacementLogEntry log) {
            journal_.push_back(std::move(log));
            log_recorded.emit(journal_.back());
        };

    for (size_t item_index = 0; item_index < request.items.size(); ++item_index) {
        PlacementItem item = request.items[item_index];
        if (is_sequence_item(item) && !item.nested_sequence) {
            const u64 sequence_uid = referenced_sequence_uid(item);
            if (sequence_uid != 0) {
                const auto it = sequence_registry_.find(sequence_uid);
                if (it != sequence_registry_.end()) {
                    item.nested_sequence = it->second.sequence;
                }
            }
        }
        const TimelineLane lane = derive_lane(request, item);
        ValidationResult validation = validation_gate.validate(item, *request.sequence);

        if (has_error_issue(validation)) {
            std::string message = "Validation failed";
            ValidationCode code = ValidationCode::NotEditable;
            for (const auto& issue : validation.issues) {
                if (issue.severity == ValidationSeverity::Error) {
                    message = issue.message;
                    code = issue.code;
                    break;
                }
            }
            result.skipped.push_back(make_skip_issue(item_index, item, code, message));
            append_skip_log(item, lane, code, message, validation.issues);
            continue;
        }

        const Rational duration = positive_duration_or_default(item, *request.sequence);
        if (duration <= zero_time()) {
            const std::string message = "Placement item has no usable duration";
            result.skipped.push_back(
                make_skip_issue(item_index, item, ValidationCode::InvalidDuration,
                                message));
            append_skip_log(item, lane, ValidationCode::InvalidDuration, message,
                            validation.issues);
            continue;
        }

        auto duplicates = enforce_duplicate_policies(request, item, lane, *request.sequence);
        if (!duplicates.ok()) {
            ValidationCode code = item.grouping.version_id.empty()
                ? ValidationCode::DuplicateAsset
                : ValidationCode::DuplicateVersion;
            const std::string message = duplicates.error().message();
            result.skipped.push_back(
                make_skip_issue(item_index, item, code, message));
            append_skip_log(item, lane, code, message);
            continue;
        }

        bool name_rejected = false;
        const std::string resolved_name =
            resolve_name(request, item, *request.sequence, lane, name_rejected);
        if (name_rejected) {
            const std::string message = "Incoming clip name already exists in sequence";
            result.skipped.push_back(
                make_skip_issue(item_index, item, ValidationCode::DuplicateName,
                                message));
            append_skip_log(item, lane, ValidationCode::DuplicateName, message,
                            std::vector<ValidationIssue>{}, std::string{}, resolved_name);
            continue;
        }

        auto media_result = resolve_media_path(request, item, validation);
        if (!media_result.ok()) {
            const std::string message = media_result.error().message();
            result.skipped.push_back(
                make_skip_issue(item_index, item, ValidationCode::BrokenSourceLink,
                                message));
            append_skip_log(item, lane, ValidationCode::BrokenSourceLink, message,
                            validation.issues, std::string{}, resolved_name);
            continue;
        }

        auto track_result = resolve_track(*request.sequence, request, item, lane);
        if (!track_result.ok()) {
            const ValidationCode code = track_resolution_issue_code(track_result.error());
            const std::string message = track_result.error().message();
            result.skipped.push_back(make_skip_issue(item_index, item, code, message));
            append_skip_log(item, lane, code, message, validation.issues,
                            derive_track_name(request, item, lane, derive_track_domain(request, item)),
                            resolved_name);
            continue;
        }

        auto [track, track_index] = track_result.value();
        if (!track || track->is_locked()) {
            const std::string message = "Target track is locked or unavailable";
            result.skipped.push_back(
                make_skip_issue(item_index, item, ValidationCode::SequenceLocked,
                                message));
            append_skip_log(item, lane, ValidationCode::SequenceLocked, message,
                            validation.issues, track ? track->name() : std::string{}, resolved_name);
            continue;
        }

        const TrackDomain track_domain = derive_track_domain(request, item);
        const Rational base_position = resolve_base_position(request, *track, next_position_by_track);
        auto clip_result = build_placement_clip(item,
                                                lane,
                                                track_domain,
                                                resolved_name,
                                                media_result.value(),
                                                base_position,
                                                duration);
        if (!clip_result.ok()) {
            const ValidationCode code = is_sequence_item(item)
                ? ValidationCode::MissingSequenceSource
                : ValidationCode::MissingIdentity;
            const std::string message = clip_result.error().message();
            result.skipped.push_back(make_skip_issue(item_index, item, code, message));
            append_skip_log(item, lane, code, message, validation.issues,
                            track->name(), resolved_name);
            continue;
        }

        auto clip = clip_result.value();
        set_sequence_version_id(*clip, request.sequence_version_id);
        const std::string ingress_route = build_ingress_route(item, lane);
        const std::vector<TrackIngressSnapshotEntry> track_before =
            request.mode == PlacementMode::Insert || request.mode == PlacementMode::Overwrite
            ? snapshot_track_ingress(*track)
            : std::vector<TrackIngressSnapshotEntry>{};
        apply_placement_mode(*track, clip, request.mode);
        const std::vector<TrackIngressSnapshotEntry> track_after =
            request.mode == PlacementMode::Insert || request.mode == PlacementMode::Overwrite
            ? snapshot_track_ingress(*track)
            : std::vector<TrackIngressSnapshotEntry>{};
        const auto impact_logs =
            collect_track_impact_logs(request,
                                      result.batch_id,
                                      *track,
                                      track_before,
                                      track_after,
                                      clip->stable_id());

        ClipIngressInfo clip_info;
        describe_clip(*track, *clip, clip_info);

        PlacementRecord record;
        record.item_index = item_index;
        record.batch_id = result.batch_id;
        record.clip_id = clip_info.clip_id;
        record.asset_id = clip_info.asset_id;
        record.asset_key = clip_info.asset_key.empty()
            ? asset_identity_key(clip_info)
            : clip_info.asset_key;
        record.collection_id = clip_info.collection.collection_id;
        record.collection_kind = clip_info.collection.kind;
        record.collection_key = clip_info.collection.collection_key;
        record.collection_label = clip_info.collection.label;
        record.source_bin_id = clip_info.collection.source_bin_id;
        record.origin_group_id = clip_info.origin_group_id;
        record.origin_group_label = clip_info.origin_group_label;
        record.candidate_set_id = clip_info.candidate_set_id;
        record.candidate_set_label = clip_info.candidate_set_label;
        record.shooting_day_id = clip_info.shooting_day_id;
        record.camera_angle_id = clip_info.camera_angle_id;
        record.character_id = clip_info.character_id;
        record.source_path = clip_info.source_path;
        record.proxy_path = clip_info.proxy_path;
        record.resolved_media_path = media_result.value().resolved_path;
        record.sequence_version_id = request.sequence_version_id;
        record.version_id = clip_info.version_id;
        record.version_order = clip_info.version_order;
        record.review_round_id = clip_info.review_round_id.empty()
            ? request.review_round_id
            : clip_info.review_round_id;
        record.tags = clip_info.tags;
        record.track_index = track_index;
        record.track_domain = clip_info.track_domain;
        record.content_kind = clip_info.content_kind;
        record.source_sequence_uid = clip_info.source_sequence_uid;
        record.timeline_in = clip->in_point();
        record.timeline_out = clip->out_point();
        record.resolved_name = resolved_name;
        record.track_name = track->name();
        record.ingress_route = ingress_route;
        record.lane = lane;
        record.candidate = clip_info.candidate;
        record.used_proxy = media_result.value().used_proxy;
        record.offline_placeholder = media_result.value().offline_placeholder;
        record.adopted = clip_info.adopted;
        record.is_reflux = clip_info.is_reflux;
        record.issues = validation.issues;
        record.issues.insert(record.issues.end(),
                             media_result.value().issues.begin(),
                             media_result.value().issues.end());
        result.placed.push_back(record);

        PlacementLogEntry log = make_log_seed(item, lane);
        log.clip_id = clip_info.clip_id;
        log.track_domain = clip_info.track_domain;
        log.content_kind = clip_info.content_kind;
        log.source_sequence_uid = clip_info.source_sequence_uid;
        log.resolved_name = resolved_name;
        log.resolved_media_path = media_result.value().resolved_path;
        log.track_name = track->name();
        log.ingress_route = ingress_route;
        log.timeline_in = clip->in_point();
        log.timeline_out = clip->out_point();
        log.preferred_duration = clip->duration();
        log.used_proxy = media_result.value().used_proxy;
        log.offline_placeholder = media_result.value().offline_placeholder;
        log.candidate = clip_info.candidate;
        log.adopted = clip_info.adopted;
        log.is_reflux = clip_info.is_reflux;
        log.action = request.mode == PlacementMode::Overwrite ? "overwrite"
                    : request.mode == PlacementMode::Insert ? "insert"
                    : request.mode == PlacementMode::Append ? "append"
                    : "drag_drop";
        if (item.is_reflux) {
            log.note = "validated_reflux";
        } else if (media_result.value().offline_placeholder) {
            log.note = "offline_placeholder";
        } else if (media_result.value().used_proxy) {
            log.note = "proxy_branch";
        }
        log.issues = record.issues;

        append_journal_log(std::move(log));
        for (auto& impact_log : impact_logs) {
            append_journal_log(std::move(impact_log));
        }

        next_position_by_track[track] = clip->out_point() + request.target.gap_after;
    }

    batch_placed.emit(result);
    return result;
}

AssetReferenceSummary AssetIngress::reference_summary(const AssetReferenceQuery& query) const {
    AssetReferenceSummary summary;
    summary.asset_id = query.asset_id;
    summary.asset_key = query.asset_key;

    std::unordered_set<u64> sequence_ids;
    std::unordered_set<std::string> version_ids;
    std::unordered_set<std::string> review_round_ids;

    for (const auto& [uid, registration] : sequence_registry_) {
        if (!registration.sequence) {
            continue;
        }

        for_each_clip(*registration.sequence, [&](const ::hola::TrackNode& track,
                                                  const ::hola::ClipNode& clip) {
            ClipIngressInfo clip_info;
            if (!describe_clip(track, clip, clip_info) || !matches_query(query, clip_info)) {
                return;
            }

            if (summary.asset_id.is_nil() && !clip_info.asset_id.is_nil()) {
                summary.asset_id = clip_info.asset_id;
            }
            if (summary.asset_key.empty()) {
                summary.asset_key = clip_info.asset_key.empty()
                    ? asset_identity_key(clip_info)
                    : clip_info.asset_key;
            }
            if (summary.display_name.empty()) {
                summary.display_name = clip_info.display_name;
            }
            if (summary.source_path.empty()) {
                summary.source_path = clip_info.source_path;
            }
            if (summary.proxy_path.empty()) {
                summary.proxy_path = clip_info.proxy_path;
            }

            ++summary.clip_count;
            sequence_ids.insert(uid);

            if (clip_info.candidate) {
                ++summary.candidate_count;
            }
            if (clip_info.adopted) {
                ++summary.adopted_count;
            }
            if (clip_info.used_proxy) {
                ++summary.proxy_count;
            }
            if (clip_info.offline_placeholder) {
                ++summary.offline_placeholder_count;
            }

            const std::string effective_sequence_version_id =
                effective_sequence_version_binding(clip_info,
                                                   registration.sequence_version_id);
            const std::string version_id =
                effective_version_binding(clip_info, registration.sequence_version_id);
            if (!version_id.empty()) {
                version_ids.insert(version_id);
            }

            const std::string review_round_id = effective_review_round_binding(
                clip_info,
                registration.review_round_id);
            if (!review_round_id.empty()) {
                review_round_ids.insert(review_round_id);
            }

            AssetReferenceSite site;
            site.sequence_uid = uid;
            site.sequence_name = registration.sequence->name();
            site.sequence_version_id = effective_sequence_version_id;
            site.review_round_id = review_round_id;
            site.clip_id = clip_info.clip_id;
            site.collection_id = clip_info.collection.collection_id;
            site.collection_kind = clip_info.collection.kind;
            site.collection_key = clip_info.collection.collection_key;
            site.collection_label = clip_info.collection.label;
            site.source_bin_id = clip_info.collection.source_bin_id;
            site.origin_group_id = clip_info.origin_group_id;
            site.origin_group_label = clip_info.origin_group_label;
            site.candidate_set_id = clip_info.candidate_set_id;
            site.candidate_set_label = clip_info.candidate_set_label;
            site.shooting_day_id = clip_info.shooting_day_id;
            site.camera_angle_id = clip_info.camera_angle_id;
            site.character_id = clip_info.character_id;
            site.version_id = clip_info.version_id;
            site.version_order = clip_info.version_order;
            site.tags = clip_info.tags;
            site.source_path = clip_info.source_path;
            site.proxy_path = clip_info.proxy_path;
            site.resolved_media_path = clip_info.resolved_media_path;
            site.source_in = clip_info.source_in;
            site.source_out = clip_info.source_out;
            site.preferred_duration = clip_info.preferred_duration;
            site.track_name = track.name();
            site.track_domain = clip_info.track_domain;
            site.content_kind = clip_info.content_kind;
            site.editability_spec = clip_info.editability_spec;
            site.ingress_route = clip_info.ingress_route;
            site.lane = clip_info.lane;
            site.used_proxy = clip_info.used_proxy;
            site.offline_placeholder = clip_info.offline_placeholder;
            site.candidate = clip_info.candidate;
            site.adopted = clip_info.adopted;
            site.is_reflux = clip_info.is_reflux;
            summary.sites.push_back(std::move(site));
        });
    }

    summary.sequence_count = static_cast<i32>(sequence_ids.size());
    summary.version_count = static_cast<i32>(version_ids.size());
    summary.review_round_count = static_cast<i32>(review_round_ids.size());
    return summary;
}

std::vector<AssetReferenceSummary> AssetIngress::reference_summaries(
    const std::vector<AssetReferenceQuery>& queries) const {
    std::vector<AssetReferenceSummary> summaries;
    summaries.reserve(queries.size());
    for (const auto& query : queries) {
        summaries.push_back(reference_summary(query));
    }
    return summaries;
}

CollectionReferenceSummary AssetIngress::collection_reference_summary(
    const CollectionReferenceQuery& query) const {
    CollectionReferenceSummary summary;
    summary.collection_id = query.collection_id;
    summary.kind = query.kind;
    summary.collection_key = normalized_query_collection_key(query);
    summary.collection_label = query.collection_label;
    summary.source_bin_id = query.source_bin_id;

    std::unordered_set<std::string> asset_keys;
    std::unordered_set<u64> sequence_ids;
    std::unordered_set<std::string> version_ids;
    std::unordered_set<std::string> review_round_ids;

    for (const auto& [uid, registration] : sequence_registry_) {
        if (!registration.sequence) {
            continue;
        }

        for_each_clip(*registration.sequence, [&](const ::hola::TrackNode& track,
                                                  const ::hola::ClipNode& clip) {
            ClipIngressInfo clip_info;
            if (!describe_clip(track, clip, clip_info)) {
                return;
            }

            if (!matches_collection_query(query,
                                          clip_info,
                                          registration.sequence_version_id,
                                          registration.review_round_id)) {
                return;
            }

            if (summary.collection_id.is_nil() && !clip_info.collection.collection_id.is_nil()) {
                summary.collection_id = clip_info.collection.collection_id;
            }
            if (query.require_kind_match
                || !query.collection_id.is_nil()
                || !query.collection_key.empty()) {
                summary.kind = clip_info.collection.kind;
            }
            if (summary.collection_key.empty()) {
                summary.collection_key = clip_info.collection.collection_key;
            }
            if (summary.collection_label.empty()) {
                summary.collection_label = clip_info.collection.label;
            }
            if (summary.source_bin_id.empty()) {
                summary.source_bin_id = clip_info.collection.source_bin_id;
            }
            if (clip_info.collection.kind == CollectionKind::VersionSet
                && clip_info.version_order > summary.version_order) {
                summary.version_order = clip_info.version_order;
            }

            ++summary.clip_count;
            sequence_ids.insert(uid);

            if (clip_info.candidate) {
                ++summary.candidate_count;
            }
            if (clip_info.adopted) {
                ++summary.adopted_count;
            }
            if (clip_info.used_proxy) {
                ++summary.proxy_count;
            }
            if (clip_info.offline_placeholder) {
                ++summary.offline_placeholder_count;
            }

            std::string asset_key = asset_identity_key(clip_info);
            if (!asset_key.empty()) {
                asset_keys.insert(asset_key);
            }

            const std::string effective_sequence_version_id =
                effective_sequence_version_binding(clip_info,
                                                   registration.sequence_version_id);
            const std::string version_id =
                effective_version_binding(clip_info, registration.sequence_version_id);
            if (!version_id.empty()) {
                version_ids.insert(version_id);
            }

            const std::string review_round_id = effective_review_round_binding(
                clip_info,
                registration.review_round_id);
            if (!review_round_id.empty()) {
                review_round_ids.insert(review_round_id);
            }

            CollectionReferenceSite site;
            site.asset_id = clip_info.asset_id;
            site.asset_key = clip_info.asset_key.empty()
                ? asset_identity_key(clip_info)
                : clip_info.asset_key;
            site.display_name = clip_info.display_name;
            site.sequence_uid = uid;
            site.sequence_name = registration.sequence->name();
            site.sequence_version_id = effective_sequence_version_id;
            site.review_round_id = review_round_id;
            site.clip_id = clip_info.clip_id;
            site.collection_id = clip_info.collection.collection_id;
            site.collection_kind = clip_info.collection.kind;
            site.collection_key = clip_info.collection.collection_key;
            site.collection_label = clip_info.collection.label;
            site.source_bin_id = clip_info.collection.source_bin_id;
            site.origin_group_id = clip_info.origin_group_id;
            site.origin_group_label = clip_info.origin_group_label;
            site.candidate_set_id = clip_info.candidate_set_id;
            site.candidate_set_label = clip_info.candidate_set_label;
            site.shooting_day_id = clip_info.shooting_day_id;
            site.camera_angle_id = clip_info.camera_angle_id;
            site.character_id = clip_info.character_id;
            site.version_id = clip_info.version_id;
            site.version_order = clip_info.version_order;
            site.tags = clip_info.tags;
            site.source_path = clip_info.source_path;
            site.proxy_path = clip_info.proxy_path;
            site.resolved_media_path = clip_info.resolved_media_path;
            site.source_in = clip_info.source_in;
            site.source_out = clip_info.source_out;
            site.preferred_duration = clip_info.preferred_duration;
            site.track_name = track.name();
            site.track_domain = clip_info.track_domain;
            site.content_kind = clip_info.content_kind;
            site.editability_spec = clip_info.editability_spec;
            site.ingress_route = clip_info.ingress_route;
            site.lane = clip_info.lane;
            site.used_proxy = clip_info.used_proxy;
            site.offline_placeholder = clip_info.offline_placeholder;
            site.candidate = clip_info.candidate;
            site.adopted = clip_info.adopted;
            site.is_reflux = clip_info.is_reflux;
            summary.sites.push_back(std::move(site));
        });
    }

    summary.asset_count = static_cast<i32>(asset_keys.size());
    summary.sequence_count = static_cast<i32>(sequence_ids.size());
    summary.version_count = static_cast<i32>(version_ids.size());
    summary.review_round_count = static_cast<i32>(review_round_ids.size());
    return summary;
}

std::vector<CollectionReferenceSummary> AssetIngress::collection_reference_summaries(
    const std::vector<CollectionReferenceQuery>& queries) const {
    std::vector<CollectionReferenceSummary> summaries;
    summaries.reserve(queries.size());
    for (const auto& query : queries) {
        summaries.push_back(collection_reference_summary(query));
    }
    return summaries;
}

std::vector<CollectionAssetReferenceSummary> AssetIngress::collection_asset_reference_summaries(
    const CollectionReferenceQuery& query) const {
    struct Accumulator {
        CollectionAssetReferenceSummary summary;
        std::unordered_set<u64> sequence_ids;
        std::unordered_set<std::string> version_ids;
        std::unordered_set<std::string> review_round_ids;
    };

    std::vector<Accumulator> accumulators;
    std::unordered_map<std::string, size_t> index_by_key;

    for (const auto& [uid, registration] : sequence_registry_) {
        if (!registration.sequence) {
            continue;
        }

        for_each_clip(*registration.sequence, [&](const ::hola::TrackNode& track,
                                                  const ::hola::ClipNode& clip) {
            ClipIngressInfo clip_info;
            if (!describe_clip(track, clip, clip_info)) {
                return;
            }

            if (!matches_collection_query(query,
                                          clip_info,
                                          registration.sequence_version_id,
                                          registration.review_round_id)) {
                return;
            }

            std::string key = asset_identity_key(clip_info);
            if (key.empty()) {
                key = clip_info.clip_id.to_string();
            }

            auto [it, inserted] = index_by_key.emplace(key, accumulators.size());
            if (inserted) {
                Accumulator accumulator;
                accumulator.summary.asset_id = clip_info.asset_id;
                accumulator.summary.asset_key = clip_info.asset_key.empty()
                    ? key
                    : clip_info.asset_key;
                accumulator.summary.display_name = clip_info.display_name;
                accumulator.summary.source_path = clip_info.source_path;
                accumulator.summary.proxy_path = clip_info.proxy_path;
                accumulators.push_back(std::move(accumulator));
            }

            auto& accumulator = accumulators[it->second];
            auto& summary = accumulator.summary;
            ++summary.clip_count;
            accumulator.sequence_ids.insert(uid);

            if (clip_info.candidate) {
                ++summary.candidate_count;
            }
            if (clip_info.adopted) {
                ++summary.adopted_count;
            }
            if (clip_info.used_proxy) {
                ++summary.proxy_count;
            }
            if (clip_info.offline_placeholder) {
                ++summary.offline_placeholder_count;
            }

            const std::string effective_sequence_version_id =
                effective_sequence_version_binding(clip_info,
                                                   registration.sequence_version_id);
            const std::string version_id =
                effective_version_binding(clip_info, registration.sequence_version_id);
            if (!version_id.empty()) {
                accumulator.version_ids.insert(version_id);
            }

            const std::string review_round_id = effective_review_round_binding(
                clip_info,
                registration.review_round_id);
            if (!review_round_id.empty()) {
                accumulator.review_round_ids.insert(review_round_id);
            }

            AssetReferenceSite site;
            site.sequence_uid = uid;
            site.sequence_name = registration.sequence->name();
            site.sequence_version_id = effective_sequence_version_id;
            site.review_round_id = review_round_id;
            site.clip_id = clip_info.clip_id;
            site.collection_id = clip_info.collection.collection_id;
            site.collection_kind = clip_info.collection.kind;
            site.collection_key = clip_info.collection.collection_key;
            site.collection_label = clip_info.collection.label;
            site.source_bin_id = clip_info.collection.source_bin_id;
            site.origin_group_id = clip_info.origin_group_id;
            site.origin_group_label = clip_info.origin_group_label;
            site.candidate_set_id = clip_info.candidate_set_id;
            site.candidate_set_label = clip_info.candidate_set_label;
            site.shooting_day_id = clip_info.shooting_day_id;
            site.camera_angle_id = clip_info.camera_angle_id;
            site.character_id = clip_info.character_id;
            site.version_id = clip_info.version_id;
            site.version_order = clip_info.version_order;
            site.tags = clip_info.tags;
            site.source_path = clip_info.source_path;
            site.proxy_path = clip_info.proxy_path;
            site.resolved_media_path = clip_info.resolved_media_path;
            site.source_in = clip_info.source_in;
            site.source_out = clip_info.source_out;
            site.preferred_duration = clip_info.preferred_duration;
            site.track_name = track.name();
            site.track_domain = clip_info.track_domain;
            site.content_kind = clip_info.content_kind;
            site.editability_spec = clip_info.editability_spec;
            site.ingress_route = clip_info.ingress_route;
            site.lane = clip_info.lane;
            site.used_proxy = clip_info.used_proxy;
            site.offline_placeholder = clip_info.offline_placeholder;
            site.candidate = clip_info.candidate;
            site.adopted = clip_info.adopted;
            site.is_reflux = clip_info.is_reflux;
            summary.sites.push_back(std::move(site));
        });
    }

    std::vector<CollectionAssetReferenceSummary> summaries;
    summaries.reserve(accumulators.size());
    for (auto& accumulator : accumulators) {
        accumulator.summary.sequence_count = static_cast<i32>(accumulator.sequence_ids.size());
        accumulator.summary.version_count = static_cast<i32>(accumulator.version_ids.size());
        accumulator.summary.review_round_count =
            static_cast<i32>(accumulator.review_round_ids.size());
        summaries.push_back(std::move(accumulator.summary));
    }

    std::sort(summaries.begin(), summaries.end(),
              [](const CollectionAssetReferenceSummary& lhs,
                 const CollectionAssetReferenceSummary& rhs) {
                  const std::string_view lhs_name = lhs.display_name.empty()
                      ? std::string_view(lhs.asset_key)
                      : std::string_view(lhs.display_name);
                  const std::string_view rhs_name = rhs.display_name.empty()
                      ? std::string_view(rhs.asset_key)
                      : std::string_view(rhs.display_name);
                  if (lhs_name == rhs_name) {
                      return lhs.asset_key < rhs.asset_key;
                  }
                  return lhs_name < rhs_name;
              });

    return summaries;
}

std::vector<PlacementLogEntry> AssetIngress::clip_log(const StableId& clip_id) const {
    std::vector<PlacementLogEntry> result;
    for (const auto& entry : journal_) {
        if (entry.clip_id == clip_id) {
            result.push_back(entry);
        }
    }
    return result;
}

std::vector<PlacementLogEntry> AssetIngress::batch_log(const StableId& batch_id) const {
    std::vector<PlacementLogEntry> result;
    for (const auto& entry : journal_) {
        if (entry.batch_id == batch_id) {
            result.push_back(entry);
        }
    }
    return result;
}

std::vector<PlacementLogEntry> AssetIngress::asset_log(const AssetReferenceQuery& query) const {
    std::vector<PlacementLogEntry> result;
    for (const auto& entry : journal_) {
        if ((!query.asset_id.is_nil() && entry.asset_id == query.asset_id)
            || (!query.asset_key.empty() && entry.asset_key == query.asset_key)
            || (!query.source_path.empty()
                && (entry.source_path == query.source_path
                    || entry.proxy_path == query.source_path
                    || entry.resolved_media_path == query.source_path))) {
            result.push_back(entry);
        }
    }
    return result;
}

std::vector<PlacementLogEntry> AssetIngress::collection_log(
    const CollectionReferenceQuery& query) const {
    std::vector<PlacementLogEntry> result;
    for (const auto& entry : journal_) {
        if (matches_collection_query(query, entry)) {
            result.push_back(entry);
        }
    }
    return result;
}

} // namespace hola::timeline
