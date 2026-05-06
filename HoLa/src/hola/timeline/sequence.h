#pragma once

#include "hola/core/rational.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/node/node.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace hola {

class TimelineNode;
class TrackNode;
class ClipNode;
class NestedSequenceNode;
class Sequence;

enum class SequenceTemplateScope : u8 {
    Custom = 0,
    BuiltIn,
    IndustryTemplate,
    ShowTemplate,
    TeamTemplate,
};

struct SequenceGovernanceMetadata {
    std::string template_id;
    SequenceTemplateScope template_scope = SequenceTemplateScope::Custom;
    std::string template_category;
    std::string inherited_template_id;
    std::string program_spec_name;
    std::string delivery_spec_name;
    std::string review_profile_name;
    bool sequence_spec_locked = false;
    bool review_locked = false;
    bool delivery_locked = false;
    bool template_inheritance_locked = false;
};

struct SequenceSettings {
    std::string name;
    i32 width = 0;
    i32 height = 0;
    Rational frame_rate;
    Rational par;
    PixelFormat pixel_format = PixelFormat::None;
    ColorSpace color_space = ColorSpace::None;
    i32 sample_rate = 0;
    i32 audio_channels = 0;
    SampleFormat audio_format = SampleFormat::None;
    i32 preview_width = 0;
    i32 preview_height = 0;
    Rational preview_frame_rate;
    bool drop_frame_timecode = false;
    i64 timecode_start_frame = 0;
    SequenceGovernanceMetadata governance;
};

SequenceSettings normalize_sequence_settings(const SequenceSettings& settings);

class ClipNode : public Node {
public:
    ClipNode() = default;
    ~ClipNode() override = default;

    std::string id() const override { return "hola.timeline.clip"; }
    std::string name() const override;
    std::string category() const override { return "Timeline"; }
    NodePtr copy() const override;

    const Rational& in_point() const { return in_point_; }
    void set_in_point(const Rational& value) { in_point_ = value; }

    const Rational& out_point() const { return out_point_; }
    void set_out_point(const Rational& value) { out_point_ = value; }

    Rational duration() const { return out_point_ - in_point_; }

    const Rational& media_in() const { return media_in_; }
    void set_media_in(const Rational& value) { media_in_ = value; }

    const std::string& media_path() const { return media_path_; }
    void set_media_path(std::string value) { media_path_ = std::move(value); }

    const std::string& label() const { return label_; }
    void set_label(std::string value) { label_ = std::move(value); }

    f64 speed() const { return speed_; }
    void set_speed(f64 value) { speed_ = value; }

protected:
    void copy_common_state_to(ClipNode& other) const;

private:
    Rational in_point_;
    Rational out_point_;
    Rational media_in_;
    std::string media_path_;
    std::string label_;
    f64 speed_ = 1.0;
};

class NestedSequenceNode : public ClipNode {
public:
    NestedSequenceNode() = default;
    ~NestedSequenceNode() override = default;

    std::string id() const override { return "hola.timeline.nested_sequence"; }
    std::string name() const override;
    NodePtr copy() const override;

    void set_sequence(Sequence* sequence);
    Sequence* sequence() const;
    void set_sequence_uid(u64 sequence_uid);
    u64 sequence_uid() const { return sequence_uid_; }

private:
    Sequence* sequence_ = nullptr;
    u64 sequence_uid_ = 0;
};

class TrackNode : public Node {
public:
    enum class Type : u8 {
        Video = 0,
        Audio,
    };

    explicit TrackNode(Type type = Type::Video, std::string name = {});
    ~TrackNode() override = default;

    std::string id() const override { return "hola.timeline.track"; }
    std::string name() const override { return name_; }
    std::string category() const override { return "Timeline"; }
    NodePtr copy() const override;

    Type type() const { return type_; }
    Type track_type() const { return type_; }

    void set_track_name(std::string name) { name_ = std::move(name); }
    void set_name(std::string name) { name_ = std::move(name); }

    void set_muted(bool value) { muted_ = value; }
    bool is_muted() const { return muted_; }

    void set_locked(bool value) { locked_ = value; }
    bool is_locked() const { return locked_; }

    const std::vector<std::shared_ptr<ClipNode>>& clips() const { return clips_; }
    std::vector<std::shared_ptr<ClipNode>>& clips() { return clips_; }

    void add_clip(std::shared_ptr<ClipNode> clip);
    void remove_clip(ClipNode* clip);

private:
    Type type_ = Type::Video;
    std::string name_;
    bool muted_ = false;
    bool locked_ = false;
    std::vector<std::shared_ptr<ClipNode>> clips_;
};

class TimelineNode : public Node {
public:
    TimelineNode() = default;
    ~TimelineNode() override = default;

