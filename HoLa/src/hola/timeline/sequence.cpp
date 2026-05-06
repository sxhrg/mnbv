#include "hola/timeline/sequence.h"

#include <algorithm>
#include <atomic>
#include <functional>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola {
namespace {

constexpr const char* kDomain = "timeline.sequence";

std::atomic<u64> g_next_sequence_uid{1};

std::unordered_map<u64, Sequence*>& live_sequence_registry() {
    static std::unordered_map<u64, Sequence*> registry;
    return registry;
}

std::mutex& live_sequence_registry_mutex() {
    static std::mutex mutex;
    return mutex;
}

void register_live_sequence(Sequence& sequence) {
    std::lock_guard<std::mutex> lock(live_sequence_registry_mutex());
    live_sequence_registry()[sequence.uid()] = &sequence;
}

void unregister_live_sequence(u64 sequence_uid) {
    std::lock_guard<std::mutex> lock(live_sequence_registry_mutex());
    live_sequence_registry().erase(sequence_uid);
}

Sequence* find_live_sequence(u64 sequence_uid) {
    if (sequence_uid == 0) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(live_sequence_registry_mutex());
    const auto it = live_sequence_registry().find(sequence_uid);
    return it == live_sequence_registry().end() ? nullptr : it->second;
}

void rebind_nested_sequence_reference(const std::shared_ptr<ClipNode>& clip) {
    auto nested = std::dynamic_pointer_cast<NestedSequenceNode>(clip);
    if (!nested) {
        return;
    }

    nested->set_sequence(find_live_sequence(nested->sequence_uid()));
}

bool valid_positive_rational(const Rational& value) {
    return value.den() > 0 && value.num() > 0;
}

Rational normalized_frame_rate(const Rational& value) {
    return valid_positive_rational(value) ? value : Rational(24, 1);
}

Rational normalized_sample_rate(i32 sample_rate) {
    return sample_rate > 0 ? Rational(1, sample_rate) : Rational(1, 48000);
}

std::shared_ptr<ClipNode> clone_clip_with_stable_id(const std::shared_ptr<ClipNode>& clip) {
    if (!clip) {
        return {};
    }

    auto clone = std::dynamic_pointer_cast<ClipNode>(clip->copy());
    if (!clone) {
        return {};
    }

    clone->restore_stable_id(clip->stable_id());
    rebind_nested_sequence_reference(clone);
    return clone;
}

void sort_track_clips(std::vector<std::shared_ptr<ClipNode>>& clips) {
    std::stable_sort(clips.begin(),
                     clips.end(),
                     [](const std::shared_ptr<ClipNode>& lhs,
                        const std::shared_ptr<ClipNode>& rhs) {
                         if (!lhs || !rhs) {
                             return static_cast<bool>(lhs);
                         }
                         if (lhs->in_point() != rhs->in_point()) {
                             return lhs->in_point() < rhs->in_point();
                         }
                         if (lhs->out_point() != rhs->out_point()) {
                             return lhs->out_point() < rhs->out_point();
                         }
                         return lhs->stable_id() < rhs->stable_id();
                     });
}

template <typename TrackContainer>
Rational container_duration(const TrackContainer& tracks) {
    Rational result;
    for (const auto& track : tracks) {
        if (!track) {
            continue;
        }
        for (const auto& clip : track->clips()) {
            if (clip && clip->out_point() > result) {
                result = clip->out_point();
            }
        }
    }
    return result;
}

template <typename PushFn>
void for_each_nested_sequence_node(const Sequence& sequence, PushFn&& push) {
    auto visit_tracks = [&](const auto& tracks) {
        for (const auto& track : tracks) {
            if (!track) {
                continue;
            }
            for (const auto& clip : track->clips()) {
                auto nested = std::dynamic_pointer_cast<NestedSequenceNode>(clip);
                if (!nested) {
                    continue;
                }
                push(*nested);
            }
        }
    };

    visit_tracks(sequence.timeline()->video_tracks());
    visit_tracks(sequence.timeline()->audio_tracks());
}

template <typename PushFn>
void for_each_nested_sequence(const Sequence& sequence, PushFn&& push) {
    for_each_nested_sequence_node(sequence, [&](const NestedSequenceNode& nested) {
        if (Sequence* nested_sequence = nested.sequence()) {
            push(*nested_sequence);
        }
    });
}

bool nested_sequence_node_targets_uid(const NestedSequenceNode& nested, u64 uid) {
    if (uid == 0) {
        return false;
    }
    if (nested.sequence_uid() == uid) {
        return true;
    }
    Sequence* sequence = nested.sequence();
    return sequence && sequence->uid() == uid;
}

bool sequence_references_uid(const Sequence& sequence, u64 uid) {
    bool references_uid = false;
    for_each_nested_sequence_node(sequence, [&](const NestedSequenceNode& nested) {
        if (nested_sequence_node_targets_uid(nested, uid)) {
            references_uid = true;
        }
    });
    return references_uid;
}

std::vector<Sequence*> direct_children(const Sequence& sequence) {
    std::vector<Sequence*> children;
    std::unordered_set<u64> seen;
    for_each_nested_sequence(sequence, [&](Sequence& child) {
        if (seen.insert(child.uid()).second) {
            children.push_back(&child);
        }
    });
    return children;
}

std::vector<Sequence*> live_sequences_snapshot() {
    std::vector<Sequence*> sequences;
    std::lock_guard<std::mutex> lock(live_sequence_registry_mutex());
    sequences.reserve(live_sequence_registry().size());
    for (const auto& entry : live_sequence_registry()) {
        if (entry.second) {
            sequences.push_back(entry.second);
        }
    }
    return sequences;
}

std::vector<Sequence*> live_parent_sequences(u64 uid) {
    std::vector<Sequence*> parents;
    std::unordered_set<u64> seen;
    for (Sequence* sequence : live_sequences_snapshot()) {
        if (!sequence || sequence->uid() == uid) {
            continue;
        }
        if (sequence_references_uid(*sequence, uid)
            && seen.insert(sequence->uid()).second) {
            parents.push_back(sequence);
        }
    }
    return parents;
}

void append_track_snapshot(std::vector<SequenceTrackSnapshot>& out,
                           const std::vector<std::shared_ptr<TrackNode>>& tracks) {
    out.reserve(out.size() + tracks.size());
    for (const auto& track : tracks) {
        if (!track) {
            continue;
        }

        SequenceTrackSnapshot snapshot;
        snapshot.type = track->type();
        snapshot.name = track->name();
        snapshot.muted = track->is_muted();
        snapshot.locked = track->is_locked();
        snapshot.enabled = track->is_enabled();
        snapshot.clips.reserve(track->clips().size());
        for (const auto& clip : track->clips()) {
            auto clone = clone_clip_with_stable_id(clip);
            if (clone) {
                snapshot.clips.push_back(std::move(clone));
            }
        }
        out.push_back(std::move(snapshot));
    }
}

void restore_tracks_from_snapshot(std::vector<std::shared_ptr<TrackNode>>& out,
                                  const std::vector<SequenceTrackSnapshot>& snapshots) {
    out.clear();
    out.reserve(snapshots.size());
    for (const auto& snapshot : snapshots) {
        auto track = std::make_shared<TrackNode>(snapshot.type, snapshot.name);
        track->set_muted(snapshot.muted);
        track->set_locked(snapshot.locked);
        track->set_enabled(snapshot.enabled);
        for (const auto& clip : snapshot.clips) {
            auto clone = clone_clip_with_stable_id(clip);
            if (clone) {
                track->add_clip(std::move(clone));
            }
        }
        out.push_back(std::move(track));
    }
}

SequencePreset make_preset(std::string name,
                           std::string category,
                           i32 width,
                           i32 height,
                           Rational frame_rate) {
    SequencePreset preset;
    preset.name = std::move(name);
    preset.category = std::move(category);
    preset.settings.name = preset.name;
    preset.settings.width = width;
    preset.settings.height = height;
    preset.settings.frame_rate = frame_rate;
    preset.settings.par = Rational(1, 1);
    preset.settings.pixel_format = PixelFormat::RGBA8;
    preset.settings.color_space = ColorSpace::Rec709;
    preset.settings.sample_rate = 48000;
    preset.settings.audio_channels = 2;
    preset.settings.audio_format = SampleFormat::F32;
    preset.settings.preview_width = width;
    preset.settings.preview_height = height;
    preset.settings.preview_frame_rate = frame_rate;
    preset.settings.governance.template_id = preset.name;
    preset.settings.governance.template_scope = SequenceTemplateScope::BuiltIn;
    preset.settings.governance.template_category = preset.category;
    return preset;
}

} // namespace

