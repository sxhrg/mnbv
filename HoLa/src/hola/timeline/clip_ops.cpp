#include "hola/timeline/clip_ops.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace hola {
namespace {

constexpr const char* kDomain = "timeline.clip_ops";

Rational zero_time() {
    return Rational(0);
}

Rational abs_rational(const Rational& value) {
    return value < zero_time() ? -value : value;
}

std::string derived_clip_name(std::string_view media_path) {
    if (media_path.empty()) {
        return "Clip";
    }

    const std::filesystem::path path(media_path);
    const std::string filename = path.filename().string();
    return filename.empty() ? std::string(media_path) : filename;
}

bool clip_name_tracks_media_path(const ClipNode& clip) {
    const std::string current_name = clip.name();
    if (current_name.empty()) {
        return true;
    }

    const std::string derived_name = derived_clip_name(clip.media_path());
    return current_name == clip.media_path() || current_name == derived_name;
}

bool clip_name_tracks_ingress_identity(const ClipNode& clip) {
    if (const auto* asset_clip =
            dynamic_cast<const timeline::AssetEntryClipNode*>(&clip)) {
        return clip.name() == asset_clip->display_name();
    }
    if (const auto* sequence_clip =
            dynamic_cast<const timeline::SequenceEntryClipNode*>(&clip)) {
        return clip.name() == sequence_clip->display_name();
    }
    return false;
}

auto& track_container(Sequence& sequence, TrackNode::Type track_type) {
    return track_type == TrackNode::Type::Audio
        ? sequence.timeline()->audio_tracks()
        : sequence.timeline()->video_tracks();
}

const auto& track_container(const Sequence& sequence, TrackNode::Type track_type) {
    return track_type == TrackNode::Type::Audio
        ? sequence.timeline()->audio_tracks()
        : sequence.timeline()->video_tracks();
}

Result<TrackNode*> resolve_track(Sequence& sequence,
                                 TrackNode::Type track_type,
                                 i32 track_index) {
    if (track_index < 0) {
        return Status::invalid_argument("Track index cannot be negative", kDomain);
    }

    auto& tracks = track_container(sequence, track_type);
    if (track_index >= static_cast<i32>(tracks.size()) || !tracks[static_cast<size_t>(track_index)]) {
        return Status::not_found("Track index is out of range", kDomain);
    }

    return tracks[static_cast<size_t>(track_index)].get();
}

Result<std::shared_ptr<ClipNode>> resolve_clip(Sequence& sequence,
                                               TrackNode::Type track_type,
                                               i32 track_index,
                                               i32 clip_index) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    if (clip_index < 0) {
        return Status::invalid_argument("Clip index cannot be negative", kDomain);
    }

    const auto& clips = track.value()->clips();
    if (clip_index >= static_cast<i32>(clips.size()) || !clips[static_cast<size_t>(clip_index)]) {
        return Status::not_found("Clip index is out of range", kDomain);
    }

    return clips[static_cast<size_t>(clip_index)];
}

std::shared_ptr<ClipNode> clone_clip_segment(const ClipNode& clip,
                                             const Rational& new_in,
                                             const Rational& new_out,
                                             const Rational& new_media_in) {
    auto clone = std::dynamic_pointer_cast<ClipNode>(clip.copy());
    if (!clone) {
        return nullptr;
    }

    clone->set_in_point(new_in);
    clone->set_out_point(new_out);
    clone->set_media_in(new_media_in);
    return clone;
}

Result<void> validate_positive_duration(const Rational& duration,
                                        std::string_view what) {
    if (duration <= zero_time()) {
        return Status::invalid_argument(std::string(what) + " must be positive", kDomain);
    }
    return {};
}

Result<void> validate_non_negative_media_in(const Rational& media_in) {
    if (media_in < zero_time()) {
        return Status::invalid_argument("Clip source offset cannot become negative", kDomain);
    }
    return {};
}

timeline::TrackDomain track_domain_for_replacement(
    TrackNode::Type track_type,
    timeline::PlacementContentKind content_kind) {
    switch (content_kind) {
    case timeline::PlacementContentKind::AudioClip:
        return timeline::TrackDomain::Audio;
    case timeline::PlacementContentKind::NestedSequence:
    case timeline::PlacementContentKind::VideoClip:
    default:
        return track_type == TrackNode::Type::Audio
            ? timeline::TrackDomain::Audio
            : timeline::TrackDomain::Video;
    }
}

