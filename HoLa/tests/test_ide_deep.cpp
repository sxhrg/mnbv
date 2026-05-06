#include "test_framework.h"

#include "hola/app/workspace_restore.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/path_utils.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/ide/command_palette.h"
#include "hola/ide/editor.h"
#include "hola/ide/editor_session_bridge.h"
#include "hola/ide/rich_document.h"

#include <cstdlib>
#include <filesystem>
#include <string>

using namespace hola;
using namespace hola::core;
using namespace hola::ide;

namespace {

RichBlock make_text_block(BlockType type,
                          std::string text,
                          InlineStyle style = InlineStyle::None) {
    RichBlock block;
    block.type = type;

    TextRun run;
    run.text = std::move(text);
    run.style = style;
    run.font_family = "Noto Sans";
    run.font_size = 12.0f;
    run.color = "#112233";
    block.runs.push_back(std::move(run));
    return block;
}

std::string serialize_document(const RichDocument& document) {
    JsonWriter writer;
    const auto status = document.serialize(writer);
    if (!status.ok()) {
        return {};
    }
    return writer.to_string();
}

std::string serialize_editor(const Editor& editor) {
    JsonWriter writer;
    const auto status = editor.serialize(writer);
    if (!status.ok()) {
        return {};
    }
    return writer.to_string();
}

class ScopedEnvVar {
public:
    ScopedEnvVar(const char* name, std::string value) : name_(name) {
#ifdef HOLA_PLATFORM_WINDOWS
        char* previous = nullptr;
        size_t previous_size = 0;
        _dupenv_s(&previous, &previous_size, name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
            std::free(previous);
        }
        _putenv_s(name, value.c_str());
#else
        const char* previous = std::getenv(name);
        if (previous != nullptr) {
            had_previous_ = true;
            previous_value_ = previous;
        }
        setenv(name, value.c_str(), 1);
#endif
    }

