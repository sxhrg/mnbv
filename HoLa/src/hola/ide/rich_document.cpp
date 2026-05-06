// hola/ide/rich_document.cpp - rich document implementation
#include "hola/ide/rich_document.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace hola::ide {

namespace {

constexpr std::string_view kDomain = "ide.rich_document";

i64 current_time_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
}

u64 fnv1a64(std::string_view text) {
    constexpr u64 kOffset = 14695981039346656037ull;
    constexpr u64 kPrime = 1099511628211ull;
    u64 hash = kOffset;
    for (const unsigned char ch : text) {
        hash ^= ch;
        hash *= kPrime;
    }
    return hash;
}

std::string hex_u64(u64 value) {
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << value;
    return oss.str();
}

std::string escape_xml(std::string_view text) {
    std::string escaped;
    escaped.reserve(text.size());
    for (const char ch : text) {
        switch (ch) {
            case '&': escaped += "&amp;"; break;
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            case '"': escaped += "&quot;"; break;
            case '\'': escaped += "&apos;"; break;
            default: escaped.push_back(ch); break;
        }
    }
    return escaped;
}

const char* block_type_name(BlockType type) {
    switch (type) {
        case BlockType::Paragraph: return "paragraph";
        case BlockType::Heading: return "heading";
        case BlockType::CodeBlock: return "code_block";
        case BlockType::MathBlock: return "math_block";
        case BlockType::Image: return "image";
        case BlockType::Table: return "table";
        case BlockType::List: return "list";
        case BlockType::Quote: return "quote";
        case BlockType::HorizontalRule: return "horizontal_rule";
        case BlockType::RawHtml: return "raw_html";
    }
    return "paragraph";
}

Result<BlockType> parse_block_type(std::string_view value) {
    if (value == "paragraph") return BlockType::Paragraph;
    if (value == "heading") return BlockType::Heading;
    if (value == "code_block") return BlockType::CodeBlock;
    if (value == "math_block") return BlockType::MathBlock;
    if (value == "image") return BlockType::Image;
    if (value == "table") return BlockType::Table;
    if (value == "list") return BlockType::List;
    if (value == "quote") return BlockType::Quote;
    if (value == "horizontal_rule") return BlockType::HorizontalRule;
    if (value == "raw_html") return BlockType::RawHtml;
    return Status::parse_error("unknown block type: " + std::string(value), std::string(kDomain));
}

const char* list_style_name(ListStyle style) {
    switch (style) {
        case ListStyle::Unordered: return "unordered";
        case ListStyle::Ordered: return "ordered";
        case ListStyle::Checklist: return "checklist";
    }
    return "unordered";
}

Result<ListStyle> parse_list_style(std::string_view value) {
    if (value == "unordered") return ListStyle::Unordered;
    if (value == "ordered") return ListStyle::Ordered;
    if (value == "checklist") return ListStyle::Checklist;
    return Status::parse_error("unknown list style: " + std::string(value), std::string(kDomain));
}

const char* export_format_name(ExportFormat format) {
    switch (format) {
        case ExportFormat::PDF: return "pdf";
        case ExportFormat::HTML: return "html";
        case ExportFormat::LaTeX: return "latex";
        case ExportFormat::Markdown: return "markdown";
        case ExportFormat::DOCX: return "docx";
        case ExportFormat::PlainText: return "plain_text";
    }
    return "pdf";
}

Result<ExportFormat> parse_export_format(std::string_view value) {
    if (value == "pdf") return ExportFormat::PDF;
    if (value == "html") return ExportFormat::HTML;
    if (value == "latex") return ExportFormat::LaTeX;
    if (value == "markdown") return ExportFormat::Markdown;
    if (value == "docx") return ExportFormat::DOCX;
    if (value == "plain_text") return ExportFormat::PlainText;
    return Status::parse_error("unknown export format: " + std::string(value),
                               std::string(kDomain));
}

Result<HeadingLevel> parse_heading_level(i64 value) {
    switch (value) {
        case 1: return HeadingLevel::H1;
        case 2: return HeadingLevel::H2;
        case 3: return HeadingLevel::H3;
        case 4: return HeadingLevel::H4;
        case 5: return HeadingLevel::H5;
        case 6: return HeadingLevel::H6;
        default:
            return Status::parse_error("heading level out of range", std::string(kDomain));
    }
}