Result<void> validate_replacement_content_kind(
    TrackNode::Type track_type,
    timeline::PlacementContentKind content_kind) {
    if (content_kind == timeline::PlacementContentKind::NestedSequence
        && track_type == TrackNode::Type::Audio) {
        return Status::invalid_argument(
            "Nested sequence replacement requires a video track",
            kDomain);
    }
    if (content_kind == timeline::PlacementContentKind::AudioClip
        && track_type != TrackNode::Type::Audio) {
        return Status::invalid_argument(
            "Audio replacement requires an audio track",
            kDomain);
    }
    if (content_kind != timeline::PlacementContentKind::AudioClip
        && track_type == TrackNode::Type::Audio) {
        return Status::invalid_argument(
            "Video or nested-sequence replacement requires a video track",
            kDomain);
    }
    return {};
}

bool is_offline_media_path(std::string_view media_path) {
    return media_path.starts_with("offline://");
}

std::string resolved_replacement_media_path(
    const timeline::PlacementItem& item,
    std::string_view explicit_resolved_path) {
    if (!explicit_resolved_path.empty()) {
        return std::string(explicit_resolved_path);
    }
    if (item.content_kind == timeline::PlacementContentKind::NestedSequence) {
        return {};
    }
    if (!item.identity.source_path.empty()) {
        return item.identity.source_path;
    }
    return item.identity.proxy_path;
}

timeline::TimelineLane derive_replacement_lane(
    const timeline::PlacementItem& item,
    const ClipNode& clip) {
    if (item.candidate_only
        || item.grouping.collection.kind == timeline::CollectionKind::CandidateSet) {
        return timeline::TimelineLane::Candidate;
    }
    if (item.adopted) {
        return timeline::TimelineLane::Adopted;
    }
    if (const auto* asset_clip =
            dynamic_cast<const timeline::AssetEntryClipNode*>(&clip)) {
        return asset_clip->lane();
    }
    if (const auto* sequence_clip =
            dynamic_cast<const timeline::SequenceEntryClipNode*>(&clip)) {
        return sequence_clip->lane();
    }
    return timeline::TimelineLane::Adopted;
}

std::string derived_replacement_label(const ClipNode& clip,
                                      const timeline::PlacementItem& item,
                                      std::string_view resolved_media_path) {
    if (!item.identity.display_name.empty()) {
        return item.identity.display_name;
    }
    if (item.content_kind == timeline::PlacementContentKind::NestedSequence
        && item.nested_sequence != nullptr) {
        return item.nested_sequence->name();
    }
    if (!resolved_media_path.empty()) {
        return derived_clip_name(resolved_media_path);
    }
    if (!item.identity.asset_key.empty()) {
        return item.identity.asset_key;
    }
    return clip.name();
}

void shift_following_clips(TrackNode& track,
                           const Rational& start_time,
                           const Rational& delta,
                           const StableId& excluded_clip_id = {}) {
    if (delta.is_zero()) {
        return;
    }

    for (const auto& clip : track.clips()) {
        if (!clip || clip->stable_id() == excluded_clip_id) {
            continue;
        }
        if (clip->in_point() < start_time) {
            continue;
        }
        clip->set_in_point(clip->in_point() + delta);
        clip->set_out_point(clip->out_point() + delta);
    }
}

