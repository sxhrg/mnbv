#include "hola/text/publication_workspace_bridge.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <array>
#include <cmath>
#include <chrono>
#include <cctype>
#include <iomanip>
#include <locale>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace hola::text {

namespace {

using Token = JsonReader::Token;

constexpr char kPublicationWorkspaceBridgeDomain[] = "text.publication_workspace_bridge";
const SemanticVersion kPublicationWorkspaceBridgeSchemaVersion{1, 6, 0};
const SemanticVersion kPublicationWorkspaceBridgeStrictWorkspaceContractSchemaVersion{1, 4, 0};
const SemanticVersion kPublicationWorkspaceBridgeFormalDocumentContractSchemaVersion{1, 6, 0};
const SemanticVersion kPublicationSurfaceWorkspaceBridgeSchemaVersion{1, 0, 0};
constexpr f32 kPublicationWorkspaceLayoutEpsilon = 1.0e-4f;

i64 workspace_now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
}

std::string trim_copy(std::string_view text) {
    size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }

    size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }

    return std::string(text.substr(begin, end - begin));
}

std::string normalize_actor(std::string actor) {
    actor = trim_copy(actor);
    return actor.empty() ? "system" : actor;
}

bool is_virtual_workspace_path(std::string_view path_value) {
    return path_value.find("://") != std::string_view::npos;
}

bool is_normalized_virtual_workspace_path(std::string_view path_value) {
    const auto scheme_sep = path_value.find(":/");
    if (scheme_sep == std::string_view::npos || scheme_sep == 0) {
        return false;
    }
    if (scheme_sep == 1 &&
        std::isalpha(static_cast<unsigned char>(path_value.front())) != 0) {
        return false;
    }
    if (scheme_sep + 2 < path_value.size() && path_value[scheme_sep + 2] == '/') {
        return false;
    }
    for (size_t index = 0; index < scheme_sep; ++index) {
        const unsigned char ch = static_cast<unsigned char>(path_value[index]);
        if (!(std::isalnum(ch) != 0 || ch == '+' || ch == '-' || ch == '.')) {
            return false;
        }
    }
    return true;
}

std::string normalize_optional_path(std::string path_value) {
    path_value = trim_copy(path_value);
    if (path_value.empty()) {
        return {};
    }
    if (is_virtual_workspace_path(path_value)) {
        return path_value;
    }
    if (is_normalized_virtual_workspace_path(path_value)) {
        const auto scheme_sep = path_value.find(":/");
        path_value.insert(scheme_sep + 1, "/");
        return path_value;
    }
    return path::normalize(path_value);
}

Result<void> ensure_parent_directory(std::string_view file_path) {
    if (file_path.empty()) {
        return {};
    }
    const std::string parent_dir(path::parent(file_path));
    if (parent_dir.empty()) {
        return {};
    }
    return path::create_directories(parent_dir);
}

bool skip_if_nested(JsonReader& reader, Token tok) {
    if (tok == Token::ObjectBegin || tok == Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return false;
}

template <typename Id>
std::string typed_id_to_string(const Id& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

template <typename Anchor>
StableId anchor_object_id_if_valid(const Anchor& anchor) {
    return anchor.is_valid() ? anchor.object_id : StableId{};
}

template <typename Anchor>
bool descriptor_anchor_id_matches(const StableId& expected_id, const Anchor& candidate_anchor) {
    return expected_id.is_nil() ||
           (candidate_anchor.is_valid() && candidate_anchor.object_id == expected_id);
}

template <typename Anchor>
int score_descriptor_anchor_id(const StableId& expected_id,
                               const Anchor& candidate_anchor,
                               int weight) {
    return (!expected_id.is_nil() && candidate_anchor.is_valid() &&
            candidate_anchor.object_id == expected_id)
               ? weight
               : 0;
}

template <typename Id>
Result<Id> parse_typed_id_or_nil(std::string_view text, std::string_view field_name) {
    if (trim_copy(text).empty()) {
        return Id{};
    }

    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error("invalid typed id for " + std::string(field_name),
                                   kPublicationWorkspaceBridgeDomain);
    }
    return parsed.value();
}

Result<StableId> parse_stable_id_or_nil(std::string_view text, std::string_view field_name) {
    if (trim_copy(text).empty()) {
        return StableId{};
    }

    auto parsed = StableId::parse(text, kPublicationWorkspaceBridgeDomain);
    if (!parsed.ok()) {
        return Status::parse_error("invalid stable id for " + std::string(field_name),
                                   kPublicationWorkspaceBridgeDomain);
    }
    return parsed.value();
}

Result<SemanticVersion> parse_semantic_version(std::string_view text, std::string_view field_name) {
    auto parsed = SemanticVersion::parse(text, kPublicationWorkspaceBridgeDomain);
    if (!parsed.ok()) {
        return Status::parse_error("invalid semantic version for " + std::string(field_name),
                                   kPublicationWorkspaceBridgeDomain);
    }
    return parsed.value();
}

Result<void> expect_object_begin(JsonReader& reader, std::string_view label) {
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(std::string(label) + ": expected object",
                                   kPublicationWorkspaceBridgeDomain);
    }
    return {};
}

std::string format_f32(f32 value) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(9) << value;
    return stream.str();
}

Result<f32> parse_f32_string(std::string_view text, std::string_view field_name) {
    std::istringstream stream(trim_copy(text));
    stream.imbue(std::locale::classic());

    f32 value = 0.0f;
    stream >> value;
    if (!stream || !stream.eof() || !std::isfinite(value)) {
        return Status::parse_error("invalid float for " + std::string(field_name),
                                   kPublicationWorkspaceBridgeDomain);
    }
    return value;
}

Result<f32> parse_f32_token(JsonReader& reader, Token tok, std::string_view field_name) {
    if (tok == Token::String) {
        return parse_f32_string(reader.string_value(), field_name);
    }
    if (tok == Token::Number) {
        return static_cast<f32>(reader.integer_value());
    }
    return Status::parse_error("expected float for " + std::string(field_name),
                               kPublicationWorkspaceBridgeDomain);
}

void write_layout_rect(JsonWriter& writer, const geo::LayoutRect& rect) {
    writer.begin_object();
    writer.write("x", format_f32(rect.x));
    writer.write("y", format_f32(rect.y));
    writer.write("width", format_f32(rect.width));
    writer.write("height", format_f32(rect.height));
    writer.end_object();
}

Result<geo::LayoutRect> read_layout_rect_body(JsonReader& reader, std::string_view label) {
    geo::LayoutRect rect;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "x") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".x");
            if (!value.ok()) {
                return value.error();
            }
            rect.x = value.value();
        } else if (key == "y") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".y");
            if (!value.ok()) {
                return value.error();
            }
            rect.y = value.value();
        } else if (key == "width") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".width");
            if (!value.ok()) {
                return value.error();
            }
            rect.width = value.value();
        } else if (key == "height") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".height");
            if (!value.ok()) {
                return value.error();
            }
            rect.height = value.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return rect;
}

Result<geo::LayoutRect> read_layout_rect(JsonReader& reader, std::string_view label) {
    HOLA_TRY(expect_object_begin(reader, label));
    return read_layout_rect_body(reader, label);
}

void write_layout_insets(JsonWriter& writer, const geo::LayoutInsets& insets) {
    writer.begin_object();
    writer.write("left", format_f32(insets.left));
    writer.write("top", format_f32(insets.top));
    writer.write("right", format_f32(insets.right));
    writer.write("bottom", format_f32(insets.bottom));
    writer.end_object();
}

Result<geo::LayoutInsets> read_layout_insets_body(JsonReader& reader,
                                                  std::string_view label) {
    geo::LayoutInsets insets;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "left") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".left");
            if (!value.ok()) {
                return value.error();
            }
            insets.left = value.value();
        } else if (key == "top") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".top");
            if (!value.ok()) {
                return value.error();
            }
            insets.top = value.value();
        } else if (key == "right") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".right");
            if (!value.ok()) {
                return value.error();
            }
            insets.right = value.value();
        } else if (key == "bottom") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".bottom");
            if (!value.ok()) {
                return value.error();
            }
            insets.bottom = value.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return insets;
}

Result<geo::LayoutInsets> read_layout_insets(JsonReader& reader, std::string_view label) {
    HOLA_TRY(expect_object_begin(reader, label));
    return read_layout_insets_body(reader, label);
}

void write_vec2(JsonWriter& writer, algo::Vec2 value) {
    writer.begin_object();
    writer.write("x", format_f32(value.x));
    writer.write("y", format_f32(value.y));
    writer.end_object();
}

Result<algo::Vec2> read_vec2_body(JsonReader& reader, std::string_view label) {
    algo::Vec2 value{0.0f, 0.0f};
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "x") {
            auto parsed = parse_f32_token(reader, tok, std::string(label) + ".x");
            if (!parsed.ok()) {
                return parsed.error();
            }
            value.x = parsed.value();
        } else if (key == "y") {
            auto parsed = parse_f32_token(reader, tok, std::string(label) + ".y");
            if (!parsed.ok()) {
                return parsed.error();
            }
            value.y = parsed.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return value;
}

void write_rule_grid_spec(JsonWriter& writer, const geo::LayoutRuleGridSpec& spec) {
    writer.begin_object();
    writer.write("enabled", spec.enabled);
    writer.write("unit", static_cast<i64>(spec.unit));
    writer.write("spacing_x", format_f32(spec.spacing_x));
    writer.write("spacing_y", format_f32(spec.spacing_y));
    writer.write("offset_x", format_f32(spec.offset_x));
    writer.write("offset_y", format_f32(spec.offset_y));
    writer.write("major_every_x", static_cast<i64>(spec.major_every_x));
    writer.write("major_every_y", static_cast<i64>(spec.major_every_y));
    writer.write("include_outer_edges", spec.include_outer_edges);
    writer.end_object();
}

Result<geo::LayoutRuleGridSpec> read_rule_grid_spec_body(JsonReader& reader,
                                                         std::string_view label) {
    geo::LayoutRuleGridSpec spec;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "enabled" && tok == Token::Bool) {
            spec.enabled = reader.bool_value();
        } else if (key == "unit" && tok == Token::Number) {
            spec.unit = static_cast<geo::LayoutUnit>(reader.integer_value());
        } else if (key == "spacing_x") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".spacing_x");
            if (!value.ok()) {
                return value.error();
            }
            spec.spacing_x = value.value();
        } else if (key == "spacing_y") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".spacing_y");
            if (!value.ok()) {
                return value.error();
            }
            spec.spacing_y = value.value();
        } else if (key == "offset_x") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".offset_x");
            if (!value.ok()) {
                return value.error();
            }
            spec.offset_x = value.value();
        } else if (key == "offset_y") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".offset_y");
            if (!value.ok()) {
                return value.error();
            }
            spec.offset_y = value.value();
        } else if (key == "major_every_x" && tok == Token::Number) {
            spec.major_every_x = static_cast<i32>(reader.integer_value());
        } else if (key == "major_every_y" && tok == Token::Number) {
            spec.major_every_y = static_cast<i32>(reader.integer_value());
        } else if (key == "include_outer_edges" && tok == Token::Bool) {
            spec.include_outer_edges = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return spec;
}

void write_layout_guide(JsonWriter& writer, const geo::LayoutGuide& guide) {
    writer.begin_object();
    writer.write("orientation", static_cast<i64>(guide.orientation));
    writer.write("unit", static_cast<i64>(guide.unit));
    writer.write("position", format_f32(guide.position));
    writer.write("enabled", guide.enabled);
    writer.end_object();
}

Result<geo::LayoutGuide> read_layout_guide_body(JsonReader& reader, std::string_view label) {
    geo::LayoutGuide guide;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "orientation" && tok == Token::Number) {
            guide.orientation = static_cast<geo::LayoutGuideOrientation>(reader.integer_value());
        } else if (key == "unit" && tok == Token::Number) {
            guide.unit = static_cast<geo::LayoutUnit>(reader.integer_value());
        } else if (key == "position") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".position");
            if (!value.ok()) {
                return value.error();
            }
            guide.position = value.value();
        } else if (key == "enabled" && tok == Token::Bool) {
            guide.enabled = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return guide;
}

void write_baseline_grid_spec(JsonWriter& writer, const PublicationBaselineGridSpec& spec) {
    writer.begin_object();
    writer.write("enabled", spec.enabled);
    writer.write("unit", static_cast<i64>(spec.unit));
    writer.write("spacing", format_f32(spec.spacing));
    writer.write("offset", format_f32(spec.offset));
    writer.write("major_every", static_cast<i64>(spec.major_every));
    writer.end_object();
}

Result<PublicationBaselineGridSpec> read_baseline_grid_spec_body(JsonReader& reader,
                                                                 std::string_view label) {
    PublicationBaselineGridSpec spec;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "enabled" && tok == Token::Bool) {
            spec.enabled = reader.bool_value();
        } else if (key == "unit" && tok == Token::Number) {
            spec.unit = static_cast<geo::LayoutUnit>(reader.integer_value());
        } else if (key == "spacing") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".spacing");
            if (!value.ok()) {
                return value.error();
            }
            spec.spacing = value.value();
        } else if (key == "offset") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".offset");
            if (!value.ok()) {
                return value.error();
            }
            spec.offset = value.value();
        } else if (key == "major_every" && tok == Token::Number) {
            spec.major_every = static_cast<i32>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return spec;
}

void write_crop_mark_spec(JsonWriter& writer, const PublicationCropMarkSpec& spec) {
    writer.begin_object();
    writer.write("unit", static_cast<i64>(spec.unit));
    writer.write("length", format_f32(spec.length));
    writer.write("offset", format_f32(spec.offset));
    writer.end_object();
}

Result<PublicationCropMarkSpec> read_crop_mark_spec_body(JsonReader& reader,
                                                         std::string_view label) {
    PublicationCropMarkSpec spec;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "unit" && tok == Token::Number) {
            spec.unit = static_cast<geo::LayoutUnit>(reader.integer_value());
        } else if (key == "length") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".length");
            if (!value.ok()) {
                return value.error();
            }
            spec.length = value.value();
        } else if (key == "offset") {
            auto value = parse_f32_token(reader, tok, std::string(label) + ".offset");
            if (!value.ok()) {
                return value.error();
            }
            spec.offset = value.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return spec;
}

void write_output_mark_policy(JsonWriter& writer, const PublicationOutputMarkPolicy& policy) {
    writer.begin_object();
    writer.write("bleed_outline_enabled", policy.bleed_outline_enabled);
    writer.write("crop_marks_enabled", policy.crop_marks_enabled);
    writer.key("crop_mark_spec");
    write_crop_mark_spec(writer, policy.crop_mark_spec);
    writer.end_object();
}

Result<PublicationOutputMarkPolicy> read_output_mark_policy_body(JsonReader& reader,
                                                                 std::string_view label) {
    PublicationOutputMarkPolicy policy;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "bleed_outline_enabled" && tok == Token::Bool) {
            policy.bleed_outline_enabled = reader.bool_value();
        } else if (key == "crop_marks_enabled" && tok == Token::Bool) {
            policy.crop_marks_enabled = reader.bool_value();
        } else if (key == "crop_mark_spec") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".crop_mark_spec: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto spec = read_crop_mark_spec_body(reader,
                                                 std::string(label) + ".crop_mark_spec");
            if (!spec.ok()) {
                return spec.error();
            }
            policy.crop_mark_spec = spec.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return policy;
}

void write_template_governance(JsonWriter& writer,
                               const PublicationTemplateGovernance& governance) {
    writer.begin_object();
    writer.write("template_document_id", stable_id_to_string(governance.template_document_id));
    writer.write("import_pages", governance.import_pages);
    writer.write("import_artboards", governance.import_artboards);
    writer.write("import_workspace_rule_grids_and_guides",
                 governance.import_workspace_rule_grids_and_guides);
    writer.write("import_workspace_baseline_grid",
                 governance.import_workspace_baseline_grid);
    writer.write("import_output_mark_policy", governance.import_output_mark_policy);
    writer.write("lock_page_geometry", governance.lock_page_geometry);
    writer.write("lock_artboard_geometry", governance.lock_artboard_geometry);
    writer.write("lock_bleed", governance.lock_bleed);
    writer.write("lock_safe_area", governance.lock_safe_area);
    writer.write("lock_names", governance.lock_names);
    writer.write("lock_page_sequence", governance.lock_page_sequence);
    writer.write("lock_artboard_sequence", governance.lock_artboard_sequence);
    writer.write("allow_local_pages", governance.allow_local_pages);
    writer.write("allow_local_artboards", governance.allow_local_artboards);
    writer.write("keep_unmatched_local_surfaces", governance.keep_unmatched_local_surfaces);
    writer.end_object();
}

Result<PublicationTemplateGovernance> read_template_governance_body(JsonReader& reader,
                                                                    std::string_view label) {
    PublicationTemplateGovernance governance;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "template_document_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(),
                                                 std::string(label) + ".template_document_id");
            if (!parsed.ok()) {
                return parsed.error();
            }
            governance.template_document_id = parsed.value();
        } else if (key == "import_pages" && tok == Token::Bool) {
            governance.import_pages = reader.bool_value();
        } else if (key == "import_artboards" && tok == Token::Bool) {
            governance.import_artboards = reader.bool_value();
        } else if (key == "import_workspace_rule_grids_and_guides" && tok == Token::Bool) {
            governance.import_workspace_rule_grids_and_guides = reader.bool_value();
        } else if (key == "import_workspace_baseline_grid" && tok == Token::Bool) {
            governance.import_workspace_baseline_grid = reader.bool_value();
        } else if (key == "import_output_mark_policy" && tok == Token::Bool) {
            governance.import_output_mark_policy = reader.bool_value();
        } else if (key == "lock_page_geometry" && tok == Token::Bool) {
            governance.lock_page_geometry = reader.bool_value();
        } else if (key == "lock_artboard_geometry" && tok == Token::Bool) {
            governance.lock_artboard_geometry = reader.bool_value();
        } else if (key == "lock_bleed" && tok == Token::Bool) {
            governance.lock_bleed = reader.bool_value();
        } else if (key == "lock_safe_area" && tok == Token::Bool) {
            governance.lock_safe_area = reader.bool_value();
        } else if (key == "lock_names" && tok == Token::Bool) {
            governance.lock_names = reader.bool_value();
        } else if (key == "lock_page_sequence" && tok == Token::Bool) {
            governance.lock_page_sequence = reader.bool_value();
        } else if (key == "lock_artboard_sequence" && tok == Token::Bool) {
            governance.lock_artboard_sequence = reader.bool_value();
        } else if (key == "allow_local_pages" && tok == Token::Bool) {
            governance.allow_local_pages = reader.bool_value();
        } else if (key == "allow_local_artboards" && tok == Token::Bool) {
            governance.allow_local_artboards = reader.bool_value();
        } else if (key == "keep_unmatched_local_surfaces" && tok == Token::Bool) {
            governance.keep_unmatched_local_surfaces = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return governance;
}