SequenceSettings normalize_sequence_settings(const SequenceSettings& settings) {
    SequenceSettings normalized = settings;

    if (normalized.name.empty()) {
        normalized.name = "Sequence";
    }
    if (normalized.width <= 0) {
        normalized.width = 1920;
    }
    if (normalized.height <= 0) {
        normalized.height = 1080;
    }

    normalized.frame_rate = normalized_frame_rate(normalized.frame_rate);
    if (!valid_positive_rational(normalized.par)) {
        normalized.par = Rational(1, 1);
    }

    if (normalized.pixel_format == PixelFormat::None) {
        normalized.pixel_format = PixelFormat::RGBA8;
    }
    if (normalized.color_space == ColorSpace::None) {
        normalized.color_space = ColorSpace::Rec709;
    }

    if (normalized.sample_rate <= 0) {
        normalized.sample_rate = 48000;
    }
    if (normalized.audio_channels <= 0) {
        normalized.audio_channels = 2;
    }
    if (normalized.audio_format == SampleFormat::None) {
        normalized.audio_format = SampleFormat::F32;
    }

    if (normalized.preview_width <= 0) {
        normalized.preview_width = normalized.width;
    }
    if (normalized.preview_height <= 0) {
        normalized.preview_height = normalized.height;
    }
    if (!valid_positive_rational(normalized.preview_frame_rate)) {
        normalized.preview_frame_rate = normalized.frame_rate;
    }

    if (!normalized.governance.template_id.empty() &&
        normalized.governance.template_scope == SequenceTemplateScope::Custom) {
        normalized.governance.template_scope = SequenceTemplateScope::BuiltIn;
    }

    return normalized;
}