void insert_range(TrackNode& track, const std::shared_ptr<ClipNode>& incoming) {
    const Rational insert_time = incoming->in_point();
    const Rational delta = incoming->duration();
    if (delta <= zero_time()) {
        track.add_clip(incoming);
        return;
    }

    std::vector<std::shared_ptr<ClipNode>> to_add;
    for (const auto& clip : track.clips()) {
        if (!clip) {
            continue;
        }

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

void overwrite_range(TrackNode& track, const std::shared_ptr<ClipNode>& incoming) {
    const Rational overwrite_in = incoming->in_point();
    const Rational overwrite_out = incoming->out_point();

    std::vector<ClipNode*> to_remove;
    std::vector<std::shared_ptr<ClipNode>> to_add;

    struct ClipState {
        ClipNode* clip = nullptr;
        Rational in;
        Rational out;
        Rational media_in;
    };
    std::vector<ClipState> overlaps;

    for (const auto& clip : track.clips()) {
        if (!clip) {
            continue;
        }

        if (clip->in_point() >= overwrite_in && clip->out_point() <= overwrite_out) {
            to_remove.push_back(clip.get());
            continue;
        }

        if (clip->in_point() < overwrite_out && clip->out_point() > overwrite_in) {
            overlaps.push_back({clip.get(), clip->in_point(), clip->out_point(), clip->media_in()});
        }
    }

    for (ClipNode* clip : to_remove) {
        track.remove_clip(clip);
    }

    for (const ClipState& state : overlaps) {
        bool clip_exists = false;
        for (const auto& existing : track.clips()) {
            if (existing.get() == state.clip) {
                clip_exists = true;
                break;
            }
        }
        if (!clip_exists) {
            continue;
        }

        if (state.in < overwrite_in && state.out > overwrite_out) {
            state.clip->set_out_point(overwrite_in);
            auto right = clone_clip_segment(*state.clip,
                                            overwrite_out,
                                            state.out,
                                            state.media_in + (overwrite_out - state.in));
            if (right) {
                to_add.push_back(std::move(right));
            }
            continue;
        }

        if (state.in < overwrite_in) {
            state.clip->set_out_point(overwrite_in);
            continue;
        }

        if (state.out > overwrite_out) {
            const Rational delta = overwrite_out - state.in;
            state.clip->set_media_in(state.media_in + delta);
            state.clip->set_in_point(overwrite_out);
        }
    }

    for (auto& clip : to_add) {
        track.add_clip(clip);
    }
    track.add_clip(incoming);
}

Result<void> create_basic_clip(Sequence& sequence,
                               TrackNode::Type track_type,
                               i32 track_index,
                               const Rational& in_point,
                               const Rational& duration,
                               std::string_view media_path,
                               bool overwrite) {
    HOLA_TRY(validate_positive_duration(duration, "Clip duration"));

    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(in_point);
    clip->set_out_point(in_point + duration);
    clip->set_media_in(Rational());
    clip->set_media_path(std::string(media_path));
    clip->set_label(derived_clip_name(media_path));

    if (overwrite) {
        overwrite_range(*track.value(), clip);
    } else {
        insert_range(*track.value(), clip);
    }
    return {};
}

std::vector<ClipNode*> ordered_clips(const TrackNode& track) {
    std::vector<ClipNode*> ordered;
    ordered.reserve(track.clips().size());
    for (const auto& clip : track.clips()) {
        if (clip) {
            ordered.push_back(clip.get());
        }
    }

    std::sort(ordered.begin(), ordered.end(), [](const ClipNode* lhs, const ClipNode* rhs) {
        if (lhs == rhs) {
            return false;
        }
        if (!lhs) {
            return false;
        }
        if (!rhs) {
            return true;
        }
        if (lhs->in_point() != rhs->in_point()) {
            return lhs->in_point() < rhs->in_point();
        }
        return lhs->stable_id() < rhs->stable_id();
    });
    return ordered;
}

Result<std::pair<ClipNode*, ClipNode*>> resolve_boundary_pair_at_playhead(
    Sequence& sequence,
    TrackNode::Type track_type,
    i32 track_index,
    const Rational& playhead_time) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    const auto ordered = ordered_clips(*track.value());
    if (ordered.size() < 2) {
        return Status::failed_precondition("Track does not contain an editable clip boundary",
                                           kDomain);
    }

    ClipNode* best_left = nullptr;
    ClipNode* best_right = nullptr;
    Rational best_distance;
    bool found = false;

    for (size_t index = 0; index + 1 < ordered.size(); ++index) {
        ClipNode* left = ordered[index];
        ClipNode* right = ordered[index + 1];
        if (!left || !right) {
            continue;
        }
        if (playhead_time < left->in_point() || playhead_time > right->out_point()) {
            continue;
        }

        const Rational distance = abs_rational(playhead_time - right->in_point());
        if (!found || distance < best_distance) {
            best_left = left;
            best_right = right;
            best_distance = distance;
            found = true;
        }
    }

    if (!found) {
        return Status::not_found("No editable boundary was found at the requested playhead",
                                 kDomain);
    }

    return std::make_pair(best_left, best_right);
}

Result<void> roll_boundary(ClipNode& left,
                           ClipNode& right,
                           const Rational& new_boundary_time) {
    if (new_boundary_time <= left.in_point()) {
        return Status::invalid_argument("Boundary cannot move before the left clip starts",
                                        kDomain);
    }
    if (new_boundary_time >= right.out_point()) {
        return Status::invalid_argument("Boundary cannot move beyond the right clip end",
                                        kDomain);
    }

    const Rational delta = new_boundary_time - right.in_point();
    const Rational new_media_in = right.media_in() + delta;
    HOLA_TRY(validate_non_negative_media_in(new_media_in));

    left.set_out_point(new_boundary_time);
    right.set_media_in(new_media_in);
    right.set_in_point(new_boundary_time);
    return {};
}

} // namespace