    ~ScopedEnvVar() {
#ifdef HOLA_PLATFORM_WINDOWS
        _putenv_s(name_.c_str(), had_previous_ ? previous_value_.c_str() : "");
#else
        if (had_previous_) {
            setenv(name_.c_str(), previous_value_.c_str(), 1);
        } else {
            unsetenv(name_.c_str());
        }
#endif
    }

private:
    std::string name_;
    std::string previous_value_;
    bool had_previous_ = false;
};

std::filesystem::path make_runtime_root(const char* prefix) {
    auto root = std::filesystem::temp_directory_path() /
        (std::string(prefix) + "_" + StableId::generate().to_string());
    std::filesystem::create_directories(root);
    return root;
}

std::string editor_restore_fact_prefix(std::string_view binding_key) {
    return "workspace.restore.entries." + std::string(binding_key);
}

std::string editor_document_type_name(DocumentType type) {
    switch (type) {
        case DocumentType::PlainText:
            return "plain_text";
        case DocumentType::Script:
            return "script";
        case DocumentType::Notebook:
            return "notebook";
        case DocumentType::RichText:
            return "rich_text";
        case DocumentType::Config:
            return "config";
        case DocumentType::Binary:
            return "binary";
        default:
            return "unknown";
    }
}

struct PreparedEditorRestore {
    app::WorkspaceRestoreCatalog catalog;
    std::string binding_key;
    std::string fact_prefix;
    std::string saved_path;
};

struct SeededEditorRestoreEntry {
    SessionWorkspaceEntry entry;
    std::string binding_key;
    std::string fact_prefix;
    std::string saved_path;
    std::string saved_text;
    std::string restored_text;
};

bool seed_editor_restore_entry(SeededEditorRestoreEntry* seeded,
                               LifecycleKernel& lifecycle,
                               const std::filesystem::path& runtime_root,
                               std::string binding_key,
                               std::string saved_file_name,
                               std::string saved_text,
                               std::string recovered_suffix) {
    ASSERT_TRUE(seeded != nullptr);

    const std::string saved_path =
        path::normalize((runtime_root / saved_file_name).string());

    Editor source(DocumentType::Script);
    source.document().set_language("lua");
    ASSERT_TRUE(source.insert_text(saved_text).ok());
    ASSERT_TRUE(source.save(saved_path).ok());
    source.dirty_tracker().clear_history();
    source.dirty_tracker().mark_saved();

    const u32 last_line = source.document().line_count() - 1;
    const u32 last_col =
        static_cast<u32>(source.document().line_at(last_line).content.size());
    ASSERT_TRUE(source.set_cursor(last_line, last_col).ok());
    ASSERT_TRUE(source.insert_text(recovered_suffix).ok());
    ASSERT_TRUE(source.is_dirty());

    EditorSessionBridge source_bridge(&source, &lifecycle);
    ASSERT_TRUE(source_bridge.sync_workspace_entry(binding_key, "hola.ide").ok());

    const auto seeded_entry = lifecycle.workspace_entry(binding_key);
    ASSERT_TRUE(seeded_entry.has_value());
    ASSERT_EQ(seeded_entry->module, "ide");
    ASSERT_EQ(seeded_entry->kind, "editor");
    ASSERT_EQ(seeded_entry->primary_path, saved_path);
    ASSERT_TRUE(seeded_entry->modified);
    ASSERT_TRUE(!seeded_entry->recovery_path.empty());
    ASSERT_TRUE(std::filesystem::exists(seeded_entry->recovery_path));

    seeded->entry = seeded_entry.value();
    seeded->binding_key = std::move(binding_key);
    seeded->fact_prefix = editor_restore_fact_prefix(seeded->binding_key);
    seeded->saved_path = saved_path;
    seeded->saved_text = std::move(saved_text);
    seeded->restored_text = source.document().full_text();

    ASSERT_TRUE(lifecycle.remove_workspace_entry(seeded->binding_key).ok());
    return true;
}

bool prepare_restored_editor_workspace(PreparedEditorRestore* prepared,
                                       LifecycleKernel& lifecycle,
                                       const std::filesystem::path& runtime_root,
                                       std::string binding_key) {
    ASSERT_TRUE(prepared != nullptr);

    const std::string saved_path =
        path::normalize((runtime_root / "restored.lua").string());

    Editor source(DocumentType::Script);
    source.document().set_language("lua");
    ASSERT_TRUE(source.insert_text("print('saved')\nreturn 1").ok());
    ASSERT_TRUE(source.save(saved_path).ok());
    source.dirty_tracker().clear_history();
    source.dirty_tracker().mark_saved();
    ASSERT_TRUE(source.set_cursor(1, 8).ok());
    ASSERT_TRUE(source.insert_text("\n-- recovered").ok());
    ASSERT_TRUE(source.select_range(2, 0, 2, 12).ok());

    EditorSessionBridge source_bridge(&source, &lifecycle);
    ASSERT_TRUE(source_bridge.sync_workspace_entry(binding_key, "hola.ide").ok());

    const auto seeded_entry = lifecycle.workspace_entry(binding_key);
    ASSERT_TRUE(seeded_entry.has_value());
    ASSERT_EQ(seeded_entry->module, "ide");
    ASSERT_EQ(seeded_entry->kind, "editor");
    ASSERT_EQ(seeded_entry->primary_path, saved_path);
    ASSERT_TRUE(seeded_entry->modified);
    ASSERT_TRUE(!seeded_entry->recovery_path.empty());
    ASSERT_TRUE(std::filesystem::exists(seeded_entry->recovery_path));

    SessionRestorePlan plan;
    plan.workspace_entries.push_back(seeded_entry.value());
    ASSERT_TRUE(lifecycle.remove_workspace_entry(binding_key).ok());

    prepared->catalog.clear();
    app::WorkspaceRestorePolicy policy;
    const auto restore = prepared->catalog.restore(plan, policy, lifecycle);
    ASSERT_TRUE(restore.ok());
    ASSERT_EQ(restore.value().restored_editor_count, 1);
    ASSERT_EQ(static_cast<i32>(prepared->catalog.editors().size()), 1);

    prepared->binding_key = std::move(binding_key);
    prepared->fact_prefix = editor_restore_fact_prefix(prepared->binding_key);
    prepared->saved_path = saved_path;
    return true;
}

bool assert_editor_restore_runtime_facts(const LifecycleKernel& lifecycle,
                                         std::string_view binding_key,
                                         const Editor& editor,
                                         std::string_view expected_path) {
    const std::string prefix = editor_restore_fact_prefix(binding_key);
    const auto entry = lifecycle.workspace_entry(binding_key);
    ASSERT_TRUE(entry.has_value());
    ASSERT_EQ(entry->module, "ide");
    ASSERT_EQ(entry->kind, "editor");
    ASSERT_EQ(entry->primary_path, expected_path);
    ASSERT_EQ(entry->modified, editor.is_dirty());
    ASSERT_EQ(entry->restore_on_launch,
              editor.is_dirty() || !std::string(expected_path).empty());

    ASSERT_EQ(lifecycle.session_fact(prefix + ".active_id"), editor.id().to_string());
    ASSERT_EQ(lifecycle.session_fact(prefix + ".document_id"),
              editor.document().id().to_string());
    ASSERT_EQ(lifecycle.session_fact(prefix + ".path"), expected_path);
    ASSERT_EQ(lifecycle.session_fact(prefix + ".dirty"),
              editor.is_dirty() ? "true" : "false");
    ASSERT_EQ(lifecycle.session_fact(prefix + ".document_type"),
              editor_document_type_name(editor.document().type()));
    ASSERT_EQ(lifecycle.session_fact(prefix + ".language"),
              editor.document().language());
    ASSERT_EQ(lifecycle.session_fact(prefix + ".line_count"),
              std::to_string(editor.document().line_count()));
    ASSERT_EQ(lifecycle.session_fact(prefix + ".selection_count"),
              std::to_string(editor.selection_count()));
    ASSERT_EQ(lifecycle.session_fact(prefix + ".undo_count"),
              std::to_string(editor.dirty_tracker().undo_count()));
    ASSERT_EQ(lifecycle.session_fact(prefix + ".redo_count"),
              std::to_string(editor.dirty_tracker().redo_count()));
    ASSERT_EQ(lifecycle.session_fact(prefix + ".restore_on_launch"),
              (editor.is_dirty() || !std::string(expected_path).empty()) ? "true" : "false");
    ASSERT_EQ(lifecycle.session_fact(prefix + ".cursor_line"),
              std::to_string(editor.cursor().line));
    ASSERT_EQ(lifecycle.session_fact(prefix + ".cursor_col"),
              std::to_string(editor.cursor().col));

    if (editor.is_dirty()) {
        ASSERT_TRUE(!entry->recovery_path.empty());
        ASSERT_TRUE(std::filesystem::exists(entry->recovery_path));
        ASSERT_EQ(lifecycle.session_fact(prefix + ".recovery_path"),
                  entry->recovery_path);
    } else {
        ASSERT_TRUE(entry->recovery_path.empty());
        ASSERT_TRUE(lifecycle.session_fact(prefix + ".recovery_path").empty());
    }

    return true;
}

} // namespace