void write_governance_rules(JsonWriter& writer, const PublicationGovernanceRules& rules) {
    writer.begin_object();
    writer.write("require_project_binding", rules.require_project_binding);
    writer.write("require_surface_project_inheritance",
                 rules.require_surface_project_inheritance);
    writer.write("require_route_for_delivery", rules.require_route_for_delivery);
    writer.write("require_approval_for_delivery", rules.require_approval_for_delivery);
    writer.write("require_template_role_consistency",
                 rules.require_template_role_consistency);
    writer.write("require_linked_pages_exist", rules.require_linked_pages_exist);
    writer.write("require_project_database_identity",
                 rules.require_project_database_identity);
    writer.end_object();
}

Result<PublicationGovernanceRules> read_governance_rules_body(JsonReader& reader,
                                                              std::string_view label) {
    PublicationGovernanceRules rules;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "require_project_binding" && tok == Token::Bool) {
            rules.require_project_binding = reader.bool_value();
        } else if (key == "require_surface_project_inheritance" && tok == Token::Bool) {
            rules.require_surface_project_inheritance = reader.bool_value();
        } else if (key == "require_route_for_delivery" && tok == Token::Bool) {
            rules.require_route_for_delivery = reader.bool_value();
        } else if (key == "require_approval_for_delivery" && tok == Token::Bool) {
            rules.require_approval_for_delivery = reader.bool_value();
        } else if (key == "require_template_role_consistency" && tok == Token::Bool) {
            rules.require_template_role_consistency = reader.bool_value();
        } else if (key == "require_linked_pages_exist" && tok == Token::Bool) {
            rules.require_linked_pages_exist = reader.bool_value();
        } else if (key == "require_project_database_identity" && tok == Token::Bool) {
            rules.require_project_database_identity = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return rules;
}

bool almost_equal(f32 lhs, f32 rhs) {
    return std::fabs(lhs - rhs) <= kPublicationWorkspaceLayoutEpsilon;
}

bool vec2_matches(algo::Vec2 lhs, algo::Vec2 rhs) {
    return almost_equal(lhs.x, rhs.x) && almost_equal(lhs.y, rhs.y);
}

bool layout_rect_matches(const geo::LayoutRect& lhs, const geo::LayoutRect& rhs) {
    return almost_equal(lhs.x, rhs.x) && almost_equal(lhs.y, rhs.y) &&
           almost_equal(lhs.width, rhs.width) && almost_equal(lhs.height, rhs.height);
}

bool layout_insets_match(const geo::LayoutInsets& lhs, const geo::LayoutInsets& rhs) {
    return almost_equal(lhs.left, rhs.left) && almost_equal(lhs.top, rhs.top) &&
           almost_equal(lhs.right, rhs.right) && almost_equal(lhs.bottom, rhs.bottom);
}

bool rule_grid_spec_matches(const geo::LayoutRuleGridSpec& lhs,
                            const geo::LayoutRuleGridSpec& rhs) {
    return lhs.enabled == rhs.enabled && lhs.unit == rhs.unit &&
           almost_equal(lhs.spacing_x, rhs.spacing_x) &&
           almost_equal(lhs.spacing_y, rhs.spacing_y) &&
           almost_equal(lhs.offset_x, rhs.offset_x) &&
           almost_equal(lhs.offset_y, rhs.offset_y) &&
           lhs.major_every_x == rhs.major_every_x &&
           lhs.major_every_y == rhs.major_every_y &&
           lhs.include_outer_edges == rhs.include_outer_edges;
}

bool guide_matches(const geo::LayoutGuide& lhs, const geo::LayoutGuide& rhs) {
    return lhs.orientation == rhs.orientation && lhs.unit == rhs.unit &&
           almost_equal(lhs.position, rhs.position) && lhs.enabled == rhs.enabled;
}

bool baseline_grid_spec_matches(const PublicationBaselineGridSpec& lhs,
                                const PublicationBaselineGridSpec& rhs) {
    return lhs.enabled == rhs.enabled && lhs.unit == rhs.unit &&
           almost_equal(lhs.spacing, rhs.spacing) && almost_equal(lhs.offset, rhs.offset) &&
           lhs.major_every == rhs.major_every;
}

bool rule_grid_specs_match(const std::vector<geo::LayoutRuleGridSpec>& lhs,
                           const std::vector<geo::LayoutRuleGridSpec>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (size_t index = 0; index < lhs.size(); ++index) {
        if (!rule_grid_spec_matches(lhs[index], rhs[index])) {
            return false;
        }
    }
    return true;
}

bool guides_match(const std::vector<geo::LayoutGuide>& lhs,
                  const std::vector<geo::LayoutGuide>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (size_t index = 0; index < lhs.size(); ++index) {
        if (!guide_matches(lhs[index], rhs[index])) {
            return false;
        }
    }
    return true;
}

void write_surface_identity(JsonWriter& writer,
                            const PublicationWorkspaceSurfaceIdentity& identity) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(identity.kind));
    writer.write("id", stable_id_to_string(identity.surface_id));
    writer.write("page_number", identity.page_number);
    writer.write("page_section_index", identity.page_section_index);
    writer.write("artboard_order", identity.artboard_order);
    writer.end_object();
}

Result<PublicationWorkspaceSurfaceIdentity> read_surface_identity_body(
    JsonReader& reader,
    std::string_view label) {
    PublicationWorkspaceSurfaceIdentity identity;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "kind" && tok == Token::Number) {
            identity.kind = static_cast<PublicationSurfaceKind>(reader.integer_value());
        } else if (key == "id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            identity.surface_id = parsed.value();
        } else if (key == "page_number" && tok == Token::Number) {
            identity.page_number = reader.integer_value();
        } else if (key == "page_section_index" && tok == Token::Number) {
            identity.page_section_index = reader.integer_value();
        } else if (key == "artboard_order" && tok == Token::Number) {
            identity.artboard_order = reader.integer_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return identity;
}

void write_page_descriptor(JsonWriter& writer,
                           const PublicationPageWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("page_id", typed_id_to_string(descriptor.page_id));
    writer.write("template_source_id", stable_id_to_string(descriptor.template_source_id));
    writer.write("name", descriptor.name);
    writer.key("trim_box");
    write_layout_rect(writer, descriptor.trim_box);
    writer.key("bleed");
    write_layout_insets(writer, descriptor.bleed);
    writer.key("safe_area");
    write_layout_insets(writer, descriptor.safe_area);
    writer.write("role", static_cast<i64>(descriptor.role));
    writer.write("approval_state", static_cast<i64>(descriptor.approval_state));
    writer.write("delivery_state", static_cast<i64>(descriptor.delivery_state));
    writer.write("page_number", descriptor.page_number);
    writer.write("section_index", descriptor.section_index);
    writer.write("facing_page", descriptor.facing_page);
    writer.write("visible", descriptor.visible);
    writer.write("locked", descriptor.locked);
    writer.write("template_managed", descriptor.template_managed);
    writer.write("geometry_locked", descriptor.geometry_locked);
    writer.write("bleed_locked", descriptor.bleed_locked);
    writer.write("safe_area_locked", descriptor.safe_area_locked);
    writer.write("name_locked", descriptor.name_locked);
    writer.write("project_bound", descriptor.project_bound);
    writer.write("timeline_bound", descriptor.timeline_bound);
    writer.write("history_bound", descriptor.history_bound);
    writer.write("delivery_bound", descriptor.delivery_bound);
    writer.write("project_anchor_id", stable_id_to_string(descriptor.project_anchor_id));
    writer.write("timeline_anchor_id", stable_id_to_string(descriptor.timeline_anchor_id));
    writer.write("history_anchor_id", stable_id_to_string(descriptor.history_anchor_id));
    writer.write("delivery_anchor_id", stable_id_to_string(descriptor.delivery_anchor_id));
    writer.end_object();
}

Result<PublicationPageWorkspaceDescriptor> read_page_descriptor_body(JsonReader& reader,
                                                                     std::string_view label) {
    PublicationPageWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "page_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<PublicationPageId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.page_id = parsed.value();
        } else if (key == "template_source_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.template_source_id = parsed.value();
        } else if (key == "name" && tok == Token::String) {
            descriptor.name = reader.string_value();
        } else if (key == "trim_box") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".trim_box: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_layout_rect_body(reader, std::string(label) + ".trim_box");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.trim_box = parsed.value();
        } else if (key == "bleed") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".bleed: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_layout_insets_body(reader, std::string(label) + ".bleed");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.bleed = parsed.value();
        } else if (key == "safe_area") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".safe_area: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_layout_insets_body(reader, std::string(label) + ".safe_area");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.safe_area = parsed.value();
        } else if (key == "role" && tok == Token::Number) {
            descriptor.role = static_cast<PublicationPageRole>(reader.integer_value());
        } else if (key == "approval_state" && tok == Token::Number) {
            descriptor.approval_state =
                static_cast<effects::ApprovalState>(reader.integer_value());
        } else if (key == "delivery_state" && tok == Token::Number) {
            descriptor.delivery_state =
                static_cast<PublicationDeliveryState>(reader.integer_value());
        } else if (key == "page_number" && tok == Token::Number) {
            descriptor.page_number = reader.integer_value();
        } else if (key == "section_index" && tok == Token::Number) {
            descriptor.section_index = reader.integer_value();
        } else if (key == "facing_page" && tok == Token::Bool) {
            descriptor.facing_page = reader.bool_value();
        } else if (key == "visible" && tok == Token::Bool) {
            descriptor.visible = reader.bool_value();
        } else if (key == "locked" && tok == Token::Bool) {
            descriptor.locked = reader.bool_value();
        } else if (key == "template_managed" && tok == Token::Bool) {
            descriptor.template_managed = reader.bool_value();
        } else if (key == "geometry_locked" && tok == Token::Bool) {
            descriptor.geometry_locked = reader.bool_value();
        } else if (key == "bleed_locked" && tok == Token::Bool) {
            descriptor.bleed_locked = reader.bool_value();
        } else if (key == "safe_area_locked" && tok == Token::Bool) {
            descriptor.safe_area_locked = reader.bool_value();
        } else if (key == "name_locked" && tok == Token::Bool) {
            descriptor.name_locked = reader.bool_value();
        } else if (key == "project_bound" && tok == Token::Bool) {
            descriptor.project_bound = reader.bool_value();
        } else if (key == "timeline_bound" && tok == Token::Bool) {
            descriptor.timeline_bound = reader.bool_value();
        } else if (key == "history_bound" && tok == Token::Bool) {
            descriptor.history_bound = reader.bool_value();
        } else if (key == "delivery_bound" && tok == Token::Bool) {
            descriptor.delivery_bound = reader.bool_value();
        } else if (key == "project_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.project_anchor_id = parsed.value();
        } else if (key == "timeline_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.timeline_anchor_id = parsed.value();
        } else if (key == "history_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.history_anchor_id = parsed.value();
        } else if (key == "delivery_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.delivery_anchor_id = parsed.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return descriptor;
}

void write_artboard_descriptor(JsonWriter& writer,
                               const PublicationArtboardWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("artboard_id", typed_id_to_string(descriptor.artboard_id));
    writer.write("template_source_id", stable_id_to_string(descriptor.template_source_id));
    writer.write("linked_page_id", stable_id_to_string(descriptor.linked_page_id));
    writer.write("name", descriptor.name);
    writer.key("frame");
    write_layout_rect(writer, descriptor.frame);
    writer.key("bleed");
    write_layout_insets(writer, descriptor.bleed);
    writer.key("safe_area");
    write_layout_insets(writer, descriptor.safe_area);
    writer.write("approval_state", static_cast<i64>(descriptor.approval_state));
    writer.write("delivery_state", static_cast<i64>(descriptor.delivery_state));
    writer.write("linked_page_number", descriptor.linked_page_number);
    writer.write("linked_page_section_index", descriptor.linked_page_section_index);
    writer.write("order", descriptor.order);
    writer.write("clip_content", descriptor.clip_content);
    writer.write("visible", descriptor.visible);
    writer.write("locked", descriptor.locked);
    writer.write("template_managed", descriptor.template_managed);
    writer.write("geometry_locked", descriptor.geometry_locked);
    writer.write("bleed_locked", descriptor.bleed_locked);
    writer.write("safe_area_locked", descriptor.safe_area_locked);
    writer.write("name_locked", descriptor.name_locked);
    writer.write("project_bound", descriptor.project_bound);
    writer.write("timeline_bound", descriptor.timeline_bound);
    writer.write("history_bound", descriptor.history_bound);
    writer.write("delivery_bound", descriptor.delivery_bound);
    writer.write("project_anchor_id", stable_id_to_string(descriptor.project_anchor_id));
    writer.write("timeline_anchor_id", stable_id_to_string(descriptor.timeline_anchor_id));
    writer.write("history_anchor_id", stable_id_to_string(descriptor.history_anchor_id));
    writer.write("delivery_anchor_id", stable_id_to_string(descriptor.delivery_anchor_id));
    writer.end_object();
}

Result<PublicationArtboardWorkspaceDescriptor> read_artboard_descriptor_body(
    JsonReader& reader,
    std::string_view label) {
    PublicationArtboardWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error(std::string(label) + ": expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "artboard_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<PublicationArtboardId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.artboard_id = parsed.value();
        } else if (key == "template_source_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.template_source_id = parsed.value();
        } else if (key == "linked_page_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.linked_page_id = parsed.value();
        } else if (key == "name" && tok == Token::String) {
            descriptor.name = reader.string_value();
        } else if (key == "frame") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".frame: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_layout_rect_body(reader, std::string(label) + ".frame");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.frame = parsed.value();
        } else if (key == "bleed") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".bleed: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_layout_insets_body(reader, std::string(label) + ".bleed");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.bleed = parsed.value();
        } else if (key == "safe_area") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(std::string(label) + ".safe_area: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_layout_insets_body(reader, std::string(label) + ".safe_area");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.safe_area = parsed.value();
        } else if (key == "approval_state" && tok == Token::Number) {
            descriptor.approval_state =
                static_cast<effects::ApprovalState>(reader.integer_value());
        } else if (key == "delivery_state" && tok == Token::Number) {
            descriptor.delivery_state =
                static_cast<PublicationDeliveryState>(reader.integer_value());
        } else if (key == "linked_page_number" && tok == Token::Number) {
            descriptor.linked_page_number = reader.integer_value();
        } else if (key == "linked_page_section_index" && tok == Token::Number) {
            descriptor.linked_page_section_index = reader.integer_value();
        } else if (key == "order" && tok == Token::Number) {
            descriptor.order = reader.integer_value();
        } else if (key == "clip_content" && tok == Token::Bool) {
            descriptor.clip_content = reader.bool_value();
        } else if (key == "visible" && tok == Token::Bool) {
            descriptor.visible = reader.bool_value();
        } else if (key == "locked" && tok == Token::Bool) {
            descriptor.locked = reader.bool_value();
        } else if (key == "template_managed" && tok == Token::Bool) {
            descriptor.template_managed = reader.bool_value();
        } else if (key == "geometry_locked" && tok == Token::Bool) {
            descriptor.geometry_locked = reader.bool_value();
        } else if (key == "bleed_locked" && tok == Token::Bool) {
            descriptor.bleed_locked = reader.bool_value();
        } else if (key == "safe_area_locked" && tok == Token::Bool) {
            descriptor.safe_area_locked = reader.bool_value();
        } else if (key == "name_locked" && tok == Token::Bool) {
            descriptor.name_locked = reader.bool_value();
        } else if (key == "project_bound" && tok == Token::Bool) {
            descriptor.project_bound = reader.bool_value();
        } else if (key == "timeline_bound" && tok == Token::Bool) {
            descriptor.timeline_bound = reader.bool_value();
        } else if (key == "history_bound" && tok == Token::Bool) {
            descriptor.history_bound = reader.bool_value();
        } else if (key == "delivery_bound" && tok == Token::Bool) {
            descriptor.delivery_bound = reader.bool_value();
        } else if (key == "project_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.project_anchor_id = parsed.value();
        } else if (key == "timeline_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.timeline_anchor_id = parsed.value();
        } else if (key == "history_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.history_anchor_id = parsed.value();
        } else if (key == "delivery_anchor_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.delivery_anchor_id = parsed.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return descriptor;
}

PublicationPageWorkspaceDescriptor describe_page_descriptor(const PublicationPage& page) {
    PublicationPageWorkspaceDescriptor descriptor;
    descriptor.page_id = page.id();
    descriptor.template_source_id = page.template_source_id();
    descriptor.name = page.name();
    descriptor.trim_box = page.trim_box();
    descriptor.bleed = page.bleed();
    descriptor.safe_area = page.safe_area();
    descriptor.role = page.role();
    descriptor.approval_state = page.approval_state();
    descriptor.delivery_state = page.delivery_state();
    descriptor.page_number = page.page_number();
    descriptor.section_index = page.section_index();
    descriptor.facing_page = page.facing_page();
    descriptor.visible = page.visible();
    descriptor.locked = page.locked();
    descriptor.template_managed = page.template_managed();
    descriptor.geometry_locked = page.geometry_locked();
    descriptor.bleed_locked = page.bleed_locked();
    descriptor.safe_area_locked = page.safe_area_locked();
    descriptor.name_locked = page.name_locked();
    descriptor.project_bound = page.lifecycle_route().has_project_binding();
    descriptor.timeline_bound = page.lifecycle_route().has_timeline_binding();
    descriptor.history_bound = page.lifecycle_route().has_history_binding();
    descriptor.delivery_bound = page.lifecycle_route().has_delivery_binding();
    descriptor.project_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().project);
    descriptor.timeline_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().timeline);
    descriptor.history_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().history);
    descriptor.delivery_anchor_id = anchor_object_id_if_valid(page.lifecycle_route().delivery);
    return descriptor;
}