Result<void> insert_clip(Sequence& sequence,
                         i32 track_index,
                         const Rational& in_point,
                         const Rational& duration,
                         std::string_view media_path) {
    return insert_clip(sequence,
                       TrackNode::Type::Video,
                       track_index,
                       in_point,
                       duration,
                       media_path);
}

Result<void> insert_clip(Sequence& sequence,
                         TrackNode::Type track_type,
                         i32 track_index,
                         const Rational& in_point,
                         const Rational& duration,
                         std::string_view media_path) {
    return create_basic_clip(sequence,
                             track_type,
                             track_index,
                             in_point,
                             duration,
                             media_path,
                             false);
}

Result<void> overwrite_clip(Sequence& sequence,
                            i32 track_index,
                            const Rational& in_point,
                            const Rational& duration,
                            std::string_view media_path) {
    return overwrite_clip(sequence,
                          TrackNode::Type::Video,
                          track_index,
                          in_point,
                          duration,
                          media_path);
}

Result<void> overwrite_clip(Sequence& sequence,
                            TrackNode::Type track_type,
                            i32 track_index,
                            const Rational& in_point,
                            const Rational& duration,
                            std::string_view media_path) {
    return create_basic_clip(sequence,
                             track_type,
                             track_index,
                             in_point,
                             duration,
                             media_path,
                             true);
}

Result<void> replace_clip(Sequence& sequence,
                          i32 track_index,
                          i32 clip_index,
                          std::string_view media_path,
                          const Rational& media_in) {
    return replace_clip(sequence,
                        TrackNode::Type::Video,
                        track_index,
                        clip_index,
                        media_path,
                        media_in);
}

Result<void> replace_clip(Sequence& sequence,
                          TrackNode::Type track_type,
                          i32 track_index,
                          i32 clip_index,
                          std::string_view media_path,
                          const Rational& media_in) {
    HOLA_TRY(validate_non_negative_media_in(media_in));

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    const bool update_label = clip_name_tracks_media_path(*clip.value());
    clip.value()->set_media_path(std::string(media_path));
    clip.value()->set_media_in(media_in);
    if (update_label) {
        clip.value()->set_label(derived_clip_name(media_path));
    }
    return {};
}

Result<void> replace_ingress_clip(Sequence& sequence,
                                  i32 track_index,
                                  i32 clip_index,
                                  const timeline::PlacementItem& item,
                                  std::string_view resolved_media_path,
                                  std::string_view sequence_version_id,
                                  std::string_view ingress_route) {
    return replace_ingress_clip(sequence,
                                TrackNode::Type::Video,
                                track_index,
                                clip_index,
                                item,
                                resolved_media_path,
                                sequence_version_id,
                                ingress_route);
}

