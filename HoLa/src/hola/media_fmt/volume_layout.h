#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/path_utils.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media_fmt/sha256.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hola::media_fmt {

enum class VolumeKind : i32 {
    Unknown = 0,
    CameraCard,
    AudioCard,
    FieldSsd,
};

enum class VolumeLayoutKind : i32 {
    Unknown = 0,
    GenericFilesystem,
    DcimCamera,
    PanasonicP2,
    CanonXf,
    SonyXdcam,
    Avchd,
    AudioRecorder,
    SonyXavcS,
    CanonCrm,
    BlackmagicRaw,
    RedcodeRaw,
    ArriRaw,
};

enum class VolumeIssueSeverity : i32 {
    Info = 0,
    Warning,
    Error,
    Critical,
};

enum class VolumeIssueCode : i32 {
    None = 0,
    EmptyVolume,
    NoMediaFiles,
    SymlinkEntriesPresent,
    OrphanCompanionGroup,
};

enum class VolumeMediaClass : i32 {
    Unknown = 0,
    Video,
    Audio,
    Image,
    Metadata,
};

struct VolumeScanProgress {
    i64 visited_files = 0;
    i64 visited_directories = 0;
    i64 total_bytes = 0;
    std::string current_path;
    std::string message;
};

struct VolumeIssue {
    VolumeIssueSeverity severity = VolumeIssueSeverity::Info;
    VolumeIssueCode code = VolumeIssueCode::None;
    std::string path;
    std::string detail;
};

struct VolumeFileEntry {
    std::string relative_path;
    std::string normalized_relative_path;
    i64 size = 0;
    bool is_directory = false;
    bool is_hidden = false;
    bool is_symlink = false;
    bool is_media = false;
};

struct VolumeClipCandidate {
    std::string clip_name;
    std::string reel_name;
    std::string relative_path;
    std::string group_key;
    std::string logical_clip_id;
    VolumeMediaClass media_class = VolumeMediaClass::Unknown;
    bool is_image_sequence = false;
    bool is_spanned = false;
    i64 total_size = 0;
    i64 package_size = 0;
    size_t primary_file_count = 0;
    size_t companion_file_count = 0;
    std::vector<std::string> primary_paths;
    std::vector<std::string> companion_paths;
};

struct VolumeInventory {
    std::string root_path;
    std::string normalized_root_path;
    std::string volume_name;
    std::string reel_name;
    VolumeKind kind = VolumeKind::Unknown;
    VolumeLayoutKind layout = VolumeLayoutKind::Unknown;
    i64 total_bytes = 0;
    i64 media_bytes = 0;
    i64 file_count = 0;
    i64 directory_count = 0;
    i64 media_file_count = 0;
    i64 hidden_entry_count = 0;
    i64 symlink_count = 0;
    i64 clip_count = 0;
    i64 sidecar_file_count = 0;
    i64 info_issue_count = 0;
    i64 warning_issue_count = 0;
    i64 error_issue_count = 0;
    bool has_video = false;
    bool has_audio = false;
    bool has_image = false;
    bool has_hidden_files = false;
    bool has_sidecars = false;
    bool has_image_sequences = false;
    bool has_symlinks = false;
    std::string directory_fingerprint;
    std::vector<std::string> detected_markers;
    std::vector<VolumeClipCandidate> clips;
    std::vector<VolumeIssue> issues;
    std::unordered_map<std::string, std::string> tags;
    std::vector<VolumeFileEntry> entries;
};

inline const char* volume_kind_name(VolumeKind kind) {
    switch (kind) {
        case VolumeKind::CameraCard:
            return "camera_card";
        case VolumeKind::AudioCard:
            return "audio_card";
        case VolumeKind::FieldSsd:
            return "field_ssd";
        case VolumeKind::Unknown:
        default:
            return "unknown";
    }
}

inline const char* volume_layout_name(VolumeLayoutKind kind) {
    switch (kind) {
        case VolumeLayoutKind::GenericFilesystem:
            return "generic_filesystem";
        case VolumeLayoutKind::DcimCamera:
            return "dcim_camera";
        case VolumeLayoutKind::PanasonicP2:
            return "panasonic_p2";
        case VolumeLayoutKind::CanonXf:
            return "canon_xf";
        case VolumeLayoutKind::SonyXdcam:
            return "sony_xdcam";
        case VolumeLayoutKind::Avchd:
            return "avchd";
        case VolumeLayoutKind::AudioRecorder:
            return "audio_recorder";
        case VolumeLayoutKind::SonyXavcS:
            return "sony_xavc_s";
        case VolumeLayoutKind::CanonCrm:
            return "canon_crm";
        case VolumeLayoutKind::BlackmagicRaw:
            return "blackmagic_raw";
        case VolumeLayoutKind::RedcodeRaw:
            return "redcode_raw";
        case VolumeLayoutKind::ArriRaw:
            return "arri_raw";
        case VolumeLayoutKind::Unknown:
        default:
            return "unknown";
    }
}

inline const char* volume_issue_severity_name(VolumeIssueSeverity severity) {
    switch (severity) {
        case VolumeIssueSeverity::Warning:
            return "warning";
        case VolumeIssueSeverity::Error:
            return "error";
        case VolumeIssueSeverity::Critical:
            return "critical";
        case VolumeIssueSeverity::Info:
        default:
            return "info";
    }
}

inline const char* volume_issue_code_name(VolumeIssueCode code) {
    switch (code) {
        case VolumeIssueCode::EmptyVolume:
            return "empty_volume";
        case VolumeIssueCode::NoMediaFiles:
            return "no_media_files";
        case VolumeIssueCode::SymlinkEntriesPresent:
            return "symlink_entries_present";
        case VolumeIssueCode::OrphanCompanionGroup:
            return "orphan_companion_group";
        case VolumeIssueCode::None:
        default:
            return "none";
    }
}

inline const char* volume_media_class_name(VolumeMediaClass media_class) {
    switch (media_class) {
        case VolumeMediaClass::Video:
            return "video";
        case VolumeMediaClass::Audio:
            return "audio";
        case VolumeMediaClass::Image:
            return "image";
        case VolumeMediaClass::Metadata:
            return "metadata";
        case VolumeMediaClass::Unknown:
        default:
            return "unknown";
    }
}