PublicationArtboardWorkspaceDescriptor describe_artboard_descriptor(
    const PublicationDocument& document,
    const PublicationArtboard& artboard) {
    PublicationArtboardWorkspaceDescriptor descriptor;
    descriptor.artboard_id = artboard.id();
    descriptor.template_source_id = artboard.template_source_id();
    descriptor.linked_page_id = artboard.linked_page_id();
    descriptor.name = artboard.name();
    descriptor.frame = artboard.frame();
    descriptor.bleed = artboard.bleed();
    descriptor.safe_area = artboard.safe_area();
    descriptor.approval_state = artboard.approval_state();
    descriptor.delivery_state = artboard.delivery_state();
    descriptor.order = artboard.order();
    descriptor.clip_content = artboard.clip_content();
    descriptor.visible = artboard.visible();
    descriptor.locked = artboard.locked();
    descriptor.template_managed = artboard.template_managed();
    descriptor.geometry_locked = artboard.geometry_locked();
    descriptor.bleed_locked = artboard.bleed_locked();
    descriptor.safe_area_locked = artboard.safe_area_locked();
    descriptor.name_locked = artboard.name_locked();
    descriptor.project_bound = artboard.lifecycle_route().has_project_binding();
    descriptor.timeline_bound = artboard.lifecycle_route().has_timeline_binding();
    descriptor.history_bound = artboard.lifecycle_route().has_history_binding();
    descriptor.delivery_bound = artboard.lifecycle_route().has_delivery_binding();
    descriptor.project_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().project);
    descriptor.timeline_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().timeline);
    descriptor.history_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().history);
    descriptor.delivery_anchor_id = anchor_object_id_if_valid(artboard.lifecycle_route().delivery);
    if (!artboard.linked_page_id().is_nil()) {
        if (const auto linked_page =
                document.find_page(PublicationPageId(artboard.linked_page_id()));
            linked_page != nullptr) {
            descriptor.linked_page_number = linked_page->page_number();
            descriptor.linked_page_section_index = linked_page->section_index();
        }
    }
    return descriptor;
}

PublicationWorkspaceSurfaceIdentity describe_surface_identity(const PublicationDocument& document,
                                                              PublicationSurfaceRef surface) {
    PublicationWorkspaceSurfaceIdentity identity;
    identity.kind = surface.kind;
    identity.surface_id = surface.id;

    switch (surface.kind) {
    case PublicationSurfaceKind::Page:
        if (const auto page = document.find_page(PublicationPageId(surface.id)); page != nullptr) {
            identity.page_number = page->page_number();
            identity.page_section_index = page->section_index();
        }
        break;
    case PublicationSurfaceKind::Artboard:
        if (const auto artboard = document.find_artboard(PublicationArtboardId(surface.id));
            artboard != nullptr) {
            identity.artboard_order = artboard->order();
        }
        break;
    }

    return identity;
}

PublicationWorkspaceSurfaceIdentity active_surface_identity_from_descriptor(
    const PublicationDocumentWorkspaceDescriptor& descriptor) {
    PublicationWorkspaceSurfaceIdentity identity;
    identity.kind = descriptor.active_surface_kind;
    identity.surface_id = descriptor.active_surface_id;
    identity.page_number = descriptor.active_page_number;
    identity.page_section_index = descriptor.active_page_section_index;
    identity.artboard_order = descriptor.active_artboard_order;
    return identity;
}

bool matches_surface_identity(const PublicationWorkspaceSurfaceIdentity& identity,
                              PublicationSurfaceRef candidate_surface,
                              const PublicationDocument& candidate) {
    if (!candidate_surface.is_valid() || identity.kind != candidate_surface.kind) {
        return false;
    }
    if (!identity.surface_id.is_nil() && identity.surface_id == candidate_surface.id) {
        return true;
    }

    switch (candidate_surface.kind) {
    case PublicationSurfaceKind::Page: {
        if (identity.page_number <= 0) {
            return false;
        }
        const auto expected_page = candidate.find_page_by_number(
            static_cast<i32>(identity.page_number),
            identity.page_section_index >= 0 ? static_cast<i32>(identity.page_section_index) : -1);
        return expected_page != nullptr &&
               expected_page->id() == PublicationPageId(candidate_surface.id);
    }
    case PublicationSurfaceKind::Artboard: {
        if (identity.artboard_order < 0) {
            return false;
        }
        const auto expected_artboard =
            candidate.find_artboard_by_order(static_cast<i32>(identity.artboard_order));
        return expected_artboard != nullptr &&
               expected_artboard->id() == PublicationArtboardId(candidate_surface.id);
    }
    }
    return false;
}

std::string default_binding_key(const PublicationDocument& document) {
    return "text.publication_document." + document.id().to_string();
}

std::string default_surface_binding_key(const PublicationDocument& document,
                                        PublicationSurfaceRef surface) {
    const char* prefix = surface.kind == PublicationSurfaceKind::Page
        ? "text.publication_page."
        : "text.publication_artboard.";
    return std::string(prefix) + document.id().to_string() + "." + surface.id.to_string();
}

PublicationDocumentWorkspaceBindingOptions normalize_binding_options(
    PublicationDocumentWorkspaceBindingOptions options) {
    options.binding_key = trim_copy(options.binding_key);
    options.display_name = trim_copy(options.display_name);
    options.primary_path = normalize_optional_path(std::move(options.primary_path));
    options.recovery_path = normalize_optional_path(std::move(options.recovery_path));
    options.module = trim_copy(options.module);
    options.surface = trim_copy(options.surface);
    options.kind = trim_copy(options.kind);
    options.actor = normalize_actor(std::move(options.actor));

    if (options.module.empty()) {
        options.module = "text";
    }
    if (options.surface.empty()) {
        options.surface = "hola.text.publication_document";
    }
    if (options.kind.empty()) {
        options.kind = "publication_document";
    }
    return options;
}

PublicationSurfaceWorkspaceBindingOptions normalize_surface_binding_options(
    PublicationSurfaceWorkspaceBindingOptions options) {
    options.binding_key = trim_copy(options.binding_key);
    options.display_name = trim_copy(options.display_name);
    options.primary_path = normalize_optional_path(std::move(options.primary_path));
    options.recovery_path = normalize_optional_path(std::move(options.recovery_path));
    options.module = trim_copy(options.module);
    options.surface = trim_copy(options.surface);
    options.kind = trim_copy(options.kind);
    options.actor = normalize_actor(std::move(options.actor));

    if (options.module.empty()) {
        options.module = "text";
    }
    if (options.surface.empty()) {
        options.surface = "hola.text.publication_surface";
    }
    if (options.kind.empty()) {
        options.kind = "publication_surface";
    }
    return options;
}

void specialize_surface_binding_options(PublicationSurfaceWorkspaceBindingOptions& options,
                                        PublicationSurfaceKind kind) {
    const bool generic_surface = options.surface.empty() ||
                                 options.surface == "hola.text.publication_surface";
    const bool generic_kind = options.kind.empty() || options.kind == "publication_surface";
    if (kind == PublicationSurfaceKind::Page) {
        if (generic_surface) {
            options.surface = "hola.text.publication_page";
        }
        if (generic_kind) {
            options.kind = "publication_page";
        }
        return;
    }
    if (generic_surface) {
        options.surface = "hola.text.publication_artboard";
    }
    if (generic_kind) {
        options.kind = "publication_artboard";
    }
}

PublicationDocumentWorkspaceBindingOptions document_binding_options_from_surface_options(
    const PublicationSurfaceWorkspaceBindingOptions& options) {
    PublicationDocumentWorkspaceBindingOptions document_options;
    document_options.primary_path = options.primary_path;
    document_options.recovery_path = options.recovery_path;
    document_options.actor = options.actor;
    document_options.modified = options.modified;
    document_options.restore_on_launch = options.restore_on_launch;
    document_options.write_primary_copy = options.write_primary_copy;
    document_options.write_recovery_copy = options.write_recovery_copy;
    return document_options;
}

struct ParsedWorkspaceEntry {
    PublicationDocumentWorkspaceBindingOptions options;
    PublicationDocumentId document_id;
    std::optional<PublicationDocumentWorkspaceDescriptor> descriptor;
};

struct ParsedSurfaceWorkspaceEntry {
    PublicationSurfaceWorkspaceBindingOptions options;
    PublicationDocumentId document_id;
    std::optional<PublicationSurfaceWorkspaceDescriptor> descriptor;
};

enum class DescriptorMatchMode {
    Strict,
    AllowStaleTemplateBindingIds,
};

bool can_relax_template_binding_descriptor(
    const PublicationDocumentWorkspaceDescriptor& descriptor) {
    return descriptor.template_bound &&
           (!descriptor.template_document_id.is_nil() ||
            !descriptor.template_workspace_id.is_nil());
}

bool supports_strict_workspace_contract_restore(
    const PublicationDocumentWorkspaceDescriptor& descriptor) {
    // Older descriptors deserialize newer workspace contract fields to defaults.
    return descriptor.schema_version >=
           kPublicationWorkspaceBridgeStrictWorkspaceContractSchemaVersion;
}

bool supports_formal_document_contract_restore(
    const PublicationDocumentWorkspaceDescriptor& descriptor) {
    return descriptor.schema_version >=
           kPublicationWorkspaceBridgeFormalDocumentContractSchemaVersion;
}

bool almost_equal(f32 lhs, f32 rhs);

bool crop_mark_spec_matches(const PublicationCropMarkSpec& lhs,
                            const PublicationCropMarkSpec& rhs) {
    return lhs.unit == rhs.unit && almost_equal(lhs.length, rhs.length) &&
           almost_equal(lhs.offset, rhs.offset);
}

bool output_mark_policy_matches(const PublicationOutputMarkPolicy& lhs,
                                const PublicationOutputMarkPolicy& rhs) {
    return lhs.bleed_outline_enabled == rhs.bleed_outline_enabled &&
           lhs.crop_marks_enabled == rhs.crop_marks_enabled &&
           crop_mark_spec_matches(lhs.crop_mark_spec, rhs.crop_mark_spec);
}

bool template_governance_matches(const PublicationTemplateGovernance& lhs,
                                 const PublicationTemplateGovernance& rhs,
                                 bool allow_stale_template_binding_ids) {
    const bool template_document_matches =
        lhs.template_document_id == rhs.template_document_id ||
        (allow_stale_template_binding_ids && !lhs.template_document_id.is_nil() &&
         !rhs.template_document_id.is_nil());
    return template_document_matches && lhs.import_pages == rhs.import_pages &&
           lhs.import_artboards == rhs.import_artboards &&
           lhs.import_workspace_rule_grids_and_guides ==
               rhs.import_workspace_rule_grids_and_guides &&
           lhs.import_workspace_baseline_grid == rhs.import_workspace_baseline_grid &&
           lhs.import_output_mark_policy == rhs.import_output_mark_policy &&
           lhs.lock_page_geometry == rhs.lock_page_geometry &&
           lhs.lock_artboard_geometry == rhs.lock_artboard_geometry &&
           lhs.lock_bleed == rhs.lock_bleed &&
           lhs.lock_safe_area == rhs.lock_safe_area &&
           lhs.lock_names == rhs.lock_names &&
           lhs.lock_page_sequence == rhs.lock_page_sequence &&
           lhs.lock_artboard_sequence == rhs.lock_artboard_sequence &&
           lhs.allow_local_pages == rhs.allow_local_pages &&
           lhs.allow_local_artboards == rhs.allow_local_artboards &&
           lhs.keep_unmatched_local_surfaces == rhs.keep_unmatched_local_surfaces;
}

bool governance_rules_match(const PublicationGovernanceRules& lhs,
                            const PublicationGovernanceRules& rhs) {
    return lhs.require_project_binding == rhs.require_project_binding &&
           lhs.require_surface_project_inheritance ==
               rhs.require_surface_project_inheritance &&
           lhs.require_route_for_delivery == rhs.require_route_for_delivery &&
           lhs.require_approval_for_delivery == rhs.require_approval_for_delivery &&
           lhs.require_template_role_consistency == rhs.require_template_role_consistency &&
           lhs.require_linked_pages_exist == rhs.require_linked_pages_exist &&
           lhs.require_project_database_identity == rhs.require_project_database_identity;
}

bool matches_descriptor_template_source(const StableId& expected_template_source_id,
                                        const StableId& candidate_template_source_id,
                                        bool expected_template_managed,
                                        bool candidate_template_managed,
                                        DescriptorMatchMode match_mode) {
    if (expected_template_source_id.is_nil()) {
        return true;
    }
    if (expected_template_source_id == candidate_template_source_id) {
        return true;
    }
    return match_mode == DescriptorMatchMode::AllowStaleTemplateBindingIds &&
           expected_template_managed && candidate_template_managed;
}

bool matches_page_descriptor(const PublicationPageWorkspaceDescriptor& descriptor,
                             const PublicationPage& candidate,
                             DescriptorMatchMode match_mode) {
    const bool page_id_matches =
        descriptor.page_id.is_nil() || descriptor.page_id == candidate.id();
    const bool semantic_identity_matches =
        descriptor.page_number == candidate.page_number() &&
        descriptor.section_index == candidate.section_index();
    if (!page_id_matches && !semantic_identity_matches) {
        return false;
    }

    return matches_descriptor_template_source(descriptor.template_source_id,
                                              candidate.template_source_id(),
                                              descriptor.template_managed,
                                              candidate.template_managed(),
                                              match_mode) &&
           (descriptor.name.empty() || descriptor.name == candidate.name()) &&
           descriptor.role == candidate.role() &&
           descriptor.approval_state == candidate.approval_state() &&
           descriptor.delivery_state == candidate.delivery_state() &&
           descriptor.page_number == candidate.page_number() &&
           descriptor.section_index == candidate.section_index() &&
           layout_rect_matches(descriptor.trim_box, candidate.trim_box()) &&
           layout_insets_match(descriptor.bleed, candidate.bleed()) &&
           layout_insets_match(descriptor.safe_area, candidate.safe_area()) &&
           descriptor.facing_page == candidate.facing_page() &&
           descriptor.visible == candidate.visible() &&
           descriptor.locked == candidate.locked() &&
           descriptor.template_managed == candidate.template_managed() &&
           descriptor.geometry_locked == candidate.geometry_locked() &&
           descriptor.bleed_locked == candidate.bleed_locked() &&
           descriptor.safe_area_locked == candidate.safe_area_locked() &&
           descriptor.name_locked == candidate.name_locked() &&
           descriptor.project_bound == candidate.lifecycle_route().has_project_binding() &&
           descriptor.timeline_bound == candidate.lifecycle_route().has_timeline_binding() &&
           descriptor.history_bound == candidate.lifecycle_route().has_history_binding() &&
           descriptor.delivery_bound == candidate.lifecycle_route().has_delivery_binding() &&
           descriptor_anchor_id_matches(descriptor.project_anchor_id,
                                        candidate.lifecycle_route().project) &&
           descriptor_anchor_id_matches(descriptor.timeline_anchor_id,
                                        candidate.lifecycle_route().timeline) &&
           descriptor_anchor_id_matches(descriptor.history_anchor_id,
                                        candidate.lifecycle_route().history) &&
           descriptor_anchor_id_matches(descriptor.delivery_anchor_id,
                                        candidate.lifecycle_route().delivery);
}

bool matches_artboard_linked_page_identity(
    const PublicationArtboardWorkspaceDescriptor& descriptor,
    const PublicationDocument& candidate_document,
    const PublicationArtboard& candidate_artboard) {
    if (descriptor.linked_page_id.is_nil()) {
        if (descriptor.linked_page_number <= 0) {
            return candidate_artboard.linked_page_id().is_nil();
        }
    } else if (descriptor.linked_page_id == candidate_artboard.linked_page_id()) {
        return true;
    }

    if (descriptor.linked_page_number <= 0 || candidate_artboard.linked_page_id().is_nil()) {
        return false;
    }

    const auto linked_page =
        candidate_document.find_page(PublicationPageId(candidate_artboard.linked_page_id()));
    return linked_page != nullptr &&
           descriptor.linked_page_number == linked_page->page_number() &&
           descriptor.linked_page_section_index == linked_page->section_index();
}

bool matches_artboard_descriptor(const PublicationArtboardWorkspaceDescriptor& descriptor,
                                 const PublicationDocument& candidate_document,
                                 const PublicationArtboard& candidate_artboard,
                                 DescriptorMatchMode match_mode) {
    const bool artboard_id_matches =
        descriptor.artboard_id.is_nil() || descriptor.artboard_id == candidate_artboard.id();
    const bool semantic_identity_matches = descriptor.order == candidate_artboard.order();
    if (!artboard_id_matches && !semantic_identity_matches) {
        return false;
    }

    return matches_descriptor_template_source(descriptor.template_source_id,
                                              candidate_artboard.template_source_id(),
                                              descriptor.template_managed,
                                              candidate_artboard.template_managed(),
                                              match_mode) &&
           (descriptor.name.empty() || descriptor.name == candidate_artboard.name()) &&
           descriptor.approval_state == candidate_artboard.approval_state() &&
           descriptor.delivery_state == candidate_artboard.delivery_state() &&
           layout_rect_matches(descriptor.frame, candidate_artboard.frame()) &&
           layout_insets_match(descriptor.bleed, candidate_artboard.bleed()) &&
           layout_insets_match(descriptor.safe_area, candidate_artboard.safe_area()) &&
           descriptor.order == candidate_artboard.order() &&
           matches_artboard_linked_page_identity(descriptor,
                                                 candidate_document,
                                                 candidate_artboard) &&
           descriptor.clip_content == candidate_artboard.clip_content() &&
           descriptor.visible == candidate_artboard.visible() &&
           descriptor.locked == candidate_artboard.locked() &&
           descriptor.template_managed == candidate_artboard.template_managed() &&
           descriptor.geometry_locked == candidate_artboard.geometry_locked() &&
           descriptor.bleed_locked == candidate_artboard.bleed_locked() &&
           descriptor.safe_area_locked == candidate_artboard.safe_area_locked() &&
           descriptor.name_locked == candidate_artboard.name_locked() &&
           descriptor.project_bound == candidate_artboard.lifecycle_route().has_project_binding() &&
           descriptor.timeline_bound == candidate_artboard.lifecycle_route().has_timeline_binding() &&
           descriptor.history_bound == candidate_artboard.lifecycle_route().has_history_binding() &&
           descriptor.delivery_bound == candidate_artboard.lifecycle_route().has_delivery_binding() &&
           descriptor_anchor_id_matches(descriptor.project_anchor_id,
                                        candidate_artboard.lifecycle_route().project) &&
           descriptor_anchor_id_matches(descriptor.timeline_anchor_id,
                                        candidate_artboard.lifecycle_route().timeline) &&
           descriptor_anchor_id_matches(descriptor.history_anchor_id,
                                        candidate_artboard.lifecycle_route().history) &&
           descriptor_anchor_id_matches(descriptor.delivery_anchor_id,
                                        candidate_artboard.lifecycle_route().delivery);
}