    std::string id() const override { return "hola.timeline.timeline"; }
    std::string name() const override { return "Timeline"; }
    std::string category() const override { return "Timeline"; }
    NodePtr copy() const override;

    TrackNode* add_video_track(std::string name);
    TrackNode* add_audio_track(std::string name);

    const std::vector<std::shared_ptr<TrackNode>>& video_tracks() const { return video_tracks_; }
    std::vector<std::shared_ptr<TrackNode>>& video_tracks() { return video_tracks_; }

    const std::vector<std::shared_ptr<TrackNode>>& audio_tracks() const { return audio_tracks_; }
    std::vector<std::shared_ptr<TrackNode>>& audio_tracks() { return audio_tracks_; }

    Rational duration() const;

private:
    std::vector<std::shared_ptr<TrackNode>> video_tracks_;
    std::vector<std::shared_ptr<TrackNode>> audio_tracks_;
};

struct SequenceTrackSnapshot {
    TrackNode::Type type = TrackNode::Type::Video;
    std::string name;
    bool muted = false;
    bool locked = false;
    bool enabled = true;
    std::vector<std::shared_ptr<ClipNode>> clips;
};

struct SequenceSnapshot {
    SequenceSettings settings;
    Rational playhead;
    bool has_work_area = false;
    Rational work_area_in;
    Rational work_area_out;
    f64 zoom_level = 1.0;
    Rational scroll_position;
    std::vector<SequenceTrackSnapshot> video_tracks;
    std::vector<SequenceTrackSnapshot> audio_tracks;
};

struct SequencePreset {
    std::string name;
    std::string category;
    SequenceSettings settings;
};

class Sequence {
public:
    Sequence();
    explicit Sequence(const SequenceSettings& settings);
    ~Sequence();

    u64 uid() const { return uid_; }

    const std::string& name() const { return settings_.name; }
    void set_name(std::string name) { settings_.name = std::move(name); }

    const SequenceSettings& settings() const { return settings_; }
    void set_settings(const SequenceSettings& settings);

    TimelineNode* timeline() { return timeline_.get(); }
    const TimelineNode* timeline() const { return timeline_.get(); }

    Rational duration() const;
    Rational frame_duration() const;
    Rational sample_duration() const;
    Rational preview_frame_duration() const;

    void set_playhead(const Rational& playhead) { playhead_ = playhead; }
    const Rational& playhead() const { return playhead_; }

    void set_work_area(const Rational& in_point, const Rational& out_point) {
        has_work_area_ = true;
        work_area_in_ = in_point;
        work_area_out_ = out_point;
    }
    bool has_work_area() const { return has_work_area_; }
    const Rational& work_area_in() const { return work_area_in_; }
    const Rational& work_area_out() const { return work_area_out_; }

    void set_zoom_level(f64 zoom_level) { zoom_level_ = zoom_level; }
    f64 zoom_level() const { return zoom_level_; }

    void set_scroll_position(const Rational& scroll_position) {
        scroll_position_ = scroll_position;
    }
    const Rational& scroll_position() const { return scroll_position_; }

    SequenceSnapshot capture_snapshot() const;
    void restore_snapshot(const SequenceSnapshot& snapshot);

private:
    u64 uid_ = 0;
    SequenceSettings settings_;
    std::shared_ptr<TimelineNode> timeline_;
    Rational playhead_;
    bool has_work_area_ = false;
    Rational work_area_in_;
    Rational work_area_out_;
    f64 zoom_level_ = 1.0;
    Rational scroll_position_;
};

bool sequence_depends_on(const Sequence& sequence, const Sequence& dependency);
bool would_create_nested_sequence_cycle(const Sequence& parent, const Sequence& child);

class SequenceManager {
public:
    SequenceManager() = default;

    size_t count() const { return sequences_.size(); }
    bool empty() const { return sequences_.empty(); }

    Sequence* create_sequence(const SequenceSettings& settings = {});
    Sequence* create_from_preset(std::string_view preset_name);
    bool remove_sequence(u64 uid);

    bool contains(u64 uid) const;
    Sequence* find(u64 uid);
    const Sequence* find(u64 uid) const;
    Sequence* find_by_name(std::string_view name);
    const Sequence* find_by_name(std::string_view name) const;
    std::vector<Sequence*> all() const;

    std::vector<Sequence*> child_sequences(u64 uid) const;
    std::vector<Sequence*> parent_sequences(u64 uid) const;
    std::vector<Sequence*> affected_sequences(u64 uid) const;
    Result<std::vector<Sequence*>> render_order() const;
    bool would_create_cycle(u64 parent_uid, u64 child_uid) const;

    static std::vector<SequencePreset> default_presets();

private:
    std::vector<std::unique_ptr<Sequence>> sequences_;
};

} // namespace hola
