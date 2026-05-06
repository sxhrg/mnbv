#include "hola/timeline/sequence_governance.h"

#include <algorithm>
#include <sstream>
#include <utility>

namespace hola::timeline {

namespace {

constexpr const char* kDomain = "timeline.sequence_governance";

template <typename T>
bool contains_value(const std::vector<T>& values, const T& candidate) {
    return std::find(values.begin(), values.end(), candidate) != values.end();
}

std::string format_bool(bool value) {
    return value ? "true" : "false";
}

std::string format_rational(const Rational& value) {
    return std::to_string(value.num()) + "/" + std::to_string(value.den());
}

std::string format_raster(i32 width, i32 height) {
    return std::to_string(width) + "x" + std::to_string(height);
}

std::string format_pixel_format(PixelFormat format) {
    switch (format) {
    case PixelFormat::None: return "None";
    case PixelFormat::RGBA8: return "RGBA8";
    case PixelFormat::BGRA8: return "BGRA8";
    case PixelFormat::RGB8: return "RGB8";
    case PixelFormat::YUV420P: return "YUV420P";
    case PixelFormat::YUV422P: return "YUV422P";
    case PixelFormat::YUV444P: return "YUV444P";
    case PixelFormat::NV12: return "NV12";
    case PixelFormat::YUV420P10: return "YUV420P10";
    case PixelFormat::YUV422P10: return "YUV422P10";
    case PixelFormat::YUV444P10: return "YUV444P10";
    case PixelFormat::RGBA16F: return "RGBA16F";
    case PixelFormat::RGB16F: return "RGB16F";
    case PixelFormat::RGBA32F: return "RGBA32F";
    case PixelFormat::RGB32F: return "RGB32F";
    case PixelFormat::R32F: return "R32F";
    case PixelFormat::Alpha8: return "Alpha8";
    case PixelFormat::Alpha16F: return "Alpha16F";
    case PixelFormat::Count: return "Count";
    }
    return "Unknown";
}

std::string format_sample_format(SampleFormat format) {
    switch (format) {
    case SampleFormat::None: return "None";
    case SampleFormat::U8: return "U8";
    case SampleFormat::S16: return "S16";
    case SampleFormat::S32: return "S32";
    case SampleFormat::F32: return "F32";
    case SampleFormat::F64: return "F64";
    case SampleFormat::U8P: return "U8P";
    case SampleFormat::S16P: return "S16P";
    case SampleFormat::S32P: return "S32P";
    case SampleFormat::F32P: return "F32P";
    case SampleFormat::F64P: return "F64P";
    case SampleFormat::Count: return "Count";
    }
    return "Unknown";
}

std::string format_color_space(ColorSpace space) {
    switch (space) {
    case ColorSpace::None: return "None";
    case ColorSpace::Linear: return "Linear";
    case ColorSpace::sRGB: return "sRGB";
    case ColorSpace::Rec709: return "Rec709";
    case ColorSpace::Rec2020: return "Rec2020";
    case ColorSpace::ACEScg: return "ACEScg";
    case ColorSpace::ACES2065_1: return "ACES2065_1";
    case ColorSpace::DCI_P3: return "DCI_P3";
    case ColorSpace::Log_C: return "Log_C";
    case ColorSpace::S_Log3: return "S_Log3";
    case ColorSpace::V_Log: return "V_Log";
    case ColorSpace::Custom: return "Custom";
    case ColorSpace::Count: return "Count";
    }
    return "Unknown";
}

std::string format_template_binding(const ::hola::SequenceGovernanceMetadata& metadata) {
    std::ostringstream stream;
    if (metadata.template_id.empty()) {
        stream << "custom";
    } else {
        stream << metadata.template_id;
    }
    stream << " [" << to_string(metadata.template_scope) << "]";
    if (!metadata.template_category.empty()) {
        stream << " category=" << metadata.template_category;
    }
    if (!metadata.inherited_template_id.empty()) {
        stream << " parent=" << metadata.inherited_template_id;
    }
    return stream.str();
}

void append_diff(std::vector<SequenceSpecDiffEntry>& diffs,
                 SequenceSpecField field,
                 const std::string& before_value,
                 const std::string& after_value) {
    if (before_value == after_value) {
        return;
    }
    diffs.push_back(SequenceSpecDiffEntry{field, before_value, after_value});
}

void append_lock(std::vector<SequenceGovernanceLockKind>& locks,
                 SequenceGovernanceLockKind lock) {
    if (!contains_value(locks, lock)) {
        locks.push_back(lock);
    }
}

void append_impact(std::vector<SequenceSpecImpact>& impacts,
                   SequenceImpactArea area,
                   SequenceImpactSeverity severity,
                   std::string message) {
    auto duplicate = std::find_if(impacts.begin(),
                                  impacts.end(),
                                  [&](const SequenceSpecImpact& impact) {
                                      return impact.area == area &&
                                             impact.severity == severity &&
                                             impact.message == message;
                                  });
    if (duplicate == impacts.end()) {
        impacts.push_back(SequenceSpecImpact{area, severity, std::move(message)});
    }
}

} // namespace

const char* to_string(::hola::SequenceTemplateScope scope) {
    switch (scope) {
    case ::hola::SequenceTemplateScope::Custom: return "custom";
    case ::hola::SequenceTemplateScope::BuiltIn: return "built_in";
    case ::hola::SequenceTemplateScope::IndustryTemplate: return "industry_template";
    case ::hola::SequenceTemplateScope::ShowTemplate: return "show_template";
    case ::hola::SequenceTemplateScope::TeamTemplate: return "team_template";
    }
    return "unknown";
}

const char* to_string(SequenceGovernanceLockKind lock) {
    switch (lock) {
    case SequenceGovernanceLockKind::SequenceSpec: return "sequence_spec";
    case SequenceGovernanceLockKind::Review: return "review";
    case SequenceGovernanceLockKind::Delivery: return "delivery";
    case SequenceGovernanceLockKind::TemplateInheritance: return "template_inheritance";
    }
    return "unknown";
}

const char* to_string(SequenceSpecField field) {
    switch (field) {
    case SequenceSpecField::Name: return "name";
    case SequenceSpecField::RasterSize: return "raster_size";
    case SequenceSpecField::FrameRate: return "frame_rate";
    case SequenceSpecField::PixelAspectRatio: return "pixel_aspect_ratio";
    case SequenceSpecField::PixelFormat: return "pixel_format";
    case SequenceSpecField::WorkingColorSpace: return "working_color_space";
    case SequenceSpecField::SampleRate: return "sample_rate";
    case SequenceSpecField::AudioChannels: return "audio_channels";
    case SequenceSpecField::AudioFormat: return "audio_format";
    case SequenceSpecField::PreviewRasterSize: return "preview_raster_size";
    case SequenceSpecField::PreviewFrameRate: return "preview_frame_rate";
    case SequenceSpecField::DropFrameTimecode: return "drop_frame_timecode";
    case SequenceSpecField::TimecodeStartFrame: return "timecode_start_frame";
    case SequenceSpecField::ProgramSpec: return "program_spec";
    case SequenceSpecField::DeliverySpec: return "delivery_spec";
    case SequenceSpecField::ReviewSpec: return "review_spec";
    case SequenceSpecField::TemplateBinding: return "template_binding";
    case SequenceSpecField::SequenceLock: return "sequence_lock";
    case SequenceSpecField::ReviewLock: return "review_lock";
    case SequenceSpecField::DeliveryLock: return "delivery_lock";
    case SequenceSpecField::TemplateInheritanceLock: return "template_inheritance_lock";
    }
    return "unknown";
}

const char* to_string(SequenceImpactArea area) {
    switch (area) {
    case SequenceImpactArea::Proxy: return "proxy";
    case SequenceImpactArea::Cache: return "cache";
    case SequenceImpactArea::Subtitle: return "subtitle";
    case SequenceImpactArea::Marker: return "marker";
    case SequenceImpactArea::Review: return "review";
    case SequenceImpactArea::Interchange: return "interchange";
    case SequenceImpactArea::Audio: return "audio";
    case SequenceImpactArea::Color: return "color";
    }
    return "unknown";
}

const char* to_string(SequenceImpactSeverity severity) {
    switch (severity) {
    case SequenceImpactSeverity::Info: return "info";
    case SequenceImpactSeverity::Warning: return "warning";
    case SequenceImpactSeverity::Critical: return "critical";
    }
    return "unknown";
}

bool has_any_override(const SequenceGovernanceOverride& overrides) {
    return overrides.template_id.has_value() ||
           overrides.template_scope.has_value() ||
           overrides.template_category.has_value() ||
           overrides.inherited_template_id.has_value() ||
           overrides.program_spec_name.has_value() ||
           overrides.delivery_spec_name.has_value() ||
           overrides.review_profile_name.has_value() ||
           overrides.sequence_spec_locked.has_value() ||
           overrides.review_locked.has_value() ||
           overrides.delivery_locked.has_value() ||
           overrides.template_inheritance_locked.has_value();
}

bool has_any_override(const SequenceSettingsOverride& overrides) {
    return overrides.name.has_value() ||
           overrides.width.has_value() ||
           overrides.height.has_value() ||
           overrides.frame_rate.has_value() ||
           overrides.par.has_value() ||
           overrides.pixel_format.has_value() ||
           overrides.color_space.has_value() ||
           overrides.sample_rate.has_value() ||
           overrides.audio_channels.has_value() ||
           overrides.audio_format.has_value() ||
           overrides.preview_width.has_value() ||
           overrides.preview_height.has_value() ||
           overrides.preview_frame_rate.has_value() ||
           overrides.drop_frame_timecode.has_value() ||
           overrides.timecode_start_frame.has_value() ||
           has_any_override(overrides.governance);
}

SequenceGovernanceOverride full_governance_override(
    const ::hola::SequenceGovernanceMetadata& metadata) {
    SequenceGovernanceOverride overrides;
    overrides.template_id = metadata.template_id;
    overrides.template_scope = metadata.template_scope;
    overrides.template_category = metadata.template_category;
    overrides.inherited_template_id = metadata.inherited_template_id;
    overrides.program_spec_name = metadata.program_spec_name;
    overrides.delivery_spec_name = metadata.delivery_spec_name;
    overrides.review_profile_name = metadata.review_profile_name;
    overrides.sequence_spec_locked = metadata.sequence_spec_locked;
    overrides.review_locked = metadata.review_locked;
    overrides.delivery_locked = metadata.delivery_locked;
    overrides.template_inheritance_locked = metadata.template_inheritance_locked;
    return overrides;
}

SequenceSettingsOverride full_settings_override(const ::hola::SequenceSettings& settings) {
    SequenceSettingsOverride overrides;
    overrides.name = settings.name;
    overrides.width = settings.width;
    overrides.height = settings.height;
    overrides.frame_rate = settings.frame_rate;
    overrides.par = settings.par;
    overrides.pixel_format = settings.pixel_format;
    overrides.color_space = settings.color_space;
    overrides.sample_rate = settings.sample_rate;
    overrides.audio_channels = settings.audio_channels;
    overrides.audio_format = settings.audio_format;
    overrides.preview_width = settings.preview_width;
    overrides.preview_height = settings.preview_height;
    overrides.preview_frame_rate = settings.preview_frame_rate;
    overrides.drop_frame_timecode = settings.drop_frame_timecode;
    overrides.timecode_start_frame = settings.timecode_start_frame;
    overrides.governance = full_governance_override(settings.governance);
    return overrides;
}

::hola::SequenceGovernanceMetadata apply_governance_override(
    const ::hola::SequenceGovernanceMetadata& base,
    const SequenceGovernanceOverride& overrides) {
    auto merged = base;

    if (overrides.template_id.has_value()) {
        merged.template_id = overrides.template_id.value();
    }
    if (overrides.template_scope.has_value()) {
        merged.template_scope = overrides.template_scope.value();
    }
    if (overrides.template_category.has_value()) {
        merged.template_category = overrides.template_category.value();
    }
    if (overrides.inherited_template_id.has_value()) {
        merged.inherited_template_id = overrides.inherited_template_id.value();
    }
    if (overrides.program_spec_name.has_value()) {
        merged.program_spec_name = overrides.program_spec_name.value();
    }
    if (overrides.delivery_spec_name.has_value()) {
        merged.delivery_spec_name = overrides.delivery_spec_name.value();
    }
    if (overrides.review_profile_name.has_value()) {
        merged.review_profile_name = overrides.review_profile_name.value();
    }
    if (overrides.sequence_spec_locked.has_value()) {
        merged.sequence_spec_locked = overrides.sequence_spec_locked.value();
    }
    if (overrides.review_locked.has_value()) {
        merged.review_locked = overrides.review_locked.value();
    }
    if (overrides.delivery_locked.has_value()) {
        merged.delivery_locked = overrides.delivery_locked.value();
    }
    if (overrides.template_inheritance_locked.has_value()) {
        merged.template_inheritance_locked = overrides.template_inheritance_locked.value();
    }

    return merged;
}

::hola::SequenceSettings apply_settings_override(
    const ::hola::SequenceSettings& base,
    const SequenceSettingsOverride& overrides) {
    auto merged = base;

    if (overrides.name.has_value()) {
        merged.name = overrides.name.value();
    }
    if (overrides.width.has_value()) {
        merged.width = overrides.width.value();
    }
    if (overrides.height.has_value()) {
        merged.height = overrides.height.value();
    }
    if (overrides.frame_rate.has_value()) {
        merged.frame_rate = overrides.frame_rate.value();
    }
    if (overrides.par.has_value()) {
        merged.par = overrides.par.value();
    }
    if (overrides.pixel_format.has_value()) {
        merged.pixel_format = overrides.pixel_format.value();
    }
    if (overrides.color_space.has_value()) {
        merged.color_space = overrides.color_space.value();
    }
    if (overrides.sample_rate.has_value()) {
        merged.sample_rate = overrides.sample_rate.value();
    }
    if (overrides.audio_channels.has_value()) {
        merged.audio_channels = overrides.audio_channels.value();
    }
    if (overrides.audio_format.has_value()) {
        merged.audio_format = overrides.audio_format.value();
    }
    if (overrides.preview_width.has_value()) {
        merged.preview_width = overrides.preview_width.value();
    }
    if (overrides.preview_height.has_value()) {
        merged.preview_height = overrides.preview_height.value();
    }
    if (overrides.preview_frame_rate.has_value()) {
        merged.preview_frame_rate = overrides.preview_frame_rate.value();
    }
    if (overrides.drop_frame_timecode.has_value()) {
        merged.drop_frame_timecode = overrides.drop_frame_timecode.value();
    }
    if (overrides.timecode_start_frame.has_value()) {
        merged.timecode_start_frame = overrides.timecode_start_frame.value();
    }

    merged.governance = apply_governance_override(base.governance, overrides.governance);
    return merged;
}

SequenceSpecRegistry::SequenceSpecRegistry()
    : templates_(default_templates()) {}

Result<void> SequenceSpecRegistry::register_template(SequenceSpecTemplate spec) {
    if (spec.id.empty()) {
        return Status::invalid_argument("Sequence spec template id cannot be empty", kDomain);
    }
    if (spec.name.empty()) {
        spec.name = spec.id;
    }
    if (find_template(spec.id) != nullptr) {
        return Status(StatusCode::AlreadyExists,
                      "Sequence spec template id already exists",
                      kDomain);
    }

    templates_.push_back(std::move(spec));
    return {};
}

const SequenceSpecTemplate* SequenceSpecRegistry::find_template(std::string_view id) const {
    auto match = std::find_if(templates_.begin(),
                              templates_.end(),
                              [&](const SequenceSpecTemplate& spec) {
                                  return spec.id == id;
                              });
    return match == templates_.end() ? nullptr : &(*match);
}

std::vector<SequenceSpecTemplate> SequenceSpecRegistry::templates_for_scope(
    ::hola::SequenceTemplateScope scope) const {
    std::vector<SequenceSpecTemplate> filtered;
    for (const auto& spec : templates_) {
        if (spec.scope == scope) {
            filtered.push_back(spec);
        }
    }
    return filtered;
}

Result<ResolvedSequenceSpecTemplate> SequenceSpecRegistry::resolve_template(
    std::string_view id) const {
    std::vector<std::string> stack;
    return resolve_template_recursive(id, stack);
}

Result<ResolvedSequenceSpecTemplate> SequenceSpecRegistry::resolve_template_recursive(
    std::string_view id,
    std::vector<std::string>& stack) const {
    const SequenceSpecTemplate* spec = find_template(id);
    if (!spec) {
        return Status::not_found("Sequence spec template not found: " + std::string(id),
                                 kDomain);
    }

    if (std::find(stack.begin(), stack.end(), spec->id) != stack.end()) {
        return Status::failed_precondition(
            "Sequence spec template inheritance cycle detected at: " + spec->id,
            kDomain);
    }

    stack.push_back(spec->id);

    ::hola::SequenceSettings resolved_settings = ::hola::normalize_sequence_settings({});
    std::vector<std::string> inheritance_chain;

    if (!spec->inherits_from_template_id.empty()) {
        auto parent = resolve_template_recursive(spec->inherits_from_template_id, stack);
        if (!parent.ok()) {
            stack.pop_back();
            return parent.error();
        }
        resolved_settings = parent.value().settings;
        inheritance_chain = parent.value().inheritance_chain;
    }

    resolved_settings = apply_settings_override(resolved_settings, spec->overrides);
    resolved_settings = ::hola::normalize_sequence_settings(resolved_settings);
    resolved_settings.governance.template_id = spec->id;
    resolved_settings.governance.template_scope = spec->scope;
    resolved_settings.governance.template_category = spec->category;
    resolved_settings.governance.inherited_template_id = spec->inherits_from_template_id;

    stack.pop_back();

    inheritance_chain.push_back(spec->id);
    return ResolvedSequenceSpecTemplate{
        spec->id,
        spec->name,
        spec->category,
        spec->scope,
        std::move(inheritance_chain),
        std::move(resolved_settings),
    };
}

std::vector<SequenceSpecTemplate> SequenceSpecRegistry::default_templates() {
    std::vector<SequenceSpecTemplate> templates;
    auto presets = ::hola::SequenceManager::default_presets();
    templates.reserve(presets.size());

    for (const auto& preset : presets) {
        SequenceSpecTemplate spec;
        spec.id = preset.settings.governance.template_id.empty()
            ? preset.name
            : preset.settings.governance.template_id;
        spec.name = preset.name;
        spec.category = preset.category;
        spec.scope = preset.settings.governance.template_scope;
        spec.overrides = full_settings_override(preset.settings);
        templates.push_back(std::move(spec));
    }

    return templates;
}

SequenceSpecChangeReport assess_sequence_spec_change(
    const ::hola::SequenceSettings& current_settings,
    const ::hola::SequenceSettings& proposed_settings) {
    const auto current = ::hola::normalize_sequence_settings(current_settings);
    const auto proposed = ::hola::normalize_sequence_settings(proposed_settings);

    SequenceSpecChangeReport report;

    append_diff(report.diffs, SequenceSpecField::Name, current.name, proposed.name);
    append_diff(report.diffs,
                SequenceSpecField::RasterSize,
                format_raster(current.width, current.height),
                format_raster(proposed.width, proposed.height));
    append_diff(report.diffs,
                SequenceSpecField::FrameRate,
                format_rational(current.frame_rate),
                format_rational(proposed.frame_rate));
    append_diff(report.diffs,
                SequenceSpecField::PixelAspectRatio,
                format_rational(current.par),
                format_rational(proposed.par));
    append_diff(report.diffs,
                SequenceSpecField::PixelFormat,
                format_pixel_format(current.pixel_format),
                format_pixel_format(proposed.pixel_format));
    append_diff(report.diffs,
                SequenceSpecField::WorkingColorSpace,
                format_color_space(current.color_space),
                format_color_space(proposed.color_space));
    append_diff(report.diffs,
                SequenceSpecField::SampleRate,
                std::to_string(current.sample_rate),
                std::to_string(proposed.sample_rate));
    append_diff(report.diffs,
                SequenceSpecField::AudioChannels,
                std::to_string(current.audio_channels),
                std::to_string(proposed.audio_channels));
    append_diff(report.diffs,
                SequenceSpecField::AudioFormat,
                format_sample_format(current.audio_format),
                format_sample_format(proposed.audio_format));
    append_diff(report.diffs,
                SequenceSpecField::PreviewRasterSize,
                format_raster(current.preview_width, current.preview_height),
                format_raster(proposed.preview_width, proposed.preview_height));
    append_diff(report.diffs,
                SequenceSpecField::PreviewFrameRate,
                format_rational(current.preview_frame_rate),
                format_rational(proposed.preview_frame_rate));
    append_diff(report.diffs,
                SequenceSpecField::DropFrameTimecode,
                format_bool(current.drop_frame_timecode),
                format_bool(proposed.drop_frame_timecode));
    append_diff(report.diffs,
                SequenceSpecField::TimecodeStartFrame,
                std::to_string(current.timecode_start_frame),
                std::to_string(proposed.timecode_start_frame));
    append_diff(report.diffs,
                SequenceSpecField::ProgramSpec,
                current.governance.program_spec_name,
                proposed.governance.program_spec_name);
    append_diff(report.diffs,
                SequenceSpecField::DeliverySpec,
                current.governance.delivery_spec_name,
                proposed.governance.delivery_spec_name);
    append_diff(report.diffs,
                SequenceSpecField::ReviewSpec,
                current.governance.review_profile_name,
                proposed.governance.review_profile_name);
    append_diff(report.diffs,
                SequenceSpecField::TemplateBinding,
                format_template_binding(current.governance),
                format_template_binding(proposed.governance));
    append_diff(report.diffs,
                SequenceSpecField::SequenceLock,
                format_bool(current.governance.sequence_spec_locked),
                format_bool(proposed.governance.sequence_spec_locked));
    append_diff(report.diffs,
                SequenceSpecField::ReviewLock,
                format_bool(current.governance.review_locked),
                format_bool(proposed.governance.review_locked));
    append_diff(report.diffs,
                SequenceSpecField::DeliveryLock,
                format_bool(current.governance.delivery_locked),
                format_bool(proposed.governance.delivery_locked));
    append_diff(report.diffs,
                SequenceSpecField::TemplateInheritanceLock,
                format_bool(current.governance.template_inheritance_locked),
                format_bool(proposed.governance.template_inheritance_locked));

    const bool raster_changed =
        current.width != proposed.width || current.height != proposed.height;
    const bool frame_rate_changed = current.frame_rate != proposed.frame_rate;
    const bool par_changed = current.par != proposed.par;
    const bool pixel_format_changed = current.pixel_format != proposed.pixel_format;
    const bool color_space_changed = current.color_space != proposed.color_space;
    const bool audio_layout_changed =
        current.sample_rate != proposed.sample_rate ||
        current.audio_channels != proposed.audio_channels ||
        current.audio_format != proposed.audio_format;
    const bool preview_changed =
        current.preview_width != proposed.preview_width ||
        current.preview_height != proposed.preview_height ||
        current.preview_frame_rate != proposed.preview_frame_rate;
    const bool timecode_changed =
        current.drop_frame_timecode != proposed.drop_frame_timecode ||
        current.timecode_start_frame != proposed.timecode_start_frame;
    const bool review_changed =
        current.governance.review_profile_name != proposed.governance.review_profile_name ||
        current.governance.review_locked != proposed.governance.review_locked;
    const bool delivery_changed =
        current.governance.program_spec_name != proposed.governance.program_spec_name ||
        current.governance.delivery_spec_name != proposed.governance.delivery_spec_name ||
        current.governance.delivery_locked != proposed.governance.delivery_locked;
    const bool template_binding_changed =
        current.governance.template_id != proposed.governance.template_id ||
        current.governance.template_scope != proposed.governance.template_scope ||
        current.governance.template_category != proposed.governance.template_category ||
        current.governance.inherited_template_id != proposed.governance.inherited_template_id ||
        current.governance.template_inheritance_locked !=
            proposed.governance.template_inheritance_locked;
    const bool sequence_spec_changed =
        current.name != proposed.name ||
        raster_changed ||
        frame_rate_changed ||
        par_changed ||
        pixel_format_changed ||
        color_space_changed ||
        audio_layout_changed ||
        preview_changed ||
        timecode_changed ||
        current.governance.sequence_spec_locked != proposed.governance.sequence_spec_locked;

    if (current.governance.sequence_spec_locked && sequence_spec_changed) {
        append_lock(report.blocking_locks, SequenceGovernanceLockKind::SequenceSpec);
    }
    if (current.governance.review_locked && review_changed) {
        append_lock(report.blocking_locks, SequenceGovernanceLockKind::Review);
    }
    if (current.governance.delivery_locked && delivery_changed) {
        append_lock(report.blocking_locks, SequenceGovernanceLockKind::Delivery);
    }
    if (current.governance.template_inheritance_locked && template_binding_changed) {
        append_lock(report.blocking_locks, SequenceGovernanceLockKind::TemplateInheritance);
    }

    if (raster_changed || preview_changed) {
        report.summary.invalidate_proxy = true;
        report.summary.invalidate_cache = true;
        report.summary.relayout_subtitles = true;
        report.summary.refresh_review = true;
        report.summary.reexport_interchange = true;

        append_impact(report.impacts,
                      SequenceImpactArea::Proxy,
                      SequenceImpactSeverity::Warning,
                      "Proxy renders should be regenerated after raster or preview changes.");
        append_impact(report.impacts,
                      SequenceImpactArea::Cache,
                      SequenceImpactSeverity::Critical,
                      "Timeline caches should be invalidated after raster or preview changes.");
        append_impact(report.impacts,
                      SequenceImpactArea::Subtitle,
                      SequenceImpactSeverity::Warning,
                      "Subtitle layout should be reviewed after raster or preview changes.");
    }

    if (frame_rate_changed || timecode_changed) {
        report.summary.invalidate_cache = true;
        report.summary.relayout_subtitles = true;
        report.summary.retime_markers = true;
        report.summary.refresh_review = true;
        report.summary.reexport_interchange = true;

        append_impact(report.impacts,
                      SequenceImpactArea::Marker,
                      SequenceImpactSeverity::Critical,
                      "Markers and review ranges must be retimed after frame-rate or timecode changes.");
        append_impact(report.impacts,
                      SequenceImpactArea::Review,
                      SequenceImpactSeverity::Warning,
                      "Review outputs should be refreshed after frame-rate or timecode changes.");
        append_impact(report.impacts,
                      SequenceImpactArea::Interchange,
                      SequenceImpactSeverity::Warning,
                      "Interchange exports should be regenerated after frame-rate or timecode changes.");
    }

    if (audio_layout_changed) {
        report.summary.invalidate_cache = true;
        report.summary.refresh_review = true;
        report.summary.reexport_interchange = true;
        report.summary.rebuild_audio_layout = true;

        append_impact(report.impacts,
                      SequenceImpactArea::Audio,
                      SequenceImpactSeverity::Critical,
                      "Audio conform, monitoring, and cache outputs should be rebuilt after audio layout changes.");
    }

    if (pixel_format_changed || color_space_changed) {
        report.summary.invalidate_cache = true;
        report.summary.refresh_review = true;
        report.summary.update_color_pipeline = true;

        append_impact(report.impacts,
                      SequenceImpactArea::Color,
                      SequenceImpactSeverity::Critical,
                      "Working color transforms should be rebuilt after color-space or pixel-format changes.");
    }

    if (review_changed) {
        report.summary.refresh_review = true;
        append_impact(report.impacts,
                      SequenceImpactArea::Review,
                      SequenceImpactSeverity::Info,
                      "Review presets should be refreshed after review governance changes.");
    }

    if (delivery_changed) {
        report.summary.reexport_interchange = true;
        append_impact(report.impacts,
                      SequenceImpactArea::Interchange,
                      SequenceImpactSeverity::Info,
                      "Delivery and program spec changes should trigger fresh interchange exports.");
    }

    if (template_binding_changed) {
        append_impact(report.impacts,
                      SequenceImpactArea::Review,
                      SequenceImpactSeverity::Info,
                      "Template lineage changed; downstream reviews should confirm the active sequence policy.");
    }

    return report;
}

std::string export_sequence_spec_change_report(const SequenceSpecChangeReport& report) {
    std::ostringstream stream;

    stream << "Diffs:\n";
    if (report.diffs.empty()) {
        stream << "- none\n";
    } else {
        for (const auto& diff : report.diffs) {
            stream << "- " << to_string(diff.field) << ": "
                   << diff.before_value << " -> " << diff.after_value << "\n";
        }
    }

    stream << "Impacts:\n";
    if (report.impacts.empty()) {
        stream << "- none\n";
    } else {
        for (const auto& impact : report.impacts) {
            stream << "- " << to_string(impact.severity)
                   << "/" << to_string(impact.area)
                   << ": " << impact.message << "\n";
        }
    }

    stream << "Blocking locks:\n";
    if (report.blocking_locks.empty()) {
        stream << "- none\n";
    } else {
        for (SequenceGovernanceLockKind lock : report.blocking_locks) {
            stream << "- " << to_string(lock) << "\n";
        }
    }

    stream << "Summary:\n";
    stream << "- invalidate_proxy=" << format_bool(report.summary.invalidate_proxy) << "\n";
    stream << "- invalidate_cache=" << format_bool(report.summary.invalidate_cache) << "\n";
    stream << "- relayout_subtitles=" << format_bool(report.summary.relayout_subtitles) << "\n";
    stream << "- retime_markers=" << format_bool(report.summary.retime_markers) << "\n";
    stream << "- refresh_review=" << format_bool(report.summary.refresh_review) << "\n";
    stream << "- reexport_interchange=" << format_bool(report.summary.reexport_interchange) << "\n";
    stream << "- rebuild_audio_layout=" << format_bool(report.summary.rebuild_audio_layout) << "\n";
    stream << "- update_color_pipeline=" << format_bool(report.summary.update_color_pipeline) << "\n";

    return stream.str();
}

Result<SequenceSpecChangeTransaction> apply_sequence_spec_change(
    ::hola::Sequence& sequence,
    const ::hola::SequenceSettings& proposed_settings) {
    SequenceSpecChangeTransaction transaction;
    transaction.report = assess_sequence_spec_change(sequence.settings(), proposed_settings);

    if (!transaction.report.can_apply()) {
        return Status::failed_precondition(
            "Sequence specification change is blocked by governance locks:\n" +
                export_sequence_spec_change_report(transaction.report),
            kDomain);
    }

    transaction.rollback_snapshot = sequence.capture_snapshot();
    sequence.set_settings(::hola::normalize_sequence_settings(proposed_settings));
    return transaction;
}

Result<void> rollback_sequence_spec_change(
    ::hola::Sequence& sequence,
    const SequenceSpecChangeTransaction& transaction) {
    sequence.restore_snapshot(transaction.rollback_snapshot);
    return {};
}

Result<::hola::Sequence*> create_sequence_from_template(
    ::hola::SequenceManager& manager,
    const SequenceSpecRegistry& registry,
    std::string_view template_id) {
    auto resolved = registry.resolve_template(template_id);
    if (!resolved.ok()) {
        return resolved.error();
    }

    ::hola::Sequence* created = manager.create_sequence(resolved.value().settings);
    if (!created) {
        return Status::internal("Failed to create sequence from resolved template", kDomain);
    }
    return created;
}

} // namespace hola::timeline