std::string ClipNode::name() const {
    if (!label_.empty()) {
        return label_;
    }
    if (!media_path_.empty()) {
        return media_path_;
    }
    return "Clip";
}

NodePtr ClipNode::copy() const {
    auto clone = std::make_shared<ClipNode>();
    copy_common_state_to(*clone);
    return clone;
}

void ClipNode::copy_common_state_to(ClipNode& other) const {
    other.set_in_point(in_point_);
    other.set_out_point(out_point_);
    other.set_media_in(media_in_);
    other.set_media_path(media_path_);
    other.set_label(label_);
    other.set_speed(speed_);
    other.set_enabled(is_enabled());
}

std::string NestedSequenceNode::name() const {
    if (!label().empty()) {
        return label();
    }
    if (Sequence* nested_sequence = sequence()) {
        return nested_sequence->name();
    }
    return "Nested Sequence";
}

void NestedSequenceNode::set_sequence(Sequence* sequence) {
    sequence_ = sequence;
    if (sequence != nullptr) {
        sequence_uid_ = sequence->uid();
    }
}

Sequence* NestedSequenceNode::sequence() const {
    if (sequence_uid_ != 0) {
        return find_live_sequence(sequence_uid_);
    }
    return sequence_;
}

void NestedSequenceNode::set_sequence_uid(u64 sequence_uid) {
    sequence_uid_ = sequence_uid;
    sequence_ = find_live_sequence(sequence_uid_);
}