inline bool volume_has_errors(const VolumeInventory& volume) {
    return volume.error_issue_count > 0 ||
           std::any_of(volume.issues.begin(), volume.issues.end(), [](const VolumeIssue& issue) {
               return issue.severity == VolumeIssueSeverity::Error ||
                      issue.severity == VolumeIssueSeverity::Critical;
           });
}

namespace detail {

namespace fs = std::filesystem;

struct FingerprintEntry {
    std::string relative_path;
    bool is_directory = false;
    bool is_symlink = false;
    i64 size = 0;
    std::string content_hash;
};

struct CompanionGroup {
    std::vector<std::string> paths;
    i64 total_size = 0;
};

struct ClipAccumulator {
    VolumeClipCandidate clip;
};

enum class PackageBucketRole : i32 {
    Primary = 0,
    Companion,
};

enum class PackageStemTransform : i32 {
    Exact = 0,
    StripTrailingTwoDigits,
    StripMatchedSuffix,
};

struct PackageBucketRule {
    std::string_view bucket_name;
    PackageBucketRole role = PackageBucketRole::Primary;
    PackageStemTransform stem_transform = PackageStemTransform::Exact;
    VolumeMediaClass media_class_override = VolumeMediaClass::Unknown;
    std::string_view required_extension;
    std::string_view required_stem_suffix;
};

struct PackageLayoutRule {
    VolumeLayoutKind layout = VolumeLayoutKind::Unknown;
    std::string_view package_root_name;
    const PackageBucketRule* buckets = nullptr;
    size_t bucket_count = 0;
};

struct PackageClipBinding {
    std::string group_key;
    std::string clip_name;
    PackageBucketRole role = PackageBucketRole::Primary;
    VolumeMediaClass media_class_override = VolumeMediaClass::Unknown;
};

inline std::string lower_copy(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

inline std::string to_upper_copy(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(
            std::toupper(static_cast<unsigned char>(ch))));
    }
    return out;
}

inline bool is_hidden_path(const fs::path& value) {
    for (const auto& part : value) {
        const std::string component = part.generic_string();
        if (!component.empty() && component.front() == '.') {
            return true;
        }
    }
    return false;
}

inline std::string normalize_absolute_path(const fs::path& value) {
    std::error_code ec;
    fs::path absolute = fs::absolute(value, ec);
    if (ec) {
        absolute = value.lexically_normal();
    } else {
        absolute = absolute.lexically_normal();
    }
    return path::normalize(absolute.generic_string());
}

