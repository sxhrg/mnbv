#include "hola/timeline/sequence_nesting.h"

#include "hola/timeline/sequence.h"

#include <algorithm>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hola::timeline {
namespace {

constexpr const char* kDomain = "timeline.sequence_nesting";

struct ResolvedClipRef {
    SequenceNestingTrackDomain track_domain = SequenceNestingTrackDomain::Video;
    i32 track_index = -1;
    TrackNode* track = nullptr;
    std::shared_ptr<ClipNode> clip;
};

struct DomainSelectionInfo {
    SequenceNestingTrackDomain track_domain = SequenceNestingTrackDomain::Video;
    std::vector<ResolvedClipRef> clips;
    std::vector<i32> ordered_track_indices;
    i32 insertion_track_index = -1;
};

const char* track_domain_name(SequenceNestingTrackDomain domain) {
    return domain == SequenceNestingTrackDomain::Audio ? "audio" : "video";
}

const std::vector<std::shared_ptr<TrackNode>>& track_container(
    const ::hola::Sequence& sequence,
    SequenceNestingTrackDomain domain) {
    return domain == SequenceNestingTrackDomain::Audio
        ? sequence.timeline()->audio_tracks()
        : sequence.timeline()->video_tracks();
}

TrackNode* track_at(::hola::Sequence& sequence,
                    SequenceNestingTrackDomain domain,
                    i32 track_index) {
    const auto& tracks = track_container(sequence, domain);
    if (track_index < 0 || track_index >= static_cast<i32>(tracks.size())) {
        return nullptr;
    }
    return tracks[static_cast<size_t>(track_index)].get();
}

bool overlaps_range(const ClipNode& clip,
                    const Rational& range_in,
                    const Rational& range_out) {
    return clip.in_point() < range_out && clip.out_point() > range_in;
}

void copy_runtime_node_state(const Node& source, Node& destination) {
    destination.set_enabled(source.is_enabled());
    for (const auto& input : source.inputs()) {
        NodeValue value = source.get_value(input.id);
        if (!value.is_null()) {
            destination.set_value(input.id, value);
        }
    }
}

std::shared_ptr<ClipNode> clone_clip_preserving_state(const ClipNode& clip) {
    auto clone = std::dynamic_pointer_cast<ClipNode>(clip.copy());
    if (!clone) {
        return nullptr;
    }

    clone->restore_stable_id(clip.stable_id());
    copy_runtime_node_state(clip, *clone);
    return clone;
}

std::string resolve_nested_sequence_name(::hola::SequenceManager& manager,
                                         const ::hola::Sequence& source_sequence,
                                         const SequenceNestingOptions& options) {
    std::string base_name = options.nested_sequence_name;
    if (base_name.empty()) {
        base_name = source_sequence.name().empty()
            ? "Nested Sequence"
            : (source_sequence.name() + " Nested");
    }

    if (!manager.find_by_name(base_name)) {
        return base_name;
    }

    for (i32 suffix = 2; suffix < 10000; ++suffix) {
        std::string candidate = base_name + " " + std::to_string(suffix);
        if (!manager.find_by_name(candidate)) {
            return candidate;
        }
    }

    return base_name + " Copy";
}

Result<ResolvedClipRef> resolve_clip_ref(::hola::Sequence& source_sequence,
                                         const SequenceNestingClipRef& ref) {
    if (ref.clip_id.is_nil()) {
        return Status::invalid_argument("Selection clip id cannot be nil", kDomain);
    }

    const auto& tracks = track_container(source_sequence, ref.track_domain);
    auto try_track = [&](i32 track_index) -> std::shared_ptr<ClipNode> {
        if (track_index < 0 || track_index >= static_cast<i32>(tracks.size())) {
            return {};
        }

        const auto& track = tracks[static_cast<size_t>(track_index)];
        for (const auto& clip : track->clips()) {
            if (clip && clip->stable_id() == ref.clip_id) {
                return clip;
            }
        }
        return {};
    };

    if (ref.track_index >= 0) {
        auto clip = try_track(ref.track_index);
        if (clip) {
            return ResolvedClipRef{
                ref.track_domain,
                ref.track_index,
                tracks[static_cast<size_t>(ref.track_index)].get(),
                std::move(clip),
            };
        }
    }

    for (i32 track_index = 0; track_index < static_cast<i32>(tracks.size()); ++track_index) {
        auto clip = try_track(track_index);
        if (clip) {
            return ResolvedClipRef{
                ref.track_domain,
                track_index,
                tracks[static_cast<size_t>(track_index)].get(),
                std::move(clip),
            };
        }
    }

    return Status::not_found(
        "Selected clip " + ref.clip_id.to_string() + " was not found on the requested "
            + track_domain_name(ref.track_domain) + " tracks",
        kDomain);
}

Result<std::vector<ResolvedClipRef>> resolve_clip_refs(
    ::hola::Sequence& source_sequence,
    const std::vector<SequenceNestingClipRef>& clip_refs) {
    std::vector<ResolvedClipRef> resolved;
    resolved.reserve(clip_refs.size());

    std::unordered_set<std::string> seen;
    for (const auto& clip_ref : clip_refs) {
        const std::string key =
            std::string(track_domain_name(clip_ref.track_domain))
            + ":" + clip_ref.clip_id.to_string();
        if (!seen.insert(key).second) {
            continue;
        }

        auto result = resolve_clip_ref(source_sequence, clip_ref);
        if (!result.ok()) {
            return result.error();
        }
        resolved.push_back(std::move(result.value()));
    }

    if (resolved.empty()) {
        return Status::invalid_argument("No clips were selected for nesting", kDomain);
    }

    std::sort(resolved.begin(),
              resolved.end(),
              [](const ResolvedClipRef& lhs, const ResolvedClipRef& rhs) {
                  if (lhs.track_domain != rhs.track_domain) {
                      return lhs.track_domain < rhs.track_domain;
                  }
                  if (lhs.track_index != rhs.track_index) {
                      return lhs.track_index < rhs.track_index;
                  }
                  if (!lhs.clip && !rhs.clip) {
                      return false;
                  }
                  if (!lhs.clip) {
                      return true;
                  }
                  if (!rhs.clip) {
                      return false;
                  }
                  if (lhs.clip->in_point() != rhs.clip->in_point()) {
                      return lhs.clip->in_point() < rhs.clip->in_point();
                  }
                  return lhs.clip->stable_id() < rhs.clip->stable_id();
              });

    return resolved;
}

Result<std::vector<DomainSelectionInfo>> validate_selection(
    ::hola::Sequence& source_sequence,
    const std::vector<ResolvedClipRef>& resolved,
    const Rational& range_in,
    const Rational& range_out) {
    std::unordered_map<i32, DomainSelectionInfo> domains;
    std::unordered_map<i32, std::unordered_set<StableId, StableIdHash>> selected_ids;

    auto domain_key = [](SequenceNestingTrackDomain domain) -> i32 {
        return static_cast<i32>(domain);
    };

    for (const auto& item : resolved) {
        if (!item.track || !item.clip) {
            return Status::internal("Resolved selection contains an invalid clip reference",
                                    kDomain);
        }
        if (item.track->is_locked()) {
            return Status::invalid_argument(
                "Cannot nest clips from a locked "
                    + std::string(track_domain_name(item.track_domain)) + " track",
                kDomain);
        }

        DomainSelectionInfo& info = domains[domain_key(item.track_domain)];
        info.track_domain = item.track_domain;
        info.clips.push_back(item);
        info.ordered_track_indices.push_back(item.track_index);
        selected_ids[domain_key(item.track_domain)].insert(item.clip->stable_id());
    }

    std::vector<DomainSelectionInfo> result;
    result.reserve(domains.size());

    for (auto& [key, info] : domains) {
        auto& ordered_tracks = info.ordered_track_indices;
        std::sort(ordered_tracks.begin(), ordered_tracks.end());
        ordered_tracks.erase(std::unique(ordered_tracks.begin(), ordered_tracks.end()),
                             ordered_tracks.end());
        info.insertion_track_index = ordered_tracks.front();

        const i32 first_track = ordered_tracks.front();
        const i32 last_track = ordered_tracks.back();
        const auto& ids = selected_ids[key];

        for (i32 track_index = first_track; track_index <= last_track; ++track_index) {
            TrackNode* track = track_at(source_sequence, info.track_domain, track_index);
            if (!track) {
                return Status::invalid_argument("Selection references a missing track", kDomain);
            }

            for (const auto& clip : track->clips()) {
                if (!clip || !overlaps_range(*clip, range_in, range_out)) {
                    continue;
                }
                if (ids.count(clip->stable_id()) == 0) {
                    return Status::invalid_argument(
                        "Cannot nest a partial " + std::string(track_domain_name(info.track_domain))
                            + " stack while overlapping clips remain on track "
                            + std::to_string(track_index),
                        kDomain);
                }
            }
        }

        result.push_back(std::move(info));
    }

    std::sort(result.begin(),
              result.end(),
              [](const DomainSelectionInfo& lhs, const DomainSelectionInfo& rhs) {
                  return lhs.track_domain < rhs.track_domain;
              });
    return result;
}

TrackNode* add_nested_track(::hola::Sequence& nested_sequence,
                            const TrackNode& source_track,
                            SequenceNestingTrackDomain domain) {
    TrackNode* nested_track = domain == SequenceNestingTrackDomain::Audio
        ? nested_sequence.timeline()->add_audio_track(source_track.name())
        : nested_sequence.timeline()->add_video_track(source_track.name());
    nested_track->set_muted(source_track.is_muted());
    nested_track->set_locked(source_track.is_locked());
    nested_track->set_enabled(source_track.is_enabled());
    return nested_track;
}

std::shared_ptr<NestedSequenceNode> build_representative_clip(
    ::hola::Sequence& nested_sequence,
    const Rational& range_in,
    const Rational& range_out,
    const SequenceNestingOptions& options) {
    auto clip = std::make_shared<NestedSequenceNode>();
    clip->set_sequence(&nested_sequence);
    clip->set_in_point(range_in);
    clip->set_out_point(range_out);
    clip->set_media_in(Rational());
    clip->set_media_path("sequence://" + std::to_string(nested_sequence.uid()));
    clip->set_label(options.nested_clip_label.empty()
                        ? nested_sequence.name()
                        : options.nested_clip_label);
    clip->set_enabled(true);
    return clip;
}

} // namespace