Result<TextRun> parse_text_run(JsonReader& reader, bool object_begin_consumed);
Result<RichBlock> parse_rich_block(JsonReader& reader, bool object_begin_consumed);
Result<LayoutRule> parse_layout_rule(JsonReader& reader, bool object_begin_consumed);
Result<FormulaRenderRecord> parse_formula_record(JsonReader& reader, bool object_begin_consumed);
Result<ExportSpec> parse_export_spec(JsonReader& reader, bool object_begin_consumed);

Result<TextRun> parse_text_run(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("TextRun: expected object", std::string(kDomain));

    TextRun run;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) break;
        if (token != JsonReader::Token::Key)
            return Status::parse_error("TextRun: expected key", std::string(kDomain));
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "text" && value_token == JsonReader::Token::String) run.text = std::string(reader.string_value());
        else if (key == "style" && value_token == JsonReader::Token::Number) run.style = static_cast<InlineStyle>(static_cast<u32>(reader.integer_value()));
        else if (key == "font_family" && value_token == JsonReader::Token::String) run.font_family = std::string(reader.string_value());
        else if (key == "font_size" && value_token == JsonReader::Token::Number) run.font_size = static_cast<f32>(reader.number_value());
        else if (key == "color" && value_token == JsonReader::Token::String) run.color = std::string(reader.string_value());
        else if (key == "link_url" && value_token == JsonReader::Token::String) run.link_url = std::string(reader.string_value());
        else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return run;
}

Result<RichBlock> parse_rich_block(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("RichBlock: expected object", std::string(kDomain));

    RichBlock block;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) break;
        if (token != JsonReader::Token::Key)
            return Status::parse_error("RichBlock: expected key", std::string(kDomain));
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "type" && value_token == JsonReader::Token::String) {
            auto type = parse_block_type(reader.string_value());
            if (!type.ok()) return type.error();
            block.type = type.value();
        } else if (key == "runs" && value_token == JsonReader::Token::ArrayBegin) {
            while (true) {
                const auto item = reader.next();
                if (item == JsonReader::Token::ArrayEnd) break;
                if (item != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("RichBlock.runs[] must be an object", std::string(kDomain));
                auto run = parse_text_run(reader, true);
                if (!run.ok()) return run.error();
                block.runs.push_back(std::move(run.value()));
            }
        } else if (key == "raw_content" && value_token == JsonReader::Token::String) block.raw_content = std::string(reader.string_value());
        else if (key == "language" && value_token == JsonReader::Token::String) block.language = std::string(reader.string_value());
        else if (key == "heading_level" && value_token == JsonReader::Token::Number) {
            auto level = parse_heading_level(reader.integer_value());
            if (!level.ok()) return level.error();
            block.heading_level = level.value();
        } else if (key == "list_style" && value_token == JsonReader::Token::String) {
            auto style = parse_list_style(reader.string_value());
            if (!style.ok()) return style.error();
            block.list_style = style.value();
        } else if (key == "image_url" && value_token == JsonReader::Token::String) block.image_url = std::string(reader.string_value());
        else if (key == "image_alt" && value_token == JsonReader::Token::String) block.image_alt = std::string(reader.string_value());
        else if (key == "image_width" && value_token == JsonReader::Token::Number) block.image_width = static_cast<u32>(reader.integer_value());
        else if (key == "image_height" && value_token == JsonReader::Token::Number) block.image_height = static_cast<u32>(reader.integer_value());
        else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return block;
}

