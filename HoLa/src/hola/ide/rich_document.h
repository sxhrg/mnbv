// hola/ide/rich_document.h - rich text and formula document model
#pragma once

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/core/typed_id.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace hola::ide {

struct RichDocIdTag {};
using RichDocId = hola::TypedId<RichDocIdTag>;

enum class BlockType : i32 {
    Paragraph,
    Heading,
    CodeBlock,
    MathBlock,
    Image,
    Table,
    List,
    Quote,
    HorizontalRule,
    RawHtml
};

enum class InlineStyle : u32 {
    None = 0,
    Bold = 1,
    Italic = 2,
    Underline = 4,
    Strikethrough = 8,
    Code = 16,
    Superscript = 32,
    Subscript = 64
};

inline InlineStyle operator|(InlineStyle a, InlineStyle b) {
    return static_cast<InlineStyle>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline InlineStyle operator&(InlineStyle a, InlineStyle b) {
    return static_cast<InlineStyle>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class HeadingLevel : i32 { H1 = 1, H2, H3, H4, H5, H6 };
enum class ListStyle : i32 { Unordered, Ordered, Checklist };
enum class ExportFormat : i32 { PDF, HTML, LaTeX, Markdown, DOCX, PlainText };

struct TextRun {
    std::string text;
    InlineStyle style = InlineStyle::None;
    std::string font_family;
    f32 font_size = 0.0f;
    std::string color;
    std::string link_url;

    Status serialize(hola::JsonWriter& w) const;
    static Result<TextRun> deserialize(hola::JsonReader& r);
};

struct RichBlock {
    BlockType type = BlockType::Paragraph;
    std::vector<TextRun> runs;
    std::string raw_content;
    std::string language;
    HeadingLevel heading_level = HeadingLevel::H1;
    ListStyle list_style = ListStyle::Unordered;
    std::string image_url;
    std::string image_alt;
    u32 image_width = 0;
    u32 image_height = 0;

    Status serialize(hola::JsonWriter& w) const;
    static Result<RichBlock> deserialize(hola::JsonReader& r);
};

struct LayoutRule {
    std::string name = "default";
    f32 page_width_mm = 210.0f;
    f32 page_height_mm = 297.0f;
    f32 margin_top_mm = 25.0f;
    f32 margin_bottom_mm = 25.0f;
    f32 margin_left_mm = 20.0f;
    f32 margin_right_mm = 20.0f;
    f32 line_spacing = 1.5f;
    std::string default_font = "Noto Sans";
    f32 default_font_size = 11.0f;
    f32 heading_scale_h1 = 2.0f;
    f32 heading_scale_h2 = 1.5f;
    f32 heading_scale_h3 = 1.25f;
    bool page_numbers = true;
    std::string header_text;
    std::string footer_text;

    Status serialize(hola::JsonWriter& w) const;
    static Result<LayoutRule> deserialize(hola::JsonReader& r);
};

struct FormulaRenderRecord {
    std::string formula_id;
    std::string latex_source;
    std::string rendered_svg;
    u32 width_px = 0;
    u32 height_px = 0;
    f64 baseline_offset = 0.0;
    i64 rendered_at_us = 0;
    bool is_display_mode = false;

    Status serialize(hola::JsonWriter& w) const;
    static Result<FormulaRenderRecord> deserialize(hola::JsonReader& r);
};

struct ExportSpec {
    ExportFormat format = ExportFormat::PDF;
    std::string output_path;
    LayoutRule layout;
    bool include_code_output = true;
    bool include_images = true;
    bool embed_fonts = false;
    std::string custom_css;
    std::string custom_preamble;

    Status serialize(hola::JsonWriter& w) const;
    static Result<ExportSpec> deserialize(hola::JsonReader& r);
};

class RichDocument {
public:
    RichDocument();
    explicit RichDocument(std::string title);

    const RichDocId& id() const { return id_; }
    const std::string& title() const { return title_; }
    void set_title(std::string t) { title_ = std::move(t); }

    u32 block_count() const;
    const RichBlock& block_at(u32 index) const;

    Result<void> insert_block(u32 index, RichBlock block);
    Result<void> remove_block(u32 index);
    Result<void> replace_block(u32 index, RichBlock block);
    void append_block(RichBlock block);

    Result<FormulaRenderRecord> render_formula(const std::string& latex, bool display_mode);
    const FormulaRenderRecord* find_formula(const std::string& formula_id) const;

    void record_export(ExportSpec spec);
    const std::vector<ExportSpec>& export_history() const { return export_history_; }

    LayoutRule& layout() { return layout_; }
    const LayoutRule& layout() const { return layout_; }

    void set_metadata(const std::string& key, std::string value) { metadata_[key] = std::move(value); }
    const std::string* get_metadata(const std::string& key) const;

    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }

    Status serialize(hola::JsonWriter& w) const;
    static Result<RichDocument> deserialize(hola::JsonReader& r);

private:
    static i64 now_us();
    static Result<RichDocument> deserialize_impl(hola::JsonReader& r,
                                                 bool object_begin_consumed);
    void touch() { modified_at_us_ = now_us(); }

    RichDocId id_;
    std::string title_;
    std::vector<RichBlock> blocks_;
    LayoutRule layout_;
    std::vector<FormulaRenderRecord> formula_cache_;
    std::vector<ExportSpec> export_history_;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    std::unordered_map<std::string, std::string> metadata_;
};

} // namespace hola::ide
