#pragma once

#include "hola/timeline/sequence.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::timeline {

enum class SequenceGovernanceLockKind : u8 {
    SequenceSpec = 0,
    Review,
    Delivery,
    TemplateInheritance,
};

enum class SequenceSpecField : u8 {
    Name = 0,
    RasterSize,
    FrameRate,
    PixelAspectRatio,
    PixelFormat,
    WorkingColorSpace,
    SampleRate,
    AudioChannels,
    AudioFormat,
    PreviewRasterSize,
    PreviewFrameRate,
    DropFrameTimecode,
    TimecodeStartFrame,
    ProgramSpec,
    DeliverySpec,
    ReviewSpec,
    TemplateBinding,
    SequenceLock,
    ReviewLock,
    DeliveryLock,
    TemplateInheritanceLock,
};

enum class SequenceImpactArea : u8 {
    Proxy = 0,
    Cache,
    Subtitle,
    Marker,
    Review,
    Interchange,
    Audio,
    Color,
};

enum class SequenceImpactSeverity : u8 {
    Info = 0,
    Warning,
    Critical,
};

const char* to_string(::hola::SequenceTemplateScope scope);
const char* to_string(SequenceGovernanceLockKind lock);
const char* to_string(SequenceSpecField field);
const char* to_string(SequenceImpactArea area);
const char* to_string(SequenceImpactSeverity severity);

struct SequenceGovernanceOverride {
    std::optional<std::string> template_id;
    std::optional<::hola::SequenceTemplateScope> template_scope;
    std::optional<std::string> template_category;
    std::optional<std::string> inherited_template_id;
    std::optional<std::string> program_spec_name;
    std::optional<std::string> delivery_spec_name;
    std::optional<std::string> review_profile_name;
    std::optional<bool> sequence_spec_locked;
    std::optional<bool> review_locked;
    std::optional<bool> delivery_locked;
    std::optional<bool> template_inheritance_locked;
};

struct SequenceSettingsOverride {
    std::optional<std::string> name;
    std::optional<i32> width;
    std::optional<i32> height;
    std::optional<Rational> frame_rate;
    std::optional<Rational> par;
    std::optional<PixelFormat> pixel_format;
    std::optional<ColorSpace> color_space;
    std::optional<i32> sample_rate;
    std::optional<i32> audio_channels;
    std::optional<SampleFormat> audio_format;
    std::optional<i32> preview_width;
    std::optional<i32> preview_height;
    std::optional<Rational> preview_frame_rate;
    std::optional<bool> drop_frame_timecode;
    std::optional<i64> timecode_start_frame;
    SequenceGovernanceOverride governance;
};

bool has_any_override(const SequenceGovernanceOverride& overrides);
bool has_any_override(const SequenceSettingsOverride& overrides);

SequenceGovernanceOverride full_governance_override(
    const ::hola::SequenceGovernanceMetadata& metadata);
SequenceSettingsOverride full_settings_override(const ::hola::SequenceSettings& settings);

::hola::SequenceGovernanceMetadata apply_governance_override(
    const ::hola::SequenceGovernanceMetadata& base,
    const SequenceGovernanceOverride& overrides);

::hola::SequenceSettings apply_settings_override(
    const ::hola::SequenceSettings& base,
    const SequenceSettingsOverride& overrides);

struct SequenceSpecTemplate {
    std::string id;
    std::string name;
    std::string category;
    ::hola::SequenceTemplateScope scope = ::hola::SequenceTemplateScope::Custom;
    std::string inherits_from_template_id;
    SequenceSettingsOverride overrides;
};

struct ResolvedSequenceSpecTemplate {
    std::string id;
    std::string name;
    std::string category;
    ::hola::SequenceTemplateScope scope = ::hola::SequenceTemplateScope::Custom;
    std::vector<std::string> inheritance_chain;
    ::hola::SequenceSettings settings;
};

class SequenceSpecRegistry {
public:
    SequenceSpecRegistry();

    Result<void> register_template(SequenceSpecTemplate spec);
    const SequenceSpecTemplate* find_template(std::string_view id) const;
    const std::vector<SequenceSpecTemplate>& templates() const { return templates_; }
    std::vector<SequenceSpecTemplate> templates_for_scope(
        ::hola::SequenceTemplateScope scope) const;
    Result<ResolvedSequenceSpecTemplate> resolve_template(std::string_view id) const;

    static std::vector<SequenceSpecTemplate> default_templates();

private:
    Result<ResolvedSequenceSpecTemplate> resolve_template_recursive(
        std::string_view id,
        std::vector<std::string>& stack) const;

    std::vector<SequenceSpecTemplate> templates_;
};

struct SequenceSpecDiffEntry {
    SequenceSpecField field = SequenceSpecField::Name;
    std::string before_value;
    std::string after_value;
};

struct SequenceSpecImpact {
    SequenceImpactArea area = SequenceImpactArea::Cache;
    SequenceImpactSeverity severity = SequenceImpactSeverity::Info;
    std::string message;
};

struct SequenceSpecImpactSummary {
    bool invalidate_proxy = false;
    bool invalidate_cache = false;
    bool relayout_subtitles = false;
    bool retime_markers = false;
    bool refresh_review = false;
    bool reexport_interchange = false;
    bool rebuild_audio_layout = false;
    bool update_color_pipeline = false;
};

struct SequenceSpecChangeReport {
    std::vector<SequenceSpecDiffEntry> diffs;
    std::vector<SequenceSpecImpact> impacts;
    std::vector<SequenceGovernanceLockKind> blocking_locks;
    SequenceSpecImpactSummary summary;

    bool has_changes() const { return !diffs.empty(); }
    bool can_apply() const { return blocking_locks.empty(); }
};

SequenceSpecChangeReport assess_sequence_spec_change(
    const ::hola::SequenceSettings& current_settings,
    const ::hola::SequenceSettings& proposed_settings);

std::string export_sequence_spec_change_report(const SequenceSpecChangeReport& report);

struct SequenceSpecChangeTransaction {
    SequenceSpecChangeReport report;
    ::hola::SequenceSnapshot rollback_snapshot;
};

Result<SequenceSpecChangeTransaction> apply_sequence_spec_change(
    ::hola::Sequence& sequence,
    const ::hola::SequenceSettings& proposed_settings);

Result<void> rollback_sequence_spec_change(
    ::hola::Sequence& sequence,
    const SequenceSpecChangeTransaction& transaction);

Result<::hola::Sequence*> create_sequence_from_template(
    ::hola::SequenceManager& manager,
    const SequenceSpecRegistry& registry,
    std::string_view template_id);

} // namespace hola::timeline