Result<void> replace_ingress_clip(Sequence& sequence,
                                  TrackNode::Type track_type,
                                  i32 track_index,
                                  i32 clip_index,
                                  const timeline::PlacementItem& item,
                                  std::string_view resolved_media_path,
                                  std::string_view sequence_version_id,
                                  std::string_view ingress_route) {
    HOLA_TRY(validate_non_negative_media_in(item.source_in));
    HOLA_TRY(validate_replacement_content_kind(track_type, item.content_kind));

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    const std::string resolved_path =
        resolved_replacement_media_path(item, resolved_media_path);
    const bool update_label = clip_name_tracks_media_path(*clip.value())
        || clip_name_tracks_ingress_identity(*clip.value());
    const timeline::TimelineLane lane =
        derive_replacement_lane(item, *clip.value());
    const std::string replacement_name =
        derived_replacement_label(*clip.value(), item, resolved_path);

    if (item.content_kind == timeline::PlacementContentKind::NestedSequence) {
        auto* sequence_clip =
            dynamic_cast<timeline::SequenceEntryClipNode*>(clip.value().get());
        if (!sequence_clip) {
            return Status::failed_precondition(
                "Target clip is not an ingress nested-sequence clip",
                kDomain);
        }
        if (!item.nested_sequence) {
            return Status::invalid_argument(
                "Nested-sequence replacement requires a source sequence",
                kDomain);
        }

        sequence_clip->set_source_sequence(item.nested_sequence);
        sequence_clip->set_asset_identity(item.identity);
        sequence_clip->set_grouping(item.grouping);
        sequence_clip->set_editability_spec(item.spec);
        sequence_clip->set_sequence_version_id(
            sequence_version_id.empty()
                ? sequence_clip->sequence_version_id()
                : std::string(sequence_version_id));
        sequence_clip->set_lane(lane);
        sequence_clip->set_candidate_only(item.candidate_only);
        sequence_clip->set_adopted(item.adopted || lane == timeline::TimelineLane::Adopted);
        sequence_clip->set_reflux(item.is_reflux);
        sequence_clip->set_media_in(item.source_in);
        if (!ingress_route.empty()) {
            sequence_clip->set_ingress_route(std::string(ingress_route));
        }
        if (update_label) {
            sequence_clip->set_label(replacement_name);
        }
        return {};
    }

    auto* asset_clip =
        dynamic_cast<timeline::AssetEntryClipNode*>(clip.value().get());
    if (!asset_clip) {
        return Status::failed_precondition(
            "Target clip is not an ingress asset clip",
            kDomain);
    }

    asset_clip->set_asset_identity(item.identity);
    asset_clip->set_grouping(item.grouping);
    asset_clip->set_editability_spec(item.spec);
    asset_clip->set_content_kind(item.content_kind);
    asset_clip->set_track_domain(
        track_domain_for_replacement(track_type, item.content_kind));
    asset_clip->set_lane(lane);
    asset_clip->set_candidate_only(item.candidate_only);
    asset_clip->set_adopted(item.adopted || lane == timeline::TimelineLane::Adopted);
    asset_clip->set_reflux(item.is_reflux);
    asset_clip->set_used_proxy(!item.identity.proxy_path.empty()
                               && resolved_path == item.identity.proxy_path
                               && !is_offline_media_path(resolved_path));
    asset_clip->set_offline_placeholder(is_offline_media_path(resolved_path));
    asset_clip->set_resolved_media_path(resolved_path);
    asset_clip->set_sequence_version_id(
        sequence_version_id.empty()
            ? asset_clip->sequence_version_id()
            : std::string(sequence_version_id));
    asset_clip->set_media_in(item.source_in);
    if (!ingress_route.empty()) {
        asset_clip->set_ingress_route(std::string(ingress_route));
    }
    if (update_label) {
        asset_clip->set_label(replacement_name);
    }
    return {};
}

Result<void> replace_clip_match_frame(Sequence& sequence,
                                      i32 track_index,
                                      i32 clip_index,
                                      const Rational& playhead_time,
                                      std::string_view media_path,
                                      const Rational& source_match_time) {
    return replace_clip_match_frame(sequence,
                                    TrackNode::Type::Video,
                                    track_index,
                                    clip_index,
                                    playhead_time,
                                    media_path,
                                    source_match_time);
}

Result<void> replace_clip_match_frame(Sequence& sequence,
                                      TrackNode::Type track_type,
                                      i32 track_index,
                                      i32 clip_index,
                                      const Rational& playhead_time,
                                      std::string_view media_path,
                                      const Rational& source_match_time) {
    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    if (playhead_time < clip.value()->in_point() || playhead_time >= clip.value()->out_point()) {
        return Status::invalid_argument("Playhead must be positioned inside the target clip",
                                        kDomain);
    }

    const Rational aligned_media_in = source_match_time - (playhead_time - clip.value()->in_point());
    HOLA_TRY(validate_non_negative_media_in(aligned_media_in));
    return replace_clip(sequence, track_type, track_index, clip_index, media_path, aligned_media_in);
}

Result<void> ripple_delete(Sequence& sequence, i32 track_index, i32 clip_index) {
    return ripple_delete(sequence, TrackNode::Type::Video, track_index, clip_index);
}