int score_page_descriptor(const PublicationPageWorkspaceDescriptor& descriptor,
                          const PublicationPage& candidate,
                          DescriptorMatchMode match_mode) {
    int score = 0;
    if (!descriptor.page_id.is_nil() && descriptor.page_id == candidate.id()) {
        score += 16;
    }
    if (!descriptor.template_source_id.is_nil()) {
        if (descriptor.template_source_id == candidate.template_source_id()) {
            score += 8;
        } else if (match_mode == DescriptorMatchMode::AllowStaleTemplateBindingIds &&
                   descriptor.template_managed && candidate.template_managed()) {
            score += 2;
        }
    }
    if (!descriptor.name.empty() && descriptor.name == candidate.name()) {
        score += 4;
    }
    if (descriptor.role == candidate.role()) {
        score += 8;
    }
    if (descriptor.approval_state == candidate.approval_state()) {
        score += 4;
    }
    if (descriptor.delivery_state == candidate.delivery_state()) {
        score += 4;
    }
    if (descriptor.page_number == candidate.page_number()) {
        score += 12;
    }
    if (descriptor.section_index == candidate.section_index()) {
        score += 8;
    }
    if (layout_rect_matches(descriptor.trim_box, candidate.trim_box())) {
        score += 20;
    }
    if (layout_insets_match(descriptor.bleed, candidate.bleed())) {
        score += 10;
    }
    if (layout_insets_match(descriptor.safe_area, candidate.safe_area())) {
        score += 10;
    }
    if (descriptor.facing_page == candidate.facing_page()) {
        score += 2;
    }
    if (descriptor.visible == candidate.visible()) {
        score += 2;
    }
    if (descriptor.locked == candidate.locked()) {
        score += 2;
    }
    if (descriptor.template_managed == candidate.template_managed()) {
        score += 2;
    }
    if (descriptor.geometry_locked == candidate.geometry_locked()) {
        score += 1;
    }
    if (descriptor.bleed_locked == candidate.bleed_locked()) {
        score += 1;
    }
    if (descriptor.safe_area_locked == candidate.safe_area_locked()) {
        score += 1;
    }
    if (descriptor.name_locked == candidate.name_locked()) {
        score += 1;
    }
    if (descriptor.project_bound == candidate.lifecycle_route().has_project_binding()) {
        score += 1;
    }
    if (descriptor.timeline_bound == candidate.lifecycle_route().has_timeline_binding()) {
        score += 1;
    }
    if (descriptor.history_bound == candidate.lifecycle_route().has_history_binding()) {
        score += 1;
    }
    if (descriptor.delivery_bound == candidate.lifecycle_route().has_delivery_binding()) {
        score += 1;
    }
    score += score_descriptor_anchor_id(descriptor.project_anchor_id,
                                        candidate.lifecycle_route().project,
                                        4);
    score += score_descriptor_anchor_id(descriptor.timeline_anchor_id,
                                        candidate.lifecycle_route().timeline,
                                        3);
    score += score_descriptor_anchor_id(descriptor.history_anchor_id,
                                        candidate.lifecycle_route().history,
                                        3);
    score += score_descriptor_anchor_id(descriptor.delivery_anchor_id,
                                        candidate.lifecycle_route().delivery,
                                        4);
    return score;
}

int score_artboard_descriptor(const PublicationArtboardWorkspaceDescriptor& descriptor,
                              const PublicationDocument& candidate_document,
                              const PublicationArtboard& candidate_artboard,
                              DescriptorMatchMode match_mode) {
    int score = 0;
    if (!descriptor.artboard_id.is_nil() && descriptor.artboard_id == candidate_artboard.id()) {
        score += 16;
    }
    if (!descriptor.template_source_id.is_nil()) {
        if (descriptor.template_source_id == candidate_artboard.template_source_id()) {
            score += 8;
        } else if (match_mode == DescriptorMatchMode::AllowStaleTemplateBindingIds &&
                   descriptor.template_managed && candidate_artboard.template_managed()) {
            score += 2;
        }
    }
    if (!descriptor.name.empty() && descriptor.name == candidate_artboard.name()) {
        score += 4;
    }
    if (descriptor.approval_state == candidate_artboard.approval_state()) {
        score += 4;
    }
    if (descriptor.delivery_state == candidate_artboard.delivery_state()) {
        score += 4;
    }
    if (layout_rect_matches(descriptor.frame, candidate_artboard.frame())) {
        score += 20;
    }
    if (layout_insets_match(descriptor.bleed, candidate_artboard.bleed())) {
        score += 10;
    }
    if (layout_insets_match(descriptor.safe_area, candidate_artboard.safe_area())) {
        score += 10;
    }
    if (descriptor.order == candidate_artboard.order()) {
        score += 12;
    }
    if (!descriptor.linked_page_id.is_nil() &&
        descriptor.linked_page_id == candidate_artboard.linked_page_id()) {
        score += 8;
    } else if (descriptor.linked_page_number > 0 && !candidate_artboard.linked_page_id().is_nil()) {
        const auto linked_page =
            candidate_document.find_page(PublicationPageId(candidate_artboard.linked_page_id()));
        if (linked_page != nullptr &&
            descriptor.linked_page_number == linked_page->page_number() &&
            descriptor.linked_page_section_index == linked_page->section_index()) {
            score += 8;
        }
    }
    if (descriptor.clip_content == candidate_artboard.clip_content()) {
        score += 2;
    }
    if (descriptor.visible == candidate_artboard.visible()) {
        score += 2;
    }
    if (descriptor.locked == candidate_artboard.locked()) {
        score += 2;
    }
    if (descriptor.template_managed == candidate_artboard.template_managed()) {
        score += 2;
    }
    if (descriptor.geometry_locked == candidate_artboard.geometry_locked()) {
        score += 1;
    }
    if (descriptor.bleed_locked == candidate_artboard.bleed_locked()) {
        score += 1;
    }
    if (descriptor.safe_area_locked == candidate_artboard.safe_area_locked()) {
        score += 1;
    }
    if (descriptor.name_locked == candidate_artboard.name_locked()) {
        score += 1;
    }
    if (descriptor.project_bound == candidate_artboard.lifecycle_route().has_project_binding()) {
        score += 1;
    }
    if (descriptor.timeline_bound == candidate_artboard.lifecycle_route().has_timeline_binding()) {
        score += 1;
    }
    if (descriptor.history_bound == candidate_artboard.lifecycle_route().has_history_binding()) {
        score += 1;
    }
    if (descriptor.delivery_bound == candidate_artboard.lifecycle_route().has_delivery_binding()) {
        score += 1;
    }
    score += score_descriptor_anchor_id(descriptor.project_anchor_id,
                                        candidate_artboard.lifecycle_route().project,
                                        4);
    score += score_descriptor_anchor_id(descriptor.timeline_anchor_id,
                                        candidate_artboard.lifecycle_route().timeline,
                                        3);
    score += score_descriptor_anchor_id(descriptor.history_anchor_id,
                                        candidate_artboard.lifecycle_route().history,
                                        3);
    score += score_descriptor_anchor_id(descriptor.delivery_anchor_id,
                                        candidate_artboard.lifecycle_route().delivery,
                                        4);
    return score;
}

bool matches_document_surface_descriptors(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                          const PublicationDocument& candidate,
                                          DescriptorMatchMode match_mode) {
    if (!descriptor.pages.empty()) {
        if (descriptor.pages.size() != static_cast<size_t>(candidate.page_count())) {
            return false;
        }

        for (size_t index = 0; index < descriptor.pages.size(); ++index) {
            const auto page = candidate.page_at(static_cast<i32>(index));
            if (page == nullptr ||
                !matches_page_descriptor(descriptor.pages[index], *page, match_mode)) {
                return false;
            }
        }
    }

    if (!descriptor.artboards.empty()) {
        if (descriptor.artboards.size() != static_cast<size_t>(candidate.artboard_count())) {
            return false;
        }

        for (size_t index = 0; index < descriptor.artboards.size(); ++index) {
            const auto artboard = candidate.artboard_at(static_cast<i32>(index));
            if (artboard == nullptr ||
                !matches_artboard_descriptor(descriptor.artboards[index],
                                            candidate,
                                            *artboard,
                                            match_mode)) {
                return false;
            }
        }
    }

    return true;
}

int score_document_surface_descriptors(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                       const PublicationDocument& candidate,
                                       DescriptorMatchMode match_mode) {
    int score = 0;

    if (!descriptor.pages.empty()) {
        if (descriptor.pages.size() != static_cast<size_t>(candidate.page_count())) {
            return -1;
        }

        for (size_t index = 0; index < descriptor.pages.size(); ++index) {
            const auto page = candidate.page_at(static_cast<i32>(index));
            if (!page) {
                return -1;
            }
            score += score_page_descriptor(descriptor.pages[index], *page, match_mode);
        }
    }

    if (!descriptor.artboards.empty()) {
        if (descriptor.artboards.size() != static_cast<size_t>(candidate.artboard_count())) {
            return -1;
        }

        for (size_t index = 0; index < descriptor.artboards.size(); ++index) {
            const auto artboard = candidate.artboard_at(static_cast<i32>(index));
            if (!artboard) {
                return -1;
            }
            score += score_artboard_descriptor(descriptor.artboards[index],
                                               candidate,
                                               *artboard,
                                               match_mode);
        }
    }

    return score;
}

int score_descriptor_revision(i64 descriptor_revision, u64 candidate_revision, int match_score) {
    return descriptor_revision > 0 &&
            descriptor_revision == static_cast<i64>(candidate_revision)
        ? match_score
        : 0;
}

bool matches_document_restore_descriptor(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                         const PublicationDocument& candidate,
                                         DescriptorMatchMode match_mode =
                                             DescriptorMatchMode::Strict);

std::shared_ptr<PublicationDocument> find_connected_document(
    PublicationProjectDatabase& database,
    PublicationDocumentId document_id);

ParsedWorkspaceEntry parse_workspace_entry(const core::SessionWorkspaceEntry& entry) {
    ParsedWorkspaceEntry parsed;
    parsed.options.binding_key = entry.binding_key;
    parsed.options.display_name = entry.display_name;
    parsed.options.primary_path = entry.primary_path;
    parsed.options.recovery_path = entry.recovery_path;
    parsed.options.module = entry.module;
    parsed.options.surface = entry.surface;
    parsed.options.kind = entry.kind;
    parsed.options.modified = entry.modified;
    parsed.options.restore_on_launch = entry.restore_on_launch;
    parsed.document_id = PublicationDocumentId(entry.entry_id);

    if (!entry.metadata_json.empty()) {
        auto descriptor =
            PublicationWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json);
        if (descriptor.ok()) {
            parsed.descriptor = descriptor.value();
            parsed.options.actor = descriptor.value().actor;
            parsed.options.write_primary_copy = descriptor.value().write_primary_copy;
            parsed.options.write_recovery_copy = descriptor.value().write_recovery_copy;
            if (parsed.options.binding_key.empty()) {
                parsed.options.binding_key = descriptor.value().binding_key;
            }
            if (parsed.options.display_name.empty()) {
                parsed.options.display_name = descriptor.value().display_name;
            }
            if (parsed.options.primary_path.empty()) {
                parsed.options.primary_path = descriptor.value().primary_path;
            }
            if (parsed.options.recovery_path.empty()) {
                parsed.options.recovery_path = descriptor.value().recovery_path;
            }
            if (parsed.options.module.empty()) {
                parsed.options.module = descriptor.value().module;
            }
            if (parsed.options.surface.empty()) {
                parsed.options.surface = descriptor.value().surface;
            }
            if (parsed.options.kind.empty()) {
                parsed.options.kind = descriptor.value().kind;
            }
            if (parsed.document_id.is_nil()) {
                parsed.document_id = descriptor.value().document_id;
            }
        }
    }

    parsed.options = normalize_binding_options(std::move(parsed.options));
    return parsed;
}

bool matches_restore_active_surface(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                    const PublicationDocument& candidate) {
    if (!descriptor.active_surface_valid) {
        return true;
    }

    const auto workspace = candidate.workspace();
    if (!workspace) {
        return false;
    }

    const auto active_surface = workspace->active_surface();
    if (!active_surface.is_valid()) {
        return false;
    }
    return matches_surface_identity(active_surface_identity_from_descriptor(descriptor),
                                    active_surface,
                                    candidate);
}

bool matches_restore_open_surfaces(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                   const PublicationDocument& candidate) {
    if (descriptor.open_surfaces.empty() && descriptor.open_surface_count <= 0) {
        return true;
    }

    const auto workspace = candidate.workspace();
    if (!workspace) {
        return false;
    }

    const auto& open_surfaces = workspace->open_surfaces();
    if (descriptor.open_surface_count > 0 &&
        static_cast<i64>(open_surfaces.size()) != descriptor.open_surface_count) {
        return false;
    }
    if (descriptor.open_surfaces.empty()) {
        return true;
    }
    if (open_surfaces.size() != descriptor.open_surfaces.size()) {
        return false;
    }

    for (size_t index = 0; index < open_surfaces.size(); ++index) {
        if (!matches_surface_identity(descriptor.open_surfaces[index],
                                      open_surfaces[index],
                                      candidate)) {
            return false;
        }
    }
    return true;
}

bool matches_workspace_measurement_semantics(
    const PublicationDocumentWorkspaceDescriptor& descriptor,
    const PublicationDocument& candidate) {
    if (!descriptor.workspace_measurement_captured) {
        return true;
    }

    const auto workspace = candidate.workspace();
    if (!workspace) {
        return false;
    }

    return rule_grid_specs_match(descriptor.rule_grids, workspace->rule_grids()) &&
           guides_match(descriptor.guides, workspace->guides()) &&
           baseline_grid_spec_matches(descriptor.baseline_grid, workspace->baseline_grid());
}

bool matches_document_governance_state(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                       const PublicationDocument& candidate) {
    if (!supports_strict_workspace_contract_restore(descriptor)) {
        return true;
    }

    return descriptor.approval_state == candidate.approval_state() &&
           descriptor.delivery_state == candidate.delivery_state();
}

bool matches_formal_document_contract(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                      const PublicationDocument& candidate,
                                      DescriptorMatchMode match_mode) {
    if (!supports_formal_document_contract_restore(descriptor)) {
        return true;
    }

    const bool allow_stale_template_binding_ids =
        match_mode == DescriptorMatchMode::AllowStaleTemplateBindingIds &&
        descriptor.template_bound && candidate.is_template_bound();
    return template_governance_matches(descriptor.template_governance,
                                       candidate.template_governance(),
                                       allow_stale_template_binding_ids) &&
           output_mark_policy_matches(descriptor.output_mark_policy,
                                      candidate.output_mark_policy()) &&
           governance_rules_match(descriptor.governance, candidate.governance());
}

bool matches_workspace_contract_semantics(
    const PublicationDocumentWorkspaceDescriptor& descriptor,
    const PublicationDocument& candidate) {
    if (!supports_strict_workspace_contract_restore(descriptor)) {
        return true;
    }

    const auto workspace = candidate.workspace();
    if (!workspace) {
        return false;
    }

    return descriptor.workspace_mode == workspace->mode() &&
           descriptor.workspace_approval_state == workspace->approval_state() &&
           descriptor.workspace_delivery_state == workspace->delivery_state() &&
           descriptor.show_pages == workspace->show_pages() &&
           descriptor.show_artboards == workspace->show_artboards() &&
           descriptor.show_bleed == workspace->show_bleed() &&
           descriptor.show_safe_area == workspace->show_safe_area() &&
           descriptor.show_rulers == workspace->show_rulers() &&
           descriptor.show_guides == workspace->show_guides() &&
           descriptor.snap_to_grid == workspace->snap_to_grid() &&
           descriptor.isolate_active_surface == workspace->isolate_active_surface() &&
           descriptor.active_surface_valid == workspace->active_surface().is_valid() &&
           descriptor.workspace_project_bound == workspace->lifecycle_route().has_project_binding() &&
           descriptor.workspace_timeline_bound ==
               workspace->lifecycle_route().has_timeline_binding() &&
           descriptor.workspace_history_bound ==
               workspace->lifecycle_route().has_history_binding() &&
           descriptor.workspace_delivery_bound ==
               workspace->lifecycle_route().has_delivery_binding() &&
           descriptor_anchor_id_matches(descriptor.workspace_project_id,
                                        workspace->lifecycle_route().project) &&
           descriptor_anchor_id_matches(descriptor.workspace_timeline_id,
                                        workspace->lifecycle_route().timeline) &&
           descriptor_anchor_id_matches(descriptor.workspace_history_id,
                                        workspace->lifecycle_route().history) &&
           descriptor_anchor_id_matches(descriptor.workspace_delivery_id,
                                        workspace->lifecycle_route().delivery);
}

bool matches_workspace_view_state_semantics(
    const PublicationDocumentWorkspaceDescriptor& descriptor,
    const PublicationDocument& candidate) {
    if (!descriptor.workspace_view_state_captured) {
        return true;
    }

    const auto workspace = candidate.workspace();
    if (!workspace) {
        return false;
    }

    return almost_equal(descriptor.zoom, workspace->zoom()) &&
           vec2_matches(descriptor.scroll, workspace->scroll()) &&
           vec2_matches(descriptor.canvas_origin, workspace->canvas_origin());
}

int score_restore_active_surface(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                 const PublicationDocument& candidate) {
    if (!descriptor.active_surface_valid) {
        return 0;
    }

    const auto workspace = candidate.workspace();
    if (!workspace) {
        return 0;
    }

    const auto active_surface = workspace->active_surface();
    if (!active_surface.is_valid()) {
        return 0;
    }

    int score = 0;
    if (descriptor.active_surface_kind == active_surface.kind) {
        score += 4;
    }
    if (!descriptor.active_surface_id.is_nil() && descriptor.active_surface_id == active_surface.id) {
        score += 12;
    }
    if (matches_surface_identity(active_surface_identity_from_descriptor(descriptor),
                                 active_surface,
                                 candidate)) {
        score += 8;
    }
    return score;
}

int score_restore_open_surfaces(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                const PublicationDocument& candidate) {
    const auto workspace = candidate.workspace();
    if (!workspace) {
        return 0;
    }

    const auto& open_surfaces = workspace->open_surfaces();
    int score = 0;
    if (descriptor.open_surface_count > 0 &&
        static_cast<i64>(open_surfaces.size()) == descriptor.open_surface_count) {
        score += 2;
    }

    if (descriptor.open_surfaces.empty() || open_surfaces.size() != descriptor.open_surfaces.size()) {
        return score;
    }

    for (size_t index = 0; index < open_surfaces.size(); ++index) {
        const auto& expected = descriptor.open_surfaces[index];
        const auto& actual = open_surfaces[index];
        if (expected.kind == actual.kind) {
            score += 1;
        }
        if (!expected.surface_id.is_nil() && expected.surface_id == actual.id) {
            score += 4;
        }
        if (matches_surface_identity(expected, actual, candidate)) {
            score += 2;
        }
    }

    return score;
}

int score_document_governance_state(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                    const PublicationDocument& candidate) {
    if (!supports_strict_workspace_contract_restore(descriptor)) {
        return 0;
    }

    int score = 0;
    if (descriptor.approval_state == candidate.approval_state()) {
        score += 6;
    }
    if (descriptor.delivery_state == candidate.delivery_state()) {
        score += 6;
    }
    return score;
}