NodePtr NestedSequenceNode::copy() const {
    auto clone = std::make_shared<NestedSequenceNode>();
    copy_common_state_to(*clone);
    clone->set_sequence_uid(sequence_uid_);
    if (Sequence* resolved = sequence()) {
        clone->set_sequence(resolved);
    }
    return clone;
}

TrackNode::TrackNode(Type type, std::string name)
    : type_(type)
    , name_(std::move(name)) {}

NodePtr TrackNode::copy() const {
    auto clone = std::make_shared<TrackNode>(type_, name_);
    clone->set_muted(muted_);
    clone->set_locked(locked_);
    clone->set_enabled(is_enabled());
    for (const auto& clip : clips_) {
        auto clip_clone = clone_clip_with_stable_id(clip);
        if (clip_clone) {
            clone->add_clip(std::move(clip_clone));
        }
    }
    return clone;
}

void TrackNode::add_clip(std::shared_ptr<ClipNode> clip) {
    if (!clip) {
        return;
    }
    clips_.push_back(std::move(clip));
    sort_track_clips(clips_);
}

void TrackNode::remove_clip(ClipNode* clip) {
    if (!clip) {
        return;
    }
    clips_.erase(std::remove_if(clips_.begin(),
                                clips_.end(),
                                [&](const std::shared_ptr<ClipNode>& candidate) {
                                    return candidate.get() == clip;
                                }),
                 clips_.end());
}

NodePtr TimelineNode::copy() const {
    auto clone = std::make_shared<TimelineNode>();
    for (const auto& track : video_tracks_) {
        auto track_clone = std::dynamic_pointer_cast<TrackNode>(track->copy());
        if (track_clone) {
            clone->video_tracks_.push_back(std::move(track_clone));
        }
    }
    for (const auto& track : audio_tracks_) {
        auto track_clone = std::dynamic_pointer_cast<TrackNode>(track->copy());
        if (track_clone) {
            clone->audio_tracks_.push_back(std::move(track_clone));
        }
    }
    clone->set_enabled(is_enabled());
    return clone;
}

TrackNode* TimelineNode::add_video_track(std::string name) {
    auto track = std::make_shared<TrackNode>(TrackNode::Type::Video, std::move(name));
    TrackNode* result = track.get();
    video_tracks_.push_back(std::move(track));
    return result;
}

TrackNode* TimelineNode::add_audio_track(std::string name) {
    auto track = std::make_shared<TrackNode>(TrackNode::Type::Audio, std::move(name));
    TrackNode* result = track.get();
    audio_tracks_.push_back(std::move(track));
    return result;
}

Rational TimelineNode::duration() const {
    Rational result = container_duration(video_tracks_);
    const Rational audio_duration = container_duration(audio_tracks_);
    if (audio_duration > result) {
        result = audio_duration;
    }
    return result;
}

Sequence::Sequence()
    : Sequence(SequenceSettings{}) {}

Sequence::Sequence(const SequenceSettings& settings)
    : uid_(g_next_sequence_uid.fetch_add(1, std::memory_order_relaxed))
    , settings_(normalize_sequence_settings(settings))
    , timeline_(std::make_shared<TimelineNode>()) {
    register_live_sequence(*this);
}

Sequence::~Sequence() {
    unregister_live_sequence(uid_);
}

void Sequence::set_settings(const SequenceSettings& settings) {
    settings_ = normalize_sequence_settings(settings);
}

Rational Sequence::duration() const {
    return timeline_ ? timeline_->duration() : Rational();
}

Rational Sequence::frame_duration() const {
    const Rational fps = normalized_frame_rate(settings_.frame_rate);
    return Rational(fps.den(), fps.num());
}

Rational Sequence::sample_duration() const {
    return normalized_sample_rate(settings_.sample_rate);
}

Rational Sequence::preview_frame_duration() const {
    const Rational fps = normalized_frame_rate(settings_.preview_frame_rate);
    return Rational(fps.den(), fps.num());
}