inline constexpr std::array<PackageBucketRule, 6> k_panasonic_p2_bucket_rules = {{
    {"VIDEO", PackageBucketRole::Primary, PackageStemTransform::Exact, VolumeMediaClass::Video},
    {"AUDIO", PackageBucketRole::Companion, PackageStemTransform::StripTrailingTwoDigits, VolumeMediaClass::Audio},
    {"CLIP", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
    {"ICON", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
    {"PROXY", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
    {"VOICE", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
}};

inline constexpr std::array<PackageBucketRule, 3> k_canon_xf_bucket_rules = {{
    {"CLIPS001",
     PackageBucketRole::Primary,
     PackageStemTransform::Exact,
     VolumeMediaClass::Video,
     ".MXF"},
    {"CLIPS001",
     PackageBucketRole::Companion,
     PackageStemTransform::Exact,
     VolumeMediaClass::Unknown,
     ".XML"},
    {"CLIPS001",
     PackageBucketRole::Companion,
     PackageStemTransform::Exact,
     VolumeMediaClass::Unknown,
     ".CIF"},
}};

inline constexpr std::array<PackageBucketRule, 3> k_sony_xdcam_bucket_rules = {{
    {"CLIP",
     PackageBucketRole::Companion,
     PackageStemTransform::StripMatchedSuffix,
     VolumeMediaClass::Unknown,
     ".XML",
     "M01"},
    {"CLIP", PackageBucketRole::Primary, PackageStemTransform::Exact, VolumeMediaClass::Video},
    {"SUB", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
}};

inline constexpr std::array<PackageBucketRule, 3> k_avchd_bucket_rules = {{
    {"STREAM", PackageBucketRole::Primary, PackageStemTransform::Exact, VolumeMediaClass::Video},
    {"CLIPINF", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
    {"PLAYLIST", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
}};

inline constexpr std::array<PackageBucketRule, 2> k_sony_xavcs_bucket_rules = {{
    {"CLIP", PackageBucketRole::Primary, PackageStemTransform::Exact, VolumeMediaClass::Video},
    {"SUB", PackageBucketRole::Companion, PackageStemTransform::Exact, VolumeMediaClass::Unknown},
}};

inline constexpr std::array<PackageLayoutRule, 5> k_package_layout_rules = {{
    {VolumeLayoutKind::PanasonicP2,
     "CONTENTS",
     k_panasonic_p2_bucket_rules.data(),
     k_panasonic_p2_bucket_rules.size()},
    {VolumeLayoutKind::CanonXf,
     "CONTENTS",
     k_canon_xf_bucket_rules.data(),
     k_canon_xf_bucket_rules.size()},
    {VolumeLayoutKind::SonyXdcam,
     "XDROOT",
     k_sony_xdcam_bucket_rules.data(),
     k_sony_xdcam_bucket_rules.size()},
    {VolumeLayoutKind::SonyXavcS,
     "M4ROOT",
     k_sony_xavcs_bucket_rules.data(),
     k_sony_xavcs_bucket_rules.size()},
    {VolumeLayoutKind::Avchd,
     "BDMV",
     k_avchd_bucket_rules.data(),
     k_avchd_bucket_rules.size()},
}};

inline std::vector<std::string_view> split_path_components(std::string_view normalized_path) {
    std::vector<std::string_view> components;
    size_t cursor = 0;
    while (cursor < normalized_path.size()) {
        const size_t slash = normalized_path.find('/', cursor);
        const size_t end = slash == std::string_view::npos ? normalized_path.size() : slash;
        if (end > cursor) {
            components.push_back(normalized_path.substr(cursor, end - cursor));
        }
        if (slash == std::string_view::npos) {
            break;
        }
        cursor = slash + 1;
    }
    return components;
}

inline std::string join_path_components(const std::vector<std::string_view>& components,
                                        size_t end_exclusive) {
    std::string out;
    for (size_t index = 0; index < end_exclusive && index < components.size(); ++index) {
        if (!out.empty()) {
            out.push_back('/');
        }
        out.append(components[index]);
    }
    return out;
}

template <size_t N>
inline bool path_contains_component_chain(std::string_view normalized_path,
                                          const std::array<std::string_view, N>& sequence) {
    const std::vector<std::string_view> components = split_path_components(normalized_path);
    if (components.size() < N || N == 0) {
        return false;
    }

    std::array<std::string, N> upper_sequence;
    for (size_t index = 0; index < N; ++index) {
        upper_sequence[index] = to_upper_copy(sequence[index]);
    }

    for (size_t index = 0; index + N <= components.size(); ++index) {
        bool matched = true;
        for (size_t sequence_index = 0; sequence_index < N; ++sequence_index) {
            if (to_upper_copy(components[index + sequence_index]) != upper_sequence[sequence_index]) {
                matched = false;
                break;
            }
        }
        if (matched) {
            return true;
        }
    }
    return false;
}

inline bool path_contains_component_sequence(std::string_view normalized_path,
                                             std::string_view first,
                                             std::string_view second) {
    return path_contains_component_chain(normalized_path, std::array<std::string_view, 2>{first, second});
}

inline bool path_has_terminal_component(std::string_view normalized_path,
                                        std::string_view component) {
    const std::vector<std::string_view> components = split_path_components(normalized_path);
    if (components.empty()) {
        return false;
    }
    return to_upper_copy(components.back()) == to_upper_copy(component);
}

inline bool ends_with_ignore_case(std::string_view value,
                                  std::string_view suffix) {
    if (suffix.size() > value.size()) {
        return false;
    }

    const size_t offset = value.size() - suffix.size();
    for (size_t index = 0; index < suffix.size(); ++index) {
        if (std::toupper(static_cast<unsigned char>(value[offset + index])) !=
            std::toupper(static_cast<unsigned char>(suffix[index]))) {
            return false;
        }
    }
    return true;
}

inline const PackageBucketRule* find_package_bucket_rule(const PackageLayoutRule& rule,
                                                         std::string_view bucket_name,
                                                         std::string_view extension,
                                                         std::string_view stem) {
    const std::string upper_bucket = to_upper_copy(bucket_name);
    const std::string upper_extension = to_upper_copy(extension);
    for (size_t index = 0; index < rule.bucket_count; ++index) {
        const PackageBucketRule& bucket_rule = rule.buckets[index];
        if (to_upper_copy(bucket_rule.bucket_name) == upper_bucket) {
            if (!bucket_rule.required_extension.empty() &&
                to_upper_copy(bucket_rule.required_extension) != upper_extension) {
                continue;
            }
            if (!bucket_rule.required_stem_suffix.empty() &&
                !ends_with_ignore_case(stem, bucket_rule.required_stem_suffix)) {
                continue;
            }
            return &bucket_rule;
        }
    }
    return nullptr;
}

inline std::string transform_package_clip_name(std::string_view stem,
                                               PackageStemTransform transform,
                                               std::string_view matched_suffix = {}) {
    switch (transform) {
        case PackageStemTransform::StripTrailingTwoDigits:
            if (stem.size() > 2 &&
                std::isdigit(static_cast<unsigned char>(stem[stem.size() - 2])) != 0 &&
                std::isdigit(static_cast<unsigned char>(stem[stem.size() - 1])) != 0) {
                return std::string(stem.substr(0, stem.size() - 2));
            }
            break;
        case PackageStemTransform::StripMatchedSuffix:
            if (!matched_suffix.empty() &&
                stem.size() > matched_suffix.size() &&
                ends_with_ignore_case(stem, matched_suffix)) {
                return std::string(stem.substr(0, stem.size() - matched_suffix.size()));
            }
            break;
        case PackageStemTransform::Exact:
        default:
            break;
    }
    return std::string(stem);
}

inline bool matches_indexed_clip_suffix(std::string_view stem,
                                        std::string_view clip_name,
                                        char prefix) {
    if (stem.size() != clip_name.size() + 3) {
        return false;
    }
    if (to_upper_copy(stem.substr(0, clip_name.size())) != to_upper_copy(clip_name)) {
        return false;
    }

    const char suffix_prefix = static_cast<char>(std::toupper(static_cast<unsigned char>(stem[clip_name.size()])));
    return suffix_prefix == static_cast<char>(std::toupper(static_cast<unsigned char>(prefix))) &&
           std::isdigit(static_cast<unsigned char>(stem[clip_name.size() + 1])) != 0 &&
           std::isdigit(static_cast<unsigned char>(stem[clip_name.size() + 2])) != 0;
}

inline std::string build_package_clip_group_key(VolumeLayoutKind layout,
                                                const std::string& package_root,
                                                std::string_view clip_name) {
    std::string logical_key(volume_layout_name(layout));
    logical_key.push_back('/');
    logical_key += package_root.empty() ? std::string(".") : package_root;
    logical_key.push_back('/');
    logical_key += clip_name;
    return lower_copy(logical_key);
}

inline std::optional<PackageClipBinding> describe_bpav_clip_binding(
    std::string_view normalized_relative_path,
    std::string_view stem,
    std::string_view extension) {
    const std::vector<std::string_view> components = split_path_components(normalized_relative_path);
    if (components.size() < 4) {
        return std::nullopt;
    }

    const std::string upper_extension = to_upper_copy(extension);
    for (size_t index = 0; index + 3 < components.size(); ++index) {
        if (to_upper_copy(components[index]) != "BPAV" ||
            to_upper_copy(components[index + 1]) != "CLPR" ||
            index + 3 != components.size() - 1) {
            continue;
        }

        const std::string clip_name(components[index + 2]);
        const std::string upper_clip_name = to_upper_copy(clip_name);
        const std::string upper_stem = to_upper_copy(stem);

        PackageClipBinding binding;
        binding.clip_name = clip_name;
        binding.media_class_override = VolumeMediaClass::Unknown;

        if (upper_extension == ".MP4" && upper_stem == upper_clip_name) {
            binding.role = PackageBucketRole::Primary;
            binding.media_class_override = VolumeMediaClass::Video;
        } else if ((upper_extension == ".XML" || upper_extension == ".XMP") &&
                   (upper_stem == upper_clip_name ||
                    matches_indexed_clip_suffix(stem, clip_name, 'M'))) {
            binding.role = PackageBucketRole::Companion;
        } else if (upper_extension == ".SMI" && upper_stem == upper_clip_name) {
            binding.role = PackageBucketRole::Companion;
        } else if (upper_extension == ".BIM" &&
                   matches_indexed_clip_suffix(stem, clip_name, 'R')) {
            binding.role = PackageBucketRole::Companion;
        } else if (upper_extension == ".PPN" &&
                   matches_indexed_clip_suffix(stem, clip_name, 'I')) {
            binding.role = PackageBucketRole::Companion;
        } else {
            continue;
        }

        const std::string package_root = join_path_components(components, index);
        binding.group_key = build_package_clip_group_key(VolumeLayoutKind::SonyXdcam,
                                                         package_root,
                                                         binding.clip_name);
        return binding;
    }

    return std::nullopt;
}

inline std::optional<PackageClipBinding> describe_package_clip_binding(
    std::string_view normalized_relative_path,
    std::string_view stem,
    std::string_view extension) {
    if (auto bpav_binding = describe_bpav_clip_binding(normalized_relative_path, stem, extension);
        bpav_binding.has_value()) {
        return bpav_binding;
    }

    const std::vector<std::string_view> components = split_path_components(normalized_relative_path);
    if (components.size() < 3) {
        return std::nullopt;
    }

    for (const PackageLayoutRule& layout_rule : k_package_layout_rules) {
        const std::string upper_root_name = to_upper_copy(layout_rule.package_root_name);
        for (size_t index = 0; index + 2 < components.size(); ++index) {
            if (to_upper_copy(components[index]) != upper_root_name) {
                continue;
            }
            if (index + 2 != components.size() - 1) {
                continue;
            }

            const PackageBucketRule* bucket_rule =
                find_package_bucket_rule(layout_rule, components[index + 1], extension, stem);
            if (bucket_rule == nullptr) {
                continue;
            }

            PackageClipBinding binding;
            binding.role = bucket_rule->role;
            binding.media_class_override = bucket_rule->media_class_override;
            binding.clip_name = transform_package_clip_name(stem,
                                                            bucket_rule->stem_transform,
                                                            bucket_rule->required_stem_suffix);
            if (binding.clip_name.empty()) {
                continue;
            }

            const std::string package_root = join_path_components(components, index);
            binding.group_key = build_package_clip_group_key(layout_rule.layout,
                                                             package_root,
                                                             binding.clip_name);
            return binding;
        }
    }

    return std::nullopt;
}

inline std::string build_directory_scoped_clip_group_key(const fs::path& relative_path,
                                                         std::string_view clip_name) {
    std::string parent = path::normalize(relative_path.parent_path().generic_string());
    if (parent == ".") {
        parent.clear();
    }
    if (parent.empty()) {
        return lower_copy(clip_name);
    }
    return lower_copy(parent + "/" + std::string(clip_name));
}

inline std::string hash_file_contents(const fs::path& file_path) {
    std::ifstream stream(file_path, std::ios::binary);
    if (!stream.is_open()) {
        return {};
    }

    Sha256 sha;
    char buffer[8192];
    while (stream.good()) {
        stream.read(buffer, static_cast<std::streamsize>(sizeof(buffer)));
        const auto read_size = static_cast<size_t>(stream.gcount());
        if (read_size == 0) {
            break;
        }
        sha.update(buffer, read_size);
    }
    return sha.final_hex();
}

inline void sort_and_unique(std::vector<std::string>& values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
}

inline bool is_raw_still_extension(std::string_view extension) {
    static const std::unordered_set<std::string> raw_still_ext = {
        ".cr2", ".cr3", ".nef", ".arw", ".dng",
    };
    return raw_still_ext.contains(lower_copy(extension));
}

inline bool is_preview_still_extension(std::string_view extension) {
    static const std::unordered_set<std::string> preview_still_ext = {
        ".jpg", ".jpeg",
    };
    return preview_still_ext.contains(lower_copy(extension));
}

inline i64 entry_size_for_path(const std::unordered_map<std::string, i64>& entry_sizes,
                               std::string_view relative_path) {
    const auto it = entry_sizes.find(std::string(relative_path));
    return it == entry_sizes.end() ? 0 : it->second;
}

inline void collapse_single_frame_image_sequence(VolumeClipCandidate& clip) {
    if (!clip.is_image_sequence || clip.primary_paths.empty()) {
        return;
    }

    std::unordered_set<std::string> unique_stems;
    unique_stems.reserve(clip.primary_paths.size());
    for (const auto& path_value : clip.primary_paths) {
        unique_stems.insert(fs::path(path_value).stem().generic_string());
    }

    if (unique_stems.size() != 1) {
        return;
    }

    const std::string clip_name = *unique_stems.begin();
    clip.is_image_sequence = false;
    clip.clip_name = clip_name;
    clip.group_key = build_directory_scoped_clip_group_key(fs::path(clip.primary_paths.front()), clip_name);
    clip.logical_clip_id = clip.group_key;
}

inline size_t move_preview_stills_to_companions(VolumeClipCandidate& clip,
                                                const std::unordered_map<std::string, i64>& entry_sizes,
                                                i64& companion_size) {
    if (clip.media_class != VolumeMediaClass::Image ||
        clip.is_image_sequence ||
        clip.primary_paths.size() <= 1) {
        return 0;
    }

    const bool has_raw_primary = std::any_of(clip.primary_paths.begin(),
                                             clip.primary_paths.end(),
                                             [&](const std::string& path_value) {
                                                 return is_raw_still_extension(
                                                     fs::path(path_value).extension().generic_string());
                                             });
    if (!has_raw_primary) {
        return 0;
    }

    std::vector<std::string> retained_primary_paths;
    std::vector<std::string> promoted_companion_paths;
    i64 promoted_companion_size = 0;
    retained_primary_paths.reserve(clip.primary_paths.size());
    promoted_companion_paths.reserve(clip.primary_paths.size());

    for (const auto& path_value : clip.primary_paths) {
        const std::string extension = lower_copy(fs::path(path_value).extension().generic_string());
        if (is_preview_still_extension(extension)) {
            promoted_companion_paths.push_back(path_value);
            promoted_companion_size += entry_size_for_path(entry_sizes, path_value);
            continue;
        }
        retained_primary_paths.push_back(path_value);
    }

    if (promoted_companion_paths.empty() || retained_primary_paths.empty()) {
        return 0;
    }

    companion_size += promoted_companion_size;
    clip.total_size -= promoted_companion_size;
    clip.primary_paths = std::move(retained_primary_paths);
    clip.companion_paths.insert(clip.companion_paths.end(),
                                promoted_companion_paths.begin(),
                                promoted_companion_paths.end());
    return promoted_companion_paths.size();
}

inline std::optional<std::string> sequence_base_name(std::string_view stem) {
    if (stem.size() < 5) {
        return std::nullopt;
    }

    size_t digit_begin = stem.size();
    while (digit_begin > 0 &&
           std::isdigit(static_cast<unsigned char>(stem[digit_begin - 1])) != 0) {
        --digit_begin;
    }

    const size_t digit_count = stem.size() - digit_begin;
    if (digit_count < 3 || digit_begin == 0) {
        return std::nullopt;
    }

    const char separator = stem[digit_begin - 1];
    if (separator != '_' && separator != '-' && separator != '.') {
        return std::nullopt;
    }

    return std::string(stem.substr(0, digit_begin - 1));
}

inline VolumeMediaClass classify_primary_media_extension(const std::string& extension) {
    static const std::unordered_set<std::string> audio_ext = {
        ".wav", ".bwf", ".aif", ".aiff", ".aifc",
        ".aac", ".flac", ".mp3", ".ogg", ".oga", ".opus", ".m4a", ".mka",
    };
    static const std::unordered_set<std::string> video_ext = {
        ".mxf", ".mov", ".mp4", ".m4v", ".avi", ".mkv", ".webm",
        ".mts", ".m2ts",
        ".crm", ".r3d", ".braw", ".ari",
    };
    static const std::unordered_set<std::string> image_ext = {
        ".png", ".jpg", ".jpeg", ".tif", ".tiff", ".dpx", ".exr",
        ".cr3", ".nef", ".arw", ".dng", ".heif", ".heic",
    };

    if (audio_ext.find(extension) != audio_ext.end()) {
        return VolumeMediaClass::Audio;
    }
    if (video_ext.find(extension) != video_ext.end()) {
        return VolumeMediaClass::Video;
    }
    if (image_ext.find(extension) != image_ext.end()) {
        return VolumeMediaClass::Image;
    }
    return VolumeMediaClass::Unknown;
}

inline VolumeLayoutKind classify_raw_layout_extension(std::string_view extension) {
    const std::string normalized = lower_copy(extension);
    if (normalized == ".crm") {
        return VolumeLayoutKind::CanonCrm;
    }
    if (normalized == ".braw") {
        return VolumeLayoutKind::BlackmagicRaw;
    }
    if (normalized == ".r3d") {
        return VolumeLayoutKind::RedcodeRaw;
    }
    if (normalized == ".ari") {
        return VolumeLayoutKind::ArriRaw;
    }
    return VolumeLayoutKind::Unknown;
}

inline VolumeLayoutKind detect_specialized_raw_layout(const VolumeInventory& inventory) {
    VolumeLayoutKind detected = VolumeLayoutKind::Unknown;
    for (const auto& entry : inventory.entries) {
        if (!entry.is_media || entry.is_directory) {
            continue;
        }

        const VolumeLayoutKind candidate =
            classify_raw_layout_extension(fs::path(entry.relative_path).extension().generic_string());
        if (candidate == VolumeLayoutKind::Unknown) {
            return VolumeLayoutKind::Unknown;
        }

        if (detected == VolumeLayoutKind::Unknown) {
            detected = candidate;
            continue;
        }

        if (detected != candidate) {
            return VolumeLayoutKind::Unknown;
        }
    }

    return detected;
}

inline bool is_companion_extension(const std::string& extension) {
    static const std::unordered_set<std::string> companion_ext = {
        ".xml", ".xmp", ".rmd", ".thm", ".bin", ".sidecar",
    };
    return companion_ext.find(extension) != companion_ext.end();
}

inline bool is_bpav_volume_metadata_artifact(std::string_view normalized_relative_path,
                                             std::string_view extension) {
    if (to_upper_copy(extension) != ".XML") {
        return false;
    }

    const std::vector<std::string_view> components = split_path_components(normalized_relative_path);
    return components.size() == 2 &&
           to_upper_copy(components[0]) == "BPAV";
}

inline bool is_canon_xf_volume_metadata_artifact(std::string_view normalized_relative_path,
                                                 std::string_view extension) {
    if (to_upper_copy(extension) != ".XML") {
        return false;
    }

    const std::vector<std::string_view> components = split_path_components(normalized_relative_path);
    return components.size() == 2 &&
           to_upper_copy(components[0]) == "CONTENTS";
}

inline bool is_xdcam_volume_metadata_artifact(std::string_view normalized_relative_path,
                                              std::string_view extension) {
    if (to_upper_copy(extension) != ".XML") {
        return false;
    }

    const std::vector<std::string_view> components = split_path_components(normalized_relative_path);
    return components.size() == 2 &&
           to_upper_copy(components[0]) == "XDROOT";
}

inline bool is_volume_metadata_artifact(std::string_view normalized_relative_path,
                                        std::string_view extension) {
    return is_bpav_volume_metadata_artifact(normalized_relative_path, extension) ||
           is_canon_xf_volume_metadata_artifact(normalized_relative_path, extension) ||
           is_xdcam_volume_metadata_artifact(normalized_relative_path, extension);
}

inline void emit_progress(Signal<VolumeScanProgress>* progress,
                          i64 visited_files,
                          i64 visited_directories,
                          i64 total_bytes,
                          std::string current_path,
                          std::string message) {
    if (!progress) {
        return;
    }

    VolumeScanProgress state;
    state.visited_files = visited_files;
    state.visited_directories = visited_directories;
    state.total_bytes = total_bytes;
    state.current_path = std::move(current_path);
    state.message = std::move(message);
    progress->emit(state);
}

inline void add_marker(std::vector<std::string>& markers, std::string marker) {
    if (std::find(markers.begin(), markers.end(), marker) == markers.end()) {
        markers.push_back(std::move(marker));
    }
}

inline void recount_issue_totals(VolumeInventory& inventory) {
    inventory.info_issue_count = 0;
    inventory.warning_issue_count = 0;
    inventory.error_issue_count = 0;

    for (const auto& issue : inventory.issues) {
        switch (issue.severity) {
            case VolumeIssueSeverity::Info:
                ++inventory.info_issue_count;
                break;
            case VolumeIssueSeverity::Warning:
                ++inventory.warning_issue_count;
                break;
            case VolumeIssueSeverity::Error:
            case VolumeIssueSeverity::Critical:
                ++inventory.error_issue_count;
                break;
        }
    }
}

inline std::string build_directory_fingerprint(std::vector<FingerprintEntry> entries) {
    std::sort(entries.begin(), entries.end(), [](const FingerprintEntry& lhs,
                                                 const FingerprintEntry& rhs) {
        return lhs.relative_path < rhs.relative_path;
    });

    Sha256 sha;
    for (const auto& entry : entries) {
        sha.update(entry.relative_path);
        sha.update("|");
        sha.update(entry.is_directory ? "d" : "f");
        sha.update(entry.is_symlink ? "l" : "-");
        sha.update("|");
        sha.update(std::to_string(entry.size));
        sha.update("|");
        sha.update(entry.content_hash);
        sha.update("\n");
    }
    return sha.final_hex();
}

inline void finalize_clips(VolumeInventory& inventory,
                           std::unordered_map<std::string, ClipAccumulator>& clip_map,
                           std::unordered_map<std::string, CompanionGroup>& companion_map) {
    std::unordered_map<std::string, i64> entry_sizes;
    entry_sizes.reserve(inventory.entries.size());
    for (const auto& entry : inventory.entries) {
        if (!entry.is_directory) {
            entry_sizes.emplace(entry.relative_path, entry.size);
        }
    }

    for (auto& [key, accumulator] : clip_map) {
        auto& clip = accumulator.clip;
        i64 companion_size = 0;

        sort_and_unique(clip.primary_paths);
        sort_and_unique(clip.companion_paths);
        collapse_single_frame_image_sequence(clip);

        const std::string companion_lookup_key =
            !clip.group_key.empty() ? clip.group_key : key;
        auto companion_it = companion_map.find(companion_lookup_key);
        if (companion_it == companion_map.end() && companion_lookup_key != key) {
            companion_it = companion_map.find(key);
        }
        if (companion_it != companion_map.end()) {
            clip.companion_paths.insert(clip.companion_paths.end(),
                                        companion_it->second.paths.begin(),
                                        companion_it->second.paths.end());
            companion_size += companion_it->second.total_size;
            companion_map.erase(companion_it);
        }

        const size_t promoted_companion_count =
            move_preview_stills_to_companions(clip, entry_sizes, companion_size);
        if (promoted_companion_count > 0) {
            inventory.sidecar_file_count += static_cast<i64>(promoted_companion_count);
            inventory.has_sidecars = true;
        }

        sort_and_unique(clip.primary_paths);
        sort_and_unique(clip.companion_paths);
        clip.primary_file_count = clip.primary_paths.size();
        clip.companion_file_count = clip.companion_paths.size();
        clip.package_size = clip.total_size + companion_size;
        clip.is_spanned = !clip.is_image_sequence && clip.primary_paths.size() > 1;
        if (!clip.primary_paths.empty()) {
            clip.relative_path = clip.primary_paths.front();
        }

        if (clip.is_image_sequence) {
            inventory.has_image_sequences = true;
        }
        inventory.clips.push_back(std::move(clip));
    }

    std::sort(inventory.clips.begin(), inventory.clips.end(), [](const VolumeClipCandidate& lhs,
                                                                 const VolumeClipCandidate& rhs) {
        return lhs.relative_path < rhs.relative_path;
    });

    for (const auto& [key, group] : companion_map) {
        (void)key;
        VolumeIssue issue;
        issue.severity = VolumeIssueSeverity::Error;
        issue.code = VolumeIssueCode::OrphanCompanionGroup;
        issue.path = group.paths.empty() ? std::string() : group.paths.front();
        issue.detail = "Companion metadata files do not match any primary media file";
        inventory.issues.push_back(std::move(issue));
    }

    inventory.clip_count = static_cast<i64>(inventory.clips.size());
}

inline Result<VolumeInventory> inspect_volume(std::string_view root_path,
                                              Signal<VolumeScanProgress>* progress,
                                              CancelToken* cancel) {
    if (root_path.empty()) {
        return Status::invalid_argument("Volume root path is empty", "media_fmt.volume_layout");
    }

    const fs::path root_fs_path(root_path);
    std::error_code ec;
    if (!fs::exists(root_fs_path, ec)) {
        return Status::not_found("Volume root not found: " + std::string(root_path),
                                 "media_fmt.volume_layout");
    }
    if (!fs::is_directory(root_fs_path, ec)) {
        return Status::invalid_argument("Volume root is not a directory: " + std::string(root_path),
                                        "media_fmt.volume_layout");
    }

    VolumeInventory inventory;
    inventory.root_path = std::string(root_path);
    inventory.normalized_root_path = normalize_absolute_path(root_fs_path);
    inventory.volume_name = root_fs_path.filename().generic_string();
    if (inventory.volume_name.empty()) {
        inventory.volume_name = inventory.normalized_root_path;
    }
    inventory.reel_name = inventory.volume_name;

    std::vector<FingerprintEntry> fingerprint_entries;
    std::unordered_map<std::string, ClipAccumulator> clip_map;
    std::unordered_map<std::string, CompanionGroup> companion_map;
    std::string first_symlink_path;

    for (fs::recursive_directory_iterator it(root_fs_path, fs::directory_options::skip_permission_denied, ec), end;
         it != end;
         it.increment(ec)) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Volume inspection cancelled", "media_fmt.volume_layout");
        }
        if (ec) {
            ec.clear();
            continue;
        }

        const fs::directory_entry& entry = *it;
        VolumeFileEntry file_entry;
        file_entry.is_symlink = entry.is_symlink(ec);
        ec.clear();
        file_entry.is_directory = entry.is_directory(ec);
        ec.clear();

        const fs::path relative_path_fs = fs::relative(entry.path(), root_fs_path, ec);
        if (ec) {
            ec.clear();
            continue;
        }

        file_entry.relative_path = path::normalize(relative_path_fs.generic_string());
        file_entry.normalized_relative_path = file_entry.relative_path;
        file_entry.is_hidden = is_hidden_path(relative_path_fs);

        const std::string upper_relative = to_upper_copy(file_entry.normalized_relative_path);
        if (upper_relative == "PROJECTS" ||
            upper_relative.rfind("PROJECTS/", 0) == 0) {
            add_marker(inventory.detected_markers, "PROJECTS");
        }
        if (upper_relative == "DCIM" ||
            upper_relative.rfind("DCIM/", 0) == 0) {
            add_marker(inventory.detected_markers, "DCIM");
        }
        if (upper_relative == "CONTENTS/VIDEO" ||
            upper_relative.rfind("CONTENTS/VIDEO/", 0) == 0 ||
            path_contains_component_sequence(file_entry.normalized_relative_path, "CONTENTS", "VIDEO")) {
            add_marker(inventory.detected_markers, "CONTENTS/VIDEO");
        }
        if (upper_relative == "CONTENTS/CLIPS001" ||
            upper_relative.rfind("CONTENTS/CLIPS001/", 0) == 0 ||
            path_contains_component_sequence(file_entry.normalized_relative_path, "CONTENTS", "CLIPS001")) {
            add_marker(inventory.detected_markers, "CONTENTS/CLIPS001");
        }
        if (upper_relative == "LASTCLIP.TXT" ||
            path_has_terminal_component(file_entry.normalized_relative_path, "LASTCLIP.TXT")) {
            add_marker(inventory.detected_markers, "LASTCLIP.TXT");
        }
        if (upper_relative == "XDROOT/CLIP" ||
            upper_relative.rfind("XDROOT/CLIP/", 0) == 0 ||
            path_contains_component_sequence(file_entry.normalized_relative_path, "XDROOT", "CLIP")) {
            add_marker(inventory.detected_markers, "XDROOT/CLIP");
        }
        if (upper_relative == "BPAV/CLPR" ||
            upper_relative.rfind("BPAV/CLPR/", 0) == 0 ||
            path_contains_component_sequence(file_entry.normalized_relative_path, "BPAV", "CLPR")) {
            add_marker(inventory.detected_markers, "BPAV/CLPR");
        }
        if (upper_relative == "PRIVATE/M4ROOT/CLIP" ||
            upper_relative.rfind("PRIVATE/M4ROOT/CLIP/", 0) == 0 ||
            path_contains_component_chain(file_entry.normalized_relative_path,
                                          std::array<std::string_view, 3>{"PRIVATE", "M4ROOT", "CLIP"})) {
            add_marker(inventory.detected_markers, "PRIVATE/M4ROOT/CLIP");
        }
        if (upper_relative == "PRIVATE/AVCHD/BDMV/STREAM" ||
            upper_relative.rfind("PRIVATE/AVCHD/BDMV/STREAM/", 0) == 0 ||
            path_contains_component_chain(file_entry.normalized_relative_path,
                                          std::array<std::string_view, 4>{"PRIVATE", "AVCHD", "BDMV", "STREAM"})) {
            add_marker(inventory.detected_markers, "PRIVATE/AVCHD/BDMV/STREAM");
        }
        if (upper_relative == "BDMV/STREAM" ||
            upper_relative.rfind("BDMV/STREAM/", 0) == 0 ||
            (!path_contains_component_chain(file_entry.normalized_relative_path,
                                            std::array<std::string_view, 3>{"AVCHD", "BDMV", "STREAM"}) &&
             path_contains_component_sequence(file_entry.normalized_relative_path, "BDMV", "STREAM"))) {
            add_marker(inventory.detected_markers, "BDMV/STREAM");
        }

        if (file_entry.is_hidden) {
            ++inventory.hidden_entry_count;
            inventory.has_hidden_files = true;
        }
        if (file_entry.is_symlink) {
            ++inventory.symlink_count;
            inventory.has_symlinks = true;
            if (first_symlink_path.empty()) {
                first_symlink_path = file_entry.relative_path;
            }
        }

        FingerprintEntry fingerprint_entry;
        fingerprint_entry.relative_path = file_entry.normalized_relative_path;
        fingerprint_entry.is_directory = file_entry.is_directory;
        fingerprint_entry.is_symlink = file_entry.is_symlink;

        if (file_entry.is_directory) {
            ++inventory.directory_count;
            inventory.entries.push_back(file_entry);
            fingerprint_entries.push_back(std::move(fingerprint_entry));
            emit_progress(progress,
                          inventory.file_count,
                          inventory.directory_count,
                          inventory.total_bytes,
                          file_entry.normalized_relative_path,
                          "scanning");
            continue;
        }

        ++inventory.file_count;
        std::uintmax_t file_size_value = entry.file_size(ec);
        if (ec) {
            file_size_value = 0;
            ec.clear();
        }
        file_entry.size = static_cast<i64>(file_size_value);
        inventory.total_bytes += file_entry.size;
        fingerprint_entry.size = file_entry.size;
        fingerprint_entry.content_hash = hash_file_contents(entry.path());

        const std::string extension = lower_copy(entry.path().extension().generic_string());
        const std::string raw_stem = entry.path().stem().generic_string();
        const auto package_binding = describe_package_clip_binding(file_entry.normalized_relative_path,
                                                                   raw_stem,
                                                                   extension);

        VolumeMediaClass media_class = classify_primary_media_extension(extension);
        if (package_binding.has_value() &&
            package_binding->media_class_override != VolumeMediaClass::Unknown) {
            media_class = package_binding->media_class_override;
        }

        const bool is_companion = is_companion_extension(extension) ||
                                  (package_binding.has_value() &&
                                   package_binding->role == PackageBucketRole::Companion);
        file_entry.is_media = media_class != VolumeMediaClass::Unknown;

        if (file_entry.is_media) {
            ++inventory.media_file_count;
            inventory.media_bytes += file_entry.size;

            switch (media_class) {
                case VolumeMediaClass::Video:
                    inventory.has_video = true;
                    break;
                case VolumeMediaClass::Audio:
                    inventory.has_audio = true;
                    break;
                case VolumeMediaClass::Image:
                    inventory.has_image = true;
                    break;
                case VolumeMediaClass::Metadata:
                case VolumeMediaClass::Unknown:
                    break;
            }
        }

        const auto sequence_base = media_class == VolumeMediaClass::Image
            ? sequence_base_name(raw_stem)
            : std::optional<std::string>{};
        const bool register_as_primary =
            package_binding.has_value()
                ? (package_binding->role == PackageBucketRole::Primary && file_entry.is_media)
                : file_entry.is_media;
        const bool preserve_as_volume_artifact =
            !package_binding.has_value() &&
            is_volume_metadata_artifact(file_entry.normalized_relative_path, extension);
        const bool register_as_companion =
            package_binding.has_value()
                ? (package_binding->role == PackageBucketRole::Companion)
                : (!file_entry.is_media && is_companion && !preserve_as_volume_artifact);

        if (register_as_primary) {
            const std::string clip_name = package_binding.has_value()
                ? package_binding->clip_name
                : (sequence_base.has_value() ? *sequence_base : raw_stem);
            const std::string clip_key = package_binding.has_value()
                ? package_binding->group_key
                : build_directory_scoped_clip_group_key(relative_path_fs, clip_name);

            auto& accumulator = clip_map[clip_key];
            if (accumulator.clip.clip_name.empty()) {
                accumulator.clip.clip_name = clip_name;
                accumulator.clip.reel_name = inventory.reel_name;
                accumulator.clip.group_key = clip_key;
                accumulator.clip.logical_clip_id = clip_key;
                accumulator.clip.media_class = media_class;
                accumulator.clip.is_image_sequence = sequence_base.has_value() && !package_binding.has_value();
            } else if (!sequence_base.has_value()) {
                accumulator.clip.is_spanned = true;
            }

            accumulator.clip.primary_paths.push_back(file_entry.relative_path);
            accumulator.clip.primary_file_count += 1;
            accumulator.clip.total_size += file_entry.size;
            accumulator.clip.package_size = accumulator.clip.total_size;
        } else if (register_as_companion) {
            ++inventory.sidecar_file_count;
            inventory.has_sidecars = true;

            const std::string companion_key = package_binding.has_value()
                ? package_binding->group_key
                : build_directory_scoped_clip_group_key(relative_path_fs, raw_stem);
            auto& group = companion_map[companion_key];
            group.paths.push_back(file_entry.relative_path);
            group.total_size += file_entry.size;
        }

        inventory.entries.push_back(file_entry);
        fingerprint_entries.push_back(std::move(fingerprint_entry));
        emit_progress(progress,
                      inventory.file_count,
                      inventory.directory_count,
                      inventory.total_bytes,
                      file_entry.normalized_relative_path,
                      "scanning");
    }

    finalize_clips(inventory, clip_map, companion_map);

    if (std::find(inventory.detected_markers.begin(),
                  inventory.detected_markers.end(),
                  "CONTENTS/VIDEO") != inventory.detected_markers.end() ||
        std::find(inventory.detected_markers.begin(),
                  inventory.detected_markers.end(),
                  "LASTCLIP.TXT") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::PanasonicP2;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "CONTENTS/CLIPS001") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::CanonXf;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "XDROOT/CLIP") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::SonyXdcam;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "BPAV/CLPR") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::SonyXdcam;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "PRIVATE/M4ROOT/CLIP") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::SonyXavcS;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "PRIVATE/AVCHD/BDMV/STREAM") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::Avchd;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "BDMV/STREAM") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::Avchd;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "PROJECTS") != inventory.detected_markers.end()) {
        inventory.kind = VolumeKind::AudioCard;
        inventory.layout = VolumeLayoutKind::AudioRecorder;
    } else if (std::find(inventory.detected_markers.begin(),
                         inventory.detected_markers.end(),
                         "DCIM") != inventory.detected_markers.end() &&
               (inventory.has_image || inventory.has_video)) {
        inventory.kind = VolumeKind::CameraCard;
        inventory.layout = VolumeLayoutKind::DcimCamera;
    } else if (inventory.media_file_count > 0) {
        const VolumeLayoutKind specialized_raw_layout = detect_specialized_raw_layout(inventory);
        if (specialized_raw_layout != VolumeLayoutKind::Unknown) {
            inventory.kind = VolumeKind::FieldSsd;
            inventory.layout = specialized_raw_layout;
        } else {
            inventory.layout = VolumeLayoutKind::GenericFilesystem;
            if (inventory.has_audio && !inventory.has_video && !inventory.has_image) {
                inventory.kind = VolumeKind::AudioCard;
            } else {
                inventory.kind = VolumeKind::FieldSsd;
            }
        }
    }

    if (inventory.file_count == 0 && inventory.directory_count == 0) {
        VolumeIssue issue;
        issue.severity = VolumeIssueSeverity::Error;
        issue.code = VolumeIssueCode::EmptyVolume;
        issue.detail = "Volume contains no files";
        inventory.issues.push_back(std::move(issue));
    } else if (inventory.media_file_count == 0) {
        VolumeIssue issue;
        issue.severity = VolumeIssueSeverity::Error;
        issue.code = VolumeIssueCode::NoMediaFiles;
        issue.detail = "Volume does not contain media files";
        inventory.issues.push_back(std::move(issue));
    }

    if (inventory.symlink_count > 0) {
        VolumeIssue issue;
        issue.severity = VolumeIssueSeverity::Error;
        issue.code = VolumeIssueCode::SymlinkEntriesPresent;
        issue.path = first_symlink_path;
        issue.detail = "Volume contains symbolic link entries";
        inventory.issues.push_back(std::move(issue));
    }

    std::sort(inventory.entries.begin(), inventory.entries.end(), [](const VolumeFileEntry& lhs,
                                                                     const VolumeFileEntry& rhs) {
        return lhs.normalized_relative_path < rhs.normalized_relative_path;
    });
    sort_and_unique(inventory.detected_markers);
    inventory.directory_fingerprint = build_directory_fingerprint(std::move(fingerprint_entries));
    inventory.tags["kind"] = volume_kind_name(inventory.kind);
    inventory.tags["layout"] = volume_layout_name(inventory.layout);
    recount_issue_totals(inventory);
    return inventory;
}

} // namespace detail

class VolumeInspector {
public:
    static Result<VolumeInventory> inspect(std::string_view root_path,
                                           Signal<VolumeScanProgress>* progress = nullptr,
                                           CancelToken* cancel = nullptr) {
        return detail::inspect_volume(root_path, progress, cancel);
    }
};

} // namespace hola::media_fmt