Result<void> ripple_delete(Sequence& sequence,
                           TrackNode::Type track_type,
                           i32 track_index,
                           i32 clip_index) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    const Rational removed_out = clip.value()->out_point();
    const Rational delta = clip.value()->duration();
    track.value()->remove_clip(clip.value().get());
    shift_following_clips(*track.value(), removed_out, -delta);
    return {};
}

Result<void> lift_clip(Sequence& sequence, i32 track_index, i32 clip_index) {
    return lift_clip(sequence, TrackNode::Type::Video, track_index, clip_index);
}

Result<void> lift_clip(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 track_index,
                       i32 clip_index) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    track.value()->remove_clip(clip.value().get());
    return {};
}

Result<void> split_clip(Sequence& sequence,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& split_time) {
    return split_clip(sequence, TrackNode::Type::Video, track_index, clip_index, split_time);
}

Result<void> split_clip(Sequence& sequence,
                        TrackNode::Type track_type,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& split_time) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    if (split_time <= clip.value()->in_point() || split_time >= clip.value()->out_point()) {
        return Status::invalid_argument("Split time must fall inside the clip", kDomain);
    }

    auto right = clone_clip_segment(*clip.value(),
                                    split_time,
                                    clip.value()->out_point(),
                                    clip.value()->media_in() + (split_time - clip.value()->in_point()));
    if (!right) {
        return Status::internal("Failed to clone clip for split", kDomain);
    }

    clip.value()->set_out_point(split_time);
    track.value()->add_clip(right);
    return {};
}

Result<void> trim_in(Sequence& sequence,
                     i32 track_index,
                     i32 clip_index,
                     const Rational& boundary_time,
                     bool ripple) {
    return trim_in(sequence,
                   TrackNode::Type::Video,
                   track_index,
                   clip_index,
                   boundary_time,
                   ripple);
}

Result<void> trim_in(Sequence& sequence,
                     TrackNode::Type track_type,
                     i32 track_index,
                     i32 clip_index,
                     const Rational& boundary_time,
                     bool ripple) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    if (boundary_time >= clip.value()->out_point()) {
        return Status::invalid_argument("Trim-in boundary must stay before the clip end", kDomain);
    }

    const Rational delta = boundary_time - clip.value()->in_point();
    const Rational new_media_in = clip.value()->media_in() + delta;
    HOLA_TRY(validate_non_negative_media_in(new_media_in));

    if (!ripple) {
        clip.value()->set_in_point(boundary_time);
        clip.value()->set_media_in(new_media_in);
        return {};
    }

    const Rational original_out = clip.value()->out_point();
    const Rational new_out = original_out - delta;
    if (new_out <= clip.value()->in_point()) {
        return Status::invalid_argument("Ripple trim would collapse the clip duration", kDomain);
    }

    clip.value()->set_media_in(new_media_in);
    clip.value()->set_out_point(new_out);
    shift_following_clips(*track.value(), original_out, -delta, clip.value()->stable_id());
    return {};
}

Result<void> trim_out(Sequence& sequence,
                      i32 track_index,
                      i32 clip_index,
                      const Rational& boundary_time,
                      bool ripple) {
    return trim_out(sequence,
                    TrackNode::Type::Video,
                    track_index,
                    clip_index,
                    boundary_time,
                    ripple);
}

Result<void> trim_out(Sequence& sequence,
                      TrackNode::Type track_type,
                      i32 track_index,
                      i32 clip_index,
                      const Rational& boundary_time,
                      bool ripple) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    if (boundary_time <= clip.value()->in_point()) {
        return Status::invalid_argument("Trim-out boundary must stay after the clip start", kDomain);
    }

    const Rational original_out = clip.value()->out_point();
    clip.value()->set_out_point(boundary_time);

    if (ripple) {
        shift_following_clips(*track.value(),
                              original_out,
                              boundary_time - original_out,
                              clip.value()->stable_id());
    }
    return {};
}

Result<void> move_clip(Sequence& sequence,
                       i32 source_track_index,
                       i32 clip_index,
                       i32 destination_track_index,
                       const Rational& new_position) {
    return move_clip(sequence,
                     TrackNode::Type::Video,
                     source_track_index,
                     clip_index,
                     destination_track_index,
                     new_position);
}