Result<LayoutRule> parse_layout_rule(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("LayoutRule: expected object", std::string(kDomain));

    LayoutRule layout;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) break;
        if (token != JsonReader::Token::Key)
            return Status::parse_error("LayoutRule: expected key", std::string(kDomain));
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "name" && value_token == JsonReader::Token::String) layout.name = std::string(reader.string_value());
        else if (key == "page_width_mm" && value_token == JsonReader::Token::Number) layout.page_width_mm = static_cast<f32>(reader.number_value());
        else if (key == "page_height_mm" && value_token == JsonReader::Token::Number) layout.page_height_mm = static_cast<f32>(reader.number_value());
        else if (key == "margin_top_mm" && value_token == JsonReader::Token::Number) layout.margin_top_mm = static_cast<f32>(reader.number_value());
        else if (key == "margin_bottom_mm" && value_token == JsonReader::Token::Number) layout.margin_bottom_mm = static_cast<f32>(reader.number_value());
        else if (key == "margin_left_mm" && value_token == JsonReader::Token::Number) layout.margin_left_mm = static_cast<f32>(reader.number_value());
        else if (key == "margin_right_mm" && value_token == JsonReader::Token::Number) layout.margin_right_mm = static_cast<f32>(reader.number_value());
        else if (key == "line_spacing" && value_token == JsonReader::Token::Number) layout.line_spacing = static_cast<f32>(reader.number_value());
        else if (key == "default_font" && value_token == JsonReader::Token::String) layout.default_font = std::string(reader.string_value());
        else if (key == "default_font_size" && value_token == JsonReader::Token::Number) layout.default_font_size = static_cast<f32>(reader.number_value());
        else if (key == "heading_scale_h1" && value_token == JsonReader::Token::Number) layout.heading_scale_h1 = static_cast<f32>(reader.number_value());
        else if (key == "heading_scale_h2" && value_token == JsonReader::Token::Number) layout.heading_scale_h2 = static_cast<f32>(reader.number_value());
        else if (key == "heading_scale_h3" && value_token == JsonReader::Token::Number) layout.heading_scale_h3 = static_cast<f32>(reader.number_value());
        else if (key == "page_numbers" && value_token == JsonReader::Token::Bool) layout.page_numbers = reader.bool_value();
        else if (key == "header_text" && value_token == JsonReader::Token::String) layout.header_text = std::string(reader.string_value());
        else if (key == "footer_text" && value_token == JsonReader::Token::String) layout.footer_text = std::string(reader.string_value());
        else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return layout;
}

Result<FormulaRenderRecord> parse_formula_record(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("FormulaRenderRecord: expected object", std::string(kDomain));

    FormulaRenderRecord record;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) break;
        if (token != JsonReader::Token::Key)
            return Status::parse_error("FormulaRenderRecord: expected key", std::string(kDomain));
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "formula_id" && value_token == JsonReader::Token::String) record.formula_id = std::string(reader.string_value());
        else if (key == "latex_source" && value_token == JsonReader::Token::String) record.latex_source = std::string(reader.string_value());
        else if (key == "rendered_svg" && value_token == JsonReader::Token::String) record.rendered_svg = std::string(reader.string_value());
        else if (key == "width_px" && value_token == JsonReader::Token::Number) record.width_px = static_cast<u32>(reader.integer_value());
        else if (key == "height_px" && value_token == JsonReader::Token::Number) record.height_px = static_cast<u32>(reader.integer_value());
        else if (key == "baseline_offset" && value_token == JsonReader::Token::Number) record.baseline_offset = reader.number_value();
        else if (key == "rendered_at_us" && value_token == JsonReader::Token::Number) record.rendered_at_us = reader.integer_value();
        else if (key == "is_display_mode" && value_token == JsonReader::Token::Bool) record.is_display_mode = reader.bool_value();
        else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return record;
}

Result<ExportSpec> parse_export_spec(JsonReader& reader, bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("ExportSpec: expected object", std::string(kDomain));

    ExportSpec spec;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) break;
        if (token != JsonReader::Token::Key)
            return Status::parse_error("ExportSpec: expected key", std::string(kDomain));
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "format" && value_token == JsonReader::Token::String) {
            auto format = parse_export_format(reader.string_value());
            if (!format.ok()) return format.error();
            spec.format = format.value();
        } else if (key == "output_path" && value_token == JsonReader::Token::String) spec.output_path = std::string(reader.string_value());
        else if (key == "layout" && value_token == JsonReader::Token::ObjectBegin) {
            auto layout = parse_layout_rule(reader, true);
            if (!layout.ok()) return layout.error();
            spec.layout = std::move(layout.value());
        } else if (key == "include_code_output" && value_token == JsonReader::Token::Bool) spec.include_code_output = reader.bool_value();
        else if (key == "include_images" && value_token == JsonReader::Token::Bool) spec.include_images = reader.bool_value();
        else if (key == "embed_fonts" && value_token == JsonReader::Token::Bool) spec.embed_fonts = reader.bool_value();
        else if (key == "custom_css" && value_token == JsonReader::Token::String) spec.custom_css = std::string(reader.string_value());
        else if (key == "custom_preamble" && value_token == JsonReader::Token::String) spec.custom_preamble = std::string(reader.string_value());
        else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return spec;
}