int score_formal_document_contract(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                   const PublicationDocument& candidate,
                                   DescriptorMatchMode match_mode) {
    if (!supports_formal_document_contract_restore(descriptor)) {
        return 0;
    }

    int score = 0;
    const bool allow_stale_template_binding_ids =
        match_mode == DescriptorMatchMode::AllowStaleTemplateBindingIds &&
        descriptor.template_bound && candidate.is_template_bound();
    const auto& template_governance = candidate.template_governance();
    if (descriptor.template_governance.template_document_id ==
        template_governance.template_document_id) {
        score += 4;
    } else if (allow_stale_template_binding_ids &&
               !descriptor.template_governance.template_document_id.is_nil() &&
               !template_governance.template_document_id.is_nil()) {
        score += 2;
    }
    if (descriptor.template_governance.import_pages == template_governance.import_pages) {
        score += 2;
    }
    if (descriptor.template_governance.import_artboards == template_governance.import_artboards) {
        score += 2;
    }
    if (descriptor.template_governance.import_workspace_rule_grids_and_guides ==
        template_governance.import_workspace_rule_grids_and_guides) {
        score += 2;
    }
    if (descriptor.template_governance.import_workspace_baseline_grid ==
        template_governance.import_workspace_baseline_grid) {
        score += 2;
    }
    if (descriptor.template_governance.import_output_mark_policy ==
        template_governance.import_output_mark_policy) {
        score += 2;
    }
    if (descriptor.template_governance.lock_page_geometry ==
        template_governance.lock_page_geometry) {
        score += 1;
    }
    if (descriptor.template_governance.lock_artboard_geometry ==
        template_governance.lock_artboard_geometry) {
        score += 1;
    }
    if (descriptor.template_governance.lock_bleed == template_governance.lock_bleed) {
        score += 1;
    }
    if (descriptor.template_governance.lock_safe_area ==
        template_governance.lock_safe_area) {
        score += 1;
    }
    if (descriptor.template_governance.lock_names == template_governance.lock_names) {
        score += 1;
    }
    if (descriptor.template_governance.lock_page_sequence ==
        template_governance.lock_page_sequence) {
        score += 2;
    }
    if (descriptor.template_governance.lock_artboard_sequence ==
        template_governance.lock_artboard_sequence) {
        score += 2;
    }
    if (descriptor.template_governance.allow_local_pages ==
        template_governance.allow_local_pages) {
        score += 2;
    }
    if (descriptor.template_governance.allow_local_artboards ==
        template_governance.allow_local_artboards) {
        score += 2;
    }
    if (descriptor.template_governance.keep_unmatched_local_surfaces ==
        template_governance.keep_unmatched_local_surfaces) {
        score += 2;
    }

    const auto& output_mark_policy = candidate.output_mark_policy();
    if (descriptor.output_mark_policy.bleed_outline_enabled ==
        output_mark_policy.bleed_outline_enabled) {
        score += 2;
    }
    if (descriptor.output_mark_policy.crop_marks_enabled ==
        output_mark_policy.crop_marks_enabled) {
        score += 2;
    }
    if (descriptor.output_mark_policy.crop_mark_spec.unit ==
        output_mark_policy.crop_mark_spec.unit) {
        score += 1;
    }
    if (almost_equal(descriptor.output_mark_policy.crop_mark_spec.length,
                     output_mark_policy.crop_mark_spec.length)) {
        score += 1;
    }
    if (almost_equal(descriptor.output_mark_policy.crop_mark_spec.offset,
                     output_mark_policy.crop_mark_spec.offset)) {
        score += 1;
    }

    const auto& governance = candidate.governance();
    if (descriptor.governance.require_project_binding ==
        governance.require_project_binding) {
        score += 2;
    }
    if (descriptor.governance.require_surface_project_inheritance ==
        governance.require_surface_project_inheritance) {
        score += 2;
    }
    if (descriptor.governance.require_route_for_delivery ==
        governance.require_route_for_delivery) {
        score += 2;
    }
    if (descriptor.governance.require_approval_for_delivery ==
        governance.require_approval_for_delivery) {
        score += 2;
    }
    if (descriptor.governance.require_template_role_consistency ==
        governance.require_template_role_consistency) {
        score += 2;
    }
    if (descriptor.governance.require_linked_pages_exist ==
        governance.require_linked_pages_exist) {
        score += 2;
    }
    if (descriptor.governance.require_project_database_identity ==
        governance.require_project_database_identity) {
        score += 2;
    }
    return score;
}

int score_workspace_contract_semantics(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                       const PublicationWorkspace& workspace) {
    if (!supports_strict_workspace_contract_restore(descriptor)) {
        return 0;
    }

    int score = 0;
    if (descriptor.workspace_mode == workspace.mode()) {
        score += 16;
    }
    if (descriptor.workspace_approval_state == workspace.approval_state()) {
        score += 6;
    }
    if (descriptor.workspace_delivery_state == workspace.delivery_state()) {
        score += 6;
    }
    if (descriptor.show_pages == workspace.show_pages()) {
        score += 2;
    }
    if (descriptor.show_artboards == workspace.show_artboards()) {
        score += 2;
    }
    if (descriptor.show_bleed == workspace.show_bleed()) {
        score += 3;
    }
    if (descriptor.show_safe_area == workspace.show_safe_area()) {
        score += 3;
    }
    if (descriptor.show_rulers == workspace.show_rulers()) {
        score += 2;
    }
    if (descriptor.show_guides == workspace.show_guides()) {
        score += 2;
    }
    if (descriptor.snap_to_grid == workspace.snap_to_grid()) {
        score += 2;
    }
    if (descriptor.isolate_active_surface == workspace.isolate_active_surface()) {
        score += 2;
    }
    if (descriptor.active_surface_valid == workspace.active_surface().is_valid()) {
        score += 2;
    }
    if (descriptor.workspace_project_bound == workspace.lifecycle_route().has_project_binding()) {
        score += 2;
    }
    if (descriptor.workspace_timeline_bound == workspace.lifecycle_route().has_timeline_binding()) {
        score += 1;
    }
    if (descriptor.workspace_history_bound == workspace.lifecycle_route().has_history_binding()) {
        score += 1;
    }
    if (descriptor.workspace_delivery_bound == workspace.lifecycle_route().has_delivery_binding()) {
        score += 2;
    }
    score += score_descriptor_anchor_id(descriptor.workspace_project_id,
                                        workspace.lifecycle_route().project,
                                        6);
    score += score_descriptor_anchor_id(descriptor.workspace_timeline_id,
                                        workspace.lifecycle_route().timeline,
                                        4);
    score += score_descriptor_anchor_id(descriptor.workspace_history_id,
                                        workspace.lifecycle_route().history,
                                        4);
    score += score_descriptor_anchor_id(descriptor.workspace_delivery_id,
                                        workspace.lifecycle_route().delivery,
                                        6);
    return score;
}

int score_workspace_restore_descriptor(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                       const PublicationDocument& candidate) {
    const auto workspace = candidate.workspace();
    if (!workspace) {
        return 0;
    }

    int score = 0;
    if (!descriptor.workspace_id.is_nil() && descriptor.workspace_id == workspace->id()) {
        score += 32;
    }
    if (!descriptor.template_workspace_id.is_nil() &&
        descriptor.template_workspace_id == workspace->template_source_id()) {
        score += 8;
    }
    score += score_workspace_contract_semantics(descriptor, *workspace);
    if (descriptor.workspace_measurement_captured) {
        if (rule_grid_specs_match(descriptor.rule_grids, workspace->rule_grids())) {
            score += 6;
        }
        if (guides_match(descriptor.guides, workspace->guides())) {
            score += 6;
        }
        if (baseline_grid_spec_matches(descriptor.baseline_grid, workspace->baseline_grid())) {
            score += 6;
        }
    }
    if (descriptor.workspace_view_state_captured) {
        if (almost_equal(descriptor.zoom, workspace->zoom())) {
            score += 4;
        }
        if (vec2_matches(descriptor.scroll, workspace->scroll())) {
            score += 4;
        }
        if (vec2_matches(descriptor.canvas_origin, workspace->canvas_origin())) {
            score += 4;
        }
    }

    score += score_restore_active_surface(descriptor, candidate);
    score += score_restore_open_surfaces(descriptor, candidate);
    return score;
}

int score_document_restore_descriptor(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                      const PublicationDocument& candidate,
                                      DescriptorMatchMode match_mode =
                                          DescriptorMatchMode::Strict) {
    if (!matches_document_restore_descriptor(descriptor, candidate, match_mode)) {
        return -1;
    }

    const int surface_descriptor_score =
        score_document_surface_descriptors(descriptor, candidate, match_mode);
    if (surface_descriptor_score < 0) {
        return -1;
    }

    int score = 0;
    if (!descriptor.document_id.is_nil() && descriptor.document_id == candidate.id()) {
        score += 48;
    }
    if (!descriptor.project_id.is_nil() && descriptor.project_id == candidate.project_id()) {
        score += 12;
    }
    if (!descriptor.document_name.empty() && descriptor.document_name == candidate.name()) {
        score += 4;
    }
    if (!descriptor.template_document_id.is_nil() &&
        descriptor.template_document_id == candidate.template_governance().template_document_id) {
        score += 8;
    }
    if (descriptor.document_role == candidate.role()) {
        score += 4;
    }
    if (descriptor.unit == candidate.unit()) {
        score += 4;
    }
    if (descriptor.template_bound == candidate.is_template_bound()) {
        score += 4;
    }
    score += score_descriptor_revision(descriptor.revision, candidate.version(), 12);
    score += score_document_governance_state(descriptor, candidate);
    if (descriptor.page_count > 0 && descriptor.page_count == candidate.page_count()) {
        score += 2;
    }
    if (descriptor.artboard_count > 0 && descriptor.artboard_count == candidate.artboard_count()) {
        score += 2;
    }
    if (descriptor.project_bound == candidate.lifecycle_route().project.is_valid()) {
        score += 1;
    }
    if (descriptor.timeline_bound == candidate.lifecycle_route().timeline.is_valid()) {
        score += 1;
    }
    if (descriptor.history_bound == candidate.lifecycle_route().history.is_valid()) {
        score += 1;
    }
    if (descriptor.delivery_bound == candidate.lifecycle_route().delivery.is_valid()) {
        score += 1;
    }

    score += surface_descriptor_score;
    score += score_workspace_restore_descriptor(descriptor, candidate);
    return score;
}

std::vector<std::shared_ptr<PublicationDocument>> collect_connected_document_descriptor_candidates(
    PublicationProjectDatabase& database,
    PublicationDocumentId document_id,
    const PublicationDocumentWorkspaceDescriptor& descriptor) {
    std::unordered_set<StableId, StableIdHash> seen_document_ids;
    std::vector<std::shared_ptr<PublicationDocument>> candidates;

    const auto consider_candidate = [&](const std::shared_ptr<PublicationDocument>& candidate) {
        if (!candidate || !seen_document_ids.insert(candidate->id().raw()).second) {
            return;
        }
        candidates.push_back(candidate);
    };
    const auto consider_owner_candidate = [&](StableId object_id) {
        if (object_id.is_nil()) {
            return;
        }
        consider_candidate(database.find_owner_document(object_id));
    };
    const auto consider_template_source_candidates = [&](StableId template_source_id) {
        if (template_source_id.is_nil()) {
            return;
        }
        for (const auto& candidate_id : database.documents_for_template_source(template_source_id)) {
            consider_candidate(database.find_document(candidate_id));
        }
    };
    const auto consider_related_documents =
        [&](const std::vector<PublicationDocumentId>& candidate_ids) {
            for (const auto& candidate_id : candidate_ids) {
                consider_candidate(database.find_document(candidate_id));
            }
        };

    consider_candidate(find_connected_document(database, document_id));

    if (!descriptor.workspace_id.is_nil()) {
        consider_candidate(database.find_owner_document(descriptor.workspace_id.raw()));
    }
    consider_owner_candidate(descriptor.active_surface_id);
    for (const auto& page : descriptor.pages) {
        consider_owner_candidate(page.page_id.raw());
    }
    for (const auto& artboard : descriptor.artboards) {
        consider_owner_candidate(artboard.artboard_id.raw());
        consider_owner_candidate(artboard.linked_page_id);
    }
    for (const auto& surface : descriptor.open_surfaces) {
        consider_owner_candidate(surface.surface_id);
    }

    if (!descriptor.project_id.is_nil()) {
        auto project_documents = database.documents_for_project(descriptor.project_id);
        if (project_documents.ok()) {
            consider_related_documents(project_documents.value());
        }
    }
    consider_related_documents(database.documents_for_history_anchor(descriptor.workspace_history_id));
    consider_related_documents(database.documents_for_delivery_anchor(descriptor.workspace_delivery_id));
    consider_template_source_candidates(descriptor.template_document_id);
    consider_template_source_candidates(descriptor.template_workspace_id);
    for (const auto& page : descriptor.pages) {
        consider_template_source_candidates(page.template_source_id);
    }
    for (const auto& artboard : descriptor.artboards) {
        consider_template_source_candidates(artboard.template_source_id);
    }

    return candidates;
}

std::shared_ptr<PublicationDocument> find_connected_document_by_descriptor(
    PublicationProjectDatabase& database,
    PublicationDocumentId document_id,
    const PublicationDocumentWorkspaceDescriptor* descriptor) {
    if (descriptor == nullptr) {
        return find_connected_document(database, document_id);
    }

    const auto select_best_candidate =
        [&](DescriptorMatchMode match_mode) -> std::shared_ptr<PublicationDocument> {
        std::shared_ptr<PublicationDocument> best_candidate;
        int best_score = -1;
        for (const auto& candidate :
             collect_connected_document_descriptor_candidates(database, document_id, *descriptor)) {
            const int score =
                score_document_restore_descriptor(*descriptor, *candidate, match_mode);
            if (score < 0) {
                continue;
            }

            if (!best_candidate || score > best_score) {
                best_candidate = candidate;
                best_score = score;
            }
        }

        return best_candidate;
    };

    if (auto strict_candidate = select_best_candidate(DescriptorMatchMode::Strict)) {
        return strict_candidate;
    }
    if (can_relax_template_binding_descriptor(*descriptor)) {
        return select_best_candidate(DescriptorMatchMode::AllowStaleTemplateBindingIds);
    }
    return nullptr;
}

bool matches_document_restore_descriptor(const PublicationDocumentWorkspaceDescriptor& descriptor,
                                         const PublicationDocument& candidate,
                                         DescriptorMatchMode match_mode) {
    const auto workspace = candidate.workspace();
    const bool active_surface_matches = matches_restore_active_surface(descriptor, candidate);
    const bool open_surface_matches = matches_restore_open_surfaces(descriptor, candidate);
    const bool governance_state_matches = matches_document_governance_state(descriptor, candidate);
    const bool workspace_contract_matches =
        matches_workspace_contract_semantics(descriptor, candidate);
    const bool measurement_semantics_match =
        matches_workspace_measurement_semantics(descriptor, candidate);
    const bool view_state_matches =
        matches_workspace_view_state_semantics(descriptor, candidate);
    const bool allow_stale_template_binding_ids =
        match_mode == DescriptorMatchMode::AllowStaleTemplateBindingIds;

    if (!descriptor.workspace_id.is_nil()) {
        if (!workspace) {
            return false;
        }
        if (descriptor.workspace_id != workspace->id()) {
            if (!descriptor.active_surface_valid || !active_surface_matches) {
                return false;
            }
        }
    }
    if (descriptor.page_count > 0 || descriptor.artboard_count > 0) {
        if (descriptor.page_count != candidate.page_count() ||
            descriptor.artboard_count != candidate.artboard_count()) {
            return false;
        }
    }
    if (!matches_document_surface_descriptors(descriptor, candidate, match_mode)) {
        return false;
    }
    if (!descriptor.active_surface_valid && !descriptor.workspace_id.is_nil() && !workspace) {
        return false;
    }
    if (!descriptor.active_surface_valid && descriptor.active_surface_id.is_nil()) {
        // No active-surface identity was captured; rely on the exact workspace id / top-level fields.
    } else if (!active_surface_matches) {
        return false;
    }
    if (!open_surface_matches) {
        return false;
    }
    if (!governance_state_matches) {
        return false;
    }
    if (!workspace_contract_matches) {
        return false;
    }
    if (!measurement_semantics_match) {
        return false;
    }
    if (!view_state_matches) {
        return false;
    }

    if (!descriptor.project_id.is_nil() && descriptor.project_id != candidate.project_id()) {
        return false;
    }
    if (!descriptor.template_document_id.is_nil() &&
        descriptor.template_document_id != candidate.template_governance().template_document_id) {
        if (!allow_stale_template_binding_ids || !descriptor.template_bound ||
            !candidate.is_template_bound()) {
            return false;
        }
    }
    if (!descriptor.template_workspace_id.is_nil()) {
        const bool exact_workspace_template_match =
            workspace && descriptor.template_workspace_id == workspace->template_source_id();
        if (!exact_workspace_template_match) {
            const bool relaxed_workspace_template_match =
                allow_stale_template_binding_ids && descriptor.template_bound &&
                candidate.is_template_bound() && workspace && workspace->template_managed();
            if (!relaxed_workspace_template_match) {
                return false;
            }
        }
    }
    if (descriptor.document_role != candidate.role()) {
        return false;
    }
    if (descriptor.unit != candidate.unit()) {
        return false;
    }
    if (descriptor.template_bound != candidate.is_template_bound()) {
        return false;
    }
    return true;
}

Result<std::shared_ptr<PublicationDocument>> restore_document_from_paths(
    std::string_view primary_path,
    std::string_view recovery_path,
    bool prefer_recovery,
    PublicationDocumentId expected_document_id,
    const PublicationDocumentWorkspaceDescriptor* expected_descriptor) {
    const std::array<std::string_view, 2> candidates =
        prefer_recovery ? std::array<std::string_view, 2>{recovery_path, primary_path}
                        : std::array<std::string_view, 2>{primary_path, recovery_path};

    Status last_error =
        Status::not_found("publication workspace entry does not reference a readable document",
                          kPublicationWorkspaceBridgeDomain);
    for (std::string_view candidate : candidates) {
        if (trim_copy(candidate).empty()) {
            continue;
        }

        auto document = PublicationWorkspaceBridge::load_document(candidate);
        if (!document.ok()) {
            last_error = document.error();
            continue;
        }
        bool descriptor_matches = expected_descriptor == nullptr;
        if (expected_descriptor != nullptr) {
            descriptor_matches = matches_document_restore_descriptor(
                *expected_descriptor, *document.value(), DescriptorMatchMode::Strict);
            if (!descriptor_matches &&
                can_relax_template_binding_descriptor(*expected_descriptor)) {
                descriptor_matches = matches_document_restore_descriptor(
                    *expected_descriptor,
                    *document.value(),
                    DescriptorMatchMode::AllowStaleTemplateBindingIds);
            }
        }
        if (!expected_document_id.is_nil() && document.value()->id() != expected_document_id &&
            !descriptor_matches) {
            last_error =
                Status::failed_precondition("publication workspace entry document id mismatch",
                                            kPublicationWorkspaceBridgeDomain);
            continue;
        }
        if (!descriptor_matches) {
            last_error =
                Status::failed_precondition("publication workspace entry descriptor mismatch",
                                            kPublicationWorkspaceBridgeDomain);
            continue;
        }
        return document.value();
    }

    return last_error;
}