Result<void> move_clip(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 source_track_index,
                       i32 clip_index,
                       i32 destination_track_index,
                       const Rational& new_position) {
    auto source_track = resolve_track(sequence, track_type, source_track_index);
    if (!source_track.ok()) {
        return source_track.error();
    }

    auto destination_track = resolve_track(sequence, track_type, destination_track_index);
    if (!destination_track.ok()) {
        return destination_track.error();
    }

    auto clip = resolve_clip(sequence, track_type, source_track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    const Rational duration = clip.value()->duration();
    HOLA_TRY(validate_positive_duration(duration, "Clip duration"));

    source_track.value()->remove_clip(clip.value().get());
    clip.value()->set_in_point(new_position);
    clip.value()->set_out_point(new_position + duration);
    destination_track.value()->add_clip(clip.value());
    return {};
}

Result<void> slip_clip(Sequence& sequence,
                       i32 track_index,
                       i32 clip_index,
                       const Rational& offset) {
    return slip_clip(sequence, TrackNode::Type::Video, track_index, clip_index, offset);
}

Result<void> slip_clip(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 track_index,
                       i32 clip_index,
                       const Rational& offset) {
    auto clip = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!clip.ok()) {
        return clip.error();
    }

    const Rational new_media_in = clip.value()->media_in() + offset;
    HOLA_TRY(validate_non_negative_media_in(new_media_in));
    clip.value()->set_media_in(new_media_in);
    return {};
}

Result<void> slide_clip(Sequence& sequence,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& offset) {
    return slide_clip(sequence, TrackNode::Type::Video, track_index, clip_index, offset);
}

Result<void> slide_clip(Sequence& sequence,
                        TrackNode::Type track_type,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& offset) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    if (clip_index <= 0) {
        return Status::failed_precondition("Slide edit requires a left neighboring clip", kDomain);
    }

    const auto& clips = track.value()->clips();
    if (clip_index + 1 >= static_cast<i32>(clips.size())) {
        return Status::failed_precondition("Slide edit requires a right neighboring clip", kDomain);
    }

    auto center = resolve_clip(sequence, track_type, track_index, clip_index);
    if (!center.ok()) {
        return center.error();
    }

    const auto left = clips[static_cast<size_t>(clip_index - 1)];
    const auto right = clips[static_cast<size_t>(clip_index + 1)];
    if (!left || !right) {
        return Status::failed_precondition("Slide edit requires populated neighboring clips",
                                           kDomain);
    }

    const Rational new_left_out = left->out_point() + offset;
    const Rational new_center_in = center.value()->in_point() + offset;
    const Rational new_center_out = center.value()->out_point() + offset;
    const Rational new_right_in = right->in_point() + offset;
    const Rational new_right_media_in = right->media_in() + offset;

    if (new_left_out <= left->in_point()) {
        return Status::invalid_argument("Slide edit would collapse the left neighboring clip",
                                        kDomain);
    }
    if (new_right_in >= right->out_point()) {
        return Status::invalid_argument("Slide edit would collapse the right neighboring clip",
                                        kDomain);
    }
    HOLA_TRY(validate_non_negative_media_in(new_right_media_in));

    left->set_out_point(new_left_out);
    center.value()->set_in_point(new_center_in);
    center.value()->set_out_point(new_center_out);
    right->set_in_point(new_right_in);
    right->set_media_in(new_right_media_in);
    return {};
}

Result<void> roll_edit(Sequence& sequence,
                       i32 track_index,
                       i32 left_clip_index,
                       const Rational& new_boundary_time) {
    return roll_edit(sequence,
                     TrackNode::Type::Video,
                     track_index,
                     left_clip_index,
                     new_boundary_time);
}

Result<void> roll_edit(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 track_index,
                       i32 left_clip_index,
                       const Rational& new_boundary_time) {
    auto track = resolve_track(sequence, track_type, track_index);
    if (!track.ok()) {
        return track.error();
    }

    if (left_clip_index < 0) {
        return Status::invalid_argument("Left clip index cannot be negative", kDomain);
    }

    const auto& clips = track.value()->clips();
    if (left_clip_index + 1 >= static_cast<i32>(clips.size())) {
        return Status::failed_precondition("Roll edit requires a clip pair", kDomain);
    }

    const auto left = clips[static_cast<size_t>(left_clip_index)];
    const auto right = clips[static_cast<size_t>(left_clip_index + 1)];
    if (!left || !right) {
        return Status::failed_precondition("Roll edit requires populated neighboring clips",
                                           kDomain);
    }

    return roll_boundary(*left, *right, new_boundary_time);
}