TEST(rich_document_mutates_blocks_and_metadata) {
    RichDocument document("Draft");
    ASSERT_TRUE(!document.id().is_nil());
    ASSERT_EQ(document.title(), "Draft");
    ASSERT_EQ(document.block_count(), 0u);
    ASSERT_TRUE(document.get_metadata("missing") == nullptr);

    const auto initial_modified = document.modified_at_us();

    auto paragraph = make_text_block(
        BlockType::Paragraph,
        "hello world",
        InlineStyle::Bold | InlineStyle::Italic);
    document.append_block(paragraph);
    ASSERT_EQ(document.block_count(), 1u);
    ASSERT_EQ(document.block_at(0).type, BlockType::Paragraph);
    ASSERT_EQ(document.block_at(0).runs.size(), 1u);
    ASSERT_EQ(document.block_at(0).runs[0].text, "hello world");
    ASSERT_EQ(static_cast<u32>(document.block_at(0).runs[0].style),
              static_cast<u32>(InlineStyle::Bold | InlineStyle::Italic));

    auto heading = make_text_block(BlockType::Heading, "Overview", InlineStyle::Underline);
    heading.heading_level = HeadingLevel::H2;
    auto insert_status = document.insert_block(0, heading);
    ASSERT_TRUE(insert_status.ok());
    ASSERT_EQ(document.block_count(), 2u);
    ASSERT_EQ(document.block_at(0).type, BlockType::Heading);
    ASSERT_EQ(document.block_at(0).heading_level, HeadingLevel::H2);

    RichBlock code_block;
    code_block.type = BlockType::CodeBlock;
    code_block.raw_content = "print('hola')";
    code_block.language = "python";
    auto replace_status = document.replace_block(1, code_block);
    ASSERT_TRUE(replace_status.ok());
    ASSERT_EQ(document.block_at(1).type, BlockType::CodeBlock);
    ASSERT_EQ(document.block_at(1).raw_content, "print('hola')");
    ASSERT_EQ(document.block_at(1).language, "python");

    auto invalid_insert = document.insert_block(5, make_text_block(BlockType::Quote, "bad"));
    ASSERT_TRUE(!invalid_insert.ok());
    ASSERT_EQ(invalid_insert.error().code(), StatusCode::InvalidArgument);

    auto invalid_replace = document.replace_block(4, make_text_block(BlockType::List, "bad"));
    ASSERT_TRUE(!invalid_replace.ok());
    ASSERT_EQ(invalid_replace.error().code(), StatusCode::InvalidArgument);

    auto remove_status = document.remove_block(0);
    ASSERT_TRUE(remove_status.ok());
    ASSERT_EQ(document.block_count(), 1u);
    ASSERT_EQ(document.block_at(0).type, BlockType::CodeBlock);

    auto invalid_remove = document.remove_block(3);
    ASSERT_TRUE(!invalid_remove.ok());
    ASSERT_EQ(invalid_remove.error().code(), StatusCode::InvalidArgument);

    document.set_metadata("author", "codex");
    const auto* author = document.get_metadata("author");
    ASSERT_TRUE(author != nullptr);
    ASSERT_EQ(*author, "codex");
    ASSERT_TRUE(document.modified_at_us() >= initial_modified);
    ASSERT_TRUE(document.created_at_us() > 0);
    return true;
}

TEST(rich_document_caches_formula_renders_and_export_history) {
    RichDocument document("Publication");

    auto inline_formula = document.render_formula("a < b & c", false);
    ASSERT_TRUE(inline_formula.ok());
    ASSERT_TRUE(!inline_formula.value().formula_id.empty());
    ASSERT_EQ(inline_formula.value().height_px, 30u);
    ASSERT_NEAR(inline_formula.value().baseline_offset, 16.0, 1e-9);
    ASSERT_TRUE(inline_formula.value().rendered_svg.find("&lt;") != std::string::npos);
    ASSERT_TRUE(inline_formula.value().rendered_svg.find("&amp;") != std::string::npos);

    const auto* cached_inline = document.find_formula(inline_formula.value().formula_id);
    ASSERT_TRUE(cached_inline != nullptr);
    ASSERT_EQ(cached_inline->latex_source, "a < b & c");

    auto inline_formula_again = document.render_formula("a < b & c", false);
    ASSERT_TRUE(inline_formula_again.ok());
    ASSERT_EQ(inline_formula_again.value().formula_id, inline_formula.value().formula_id);
    ASSERT_EQ(inline_formula_again.value().rendered_at_us, inline_formula.value().rendered_at_us);

    auto display_formula = document.render_formula("a < b & c", true);
    ASSERT_TRUE(display_formula.ok());
    ASSERT_TRUE(display_formula.value().formula_id != inline_formula.value().formula_id);
    ASSERT_EQ(display_formula.value().height_px, 44u);
    ASSERT_NEAR(display_formula.value().baseline_offset, 0.0, 1e-9);

    ExportSpec html_export;
    html_export.format = ExportFormat::HTML;
    document.record_export(html_export);

    ExportSpec markdown_export;
    markdown_export.format = ExportFormat::Markdown;
    markdown_export.output_path = "notes.md";
    document.record_export(markdown_export);

    ASSERT_EQ(document.export_history().size(), 2u);
    ASSERT_EQ(document.export_history()[0].output_path, "untitled.html");
    ASSERT_EQ(document.export_history()[1].output_path, "notes.md");
    return true;
}