std::string build_formula_id(std::string_view latex, bool display_mode) {
    return "formula_" + hex_u64(fnv1a64(std::string(display_mode ? "display:" : "inline:") +
                                        std::string(latex)));
}

std::string build_formula_svg(std::string_view latex, bool display_mode, u32 width_px, u32 height_px) {
    const int font_size = display_mode ? 20 : 16;
    const int x = display_mode ? 18 : 10;
    const int y = display_mode ? 26 : 19;
    std::ostringstream svg;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width_px
        << "\" height=\"" << height_px << "\" viewBox=\"0 0 " << width_px << " "
        << height_px << "\">";
    svg << "<rect x=\"0\" y=\"0\" width=\"" << width_px << "\" height=\"" << height_px
        << "\" rx=\"6\" fill=\"" << (display_mode ? "#f7f7f7" : "#ffffff")
        << "\" stroke=\"#d0d0d0\"/>";
    svg << "<text x=\"" << x << "\" y=\"" << y
        << "\" font-family=\"Cambria Math, STIX Two Math, Noto Sans\" font-size=\""
        << font_size << "\" fill=\"#1f2937\">";
    svg << escape_xml(latex);
    svg << "</text></svg>";
    return svg.str();
}

} // namespace

Status TextRun::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("text", text);
    writer.write("style", static_cast<i64>(static_cast<u32>(style)));
    writer.write("font_family", font_family);
    writer.write("font_size", static_cast<f64>(font_size));
    writer.write("color", color);
    writer.write("link_url", link_url);
    writer.end_object();
    return {};
}

Result<TextRun> TextRun::deserialize(hola::JsonReader& reader) {
    return parse_text_run(reader, false);
}

Status RichBlock::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("type", block_type_name(type));
    writer.key("runs");
    writer.begin_array();
    for (const auto& run : runs) {
        const auto status = run.serialize(writer);
        if (!status.ok()) return status;
    }
    writer.end_array();
    writer.write("raw_content", raw_content);
    writer.write("language", language);
    writer.write("heading_level", static_cast<i64>(heading_level));
    writer.write("list_style", list_style_name(list_style));
    writer.write("image_url", image_url);
    writer.write("image_alt", image_alt);
    writer.write("image_width", static_cast<i64>(image_width));
    writer.write("image_height", static_cast<i64>(image_height));
    writer.end_object();
    return {};
}

Result<RichBlock> RichBlock::deserialize(hola::JsonReader& reader) {
    return parse_rich_block(reader, false);
}

Status LayoutRule::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("name", name);
    writer.write("page_width_mm", static_cast<f64>(page_width_mm));
    writer.write("page_height_mm", static_cast<f64>(page_height_mm));
    writer.write("margin_top_mm", static_cast<f64>(margin_top_mm));
    writer.write("margin_bottom_mm", static_cast<f64>(margin_bottom_mm));
    writer.write("margin_left_mm", static_cast<f64>(margin_left_mm));
    writer.write("margin_right_mm", static_cast<f64>(margin_right_mm));
    writer.write("line_spacing", static_cast<f64>(line_spacing));
    writer.write("default_font", default_font);
    writer.write("default_font_size", static_cast<f64>(default_font_size));
    writer.write("heading_scale_h1", static_cast<f64>(heading_scale_h1));
    writer.write("heading_scale_h2", static_cast<f64>(heading_scale_h2));
    writer.write("heading_scale_h3", static_cast<f64>(heading_scale_h3));
    writer.write("page_numbers", page_numbers);
    writer.write("header_text", header_text);
    writer.write("footer_text", footer_text);
    writer.end_object();
    return {};
}

Result<LayoutRule> LayoutRule::deserialize(hola::JsonReader& reader) {
    return parse_layout_rule(reader, false);
}

Status FormulaRenderRecord::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("formula_id", formula_id);
    writer.write("latex_source", latex_source);
    writer.write("rendered_svg", rendered_svg);
    writer.write("width_px", static_cast<i64>(width_px));
    writer.write("height_px", static_cast<i64>(height_px));
    writer.write("baseline_offset", baseline_offset);
    writer.write("rendered_at_us", rendered_at_us);
    writer.write("is_display_mode", is_display_mode);
    writer.end_object();
    return {};
}

Result<FormulaRenderRecord> FormulaRenderRecord::deserialize(hola::JsonReader& reader) {
    return parse_formula_record(reader, false);
}