Result<void> extend_edit_to_playhead(Sequence& sequence,
                                     i32 track_index,
                                     const Rational& playhead_time) {
    return extend_edit_to_playhead(sequence,
                                   TrackNode::Type::Video,
                                   track_index,
                                   playhead_time);
}

Result<void> extend_edit_to_playhead(Sequence& sequence,
                                     TrackNode::Type track_type,
                                     i32 track_index,
                                     const Rational& playhead_time) {
    auto boundary = resolve_boundary_pair_at_playhead(sequence,
                                                      track_type,
                                                      track_index,
                                                      playhead_time);
    if (!boundary.ok()) {
        return boundary.error();
    }

    return roll_boundary(*boundary.value().first, *boundary.value().second, playhead_time);
}

Rational sequence_duration(const Sequence& sequence) {
    Rational duration = zero_time();

    auto update_duration = [&duration](const auto& tracks) {
        for (const auto& track : tracks) {
            if (!track) {
                continue;
            }
            for (const auto& clip : track->clips()) {
                if (clip && clip->out_point() > duration) {
                    duration = clip->out_point();
                }
            }
        }
    };

    update_duration(sequence.timeline()->video_tracks());
    update_duration(sequence.timeline()->audio_tracks());
    return duration;
}

i32 find_clip_at(const Sequence& sequence, i32 track_index, const Rational& time) {
    return find_clip_at(sequence, TrackNode::Type::Video, track_index, time);
}

i32 find_clip_at(const Sequence& sequence,
                 TrackNode::Type track_type,
                 i32 track_index,
                 const Rational& time) {
    if (track_index < 0) {
        return -1;
    }

    const auto& tracks = track_container(sequence, track_type);
    if (track_index >= static_cast<i32>(tracks.size()) || !tracks[static_cast<size_t>(track_index)]) {
        return -1;
    }

    const auto& clips = tracks[static_cast<size_t>(track_index)]->clips();
    for (i32 index = 0; index < static_cast<i32>(clips.size()); ++index) {
        const auto& clip = clips[static_cast<size_t>(index)];
        if (clip && time >= clip->in_point() && time < clip->out_point()) {
            return index;
        }
    }
    return -1;
}

Rational snap_to_edit(const Sequence& sequence,
                      const Rational& time,
                      const Rational& threshold) {
    if (threshold < zero_time()) {
        return time;
    }

    Rational best_time = time;
    Rational best_distance;
    bool found = false;

    auto consider_tracks = [&](const auto& tracks) {
        for (const auto& track : tracks) {
            if (!track) {
                continue;
            }
            for (const auto& clip : track->clips()) {
                if (!clip) {
                    continue;
                }

                for (const Rational& candidate : {clip->in_point(), clip->out_point()}) {
                    const Rational distance = abs_rational(candidate - time);
                    if (distance > threshold) {
                        continue;
                    }
                    if (!found || distance < best_distance) {
                        best_time = candidate;
                        best_distance = distance;
                        found = true;
                    }
                }
            }
        }
    };

    consider_tracks(sequence.timeline()->video_tracks());
    consider_tracks(sequence.timeline()->audio_tracks());
    return best_time;
}

bool has_overlaps(const Sequence& sequence, i32 track_index) {
    return has_overlaps(sequence, TrackNode::Type::Video, track_index);
}

bool has_overlaps(const Sequence& sequence,
                  TrackNode::Type track_type,
                  i32 track_index) {
    if (track_index < 0) {
        return false;
    }

    const auto& tracks = track_container(sequence, track_type);
    if (track_index >= static_cast<i32>(tracks.size()) || !tracks[static_cast<size_t>(track_index)]) {
        return false;
    }

    const auto ordered = ordered_clips(*tracks[static_cast<size_t>(track_index)]);
    for (size_t index = 1; index < ordered.size(); ++index) {
        if (ordered[index]->in_point() < ordered[index - 1]->out_point()) {
            return true;
        }
    }
    return false;
}

} // namespace hola