SequenceSnapshot Sequence::capture_snapshot() const {
    SequenceSnapshot snapshot;
    snapshot.settings = settings_;
    snapshot.playhead = playhead_;
    snapshot.has_work_area = has_work_area_;
    snapshot.work_area_in = work_area_in_;
    snapshot.work_area_out = work_area_out_;
    snapshot.zoom_level = zoom_level_;
    snapshot.scroll_position = scroll_position_;
    append_track_snapshot(snapshot.video_tracks, timeline_->video_tracks());
    append_track_snapshot(snapshot.audio_tracks, timeline_->audio_tracks());
    return snapshot;
}

void Sequence::restore_snapshot(const SequenceSnapshot& snapshot) {
    settings_ = normalize_sequence_settings(snapshot.settings);
    playhead_ = snapshot.playhead;
    has_work_area_ = snapshot.has_work_area;
    work_area_in_ = snapshot.work_area_in;
    work_area_out_ = snapshot.work_area_out;
    zoom_level_ = snapshot.zoom_level;
    scroll_position_ = snapshot.scroll_position;
    restore_tracks_from_snapshot(timeline_->video_tracks(), snapshot.video_tracks);
    restore_tracks_from_snapshot(timeline_->audio_tracks(), snapshot.audio_tracks);
}

bool sequence_depends_on(const Sequence& sequence, const Sequence& dependency) {
    if (sequence.uid() == dependency.uid()) {
        return false;
    }

    std::unordered_set<u64> visited;
    std::function<bool(const Sequence&)> visit = [&](const Sequence& current) {
        if (!visited.insert(current.uid()).second) {
            return false;
        }

        for (Sequence* child : direct_children(current)) {
            if (!child) {
                continue;
            }
            if (child->uid() == dependency.uid()) {
                return true;
            }
            if (visit(*child)) {
                return true;
            }
        }

        return false;
    };

    return visit(sequence);
}

bool would_create_nested_sequence_cycle(const Sequence& parent, const Sequence& child) {
    return parent.uid() == child.uid() || sequence_depends_on(child, parent);
}

Sequence* SequenceManager::create_sequence(const SequenceSettings& settings) {
    auto sequence = std::make_unique<Sequence>(settings);
    Sequence* result = sequence.get();
    sequences_.push_back(std::move(sequence));
    return result;
}

Sequence* SequenceManager::create_from_preset(std::string_view preset_name) {
    const auto presets = default_presets();
    auto match = std::find_if(presets.begin(),
                              presets.end(),
                              [&](const SequencePreset& preset) {
                                  return preset.name == preset_name ||
                                         preset.settings.governance.template_id == preset_name;
                              });
    if (match == presets.end()) {
        return nullptr;
    }
    return create_sequence(match->settings);
}

bool SequenceManager::remove_sequence(u64 uid) {
    if (!find(uid)) {
        return false;
    }

    if (!live_parent_sequences(uid).empty()) {
        return false;
    }

    auto it = std::remove_if(sequences_.begin(),
                             sequences_.end(),
                             [&](const std::unique_ptr<Sequence>& sequence) {
                                 return sequence && sequence->uid() == uid;
                             });
    const bool removed = it != sequences_.end();
    sequences_.erase(it, sequences_.end());
    return removed;
}

bool SequenceManager::contains(u64 uid) const {
    return find(uid) != nullptr;
}

Sequence* SequenceManager::find(u64 uid) {
    auto it = std::find_if(sequences_.begin(),
                           sequences_.end(),
                           [&](const std::unique_ptr<Sequence>& sequence) {
                               return sequence && sequence->uid() == uid;
                           });
    return it == sequences_.end() ? nullptr : it->get();
}

const Sequence* SequenceManager::find(u64 uid) const {
    auto it = std::find_if(sequences_.begin(),
                           sequences_.end(),
                           [&](const std::unique_ptr<Sequence>& sequence) {
                               return sequence && sequence->uid() == uid;
                           });
    return it == sequences_.end() ? nullptr : it->get();
}