Status ExportSpec::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("format", export_format_name(format));
    writer.write("output_path", output_path);
    writer.key("layout");
    {
        const auto status = layout.serialize(writer);
        if (!status.ok()) return status;
    }
    writer.write("include_code_output", include_code_output);
    writer.write("include_images", include_images);
    writer.write("embed_fonts", embed_fonts);
    writer.write("custom_css", custom_css);
    writer.write("custom_preamble", custom_preamble);
    writer.end_object();
    return {};
}

Result<ExportSpec> ExportSpec::deserialize(hola::JsonReader& reader) {
    return parse_export_spec(reader, false);
}

RichDocument::RichDocument()
    : id_(RichDocId::generate())
    , created_at_us_(now_us())
    , modified_at_us_(created_at_us_) {}

RichDocument::RichDocument(std::string title)
    : RichDocument() {
    title_ = std::move(title);
}

u32 RichDocument::block_count() const {
    return static_cast<u32>(blocks_.size());
}

const RichBlock& RichDocument::block_at(u32 index) const {
    return blocks_.at(index);
}

Result<void> RichDocument::insert_block(u32 index, RichBlock block) {
    if (index > static_cast<u32>(blocks_.size()))
        return Status::invalid_argument("block index out of range", std::string(kDomain));
    blocks_.insert(blocks_.begin() + index, std::move(block));
    touch();
    return {};
}

Result<void> RichDocument::remove_block(u32 index) {
    if (index >= static_cast<u32>(blocks_.size()))
        return Status::invalid_argument("block index out of range", std::string(kDomain));
    blocks_.erase(blocks_.begin() + index);
    touch();
    return {};
}

Result<void> RichDocument::replace_block(u32 index, RichBlock block) {
    if (index >= static_cast<u32>(blocks_.size()))
        return Status::invalid_argument("block index out of range", std::string(kDomain));
    blocks_[index] = std::move(block);
    touch();
    return {};
}

void RichDocument::append_block(RichBlock block) {
    blocks_.push_back(std::move(block));
    touch();
}

Result<FormulaRenderRecord> RichDocument::render_formula(const std::string& latex, bool display_mode) {
    if (latex.empty())
        return Status::invalid_argument("latex source must not be empty", std::string(kDomain));

    const auto existing = std::find_if(formula_cache_.begin(), formula_cache_.end(),
        [&](const FormulaRenderRecord& record) {
            return record.latex_source == latex && record.is_display_mode == display_mode;
        });
    if (existing != formula_cache_.end()) return *existing;

    FormulaRenderRecord record;
    record.formula_id = build_formula_id(latex, display_mode);
    record.latex_source = latex;
    record.width_px = std::clamp<u32>(
        static_cast<u32>(latex.size() * (display_mode ? 11u : 9u) + (display_mode ? 64u : 36u)),
        80u,
        2048u);
    record.height_px = display_mode ? 44u : 30u;
    record.baseline_offset = display_mode ? 0.0 : 16.0;
    record.rendered_at_us = now_us();
    record.is_display_mode = display_mode;
    record.rendered_svg = build_formula_svg(latex, display_mode, record.width_px, record.height_px);
    formula_cache_.push_back(record);
    touch();
    return formula_cache_.back();
}

const FormulaRenderRecord* RichDocument::find_formula(const std::string& formula_id) const {
    const auto it = std::find_if(formula_cache_.begin(), formula_cache_.end(),
        [&](const FormulaRenderRecord& record) { return record.formula_id == formula_id; });
    return it == formula_cache_.end() ? nullptr : &*it;
}

void RichDocument::record_export(ExportSpec spec) {
    if (spec.output_path.empty()) {
        spec.output_path = "untitled." + std::string(export_format_name(spec.format));
    }
    export_history_.push_back(std::move(spec));
    touch();
}

const std::string* RichDocument::get_metadata(const std::string& key) const {
    const auto it = metadata_.find(key);
    return it == metadata_.end() ? nullptr : &it->second;
}

i64 RichDocument::now_us() {
    return current_time_us();
}