std::shared_ptr<PublicationDocument> find_connected_document(
    PublicationProjectDatabase& database,
    PublicationDocumentId document_id) {
    if (document_id.is_nil()) {
        return nullptr;
    }
    return database.find_document(document_id);
}

Result<void> connect_or_replace_document(PublicationProjectDatabase& database,
                                         const std::shared_ptr<PublicationDocument>& document) {
    if (!document) {
        return Status::invalid_argument("publication workspace bridge requires a document instance",
                                        kPublicationWorkspaceBridgeDomain);
    }

    if (const auto existing = database.find_document(document->id()); existing != nullptr) {
        if (existing == document) {
            HOLA_TRY(database.sync_document(document));
            return {};
        }
        HOLA_TRY(database.disconnect_document(document->id()));
    }

    HOLA_TRY(database.connect_document(document));
    return {};
}

void write_descriptor(JsonWriter& writer, const PublicationDocumentWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.write("document_id", typed_id_to_string(descriptor.document_id));
    writer.write("workspace_id", typed_id_to_string(descriptor.workspace_id));
    writer.write("project_id", typed_id_to_string(descriptor.project_id));
    writer.write("template_document_id", stable_id_to_string(descriptor.template_document_id));
    writer.write("template_workspace_id", stable_id_to_string(descriptor.template_workspace_id));
    writer.write("workspace_project_id", stable_id_to_string(descriptor.workspace_project_id));
    writer.write("workspace_timeline_id", stable_id_to_string(descriptor.workspace_timeline_id));
    writer.write("workspace_history_id", stable_id_to_string(descriptor.workspace_history_id));
    writer.write("workspace_delivery_id", stable_id_to_string(descriptor.workspace_delivery_id));
    writer.write("active_surface_kind", static_cast<i64>(descriptor.active_surface_kind));
    writer.write("active_surface_id", stable_id_to_string(descriptor.active_surface_id));
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.write("document_name", descriptor.document_name);
    writer.write("document_role", static_cast<i64>(descriptor.document_role));
    writer.write("workspace_mode", static_cast<i64>(descriptor.workspace_mode));
    writer.write("unit", static_cast<i64>(descriptor.unit));
    writer.write("approval_state", static_cast<i64>(descriptor.approval_state));
    writer.write("delivery_state", static_cast<i64>(descriptor.delivery_state));
    writer.write("active_page_number", descriptor.active_page_number);
    writer.write("active_page_section_index", descriptor.active_page_section_index);
    writer.write("active_artboard_order", descriptor.active_artboard_order);
    writer.key("pages");
    writer.begin_array();
    for (const auto& page : descriptor.pages) {
        write_page_descriptor(writer, page);
    }
    writer.end_array();
    writer.key("artboards");
    writer.begin_array();
    for (const auto& artboard : descriptor.artboards) {
        write_artboard_descriptor(writer, artboard);
    }
    writer.end_array();
    writer.key("open_surfaces");
    writer.begin_array();
    for (const auto& surface : descriptor.open_surfaces) {
        write_surface_identity(writer, surface);
    }
    writer.end_array();
    writer.key("rule_grids");
    writer.begin_array();
    for (const auto& rule_grid : descriptor.rule_grids) {
        write_rule_grid_spec(writer, rule_grid);
    }
    writer.end_array();
    writer.key("guides");
    writer.begin_array();
    for (const auto& guide : descriptor.guides) {
        write_layout_guide(writer, guide);
    }
    writer.end_array();
    writer.key("baseline_grid");
    write_baseline_grid_spec(writer, descriptor.baseline_grid);
    writer.write("workspace_approval_state", static_cast<i64>(descriptor.workspace_approval_state));
    writer.write("workspace_delivery_state", static_cast<i64>(descriptor.workspace_delivery_state));
    writer.write("workspace_measurement_captured", descriptor.workspace_measurement_captured);
    writer.write("workspace_view_state_captured", descriptor.workspace_view_state_captured);
    writer.write("zoom", format_f32(descriptor.zoom));
    writer.key("scroll");
    write_vec2(writer, descriptor.scroll);
    writer.key("canvas_origin");
    write_vec2(writer, descriptor.canvas_origin);
    writer.write("page_count", descriptor.page_count);
    writer.write("artboard_count", descriptor.artboard_count);
    writer.write("open_surface_count", descriptor.open_surface_count);
    writer.write("revision", descriptor.revision);
    writer.write("created_at_us", descriptor.created_at_us);
    writer.write("modified_at_us", descriptor.modified_at_us);
    writer.write("show_pages", descriptor.show_pages);
    writer.write("show_artboards", descriptor.show_artboards);
    writer.write("show_bleed", descriptor.show_bleed);
    writer.write("show_safe_area", descriptor.show_safe_area);
    writer.write("show_rulers", descriptor.show_rulers);
    writer.write("show_guides", descriptor.show_guides);
    writer.write("snap_to_grid", descriptor.snap_to_grid);
    writer.write("isolate_active_surface", descriptor.isolate_active_surface);
    writer.write("active_surface_valid", descriptor.active_surface_valid);
    writer.write("template_bound", descriptor.template_bound);
    writer.write("workspace_project_bound", descriptor.workspace_project_bound);
    writer.write("workspace_timeline_bound", descriptor.workspace_timeline_bound);
    writer.write("workspace_history_bound", descriptor.workspace_history_bound);
    writer.write("workspace_delivery_bound", descriptor.workspace_delivery_bound);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("write_primary_copy", descriptor.write_primary_copy);
    writer.write("write_recovery_copy", descriptor.write_recovery_copy);
    writer.write("project_bound", descriptor.project_bound);
    writer.write("timeline_bound", descriptor.timeline_bound);
    writer.write("history_bound", descriptor.history_bound);
    writer.write("delivery_bound", descriptor.delivery_bound);
    writer.end_object();
}

Result<PublicationDocumentWorkspaceDescriptor> read_descriptor_body(JsonReader& reader) {
    PublicationDocumentWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("publication workspace descriptor: expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == Token::String) {
            auto parsed =
                parse_semantic_version(reader.string_value(), "publication workspace schema_version");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.schema_version = parsed.value();
        } else if (key == "document_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<PublicationDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.document_id = parsed.value();
        } else if (key == "workspace_id" && tok == Token::String) {
            auto parsed =
                parse_typed_id_or_nil<PublicationWorkspaceId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.workspace_id = parsed.value();
        } else if (key == "project_id" && tok == Token::String) {
            auto parsed = parse_typed_id_or_nil<ProjectId>(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.project_id = parsed.value();
        } else if (key == "template_document_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.template_document_id = parsed.value();
        } else if (key == "template_workspace_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.template_workspace_id = parsed.value();
        } else if (key == "workspace_project_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.workspace_project_id = parsed.value();
        } else if (key == "workspace_timeline_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.workspace_timeline_id = parsed.value();
        } else if (key == "workspace_history_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.workspace_history_id = parsed.value();
        } else if (key == "workspace_delivery_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.workspace_delivery_id = parsed.value();
        } else if (key == "active_surface_kind" && tok == Token::Number) {
            descriptor.active_surface_kind =
                static_cast<PublicationSurfaceKind>(reader.integer_value());
        } else if (key == "active_surface_id" && tok == Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.active_surface_id = parsed.value();
        } else if (key == "binding_key" && tok == Token::String) {
            descriptor.binding_key = reader.string_value();
        } else if (key == "display_name" && tok == Token::String) {
            descriptor.display_name = reader.string_value();
        } else if (key == "primary_path" && tok == Token::String) {
            descriptor.primary_path =
                normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "recovery_path" && tok == Token::String) {
            descriptor.recovery_path =
                normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "module" && tok == Token::String) {
            descriptor.module = reader.string_value();
        } else if (key == "surface" && tok == Token::String) {
            descriptor.surface = reader.string_value();
        } else if (key == "kind" && tok == Token::String) {
            descriptor.kind = reader.string_value();
        } else if (key == "actor" && tok == Token::String) {
            descriptor.actor = normalize_actor(std::string(reader.string_value()));
        } else if (key == "document_name" && tok == Token::String) {
            descriptor.document_name = reader.string_value();
        } else if (key == "document_role" && tok == Token::Number) {
            descriptor.document_role =
                static_cast<PublicationDocumentRole>(reader.integer_value());
        } else if (key == "workspace_mode" && tok == Token::Number) {
            descriptor.workspace_mode =
                static_cast<PublicationWorkspaceMode>(reader.integer_value());
        } else if (key == "unit" && tok == Token::Number) {
            descriptor.unit = static_cast<geo::LayoutUnit>(reader.integer_value());
        } else if (key == "approval_state" && tok == Token::Number) {
            descriptor.approval_state =
                static_cast<effects::ApprovalState>(reader.integer_value());
        } else if (key == "delivery_state" && tok == Token::Number) {
            descriptor.delivery_state =
                static_cast<PublicationDeliveryState>(reader.integer_value());
        } else if (key == "active_page_number" && tok == Token::Number) {
            descriptor.active_page_number = reader.integer_value();
        } else if (key == "active_page_section_index" && tok == Token::Number) {
            descriptor.active_page_section_index = reader.integer_value();
        } else if (key == "active_artboard_order" && tok == Token::Number) {
            descriptor.active_artboard_order = reader.integer_value();
        } else if (key == "pages") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("publication workspace descriptor pages: expected array",
                                           kPublicationWorkspaceBridgeDomain);
            }
            while (true) {
                tok = reader.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "publication workspace descriptor pages: expected object",
                        kPublicationWorkspaceBridgeDomain);
                }
                auto page = read_page_descriptor_body(reader,
                                                      "publication workspace descriptor pages");
                if (!page.ok()) {
                    return page.error();
                }
                descriptor.pages.push_back(page.value());
            }
        } else if (key == "artboards") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error(
                    "publication workspace descriptor artboards: expected array",
                    kPublicationWorkspaceBridgeDomain);
            }
            while (true) {
                tok = reader.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "publication workspace descriptor artboards: expected object",
                        kPublicationWorkspaceBridgeDomain);
                }
                auto artboard =
                    read_artboard_descriptor_body(reader,
                                                  "publication workspace descriptor artboards");
                if (!artboard.ok()) {
                    return artboard.error();
                }
                descriptor.artboards.push_back(artboard.value());
            }
        } else if (key == "open_surfaces") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("publication workspace descriptor open_surfaces: expected array",
                                           kPublicationWorkspaceBridgeDomain);
            }
            while (true) {
                tok = reader.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "publication workspace descriptor open_surfaces: expected object",
                        kPublicationWorkspaceBridgeDomain);
                }
                auto surface = read_surface_identity_body(
                    reader,
                    "publication workspace descriptor open_surfaces");
                if (!surface.ok()) {
                    return surface.error();
                }
                descriptor.open_surfaces.push_back(surface.value());
            }
        } else if (key == "rule_grids") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("publication workspace descriptor rule_grids: expected array",
                                           kPublicationWorkspaceBridgeDomain);
            }
            while (true) {
                tok = reader.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "publication workspace descriptor rule_grids: expected object",
                        kPublicationWorkspaceBridgeDomain);
                }
                auto rule_grid = read_rule_grid_spec_body(
                    reader,
                    "publication workspace descriptor rule_grids");
                if (!rule_grid.ok()) {
                    return rule_grid.error();
                }
                descriptor.rule_grids.push_back(rule_grid.value());
            }
        } else if (key == "guides") {
            if (tok != Token::ArrayBegin) {
                return Status::parse_error("publication workspace descriptor guides: expected array",
                                           kPublicationWorkspaceBridgeDomain);
            }
            while (true) {
                tok = reader.next();
                if (tok == Token::ArrayEnd) {
                    break;
                }
                if (tok != Token::ObjectBegin) {
                    return Status::parse_error(
                        "publication workspace descriptor guides: expected object",
                        kPublicationWorkspaceBridgeDomain);
                }
                auto guide = read_layout_guide_body(reader,
                                                    "publication workspace descriptor guides");
                if (!guide.ok()) {
                    return guide.error();
                }
                descriptor.guides.push_back(guide.value());
            }
        } else if (key == "baseline_grid") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(
                    "publication workspace descriptor baseline_grid: expected object",
                    kPublicationWorkspaceBridgeDomain);
            }
            auto baseline_grid =
                read_baseline_grid_spec_body(reader,
                                             "publication workspace descriptor baseline_grid");
            if (!baseline_grid.ok()) {
                return baseline_grid.error();
            }
            descriptor.baseline_grid = baseline_grid.value();
        } else if (key == "workspace_approval_state" && tok == Token::Number) {
            descriptor.workspace_approval_state =
                static_cast<effects::ApprovalState>(reader.integer_value());
        } else if (key == "workspace_delivery_state" && tok == Token::Number) {
            descriptor.workspace_delivery_state =
                static_cast<PublicationDeliveryState>(reader.integer_value());
        } else if (key == "workspace_measurement_captured" && tok == Token::Bool) {
            descriptor.workspace_measurement_captured = reader.bool_value();
        } else if (key == "workspace_view_state_captured" && tok == Token::Bool) {
            descriptor.workspace_view_state_captured = reader.bool_value();
        } else if (key == "zoom") {
            auto parsed = parse_f32_token(reader, tok, "publication workspace descriptor.zoom");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.zoom = parsed.value();
        } else if (key == "scroll") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error("publication workspace descriptor scroll: expected object",
                                           kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_vec2_body(reader, "publication workspace descriptor.scroll");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.scroll = parsed.value();
        } else if (key == "canvas_origin") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(
                    "publication workspace descriptor canvas_origin: expected object",
                    kPublicationWorkspaceBridgeDomain);
            }
            auto parsed =
                read_vec2_body(reader, "publication workspace descriptor.canvas_origin");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.canvas_origin = parsed.value();
        } else if (key == "page_count" && tok == Token::Number) {
            descriptor.page_count = reader.integer_value();
        } else if (key == "artboard_count" && tok == Token::Number) {
            descriptor.artboard_count = reader.integer_value();
        } else if (key == "open_surface_count" && tok == Token::Number) {
            descriptor.open_surface_count = reader.integer_value();
        } else if (key == "revision" && tok == Token::Number) {
            descriptor.revision = reader.integer_value();
        } else if (key == "created_at_us" && tok == Token::Number) {
            descriptor.created_at_us = reader.integer_value();
        } else if (key == "modified_at_us" && tok == Token::Number) {
            descriptor.modified_at_us = reader.integer_value();
        } else if (key == "show_pages" && tok == Token::Bool) {
            descriptor.show_pages = reader.bool_value();
        } else if (key == "show_artboards" && tok == Token::Bool) {
            descriptor.show_artboards = reader.bool_value();
        } else if (key == "show_bleed" && tok == Token::Bool) {
            descriptor.show_bleed = reader.bool_value();
        } else if (key == "show_safe_area" && tok == Token::Bool) {
            descriptor.show_safe_area = reader.bool_value();
        } else if (key == "show_rulers" && tok == Token::Bool) {
            descriptor.show_rulers = reader.bool_value();
        } else if (key == "show_guides" && tok == Token::Bool) {
            descriptor.show_guides = reader.bool_value();
        } else if (key == "snap_to_grid" && tok == Token::Bool) {
            descriptor.snap_to_grid = reader.bool_value();
        } else if (key == "isolate_active_surface" && tok == Token::Bool) {
            descriptor.isolate_active_surface = reader.bool_value();
        } else if (key == "active_surface_valid" && tok == Token::Bool) {
            descriptor.active_surface_valid = reader.bool_value();
        } else if (key == "template_bound" && tok == Token::Bool) {
            descriptor.template_bound = reader.bool_value();
        } else if (key == "workspace_project_bound" && tok == Token::Bool) {
            descriptor.workspace_project_bound = reader.bool_value();
        } else if (key == "workspace_timeline_bound" && tok == Token::Bool) {
            descriptor.workspace_timeline_bound = reader.bool_value();
        } else if (key == "workspace_history_bound" && tok == Token::Bool) {
            descriptor.workspace_history_bound = reader.bool_value();
        } else if (key == "workspace_delivery_bound" && tok == Token::Bool) {
            descriptor.workspace_delivery_bound = reader.bool_value();
        } else if (key == "modified" && tok == Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && tok == Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "write_primary_copy" && tok == Token::Bool) {
            descriptor.write_primary_copy = reader.bool_value();
        } else if (key == "write_recovery_copy" && tok == Token::Bool) {
            descriptor.write_recovery_copy = reader.bool_value();
        } else if (key == "project_bound" && tok == Token::Bool) {
            descriptor.project_bound = reader.bool_value();
        } else if (key == "timeline_bound" && tok == Token::Bool) {
            descriptor.timeline_bound = reader.bool_value();
        } else if (key == "history_bound" && tok == Token::Bool) {
            descriptor.history_bound = reader.bool_value();
        } else if (key == "delivery_bound" && tok == Token::Bool) {
            descriptor.delivery_bound = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    descriptor.binding_key = trim_copy(descriptor.binding_key);
    descriptor.display_name = trim_copy(descriptor.display_name);
    descriptor.primary_path = normalize_optional_path(std::move(descriptor.primary_path));
    descriptor.recovery_path = normalize_optional_path(std::move(descriptor.recovery_path));
    descriptor.module = trim_copy(descriptor.module);
    descriptor.surface = trim_copy(descriptor.surface);
    descriptor.kind = trim_copy(descriptor.kind);
    descriptor.actor = normalize_actor(std::move(descriptor.actor));
    if (descriptor.module.empty()) {
        descriptor.module = "text";
    }
    if (descriptor.surface.empty()) {
        descriptor.surface = "hola.text.publication_document";
    }
    if (descriptor.kind.empty()) {
        descriptor.kind = "publication_document";
    }
    if (descriptor.page_count <= 0 && !descriptor.pages.empty()) {
        descriptor.page_count = static_cast<i64>(descriptor.pages.size());
    }
    if (descriptor.artboard_count <= 0 && !descriptor.artboards.empty()) {
        descriptor.artboard_count = static_cast<i64>(descriptor.artboards.size());
    }
    return descriptor;
}

void write_surface_descriptor(JsonWriter& writer,
                              const PublicationSurfaceWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.key("surface_identity");
    write_surface_identity(writer, descriptor.surface_identity);
    writer.key("document");
    write_descriptor(writer, descriptor.document);
    writer.write("revision", descriptor.revision);
    writer.write("created_at_us", descriptor.created_at_us);
    writer.write("modified_at_us", descriptor.modified_at_us);
    writer.write("workspace_surface_open", descriptor.workspace_surface_open);
    writer.write("workspace_surface_active", descriptor.workspace_surface_active);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("write_primary_copy", descriptor.write_primary_copy);
    writer.write("write_recovery_copy", descriptor.write_recovery_copy);
    writer.end_object();
}