Result<SequenceNestingResult> nest_clips_into_sequence(
    ::hola::SequenceManager& manager,
    ::hola::Sequence& source_sequence,
    const std::vector<SequenceNestingClipRef>& clip_refs,
    const SequenceNestingOptions& options) {
    auto resolved = resolve_clip_refs(source_sequence, clip_refs);
    if (!resolved.ok()) {
        return resolved.error();
    }

    Rational range_in = resolved.value().front().clip->in_point();
    Rational range_out = resolved.value().front().clip->out_point();
    for (const auto& item : resolved.value()) {
        range_in = std::min(range_in, item.clip->in_point());
        range_out = std::max(range_out, item.clip->out_point());
    }

    if (range_out <= range_in) {
        return Status::invalid_argument("Nested selection must cover a positive duration", kDomain);
    }

    auto validation = validate_selection(source_sequence, resolved.value(), range_in, range_out);
    if (!validation.ok()) {
        return validation.error();
    }

    SequenceSettings nested_settings = source_sequence.settings();
    nested_settings.name = resolve_nested_sequence_name(manager, source_sequence, options);

    ::hola::Sequence* nested_sequence = manager.create_sequence(nested_settings);
    if (!nested_sequence) {
        return Status::internal("Failed to create nested sequence", kDomain);
    }

    SequenceNestingResult result;
    result.nested_sequence = nested_sequence;
    result.range_in = range_in;
    result.range_out = range_out;
    result.moved_clip_count = static_cast<i32>(resolved.value().size());

    const auto rollback = [&]() {
        manager.remove_sequence(nested_sequence->uid());
    };

    std::unordered_map<i32, std::vector<const ResolvedClipRef*>> clips_by_track;
    for (const auto& item : resolved.value()) {
        const i32 key = (static_cast<i32>(item.track_domain) << 16) | item.track_index;
        clips_by_track[key].push_back(&item);
    }

    for (const auto& domain_info : validation.value()) {
        for (i32 nested_track_index = 0;
             nested_track_index < static_cast<i32>(domain_info.ordered_track_indices.size());
             ++nested_track_index) {
            const i32 source_track_index = domain_info.ordered_track_indices[static_cast<size_t>(
                nested_track_index)];
            TrackNode* source_track =
                track_at(source_sequence, domain_info.track_domain, source_track_index);
            if (!source_track) {
                rollback();
                return Status::internal("Failed to resolve source track for nested sequence",
                                        kDomain);
            }

            TrackNode* nested_track =
                add_nested_track(*nested_sequence, *source_track, domain_info.track_domain);
            const i32 track_key =
                (static_cast<i32>(domain_info.track_domain) << 16) | source_track_index;
            const auto clips_it = clips_by_track.find(track_key);
            if (clips_it != clips_by_track.end()) {
                for (const ResolvedClipRef* item : clips_it->second) {
                    auto clone = clone_clip_preserving_state(*item->clip);
                    if (!clone) {
                        rollback();
                        return Status::internal(
                            "Failed to clone selected clip into nested sequence",
                            kDomain);
                    }

                    clone->set_in_point(item->clip->in_point() - range_in);
                    clone->set_out_point(item->clip->out_point() - range_in);
                    nested_track->add_clip(std::move(clone));
                }
            }

            result.track_map.push_back(SequenceNestingTrackMap{
                domain_info.track_domain,
                source_track_index,
                nested_track_index,
                clips_it == clips_by_track.end()
                    ? 0
                    : static_cast<i32>(clips_it->second.size()),
            });
        }
    }

    std::shared_ptr<NestedSequenceNode> nested_video_clip;
    std::shared_ptr<NestedSequenceNode> nested_audio_clip;
    for (const auto& domain_info : validation.value()) {
        auto clip = build_representative_clip(*nested_sequence, range_in, range_out, options);
        if (domain_info.track_domain == SequenceNestingTrackDomain::Audio) {
            nested_audio_clip = std::move(clip);
        } else {
            nested_video_clip = std::move(clip);
        }
    }

    for (const auto& item : resolved.value()) {
        item.track->remove_clip(item.clip.get());
    }

    for (const auto& domain_info : validation.value()) {
        TrackNode* insertion_track =
            track_at(source_sequence, domain_info.track_domain, domain_info.insertion_track_index);
        if (!insertion_track) {
            rollback();
            return Status::internal("Failed to resolve insertion track for nested clip", kDomain);
        }

        if (domain_info.track_domain == SequenceNestingTrackDomain::Audio) {
            insertion_track->add_clip(nested_audio_clip);
            result.nested_audio_clip_id = nested_audio_clip->stable_id();
        } else {
            insertion_track->add_clip(nested_video_clip);
            result.nested_video_clip_id = nested_video_clip->stable_id();
        }
    }

    return result;
}

} // namespace hola::timeline