Result<RichDocument> RichDocument::deserialize_impl(hola::JsonReader& reader,
                                                    bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != JsonReader::Token::ObjectBegin)
        return Status::parse_error("RichDocument: expected object", std::string(kDomain));

    RichDocument document;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) break;
        if (token != JsonReader::Token::Key)
            return Status::parse_error("RichDocument: expected key", std::string(kDomain));
        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "id" && value_token == JsonReader::Token::String) {
            auto parsed_id = RichDocId::parse(reader.string_value());
            if (!parsed_id.ok()) return parsed_id.error();
            document.id_ = parsed_id.value();
        } else if (key == "title" && value_token == JsonReader::Token::String) document.title_ = std::string(reader.string_value());
        else if (key == "blocks" && value_token == JsonReader::Token::ArrayBegin) {
            document.blocks_.clear();
            while (true) {
                const auto item = reader.next();
                if (item == JsonReader::Token::ArrayEnd) break;
                if (item != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("RichDocument.blocks[] must be an object", std::string(kDomain));
                auto block = parse_rich_block(reader, true);
                if (!block.ok()) return block.error();
                document.blocks_.push_back(std::move(block.value()));
            }
        } else if (key == "layout" && value_token == JsonReader::Token::ObjectBegin) {
            auto layout = parse_layout_rule(reader, true);
            if (!layout.ok()) return layout.error();
            document.layout_ = std::move(layout.value());
        } else if (key == "formula_cache" && value_token == JsonReader::Token::ArrayBegin) {
            document.formula_cache_.clear();
            while (true) {
                const auto item = reader.next();
                if (item == JsonReader::Token::ArrayEnd) break;
                if (item != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("RichDocument.formula_cache[] must be an object", std::string(kDomain));
                auto formula = parse_formula_record(reader, true);
                if (!formula.ok()) return formula.error();
                document.formula_cache_.push_back(std::move(formula.value()));
            }
        } else if (key == "export_history" && value_token == JsonReader::Token::ArrayBegin) {
            document.export_history_.clear();
            while (true) {
                const auto item = reader.next();
                if (item == JsonReader::Token::ArrayEnd) break;
                if (item != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("RichDocument.export_history[] must be an object", std::string(kDomain));
                auto spec = parse_export_spec(reader, true);
                if (!spec.ok()) return spec.error();
                document.export_history_.push_back(std::move(spec.value()));
            }
        } else if (key == "created_at_us" && value_token == JsonReader::Token::Number) document.created_at_us_ = reader.integer_value();
        else if (key == "modified_at_us" && value_token == JsonReader::Token::Number) document.modified_at_us_ = reader.integer_value();
        else if (key == "metadata" && value_token == JsonReader::Token::ObjectBegin) {
            document.metadata_.clear();
            while (true) {
                const auto mt = reader.next();
                if (mt == JsonReader::Token::ObjectEnd) break;
                if (mt != JsonReader::Token::Key)
                    return Status::parse_error("RichDocument.metadata expected key", std::string(kDomain));
                const std::string meta_key(reader.string_value());
                if (reader.next() != JsonReader::Token::String)
                    return Status::parse_error("RichDocument.metadata values must be strings", std::string(kDomain));
                document.metadata_[meta_key] = std::string(reader.string_value());
            }
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }

    if (document.created_at_us_ == 0) document.created_at_us_ = current_time_us();
    if (document.modified_at_us_ == 0) document.modified_at_us_ = document.created_at_us_;
    if (document.id_.is_nil()) document.id_ = RichDocId::generate();
    return document;
}

Status RichDocument::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("id", id_.to_string());
    writer.write("title", title_);
    writer.key("blocks");
    writer.begin_array();
    for (const auto& block : blocks_) {
        const auto status = block.serialize(writer);
        if (!status.ok()) return status;
    }
    writer.end_array();
    writer.key("layout");
    {
        const auto status = layout_.serialize(writer);
        if (!status.ok()) return status;
    }
    writer.key("formula_cache");
    writer.begin_array();
    for (const auto& formula : formula_cache_) {
        const auto status = formula.serialize(writer);
        if (!status.ok()) return status;
    }
    writer.end_array();
    writer.key("export_history");
    writer.begin_array();
    for (const auto& spec : export_history_) {
        const auto status = spec.serialize(writer);
        if (!status.ok()) return status;
    }
    writer.end_array();
    writer.write("created_at_us", created_at_us_);
    writer.write("modified_at_us", modified_at_us_);
    writer.key("metadata");
    writer.begin_object();
    for (const auto& [key, value] : metadata_) writer.write(key, value);
    writer.end_object();
    writer.end_object();
    return {};
}

Result<RichDocument> RichDocument::deserialize(hola::JsonReader& reader) {
    return deserialize_impl(reader, false);
}

} // namespace hola::ide