Result<PublicationSurfaceWorkspaceDescriptor> read_surface_descriptor_body(JsonReader& reader) {
    PublicationSurfaceWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == Token::ObjectEnd) {
            break;
        }
        if (tok != Token::Key) {
            return Status::parse_error("publication surface workspace descriptor: expected key",
                                       kPublicationWorkspaceBridgeDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(),
                                                 "publication surface workspace schema_version");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.schema_version = parsed.value();
        } else if (key == "binding_key" && tok == Token::String) {
            descriptor.binding_key = reader.string_value();
        } else if (key == "display_name" && tok == Token::String) {
            descriptor.display_name = reader.string_value();
        } else if (key == "primary_path" && tok == Token::String) {
            descriptor.primary_path = normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "recovery_path" && tok == Token::String) {
            descriptor.recovery_path = normalize_optional_path(std::string(reader.string_value()));
        } else if (key == "module" && tok == Token::String) {
            descriptor.module = reader.string_value();
        } else if (key == "surface" && tok == Token::String) {
            descriptor.surface = reader.string_value();
        } else if (key == "kind" && tok == Token::String) {
            descriptor.kind = reader.string_value();
        } else if (key == "actor" && tok == Token::String) {
            descriptor.actor = normalize_actor(std::string(reader.string_value()));
        } else if (key == "surface_identity") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(
                    "publication surface workspace descriptor surface_identity: expected object",
                    kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_surface_identity_body(
                reader,
                "publication surface workspace descriptor surface_identity");
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.surface_identity = parsed.value();
        } else if (key == "document") {
            if (tok != Token::ObjectBegin) {
                return Status::parse_error(
                    "publication surface workspace descriptor document: expected object",
                    kPublicationWorkspaceBridgeDomain);
            }
            auto parsed = read_descriptor_body(reader);
            if (!parsed.ok()) {
                return parsed.error();
            }
            descriptor.document = parsed.value();
        } else if (key == "revision" && tok == Token::Number) {
            descriptor.revision = reader.integer_value();
        } else if (key == "created_at_us" && tok == Token::Number) {
            descriptor.created_at_us = reader.integer_value();
        } else if (key == "modified_at_us" && tok == Token::Number) {
            descriptor.modified_at_us = reader.integer_value();
        } else if (key == "workspace_surface_open" && tok == Token::Bool) {
            descriptor.workspace_surface_open = reader.bool_value();
        } else if (key == "workspace_surface_active" && tok == Token::Bool) {
            descriptor.workspace_surface_active = reader.bool_value();
        } else if (key == "modified" && tok == Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && tok == Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "write_primary_copy" && tok == Token::Bool) {
            descriptor.write_primary_copy = reader.bool_value();
        } else if (key == "write_recovery_copy" && tok == Token::Bool) {
            descriptor.write_recovery_copy = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    descriptor.binding_key = trim_copy(descriptor.binding_key);
    descriptor.display_name = trim_copy(descriptor.display_name);
    descriptor.primary_path = normalize_optional_path(std::move(descriptor.primary_path));
    descriptor.recovery_path = normalize_optional_path(std::move(descriptor.recovery_path));
    descriptor.module = trim_copy(descriptor.module);
    descriptor.surface = trim_copy(descriptor.surface);
    descriptor.kind = trim_copy(descriptor.kind);
    descriptor.actor = normalize_actor(std::move(descriptor.actor));
    if (descriptor.module.empty()) {
        descriptor.module = "text";
    }
    if (descriptor.surface.empty()) {
        descriptor.surface = "hola.text.publication_surface";
    }
    if (descriptor.kind.empty()) {
        descriptor.kind = "publication_surface";
    }
    if (descriptor.display_name.empty()) {
        descriptor.display_name = descriptor.binding_key;
    }
    return descriptor;
}

ParsedSurfaceWorkspaceEntry parse_surface_workspace_entry(const core::SessionWorkspaceEntry& entry) {
    ParsedSurfaceWorkspaceEntry parsed;
    parsed.options.binding_key = entry.binding_key;
    parsed.options.display_name = entry.display_name;
    parsed.options.primary_path = entry.primary_path;
    parsed.options.recovery_path = entry.recovery_path;
    parsed.options.module = entry.module;
    parsed.options.surface = entry.surface;
    parsed.options.kind = entry.kind;
    parsed.options.modified = entry.modified;
    parsed.options.restore_on_launch = entry.restore_on_launch;

    if (!entry.metadata_json.empty()) {
        auto descriptor =
            PublicationWorkspaceBridge::deserialize_surface_descriptor_json(entry.metadata_json);
        if (descriptor.ok()) {
            parsed.descriptor = descriptor.value();
            parsed.options.actor = descriptor.value().actor;
            parsed.options.write_primary_copy = descriptor.value().write_primary_copy;
            parsed.options.write_recovery_copy = descriptor.value().write_recovery_copy;
            if (parsed.options.binding_key.empty()) {
                parsed.options.binding_key = descriptor.value().binding_key;
            }
            if (parsed.options.display_name.empty()) {
                parsed.options.display_name = descriptor.value().display_name;
            }
            if (parsed.options.primary_path.empty()) {
                parsed.options.primary_path = descriptor.value().primary_path;
            }
            if (parsed.options.recovery_path.empty()) {
                parsed.options.recovery_path = descriptor.value().recovery_path;
            }
            if (parsed.options.module.empty()) {
                parsed.options.module = descriptor.value().module;
            }
            if (parsed.options.surface.empty()) {
                parsed.options.surface = descriptor.value().surface;
            }
            if (parsed.options.kind.empty()) {
                parsed.options.kind = descriptor.value().kind;
            }
            parsed.document_id = descriptor.value().document.document_id;
        }
    }

    parsed.options = normalize_surface_binding_options(std::move(parsed.options));
    return parsed;
}

const PublicationPageWorkspaceDescriptor* expected_page_surface_descriptor(
    const PublicationSurfaceWorkspaceDescriptor& descriptor) {
    if (descriptor.surface_identity.kind != PublicationSurfaceKind::Page) {
        return nullptr;
    }

    for (const auto& page : descriptor.document.pages) {
        if (!descriptor.surface_identity.surface_id.is_nil() &&
            page.page_id == PublicationPageId(descriptor.surface_identity.surface_id)) {
            return &page;
        }
        if (descriptor.surface_identity.page_number > 0 &&
            page.page_number == descriptor.surface_identity.page_number &&
            page.section_index == descriptor.surface_identity.page_section_index) {
            return &page;
        }
    }

    return descriptor.document.pages.size() == 1 ? &descriptor.document.pages.front() : nullptr;
}

const PublicationArtboardWorkspaceDescriptor* expected_artboard_surface_descriptor(
    const PublicationSurfaceWorkspaceDescriptor& descriptor) {
    if (descriptor.surface_identity.kind != PublicationSurfaceKind::Artboard) {
        return nullptr;
    }

    for (const auto& artboard : descriptor.document.artboards) {
        if (!descriptor.surface_identity.surface_id.is_nil() &&
            artboard.artboard_id == PublicationArtboardId(descriptor.surface_identity.surface_id)) {
            return &artboard;
        }
        if (descriptor.surface_identity.artboard_order >= 0 &&
            artboard.order == descriptor.surface_identity.artboard_order) {
            return &artboard;
        }
    }

    return descriptor.document.artboards.size() == 1
        ? &descriptor.document.artboards.front()
        : nullptr;
}

Result<PublicationSurfaceRef> resolve_surface_from_descriptor(
    const PublicationSurfaceWorkspaceDescriptor& descriptor,
    const PublicationDocument& document) {
    switch (descriptor.surface_identity.kind) {
    case PublicationSurfaceKind::Page: {
        if (!descriptor.surface_identity.surface_id.is_nil()) {
            if (const auto page =
                    document.find_page(PublicationPageId(descriptor.surface_identity.surface_id));
                page != nullptr) {
                return PublicationSurfaceRef::from_page(page->id());
            }
        }

        const auto* expected = expected_page_surface_descriptor(descriptor);
        if (expected != nullptr) {
            auto select = [&](DescriptorMatchMode match_mode)
                -> std::shared_ptr<PublicationPage> {
                std::shared_ptr<PublicationPage> best_page;
                int best_score = -1;
                for (const auto& page : document.pages()) {
                    if (!page || !matches_page_descriptor(*expected, *page, match_mode)) {
                        continue;
                    }
                    int score = score_page_descriptor(*expected, *page, match_mode);
                    if (matches_surface_identity(descriptor.surface_identity,
                                                 PublicationSurfaceRef::from_page(page->id()),
                                                 document)) {
                        score += 8;
                    }
                    if (!best_page || score > best_score) {
                        best_page = page;
                        best_score = score;
                    }
                }
                return best_page;
            };

            if (auto page = select(DescriptorMatchMode::Strict); page != nullptr) {
                return PublicationSurfaceRef::from_page(page->id());
            }
            if (auto page = select(DescriptorMatchMode::AllowStaleTemplateBindingIds);
                page != nullptr) {
                return PublicationSurfaceRef::from_page(page->id());
            }
        }

        if (descriptor.surface_identity.page_number > 0) {
            if (const auto page = document.find_page_by_number(
                    static_cast<i32>(descriptor.surface_identity.page_number),
                    descriptor.surface_identity.page_section_index >= 0
                        ? static_cast<i32>(descriptor.surface_identity.page_section_index)
                        : -1);
                page != nullptr) {
                return PublicationSurfaceRef::from_page(page->id());
            }
        }

        return Status::not_found("publication surface workspace page could not be resolved",
                                 kPublicationWorkspaceBridgeDomain);
    }
    case PublicationSurfaceKind::Artboard: {
        if (!descriptor.surface_identity.surface_id.is_nil()) {
            if (const auto artboard = document.find_artboard(
                    PublicationArtboardId(descriptor.surface_identity.surface_id));
                artboard != nullptr) {
                return PublicationSurfaceRef::from_artboard(artboard->id());
            }
        }

        const auto* expected = expected_artboard_surface_descriptor(descriptor);
        if (expected != nullptr) {
            auto select = [&](DescriptorMatchMode match_mode)
                -> std::shared_ptr<PublicationArtboard> {
                std::shared_ptr<PublicationArtboard> best_artboard;
                int best_score = -1;
                for (const auto& artboard : document.artboards()) {
                    if (!artboard ||
                        !matches_artboard_descriptor(*expected, document, *artboard, match_mode)) {
                        continue;
                    }
                    int score =
                        score_artboard_descriptor(*expected, document, *artboard, match_mode);
                    if (matches_surface_identity(descriptor.surface_identity,
                                                 PublicationSurfaceRef::from_artboard(
                                                     artboard->id()),
                                                 document)) {
                        score += 8;
                    }
                    if (!best_artboard || score > best_score) {
                        best_artboard = artboard;
                        best_score = score;
                    }
                }
                return best_artboard;
            };

            if (auto artboard = select(DescriptorMatchMode::Strict); artboard != nullptr) {
                return PublicationSurfaceRef::from_artboard(artboard->id());
            }
            if (auto artboard = select(DescriptorMatchMode::AllowStaleTemplateBindingIds);
                artboard != nullptr) {
                return PublicationSurfaceRef::from_artboard(artboard->id());
            }
        }

        if (descriptor.surface_identity.artboard_order >= 0) {
            if (const auto artboard = document.find_artboard_by_order(
                    static_cast<i32>(descriptor.surface_identity.artboard_order));
                artboard != nullptr) {
                return PublicationSurfaceRef::from_artboard(artboard->id());
            }
        }

        return Status::not_found("publication surface workspace artboard could not be resolved",
                                 kPublicationWorkspaceBridgeDomain);
    }
    }
    return Status::invalid_argument("publication surface workspace surface kind is invalid",
                                    kPublicationWorkspaceBridgeDomain);
}

struct ConnectedSurfaceRestoreCandidate {
    std::shared_ptr<PublicationDocument> document;
    PublicationSurfaceRef surface;
};

int score_surface_workspace_descriptor(const PublicationSurfaceWorkspaceDescriptor& descriptor,
                                       const PublicationDocument& document,
                                       PublicationSurfaceRef surface) {
    int score = 0;
    const auto workspace = document.workspace();
    if (workspace != nullptr) {
        if (descriptor.workspace_surface_open == workspace->is_surface_open(surface.id)) {
            score += 2;
        }
        if (descriptor.workspace_surface_active &&
            workspace->active_surface().kind == surface.kind &&
            workspace->active_surface().id == surface.id) {
            score += 4;
        } else if (!descriptor.workspace_surface_active &&
                   !(workspace->active_surface().kind == surface.kind &&
                     workspace->active_surface().id == surface.id)) {
            score += 4;
        }
    }

    switch (surface.kind) {
    case PublicationSurfaceKind::Page: {
        const auto page = document.find_page(PublicationPageId(surface.id));
        if (!page) {
            return -1;
        }
        score += score_descriptor_revision(descriptor.revision, page->version(), 16);
        return score;
    }
    case PublicationSurfaceKind::Artboard: {
        const auto artboard = document.find_artboard(PublicationArtboardId(surface.id));
        if (!artboard) {
            return -1;
        }
        score += score_descriptor_revision(descriptor.revision, artboard->version(), 16);
        return score;
    }
    }
    return -1;
}

std::optional<ConnectedSurfaceRestoreCandidate> find_connected_surface_by_descriptor(
    PublicationProjectDatabase& database,
    PublicationDocumentId document_id,
    const PublicationSurfaceWorkspaceDescriptor& descriptor) {
    const auto select_best_candidate =
        [&](DescriptorMatchMode match_mode) -> std::optional<ConnectedSurfaceRestoreCandidate> {
        std::optional<ConnectedSurfaceRestoreCandidate> best_candidate;
        int best_score = -1;
        for (const auto& candidate : collect_connected_document_descriptor_candidates(
                 database,
                 document_id,
                 descriptor.document)) {
            const int document_score =
                score_document_restore_descriptor(descriptor.document, *candidate, match_mode);
            if (document_score < 0) {
                continue;
            }

            auto surface = resolve_surface_from_descriptor(descriptor, *candidate);
            if (!surface.ok()) {
                continue;
            }

            const int surface_score =
                score_surface_workspace_descriptor(descriptor, *candidate, surface.value());
            if (surface_score < 0) {
                continue;
            }

            const int score = document_score + surface_score;
            if (!best_candidate.has_value() || score > best_score) {
                best_candidate =
                    ConnectedSurfaceRestoreCandidate{candidate, surface.value()};
                best_score = score;
            }
        }
        return best_candidate;
    };

    if (auto strict_candidate = select_best_candidate(DescriptorMatchMode::Strict);
        strict_candidate.has_value()) {
        return strict_candidate;
    }
    if (can_relax_template_binding_descriptor(descriptor.document)) {
        return select_best_candidate(DescriptorMatchMode::AllowStaleTemplateBindingIds);
    }
    return std::nullopt;
}

Result<void> focus_restored_surface(const std::shared_ptr<PublicationDocument>& document,
                                    PublicationSurfaceRef surface) {
    if (!document || !document->workspace()) {
        return Status::failed_precondition(
            "publication surface workspace requires the restored document workspace",
            kPublicationWorkspaceBridgeDomain);
    }
    HOLA_TRY(document->workspace()->open_surface(surface));
    HOLA_TRY(document->workspace()->set_active_surface(surface));
    return {};
}

} // namespace

Result<void> PublicationWorkspaceBridge::save_document(const PublicationDocument& document,
                                                       std::string_view path) {
    const std::string normalized_path = normalize_optional_path(std::string(path));
    if (normalized_path.empty()) {
        return Status::invalid_argument("publication workspace save path cannot be empty",
                                        kPublicationWorkspaceBridgeDomain);
    }

    auto json = document.serialize_json();
    if (!json.ok()) {
        return json.error();
    }
    HOLA_TRY(ensure_parent_directory(normalized_path));
    return io::write_text_file(normalized_path, json.value());
}

Result<std::shared_ptr<PublicationDocument>> PublicationWorkspaceBridge::load_document(
    std::string_view path) {
    const std::string normalized_path = normalize_optional_path(std::string(path));
    if (normalized_path.empty()) {
        return Status::invalid_argument("publication workspace load path cannot be empty",
                                        kPublicationWorkspaceBridgeDomain);
    }

    auto json = io::read_text_file(normalized_path);
    if (!json.ok()) {
        return json.error();
    }
    return PublicationDocument::deserialize_json(json.value());
}