Sequence* SequenceManager::find_by_name(std::string_view name) {
    auto it = std::find_if(sequences_.begin(),
                           sequences_.end(),
                           [&](const std::unique_ptr<Sequence>& sequence) {
                               return sequence && sequence->name() == name;
                           });
    return it == sequences_.end() ? nullptr : it->get();
}

const Sequence* SequenceManager::find_by_name(std::string_view name) const {
    auto it = std::find_if(sequences_.begin(),
                           sequences_.end(),
                           [&](const std::unique_ptr<Sequence>& sequence) {
                               return sequence && sequence->name() == name;
                           });
    return it == sequences_.end() ? nullptr : it->get();
}

std::vector<Sequence*> SequenceManager::all() const {
    std::vector<Sequence*> sequences;
    sequences.reserve(sequences_.size());
    for (const auto& sequence : sequences_) {
        if (sequence) {
            sequences.push_back(sequence.get());
        }
    }
    return sequences;
}

std::vector<Sequence*> SequenceManager::child_sequences(u64 uid) const {
    const Sequence* sequence = find(uid);
    if (!sequence) {
        return {};
    }
    return direct_children(*sequence);
}

std::vector<Sequence*> SequenceManager::parent_sequences(u64 uid) const {
    std::vector<Sequence*> parents;
    for (const auto& sequence : sequences_) {
        if (!sequence || sequence->uid() == uid) {
            continue;
        }
        auto children = direct_children(*sequence);
        if (std::any_of(children.begin(),
                        children.end(),
                        [&](Sequence* child) { return child && child->uid() == uid; })) {
            parents.push_back(sequence.get());
        }
    }
    return parents;
}

std::vector<Sequence*> SequenceManager::affected_sequences(u64 uid) const {
    Sequence* root = const_cast<Sequence*>(find(uid));
    if (!root) {
        return {};
    }

    std::vector<Sequence*> affected;
    std::unordered_set<u64> visited;
    std::function<void(Sequence*)> visit = [&](Sequence* sequence) {
        if (!sequence || !visited.insert(sequence->uid()).second) {
            return;
        }
        affected.push_back(sequence);
        for (Sequence* parent : parent_sequences(sequence->uid())) {
            visit(parent);
        }
    };

    visit(root);
    return affected;
}

Result<std::vector<Sequence*>> SequenceManager::render_order() const {
    enum class VisitState : u8 {
        Unvisited = 0,
        Visiting,
        Visited,
    };

    std::unordered_map<u64, VisitState> states;
    std::vector<Sequence*> order;
    order.reserve(sequences_.size());

    std::function<Result<void>(Sequence&)> visit = [&](Sequence& sequence) -> Result<void> {
        VisitState& state = states[sequence.uid()];
        if (state == VisitState::Visited) {
            return {};
        }
        if (state == VisitState::Visiting) {
            return Status::failed_precondition(
                "Nested sequence cycle detected while building render order",
                kDomain);
        }

        state = VisitState::Visiting;
        for (Sequence* child : direct_children(sequence)) {
            if (!child) {
                continue;
            }
            HOLA_TRY(visit(*child));
        }
        state = VisitState::Visited;
        order.push_back(&sequence);
        return {};
    };

    for (const auto& sequence : sequences_) {
        if (!sequence) {
            continue;
        }
        HOLA_TRY(visit(*sequence));
    }

    return order;
}

bool SequenceManager::would_create_cycle(u64 parent_uid, u64 child_uid) const {
    const Sequence* parent = find(parent_uid);
    const Sequence* child = find(child_uid);
    if (!parent || !child) {
        return false;
    }
    return would_create_nested_sequence_cycle(*parent, *child);
}

std::vector<SequencePreset> SequenceManager::default_presets() {
    std::vector<SequencePreset> presets;
    presets.reserve(3);
    presets.push_back(make_preset("1080p24", "HD", 1920, 1080, Rational(24, 1)));
    presets.push_back(make_preset("1080p2997", "HD", 1920, 1080, Rational(30000, 1001)));
    presets.push_back(make_preset("2160p24", "UHD", 3840, 2160, Rational(24, 1)));
    return presets;
}

} // namespace hola