TEST(rich_document_serializes_roundtrip_with_layout_formula_and_exports) {
    RichDocument document("Spec");
    document.set_metadata("author", "codex");
    document.set_metadata("topic", "publication");

    auto& layout = document.layout();
    layout.name = "letter";
    layout.page_width_mm = 216.0f;
    layout.page_height_mm = 279.0f;
    layout.default_font = "Noto Serif";
    layout.default_font_size = 10.5f;
    layout.page_numbers = false;
    layout.header_text = "Header";
    layout.footer_text = "Footer";

    auto heading = make_text_block(BlockType::Heading, "Launch Plan", InlineStyle::Bold);
    heading.heading_level = HeadingLevel::H2;
    document.append_block(heading);

    RichBlock image;
    image.type = BlockType::Image;
    image.image_url = "cover.png";
    image.image_alt = "cover";
    image.image_width = 1280;
    image.image_height = 720;
    document.append_block(image);

    auto formula = document.render_formula("\\int_0^1 x^2 dx", true);
    ASSERT_TRUE(formula.ok());

    ExportSpec export_spec;
    export_spec.format = ExportFormat::DOCX;
    export_spec.output_path = "launch-plan.docx";
    export_spec.layout = layout;
    export_spec.include_images = true;
    export_spec.embed_fonts = true;
    export_spec.custom_css = "body { color: #222; }";
    export_spec.custom_preamble = "\\usepackage{booktabs}";
    document.record_export(export_spec);

    const auto json = serialize_document(document);
    ASSERT_TRUE(!json.empty());
    ASSERT_TRUE(json.find("\"launch-plan.docx\"") != std::string::npos);

    JsonReader reader(json);
    auto restored = RichDocument::deserialize(reader);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(reader.next(), JsonReader::Token::End);

    const auto& roundtrip = restored.value();
    ASSERT_EQ(roundtrip.id(), document.id());
    ASSERT_EQ(roundtrip.title(), "Spec");
    ASSERT_EQ(roundtrip.block_count(), 2u);
    ASSERT_EQ(roundtrip.block_at(0).type, BlockType::Heading);
    ASSERT_EQ(roundtrip.block_at(0).heading_level, HeadingLevel::H2);
    ASSERT_EQ(roundtrip.block_at(0).runs.size(), 1u);
    ASSERT_EQ(roundtrip.block_at(0).runs[0].text, "Launch Plan");
    ASSERT_EQ(roundtrip.block_at(1).type, BlockType::Image);
    ASSERT_EQ(roundtrip.block_at(1).image_url, "cover.png");
    ASSERT_EQ(roundtrip.layout().name, "letter");
    ASSERT_NEAR(roundtrip.layout().page_width_mm, 216.0, 1e-6);
    ASSERT_EQ(roundtrip.layout().default_font, "Noto Serif");
    ASSERT_TRUE(!roundtrip.layout().page_numbers);

    const auto* author = roundtrip.get_metadata("author");
    ASSERT_TRUE(author != nullptr);
    ASSERT_EQ(*author, "codex");
    const auto* topic = roundtrip.get_metadata("topic");
    ASSERT_TRUE(topic != nullptr);
    ASSERT_EQ(*topic, "publication");

    ASSERT_EQ(roundtrip.export_history().size(), 1u);
    ASSERT_EQ(roundtrip.export_history()[0].output_path, "launch-plan.docx");
    ASSERT_TRUE(roundtrip.export_history()[0].embed_fonts);
    ASSERT_EQ(roundtrip.export_history()[0].custom_preamble, "\\usepackage{booktabs}");

    const auto* restored_formula = roundtrip.find_formula(formula.value().formula_id);
    ASSERT_TRUE(restored_formula != nullptr);
    ASSERT_EQ(restored_formula->latex_source, "\\int_0^1 x^2 dx");
    ASSERT_TRUE(restored_formula->is_display_mode);
    return true;
}

TEST(rich_document_rejects_invalid_block_type_during_deserialize) {
    JsonReader reader(R"({
        "title": "Broken",
        "blocks": [
            {
                "type": "mystery"
            }
        ]
    })");

    auto restored = RichDocument::deserialize(reader);
    ASSERT_TRUE(!restored.ok());
    ASSERT_EQ(restored.error().code(), StatusCode::ParseError);
    return true;
}

TEST(editor_undo_redo_replays_single_line_insert) {
    Editor editor(DocumentType::Script);

    auto insert = editor.insert_text("print('hola')");
    ASSERT_TRUE(insert.ok());
    ASSERT_EQ(editor.document().full_text(), "print('hola')");
    ASSERT_TRUE(editor.is_dirty());
    ASSERT_EQ(editor.dirty_tracker().undo_count(), 1u);
    ASSERT_EQ(editor.cursor().line, 0u);
    ASSERT_EQ(editor.cursor().col, 13u);

    auto undo = editor.undo();
    ASSERT_TRUE(undo.ok());
    ASSERT_EQ(undo.value().op, EditOperation::Insert);
    ASSERT_EQ(editor.document().full_text(), "");
    ASSERT_TRUE(!editor.is_dirty());
    ASSERT_EQ(editor.dirty_tracker().undo_count(), 0u);
    ASSERT_EQ(editor.dirty_tracker().redo_count(), 1u);
    ASSERT_EQ(editor.cursor().line, 0u);
    ASSERT_EQ(editor.cursor().col, 0u);

    auto redo = editor.redo();
    ASSERT_TRUE(redo.ok());
    ASSERT_EQ(redo.value().new_text, "print('hola')");
    ASSERT_EQ(editor.document().full_text(), "print('hola')");
    ASSERT_TRUE(editor.is_dirty());
    ASSERT_EQ(editor.dirty_tracker().undo_count(), 1u);
    ASSERT_EQ(editor.dirty_tracker().redo_count(), 0u);
    ASSERT_EQ(editor.cursor().line, 0u);
    ASSERT_EQ(editor.cursor().col, 13u);
    return true;
}

TEST(editor_undo_redo_replays_multiline_delete) {
    Editor editor(DocumentType::PlainText);
    ASSERT_TRUE(editor.document().set_full_text("abcd\nefgh").ok());
    editor.dirty_tracker().clear_history();
    editor.dirty_tracker().mark_saved();
    ASSERT_TRUE(editor.set_cursor(0, 1).ok());
    ASSERT_TRUE(editor.select_range(0, 1, 1, 2).ok());

    auto deleted = editor.delete_selection();
    ASSERT_TRUE(deleted.ok());
    ASSERT_EQ(editor.document().full_text(), "agh");
    ASSERT_EQ(editor.cursor().line, 0u);
    ASSERT_EQ(editor.cursor().col, 1u);
    ASSERT_TRUE(editor.is_dirty());

    auto undo = editor.undo();
    ASSERT_TRUE(undo.ok());
    ASSERT_EQ(editor.document().full_text(), "abcd\nefgh");
    ASSERT_EQ(editor.cursor().line, 1u);
    ASSERT_EQ(editor.cursor().col, 2u);
    ASSERT_TRUE(!editor.is_dirty());
    ASSERT_EQ(editor.dirty_tracker().redo_count(), 1u);

    auto redo = editor.redo();
    ASSERT_TRUE(redo.ok());
    ASSERT_EQ(editor.document().full_text(), "agh");
    ASSERT_EQ(editor.cursor().line, 0u);
    ASSERT_EQ(editor.cursor().col, 1u);
    ASSERT_TRUE(editor.is_dirty());
    return true;
}