Result<PublicationDocumentWorkspaceDescriptor> PublicationWorkspaceBridge::describe_document(
    const PublicationDocument& document,
    PublicationDocumentWorkspaceBindingOptions options) {
    HOLA_TRY(document.validate());
    options = normalize_binding_options(std::move(options));

    const auto workspace = document.workspace();
    if (!workspace) {
        return Status::failed_precondition(
            "publication workspace bridge requires a document workspace",
            kPublicationWorkspaceBridgeDomain);
    }

    if (options.binding_key.empty()) {
        options.binding_key = default_binding_key(document);
    }

    PublicationDocumentWorkspaceDescriptor descriptor;
    descriptor.document_id = document.id();
    descriptor.workspace_id = workspace->id();
    descriptor.project_id = document.project_id();
    descriptor.template_document_id = document.template_governance().template_document_id;
    descriptor.template_workspace_id = workspace->template_source_id();
    descriptor.workspace_project_id = anchor_object_id_if_valid(workspace->lifecycle_route().project);
    descriptor.workspace_timeline_id =
        anchor_object_id_if_valid(workspace->lifecycle_route().timeline);
    descriptor.workspace_history_id =
        anchor_object_id_if_valid(workspace->lifecycle_route().history);
    descriptor.workspace_delivery_id =
        anchor_object_id_if_valid(workspace->lifecycle_route().delivery);
    descriptor.schema_version = kPublicationWorkspaceBridgeSchemaVersion;
    descriptor.binding_key = options.binding_key;
    descriptor.display_name =
        options.display_name.empty() ? document.name() : options.display_name;
    if (descriptor.display_name.empty()) {
        descriptor.display_name = descriptor.binding_key;
    }
    descriptor.primary_path = options.primary_path;
    descriptor.recovery_path = options.recovery_path;
    descriptor.module = options.module;
    descriptor.surface = options.surface;
    descriptor.kind = options.kind;
    descriptor.actor = options.actor;
    descriptor.document_name = document.name();
    descriptor.document_role = document.role();
    descriptor.workspace_mode = workspace->mode();
    descriptor.unit = document.unit();
    descriptor.approval_state = document.approval_state();
    descriptor.delivery_state = document.delivery_state();
    descriptor.active_page_section_index = -1;
    descriptor.active_artboard_order = -1;
    if (workspace->active_surface().is_valid()) {
        const auto active_surface_identity =
            describe_surface_identity(document, workspace->active_surface());
        switch (workspace->active_surface().kind) {
        case PublicationSurfaceKind::Page:
            descriptor.active_page_number = active_surface_identity.page_number;
            descriptor.active_page_section_index = active_surface_identity.page_section_index;
            break;
        case PublicationSurfaceKind::Artboard:
            descriptor.active_artboard_order = active_surface_identity.artboard_order;
            break;
        }
    }
    descriptor.open_surfaces.reserve(workspace->open_surfaces().size());
    for (const auto& surface : workspace->open_surfaces()) {
        descriptor.open_surfaces.push_back(describe_surface_identity(document, surface));
    }
    descriptor.rule_grids = workspace->rule_grids();
    descriptor.guides = workspace->guides();
    descriptor.baseline_grid = workspace->baseline_grid();
    descriptor.workspace_approval_state = workspace->approval_state();
    descriptor.workspace_delivery_state = workspace->delivery_state();
    descriptor.workspace_measurement_captured = true;
    descriptor.zoom = workspace->zoom();
    descriptor.scroll = workspace->scroll();
    descriptor.canvas_origin = workspace->canvas_origin();
    descriptor.workspace_view_state_captured = true;
    descriptor.page_count = document.page_count();
    descriptor.artboard_count = document.artboard_count();
    descriptor.open_surface_count = static_cast<i64>(workspace->open_surfaces().size());
    descriptor.revision = static_cast<i64>(document.version());
    descriptor.created_at_us = document.created_at_us();
    descriptor.modified_at_us = document.modified_at_us();
    descriptor.show_pages = workspace->show_pages();
    descriptor.show_artboards = workspace->show_artboards();
    descriptor.show_bleed = workspace->show_bleed();
    descriptor.show_safe_area = workspace->show_safe_area();
    descriptor.show_rulers = workspace->show_rulers();
    descriptor.show_guides = workspace->show_guides();
    descriptor.snap_to_grid = workspace->snap_to_grid();
    descriptor.isolate_active_surface = workspace->isolate_active_surface();
    descriptor.active_surface_valid = workspace->active_surface().is_valid();
    descriptor.active_surface_kind = workspace->active_surface().kind;
    descriptor.active_surface_id = workspace->active_surface().id;
    descriptor.template_bound = document.is_template_bound();
    descriptor.workspace_project_bound = workspace->lifecycle_route().has_project_binding();
    descriptor.workspace_timeline_bound = workspace->lifecycle_route().has_timeline_binding();
    descriptor.workspace_history_bound = workspace->lifecycle_route().has_history_binding();
    descriptor.workspace_delivery_bound = workspace->lifecycle_route().has_delivery_binding();
    descriptor.pages.reserve(document.pages().size());
    for (const auto& page : document.pages()) {
        if (page != nullptr) {
            descriptor.pages.push_back(describe_page_descriptor(*page));
        }
    }
    descriptor.artboards.reserve(document.artboards().size());
    for (const auto& artboard : document.artboards()) {
        if (artboard != nullptr) {
            descriptor.artboards.push_back(describe_artboard_descriptor(document, *artboard));
        }
    }
    descriptor.modified = options.modified.value_or(false);
    descriptor.restore_on_launch = options.restore_on_launch.value_or(true);
    descriptor.write_primary_copy = options.write_primary_copy;
    descriptor.write_recovery_copy = options.write_recovery_copy;
    descriptor.project_bound = document.lifecycle_route().project.is_valid();
    descriptor.timeline_bound = document.lifecycle_route().timeline.is_valid();
    descriptor.history_bound = document.lifecycle_route().history.is_valid();
    descriptor.delivery_bound = document.lifecycle_route().delivery.is_valid();
    return descriptor;
}

Result<PublicationSurfaceWorkspaceDescriptor> PublicationWorkspaceBridge::describe_surface(
    const PublicationDocument& document,
    PublicationSurfaceRef surface,
    PublicationSurfaceWorkspaceBindingOptions options) {
    HOLA_TRY(document.validate());
    options = normalize_surface_binding_options(std::move(options));
    specialize_surface_binding_options(options, surface.kind);

    const auto surface_descriptor = document.surface_descriptor(surface);
    if (!surface_descriptor.ok()) {
        return surface_descriptor.error();
    }

    auto document_descriptor = describe_document(
        document,
        document_binding_options_from_surface_options(options));
    if (!document_descriptor.ok()) {
        return document_descriptor.error();
    }

    if (options.binding_key.empty()) {
        options.binding_key = default_surface_binding_key(document, surface);
    }

    PublicationSurfaceWorkspaceDescriptor descriptor;
    descriptor.document = std::move(document_descriptor.value());
    descriptor.surface_identity = describe_surface_identity(document, surface);
    descriptor.schema_version = kPublicationSurfaceWorkspaceBridgeSchemaVersion;
    descriptor.binding_key = options.binding_key;
    descriptor.display_name = options.display_name;
    if (descriptor.display_name.empty()) {
        descriptor.display_name = surface_descriptor.value().name;
    }
    if (descriptor.display_name.empty()) {
        descriptor.display_name = descriptor.binding_key;
    }
    descriptor.primary_path = options.primary_path;
    descriptor.recovery_path = options.recovery_path;
    descriptor.module = options.module;
    descriptor.surface = options.surface;
    descriptor.kind = options.kind;
    descriptor.actor = options.actor;
    descriptor.modified = options.modified.value_or(false);
    descriptor.restore_on_launch = options.restore_on_launch.value_or(true);
    descriptor.write_primary_copy = options.write_primary_copy;
    descriptor.write_recovery_copy = options.write_recovery_copy;

    const auto workspace = document.workspace();
    if (workspace != nullptr) {
        descriptor.workspace_surface_open = workspace->is_surface_open(surface.id);
        descriptor.workspace_surface_active =
            workspace->active_surface().kind == surface.kind &&
            workspace->active_surface().id == surface.id;
    }

    switch (surface.kind) {
    case PublicationSurfaceKind::Page: {
        const auto page = document.find_page(PublicationPageId(surface.id));
        if (!page) {
            return Status::not_found("publication surface workspace page could not be described",
                                     kPublicationWorkspaceBridgeDomain);
        }
        descriptor.revision = static_cast<i64>(page->version());
        descriptor.created_at_us = page->created_at_us();
        descriptor.modified_at_us = page->modified_at_us();
        break;
    }
    case PublicationSurfaceKind::Artboard: {
        const auto artboard = document.find_artboard(PublicationArtboardId(surface.id));
        if (!artboard) {
            return Status::not_found(
                "publication surface workspace artboard could not be described",
                kPublicationWorkspaceBridgeDomain);
        }
        descriptor.revision = static_cast<i64>(artboard->version());
        descriptor.created_at_us = artboard->created_at_us();
        descriptor.modified_at_us = artboard->modified_at_us();
        break;
    }
    }

    return descriptor;
}

Result<std::string> PublicationWorkspaceBridge::serialize_descriptor_json(
    const PublicationDocumentWorkspaceDescriptor& descriptor) {
    JsonWriter writer;
    write_descriptor(writer, descriptor);
    return writer.to_string();
}

Result<std::string> PublicationWorkspaceBridge::serialize_surface_descriptor_json(
    const PublicationSurfaceWorkspaceDescriptor& descriptor) {
    JsonWriter writer;
    write_surface_descriptor(writer, descriptor);
    return writer.to_string();
}

Result<PublicationDocumentWorkspaceDescriptor>
PublicationWorkspaceBridge::deserialize_descriptor_json(std::string_view json) {
    JsonReader reader(json);
    HOLA_TRY(expect_object_begin(reader, "publication workspace descriptor"));
    return read_descriptor_body(reader);
}

Result<PublicationSurfaceWorkspaceDescriptor>
PublicationWorkspaceBridge::deserialize_surface_descriptor_json(std::string_view json) {
    JsonReader reader(json);
    HOLA_TRY(expect_object_begin(reader, "publication surface workspace descriptor"));
    return read_surface_descriptor_body(reader);
}

Result<core::SessionWorkspaceEntry> PublicationWorkspaceBridge::make_workspace_entry(
    const PublicationDocument& document,
    PublicationDocumentWorkspaceBindingOptions options) {
    auto descriptor = describe_document(document, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    auto metadata_json = serialize_descriptor_json(descriptor.value());
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    core::SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.value().document_id.raw();
    entry.binding_key = descriptor.value().binding_key;
    entry.module = descriptor.value().module;
    entry.surface = descriptor.value().surface;
    entry.kind = descriptor.value().kind;
    entry.display_name = descriptor.value().display_name;
    entry.primary_path = descriptor.value().primary_path;
    entry.recovery_path = descriptor.value().recovery_path;
    entry.modified = descriptor.value().modified;
    entry.restore_on_launch = descriptor.value().restore_on_launch;
    entry.last_touched_at = descriptor.value().modified_at_us != 0
        ? descriptor.value().modified_at_us
        : workspace_now_us();
    entry.metadata_json = std::move(metadata_json.value());
    return entry;
}

Result<core::SessionWorkspaceEntry> PublicationWorkspaceBridge::make_surface_workspace_entry(
    const PublicationDocument& document,
    PublicationSurfaceRef surface,
    PublicationSurfaceWorkspaceBindingOptions options) {
    auto descriptor = describe_surface(document, surface, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    auto metadata_json = serialize_surface_descriptor_json(descriptor.value());
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    core::SessionWorkspaceEntry entry;
    entry.entry_id = descriptor.value().surface_identity.surface_id;
    entry.binding_key = descriptor.value().binding_key;
    entry.module = descriptor.value().module;
    entry.surface = descriptor.value().surface;
    entry.kind = descriptor.value().kind;
    entry.display_name = descriptor.value().display_name;
    entry.primary_path = descriptor.value().primary_path;
    entry.recovery_path = descriptor.value().recovery_path;
    entry.modified = descriptor.value().modified;
    entry.restore_on_launch = descriptor.value().restore_on_launch;
    entry.last_touched_at = descriptor.value().modified_at_us != 0
        ? descriptor.value().modified_at_us
        : workspace_now_us();
    entry.metadata_json = std::move(metadata_json.value());
    return entry;
}

PublicationDocumentWorkspaceBindingOptions PublicationWorkspaceBridge::restore_binding_options(
    const core::SessionWorkspaceEntry& entry) {
    return parse_workspace_entry(entry).options;
}

PublicationSurfaceWorkspaceBindingOptions PublicationWorkspaceBridge::restore_surface_binding_options(
    const core::SessionWorkspaceEntry& entry) {
    return parse_surface_workspace_entry(entry).options;
}

Result<void> PublicationWorkspaceBridge::persist_workspace(
    const PublicationDocument& document,
    PublicationDocumentWorkspaceBindingOptions options) {
    options = normalize_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (!write_primary && !write_recovery) {
        return Status::invalid_argument(
            "publication workspace persistence requires a primary or recovery path",
            kPublicationWorkspaceBridgeDomain);
    }

    if (write_primary) {
        HOLA_TRY(save_document(document, options.primary_path));
    }
    if (write_recovery && (!write_primary || options.recovery_path != options.primary_path)) {
        HOLA_TRY(save_document(document, options.recovery_path));
    }
    return {};
}

Result<void> PublicationWorkspaceBridge::persist_surface_workspace(
    const PublicationDocument& document,
    PublicationSurfaceRef surface,
    PublicationSurfaceWorkspaceBindingOptions options) {
    auto descriptor = describe_surface(document, surface, std::move(options));
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    PublicationDocumentWorkspaceBindingOptions document_options;
    document_options.primary_path = descriptor.value().primary_path;
    document_options.recovery_path = descriptor.value().recovery_path;
    document_options.write_primary_copy = descriptor.value().write_primary_copy;
    document_options.write_recovery_copy = descriptor.value().write_recovery_copy;
    return persist_workspace(document, std::move(document_options));
}

Result<void> PublicationWorkspaceBridge::sync_workspace(
    core::LifecycleKernel& lifecycle,
    const PublicationDocument& document,
    PublicationDocumentWorkspaceBindingOptions options) {
    options = normalize_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (write_primary || write_recovery) {
        HOLA_TRY(persist_workspace(document, options));
    }

    auto entry = make_workspace_entry(document, std::move(options));
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<void> PublicationWorkspaceBridge::sync_surface_workspace(
    core::LifecycleKernel& lifecycle,
    const PublicationDocument& document,
    PublicationSurfaceRef surface,
    PublicationSurfaceWorkspaceBindingOptions options) {
    options = normalize_surface_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (write_primary || write_recovery) {
        HOLA_TRY(persist_surface_workspace(document, surface, options));
    }

    auto entry = make_surface_workspace_entry(document, surface, std::move(options));
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<void> PublicationWorkspaceBridge::sync_connected_workspace(
    core::LifecycleKernel& lifecycle,
    PublicationProjectDatabase& database,
    const std::shared_ptr<PublicationDocument>& document,
    PublicationDocumentWorkspaceBindingOptions options) {
    if (!document) {
        return Status::invalid_argument("publication workspace bridge cannot sync a null document",
                                        kPublicationWorkspaceBridgeDomain);
    }

    options = normalize_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (write_primary || write_recovery) {
        HOLA_TRY(persist_workspace(*document, options));
    }

    HOLA_TRY(connect_or_replace_document(database, document));

    auto entry = make_workspace_entry(*document, std::move(options));
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<void> PublicationWorkspaceBridge::sync_connected_surface_workspace(
    core::LifecycleKernel& lifecycle,
    PublicationProjectDatabase& database,
    const std::shared_ptr<PublicationDocument>& document,
    PublicationSurfaceRef surface,
    PublicationSurfaceWorkspaceBindingOptions options) {
    if (!document) {
        return Status::invalid_argument(
            "publication surface workspace bridge cannot sync a null document",
            kPublicationWorkspaceBridgeDomain);
    }

    options = normalize_surface_binding_options(std::move(options));
    const bool write_primary = options.write_primary_copy && !options.primary_path.empty();
    const bool write_recovery = options.write_recovery_copy && !options.recovery_path.empty();
    if (write_primary || write_recovery) {
        HOLA_TRY(persist_surface_workspace(*document, surface, options));
    }

    HOLA_TRY(connect_or_replace_document(database, document));

    auto entry = make_surface_workspace_entry(*document, surface, std::move(options));
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle.upsert_workspace_entry(std::move(entry.value()));
}

Result<std::shared_ptr<PublicationDocument>> PublicationWorkspaceBridge::restore_document(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery) {
    const auto parsed = parse_workspace_entry(entry);
    return restore_document_from_paths(parsed.options.primary_path,
                                       parsed.options.recovery_path,
                                       prefer_recovery,
                                       parsed.document_id,
                                       parsed.descriptor.has_value() ? &parsed.descriptor.value()
                                                                     : nullptr);
}

Result<RestoredPublicationSurfaceWorkspace> PublicationWorkspaceBridge::restore_surface(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery) {
    const auto parsed = parse_surface_workspace_entry(entry);
    if (!parsed.descriptor.has_value()) {
        return Status::invalid_argument(
            "publication surface workspace restore requires a surface descriptor",
            kPublicationWorkspaceBridgeDomain);
    }

    auto restored = restore_document_from_paths(parsed.options.primary_path,
                                                parsed.options.recovery_path,
                                                prefer_recovery,
                                                parsed.document_id,
                                                &parsed.descriptor.value().document);
    if (!restored.ok()) {
        return restored.error();
    }

    auto surface = resolve_surface_from_descriptor(parsed.descriptor.value(), *restored.value());
    if (!surface.ok()) {
        return surface.error();
    }
    HOLA_TRY(focus_restored_surface(restored.value(), surface.value()));
    return RestoredPublicationSurfaceWorkspace{restored.value(), surface.value()};
}

Result<std::shared_ptr<PublicationDocument>> PublicationWorkspaceBridge::restore_connected_document(
    const core::SessionWorkspaceEntry& entry,
    PublicationProjectDatabase& database,
    bool prefer_recovery) {
    const auto parsed = parse_workspace_entry(entry);
    auto restored = restore_document_from_paths(parsed.options.primary_path,
                                                parsed.options.recovery_path,
                                                prefer_recovery,
                                                parsed.document_id,
                                                parsed.descriptor.has_value()
                                                    ? &parsed.descriptor.value()
                                                    : nullptr);
    if (!restored.ok()) {
        if (auto connected = find_connected_document_by_descriptor(
                database,
                parsed.document_id,
                parsed.descriptor.has_value() ? &parsed.descriptor.value() : nullptr);
            connected != nullptr) {
            return connected;
        }
        return restored.error();
    }

    if (!parsed.document_id.is_nil() &&
        parsed.document_id != restored.value()->id() &&
        database.contains(parsed.document_id)) {
        HOLA_TRY(database.disconnect_document(parsed.document_id));
    }

    HOLA_TRY(connect_or_replace_document(database, restored.value()));
    return restored.value();
}

Result<RestoredPublicationSurfaceWorkspace> PublicationWorkspaceBridge::restore_connected_surface(
    const core::SessionWorkspaceEntry& entry,
    PublicationProjectDatabase& database,
    bool prefer_recovery) {
    const auto parsed = parse_surface_workspace_entry(entry);
    if (!parsed.descriptor.has_value()) {
        return Status::invalid_argument(
            "publication connected surface restore requires a surface descriptor",
            kPublicationWorkspaceBridgeDomain);
    }

    auto restored = restore_document_from_paths(parsed.options.primary_path,
                                                parsed.options.recovery_path,
                                                prefer_recovery,
                                                parsed.document_id,
                                                &parsed.descriptor.value().document);
    if (!restored.ok()) {
        if (auto connected = find_connected_surface_by_descriptor(
                database,
                parsed.document_id,
                parsed.descriptor.value());
            connected.has_value()) {
            HOLA_TRY(focus_restored_surface(connected->document, connected->surface));
            return RestoredPublicationSurfaceWorkspace{connected->document, connected->surface};
        }
        return restored.error();
    }

    if (!parsed.document_id.is_nil() &&
        parsed.document_id != restored.value()->id() &&
        database.contains(parsed.document_id)) {
        HOLA_TRY(database.disconnect_document(parsed.document_id));
    }

    HOLA_TRY(connect_or_replace_document(database, restored.value()));
    auto surface = resolve_surface_from_descriptor(parsed.descriptor.value(), *restored.value());
    if (!surface.ok()) {
        return surface.error();
    }
    HOLA_TRY(focus_restored_surface(restored.value(), surface.value()));
    return RestoredPublicationSurfaceWorkspace{restored.value(), surface.value()};
}

} // namespace hola::text