TEST(editor_deserialize_preserves_undo_redo_replay_state) {
    Editor editor(DocumentType::Script);
    ASSERT_TRUE(editor.insert_text("line1\nline2").ok());

    const auto json = serialize_editor(editor);
    ASSERT_TRUE(!json.empty());

    JsonReader reader(json);
    auto restored = Editor::deserialize(reader);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(reader.next(), JsonReader::Token::End);

    auto& replayed = restored.value();
    ASSERT_EQ(replayed.document().full_text(), "line1\nline2");
    ASSERT_EQ(replayed.dirty_tracker().undo_count(), 1u);
    ASSERT_TRUE(replayed.undo().ok());
    ASSERT_EQ(replayed.document().full_text(), "");
    ASSERT_TRUE(replayed.redo().ok());
    ASSERT_EQ(replayed.document().full_text(), "line1\nline2");
    ASSERT_EQ(replayed.cursor().line, 1u);
    ASSERT_EQ(replayed.cursor().col, 5u);
    return true;
}

TEST(workspace_restore_editor_runtime_facts_stay_in_sync) {
    const auto runtime_root = make_runtime_root("hola_editor_restore_runtime");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "EditorRestoreRuntimeFactsTest";
    ASSERT_TRUE(lifecycle.begin_launch(request).ok());

    PreparedEditorRestore prepared;
    ASSERT_TRUE(prepare_restored_editor_workspace(&prepared,
                                                  lifecycle,
                                                  runtime_root,
                                                  "editor.restore.primary"));

    auto& restored =
        const_cast<app::RestoredEditorWorkspace&>(prepared.catalog.editors().front());
    ASSERT_TRUE(restored.restored_from_recovery);
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".undo_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".redo_count"), "0");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_line"), "2");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_col"), "12");

    restored.editor.clear_selection();
    ASSERT_TRUE(restored.editor.insert_text("\nprint('runtime')").ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".line_count"), "4");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "0");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".undo_count"), "2");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".redo_count"), "0");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_line"), "3");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_col"), "16");

    ASSERT_TRUE(restored.editor.undo().ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".line_count"), "3");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "0");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".undo_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".redo_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_line"), "2");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_col"), "12");

    const auto dirty_entry = lifecycle.workspace_entry(prepared.binding_key);
    ASSERT_TRUE(dirty_entry.has_value());
    const std::string recovery_path = dirty_entry->recovery_path;
    ASSERT_TRUE(!recovery_path.empty());
    ASSERT_TRUE(std::filesystem::exists(recovery_path));

    ASSERT_TRUE(restored.editor.save(prepared.saved_path).ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_TRUE(!std::filesystem::exists(recovery_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".dirty"), "false");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "0");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".undo_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".redo_count"), "1");

    ASSERT_TRUE(restored.editor.select_range(0, 0, 0, 5).ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".dirty"), "false");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_line"), "0");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".cursor_col"), "5");

    ASSERT_TRUE(lifecycle.finish_launch().ok());
    ASSERT_TRUE(lifecycle.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(lifecycle.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(workspace_restore_editor_runtime_facts_cleanup_after_rebind_and_remove) {
    const auto runtime_root = make_runtime_root("hola_editor_restore_cleanup");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "EditorRestoreRuntimeCleanupTest";
    ASSERT_TRUE(lifecycle.begin_launch(request).ok());

    PreparedEditorRestore prepared;
    ASSERT_TRUE(prepare_restored_editor_workspace(&prepared,
                                                  lifecycle,
                                                  runtime_root,
                                                  "editor.restore.primary"));

    auto& restored =
        const_cast<app::RestoredEditorWorkspace&>(prepared.catalog.editors().front());
    ASSERT_TRUE(restored.restored_from_recovery);
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));

    const std::string rebound_key = "editor.restore.rebound";
    const std::string rebound_prefix = editor_restore_fact_prefix(rebound_key);
    EditorSessionBridge bridge(&restored.editor, &lifecycle);
    ASSERT_TRUE(bridge.sync_workspace_entry(rebound_key, "hola.ide").ok());

    ASSERT_TRUE(!lifecycle.workspace_entry(prepared.binding_key).has_value());
    ASSERT_TRUE(lifecycle.session_fact(prepared.fact_prefix + ".path").empty());
    ASSERT_TRUE(lifecycle.session_fact(prepared.fact_prefix + ".dirty").empty());
    ASSERT_TRUE(lifecycle.session_fact(prepared.fact_prefix + ".selection_count").empty());
    ASSERT_TRUE(lifecycle.session_fact(prepared.fact_prefix + ".recovery_path").empty());

    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    rebound_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    const auto rebound_entry = lifecycle.workspace_entry(rebound_key);
    ASSERT_TRUE(rebound_entry.has_value());
    const std::string rebound_recovery_path = rebound_entry->recovery_path;
    ASSERT_TRUE(!rebound_recovery_path.empty());
    ASSERT_TRUE(std::filesystem::exists(rebound_recovery_path));

    ASSERT_TRUE(bridge.remove_workspace_entry(rebound_key).ok());
    ASSERT_TRUE(!lifecycle.workspace_entry(rebound_key).has_value());
    ASSERT_TRUE(!std::filesystem::exists(rebound_recovery_path));
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".path").empty());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".dirty").empty());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".selection_count").empty());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".undo_count").empty());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".recovery_path").empty());

    ASSERT_TRUE(lifecycle.finish_launch().ok());
    ASSERT_TRUE(lifecycle.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(lifecycle.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(workspace_restore_editor_command_context_routes_to_active_target_and_cleans_stale_bindings) {
    const auto runtime_root = make_runtime_root("hola_editor_restore_commands");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "EditorRestoreCommandContextTest";
    ASSERT_TRUE(lifecycle.begin_launch(request).ok());

    PreparedEditorRestore prepared;
    ASSERT_TRUE(prepare_restored_editor_workspace(&prepared,
                                                  lifecycle,
                                                  runtime_root,
                                                  "editor.restore.primary"));

    auto& restored =
        const_cast<app::RestoredEditorWorkspace&>(prepared.catalog.editors().front());
    ASSERT_TRUE(restored.restored_from_recovery);

    EditorCommandContextHost command_host;
    ASSERT_TRUE(command_host.attach_editor(prepared.binding_key, &restored.editor).ok());
    ASSERT_TRUE(command_host.take_over_panel(prepared.binding_key,
                                            "editor.restore.panel.primary").ok());
    ASSERT_TRUE(command_host.current_command_target() == &restored.editor);
    ASSERT_EQ(command_host.current_command_context(), prepared.binding_key);
    ASSERT_EQ(command_host.active_panel_host(), "editor.restore.panel.primary");

    const auto* undo_binding = command_host.palette().find_binding("edit.undo");
    ASSERT_TRUE(undo_binding != nullptr);
    ASSERT_EQ(undo_binding->context, prepared.binding_key);

    restored.editor.clear_selection();
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "0");

    ASSERT_TRUE(command_host.execute_command("edit.select_all", prepared.binding_key).ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(restored.editor.selection_count(), 1u);
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".selection_count"), "1");
    ASSERT_EQ(restored.editor.cursor().line, restored.editor.document().line_count() - 1);
    ASSERT_EQ(restored.editor.cursor().col,
              static_cast<u32>(
                  restored.editor.document()
                      .line_at(restored.editor.document().line_count() - 1)
                      .content.size()));

    ASSERT_TRUE(command_host.execute_command("edit.deselect_all", prepared.binding_key).ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(restored.editor.selection_count(), 0u);

    const std::string before_command_insert = restored.editor.document().full_text();
    ASSERT_TRUE(restored.editor.insert_text("\nprint('command')").ok());
    ASSERT_TRUE(restored.editor.is_dirty());
    ASSERT_EQ(restored.editor.dirty_tracker().undo_count(), 2u);

    ASSERT_TRUE(command_host.dispatch_key("Z", KeyModifier::Ctrl, prepared.binding_key).ok());
    ASSERT_EQ(restored.editor.document().full_text(), before_command_insert);
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".undo_count"), "1");
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".redo_count"), "1");

    const auto dirty_entry = lifecycle.workspace_entry(prepared.binding_key);
    ASSERT_TRUE(dirty_entry.has_value());
    const std::string recovery_path = dirty_entry->recovery_path;
    ASSERT_TRUE(!recovery_path.empty());
    ASSERT_TRUE(std::filesystem::exists(recovery_path));

    ASSERT_TRUE(command_host.dispatch_key("S", KeyModifier::Ctrl, prepared.binding_key).ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    prepared.binding_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_TRUE(!restored.editor.is_dirty());
    ASSERT_TRUE(!std::filesystem::exists(recovery_path));
    ASSERT_EQ(lifecycle.session_fact(prepared.fact_prefix + ".dirty"), "false");

    EditorSessionBridge bridge(&restored.editor, &lifecycle);
    const std::string rebound_key = "editor.restore.rebound";
    const std::string rebound_prefix = editor_restore_fact_prefix(rebound_key);
    ASSERT_TRUE(bridge.sync_workspace_entry(rebound_key, "hola.ide").ok());
    ASSERT_TRUE(command_host.rebind_editor(prepared.binding_key, rebound_key).ok());
    ASSERT_TRUE(command_host.take_over_panel(rebound_key,
                                            "editor.restore.panel.rebound").ok());

    ASSERT_TRUE(command_host.current_command_target() == &restored.editor);
    ASSERT_EQ(command_host.current_command_context(), rebound_key);
    ASSERT_EQ(command_host.active_panel_host(), "editor.restore.panel.rebound");
    ASSERT_TRUE(!lifecycle.workspace_entry(prepared.binding_key).has_value());
    ASSERT_TRUE(lifecycle.session_fact(prepared.fact_prefix + ".path").empty());
    ASSERT_TRUE(lifecycle.session_fact(prepared.fact_prefix + ".selection_count").empty());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    rebound_key,
                                                    restored.editor,
                                                    prepared.saved_path));

    const auto* rebound_save_binding = command_host.palette().find_binding("file.save");
    ASSERT_TRUE(rebound_save_binding != nullptr);
    ASSERT_EQ(rebound_save_binding->context, rebound_key);

    restored.editor.clear_selection();
    ASSERT_TRUE(command_host.execute_command("edit.select_all", rebound_key).ok());
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    rebound_key,
                                                    restored.editor,
                                                    prepared.saved_path));
    ASSERT_EQ(restored.editor.selection_count(), 1u);
    ASSERT_EQ(lifecycle.session_fact(rebound_prefix + ".selection_count"), "1");

    const std::string after_rebind_text = restored.editor.document().full_text();
    const u32 undo_count = restored.editor.dirty_tracker().undo_count();
    const auto stale_context = command_host.execute_command("edit.undo", prepared.binding_key);
    ASSERT_TRUE(!stale_context.ok());
    ASSERT_EQ(stale_context.error().code(), StatusCode::NotFound);
    ASSERT_EQ(restored.editor.document().full_text(), after_rebind_text);
    ASSERT_EQ(restored.editor.dirty_tracker().undo_count(), undo_count);

    ASSERT_TRUE(bridge.remove_workspace_entry(rebound_key).ok());
    ASSERT_TRUE(command_host.remove_editor(rebound_key).ok());
    ASSERT_TRUE(command_host.current_command_target() == nullptr);
    ASSERT_TRUE(command_host.current_command_context().empty());
    ASSERT_TRUE(command_host.active_panel_host().empty());
    ASSERT_TRUE(!lifecycle.workspace_entry(rebound_key).has_value());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".path").empty());
    ASSERT_TRUE(lifecycle.session_fact(rebound_prefix + ".selection_count").empty());
    ASSERT_TRUE(command_host.palette().find_binding("edit.undo") == nullptr);
    ASSERT_TRUE(command_host.palette().find_binding("file.save") == nullptr);

    const auto removed_context = command_host.execute_command("edit.select_all", rebound_key);
    ASSERT_TRUE(!removed_context.ok());
    ASSERT_EQ(removed_context.error().code(), StatusCode::FailedPrecondition);

    ASSERT_TRUE(lifecycle.finish_launch().ok());
    ASSERT_TRUE(lifecycle.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(lifecycle.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}

TEST(workspace_restore_editor_command_context_switches_between_restored_panels_reversibly) {
    const auto runtime_root = make_runtime_root("hola_editor_restore_panel_switch");
    ScopedEnvVar runtime_override("HOLA_HOME", runtime_root.string());

    LifecycleKernel lifecycle;
    LaunchRequest request;
    request.application_name = "EditorRestorePanelSwitchTest";
    ASSERT_TRUE(lifecycle.begin_launch(request).ok());

    SeededEditorRestoreEntry editor_a;
    ASSERT_TRUE(seed_editor_restore_entry(&editor_a,
                                          lifecycle,
                                          runtime_root,
                                          "editor.restore.alpha",
                                          "restored_alpha.lua",
                                          "print('alpha')\nreturn 'A'",
                                          "\n-- recovered alpha"));

    SeededEditorRestoreEntry editor_b;
    ASSERT_TRUE(seed_editor_restore_entry(&editor_b,
                                          lifecycle,
                                          runtime_root,
                                          "editor.restore.beta",
                                          "restored_beta.lua",
                                          "print('beta')\nreturn 'B'",
                                          "\n-- recovered beta"));

    SessionRestorePlan plan;
    plan.workspace_entries.push_back(editor_a.entry);
    plan.workspace_entries.push_back(editor_b.entry);

    app::WorkspaceRestoreCatalog catalog;
    app::WorkspaceRestorePolicy policy;
    const auto restore = catalog.restore(plan, policy, lifecycle);
    ASSERT_TRUE(restore.ok());
    ASSERT_EQ(restore.value().restored_editor_count, 2);
    ASSERT_EQ(static_cast<i32>(catalog.editors().size()), 2);

    auto& editors =
        const_cast<std::vector<app::RestoredEditorWorkspace>&>(catalog.editors());
    const auto find_restored = [&](std::string_view binding_key) -> app::RestoredEditorWorkspace* {
        for (auto& restored : editors) {
            if (restored.source_entry.binding_key == binding_key) {
                return &restored;
            }
        }
        return nullptr;
    };

    auto* restored_a = find_restored(editor_a.binding_key);
    auto* restored_b = find_restored(editor_b.binding_key);
    ASSERT_TRUE(restored_a != nullptr);
    ASSERT_TRUE(restored_b != nullptr);
    ASSERT_TRUE(restored_a->restored_from_recovery);
    ASSERT_TRUE(restored_b->restored_from_recovery);
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a.restored_text);
    ASSERT_EQ(restored_b->editor.document().full_text(), editor_b.restored_text);

    restored_a->editor.clear_selection();
    restored_b->editor.clear_selection();
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    editor_a.binding_key,
                                                    restored_a->editor,
                                                    editor_a.saved_path));
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    editor_b.binding_key,
                                                    restored_b->editor,
                                                    editor_b.saved_path));

    EditorCommandContextHost command_host;
    ASSERT_TRUE(command_host.attach_editor(editor_a.binding_key, &restored_a->editor).ok());
    ASSERT_TRUE(command_host.attach_editor(editor_b.binding_key, &restored_b->editor).ok());

    const auto assert_binding_context = [&](std::string_view binding_key) {
        const auto* select_all_binding = command_host.palette().find_binding("edit.select_all");
        const auto* undo_binding = command_host.palette().find_binding("edit.undo");
        const auto* save_binding = command_host.palette().find_binding("file.save");
        ASSERT_TRUE(select_all_binding != nullptr);
        ASSERT_TRUE(undo_binding != nullptr);
        ASSERT_TRUE(save_binding != nullptr);
        ASSERT_EQ(select_all_binding->context, binding_key);
        ASSERT_EQ(undo_binding->context, binding_key);
        ASSERT_EQ(save_binding->context, binding_key);
        return true;
    };

    ASSERT_TRUE(command_host.take_over_panel(editor_a.binding_key,
                                             "editor.restore.panel.alpha").ok());
    ASSERT_TRUE(command_host.current_command_target() == &restored_a->editor);
    ASSERT_EQ(command_host.current_command_context(), editor_a.binding_key);
    ASSERT_EQ(command_host.active_panel_host(), "editor.restore.panel.alpha");
    ASSERT_TRUE(assert_binding_context(editor_a.binding_key));

    const std::string editor_a_text_before_switch = restored_a->editor.document().full_text();
    const std::string editor_b_text_before_switch = restored_b->editor.document().full_text();
    ASSERT_TRUE(command_host.execute_command("edit.select_all", editor_a.binding_key).ok());
    ASSERT_EQ(restored_a->editor.selection_count(), 1u);
    ASSERT_EQ(restored_b->editor.selection_count(), 0u);
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a_text_before_switch);
    ASSERT_EQ(restored_b->editor.document().full_text(), editor_b_text_before_switch);

    ASSERT_TRUE(command_host.take_over_panel(editor_b.binding_key,
                                             "editor.restore.panel.beta").ok());
    ASSERT_TRUE(command_host.current_command_target() == &restored_b->editor);
    ASSERT_EQ(command_host.current_command_context(), editor_b.binding_key);
    ASSERT_EQ(command_host.active_panel_host(), "editor.restore.panel.beta");
    ASSERT_TRUE(assert_binding_context(editor_b.binding_key));

    const std::string editor_a_text_before_b_commands = restored_a->editor.document().full_text();
    const bool editor_a_dirty_before_b_commands = restored_a->editor.is_dirty();
    const u32 editor_a_selection_before_b_commands = restored_a->editor.selection_count();
    const u32 editor_a_audit_size_before_b_commands = restored_a->editor.audit_log().size();
    const u32 editor_b_audit_size_before_save = restored_b->editor.audit_log().size();

    ASSERT_TRUE(command_host.dispatch_key("A", KeyModifier::Ctrl, editor_b.binding_key).ok());
    ASSERT_EQ(restored_b->editor.selection_count(), 1u);
    ASSERT_EQ(restored_a->editor.selection_count(), editor_a_selection_before_b_commands);
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a_text_before_b_commands);

    ASSERT_TRUE(command_host.dispatch_key("Z", KeyModifier::Ctrl, editor_b.binding_key).ok());
    ASSERT_EQ(restored_b->editor.document().full_text(), editor_b.saved_text);
    ASSERT_TRUE(!restored_b->editor.is_dirty());
    ASSERT_EQ(restored_b->editor.dirty_tracker().undo_count(), 0u);
    ASSERT_EQ(restored_b->editor.dirty_tracker().redo_count(), 1u);
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a_text_before_b_commands);
    ASSERT_EQ(restored_a->editor.selection_count(), editor_a_selection_before_b_commands);
    ASSERT_EQ(restored_a->editor.is_dirty(), editor_a_dirty_before_b_commands);
    ASSERT_EQ(restored_a->editor.audit_log().size(), editor_a_audit_size_before_b_commands);

    ASSERT_TRUE(command_host.dispatch_key("S", KeyModifier::Ctrl, editor_b.binding_key).ok());
    ASSERT_EQ(restored_b->editor.audit_log().size(), editor_b_audit_size_before_save + 1);
    const auto* editor_b_last_save = restored_b->editor.audit_log().last_successful_save();
    ASSERT_TRUE(editor_b_last_save != nullptr);
    ASSERT_EQ(editor_b_last_save->file_path, editor_b.saved_path);
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a_text_before_b_commands);
    ASSERT_EQ(restored_a->editor.selection_count(), editor_a_selection_before_b_commands);
    ASSERT_EQ(restored_a->editor.is_dirty(), editor_a_dirty_before_b_commands);
    ASSERT_EQ(restored_a->editor.audit_log().size(), editor_a_audit_size_before_b_commands);
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    editor_a.binding_key,
                                                    restored_a->editor,
                                                    editor_a.saved_path));
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    editor_b.binding_key,
                                                    restored_b->editor,
                                                    editor_b.saved_path));

    const auto stale_command = command_host.execute_command("edit.undo", editor_a.binding_key);
    ASSERT_TRUE(!stale_command.ok());
    ASSERT_EQ(stale_command.error().code(), StatusCode::NotFound);
    const auto stale_key = command_host.dispatch_key("Z", KeyModifier::Ctrl, editor_a.binding_key);
    ASSERT_TRUE(!stale_key.ok());
    ASSERT_EQ(stale_key.error().code(), StatusCode::NotFound);
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a_text_before_b_commands);
    ASSERT_EQ(restored_b->editor.document().full_text(), editor_b.saved_text);

    const u32 editor_b_audit_size_after_save = restored_b->editor.audit_log().size();
    ASSERT_TRUE(command_host.take_over_panel(editor_a.binding_key,
                                             "editor.restore.panel.alpha").ok());
    ASSERT_TRUE(command_host.current_command_target() == &restored_a->editor);
    ASSERT_EQ(command_host.current_command_context(), editor_a.binding_key);
    ASSERT_EQ(command_host.active_panel_host(), "editor.restore.panel.alpha");
    ASSERT_TRUE(assert_binding_context(editor_a.binding_key));

    ASSERT_TRUE(command_host.dispatch_key("Z", KeyModifier::Ctrl, editor_a.binding_key).ok());
    ASSERT_EQ(restored_a->editor.document().full_text(), editor_a.saved_text);
    ASSERT_TRUE(!restored_a->editor.is_dirty());
    ASSERT_EQ(restored_a->editor.dirty_tracker().undo_count(), 0u);
    ASSERT_EQ(restored_a->editor.dirty_tracker().redo_count(), 1u);
    ASSERT_EQ(restored_b->editor.document().full_text(), editor_b.saved_text);
    ASSERT_EQ(restored_b->editor.audit_log().size(), editor_b_audit_size_after_save);
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    editor_a.binding_key,
                                                    restored_a->editor,
                                                    editor_a.saved_path));
    ASSERT_TRUE(assert_editor_restore_runtime_facts(lifecycle,
                                                    editor_b.binding_key,
                                                    restored_b->editor,
                                                    editor_b.saved_path));

    ASSERT_TRUE(lifecycle.finish_launch().ok());
    ASSERT_TRUE(lifecycle.begin_shutdown(ExitKind::Clean, "tests.shutdown").ok());
    ASSERT_TRUE(lifecycle.finish_shutdown().ok());

    std::filesystem::remove_all(runtime_root);
    return true;
}
