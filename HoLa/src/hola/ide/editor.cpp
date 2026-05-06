#include "hola/ide/editor.h"

#include "hola/core/logger.h"
#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"
#include "hola/ide/editor_session_bridge.h"

namespace hola::ide {

namespace {

constexpr std::string_view kDomain = "ide.editor";

std::string editor_mode_name(EditorMode mode) {
    switch (mode) {
        case EditorMode::Normal: return "normal";
        case EditorMode::Insert: return "insert";
        case EditorMode::Visual: return "visual";
        case EditorMode::Command: return "command";
        case EditorMode::ReadOnly: return "read_only";
        default: return "normal";
    }
}

EditorMode editor_mode_from_name(std::string_view name) {
    if (name == "insert") {
        return EditorMode::Insert;
    }
    if (name == "visual") {
        return EditorMode::Visual;
    }
    if (name == "command") {
        return EditorMode::Command;
    }
    if (name == "read_only") {
        return EditorMode::ReadOnly;
    }
    return EditorMode::Normal;
}

} // namespace

Editor::Editor()
    : id_(EditorId::generate())
    , document_()
    , dirty_tracker_(document_.id()) {}

Editor::Editor(DocumentType type, std::string path)
    : id_(EditorId::generate())
    , document_(type, std::move(path))
    , dirty_tracker_(document_.id()) {}

void Editor::bind_runtime_lifecycle_sync(RuntimeLifecycleSyncContext context) {
    runtime_lifecycle_sync_ = std::move(context);
}

void Editor::clear_runtime_lifecycle_sync() {
    runtime_lifecycle_sync_ = {};
}

void Editor::sync_runtime_lifecycle_state_if_configured() {
    if (runtime_lifecycle_sync_.lifecycle == nullptr ||
        runtime_lifecycle_sync_.fact_prefix.empty()) {
        return;
    }

    EditorSessionBridge bridge(this, runtime_lifecycle_sync_.lifecycle);
    const auto workspace_status = bridge.sync_workspace_entry(runtime_lifecycle_sync_.binding_key,
                                                              runtime_lifecycle_sync_.surface);
    if (!workspace_status.ok()) {
        HOLA_WARN("Editor runtime workspace sync failed: %s",
                  workspace_status.error().to_string().c_str());
    }

    const auto facts_status = bridge.sync_session_facts(runtime_lifecycle_sync_.fact_prefix);
    if (!facts_status.ok()) {
        HOLA_WARN("Editor runtime fact sync failed: %s",
                  facts_status.error().to_string().c_str());
    }
}

Result<void> Editor::set_cursor(u32 line, u32 col) {
    if (line >= document_.line_count()) {
        return Status::invalid_argument("cursor line is out of range", std::string(kDomain));
    }
    const auto& text_line = document_.line_at(line);
    cursor_.line = line;
    cursor_.col = std::min<u32>(col, static_cast<u32>(text_line.content.size()));
    sync_runtime_lifecycle_state_if_configured();
    return {};
}

Result<void> Editor::select_range(u32 start_line, u32 start_col, u32 end_line, u32 end_col) {
    if (start_line >= document_.line_count() || end_line >= document_.line_count()) {
        return Status::invalid_argument("selection line is out of range", std::string(kDomain));
    }

    EditorSelection selection{start_line, start_col, end_line, end_col};
    normalize_selection(selection);
    selections_.clear();
    selections_.push_back(selection);
    cursor_.line = selection.end_line;
    cursor_.col = selection.end_col;
    sync_runtime_lifecycle_state_if_configured();
    return {};
}

Result<void> Editor::select_all() {
    const u32 last_line = document_.line_count() - 1;
    const auto& line = document_.line_at(last_line);
    return select_range(0, 0, last_line, static_cast<u32>(line.content.size()));
}

void Editor::clear_selection() {
    clear_selection_internal(true);
}

Result<EditRecord> Editor::insert_text(std::string text) {
    if (!selections_.empty()) {
        const auto deleted = delete_selection();
        if (!deleted.ok()) {
            return deleted.error();
        }
    }

    EditRecord record;
    record.op = EditOperation::Insert;
    record.line = cursor_.line;
    record.col = cursor_.col;
    record.new_text = std::move(text);
    const auto end_cursor = advance_cursor(cursor_, record.new_text);
    record.end_line = end_cursor.line;
    record.end_col = end_cursor.col;

    HOLA_TRY(apply_forward(record));
    dirty_tracker_.record_edit(record);
    sync_runtime_lifecycle_state_if_configured();
    return record;
}

Result<EditRecord> Editor::delete_selection() {
    if (selections_.empty()) {
        return Status::failed_precondition("selection is empty", std::string(kDomain));
    }

    EditorSelection selection = selections_.front();
    normalize_selection(selection);

    EditRecord record;
    record.op = EditOperation::Delete;
    record.line = selection.start_line;
    record.col = selection.start_col;
    record.end_line = selection.end_line;
    record.end_col = selection.end_col;
    record.old_text = text_in_selection(selection);

    HOLA_TRY(apply_forward(record));
    dirty_tracker_.record_edit(record);
    sync_runtime_lifecycle_state_if_configured();
    return record;
}

Result<EditRecord> Editor::undo() {
    auto record = dirty_tracker_.undo();
    if (!record.ok()) {
        return record.error();
    }
    HOLA_TRY(apply_inverse(record.value()));
    sync_runtime_lifecycle_state_if_configured();
    return record.value();
}

Result<EditRecord> Editor::redo() {
    auto record = dirty_tracker_.redo();
    if (!record.ok()) {
        return record.error();
    }
    HOLA_TRY(apply_forward(record.value()));
    sync_runtime_lifecycle_state_if_configured();
    return record.value();
}

Result<void> Editor::load(std::string_view path_value) {
    const auto text = io::read_text_file(path_value);
    if (!text.ok()) {
        return text.error();
    }

    document_ = DocumentModel(document_.type(), path::normalize(path_value));
    HOLA_TRY(document_.set_full_text(text.value()));
    dirty_tracker_ = DirtyTracker(document_.id());
    dirty_tracker_.mark_saved();
    audit_log_.clear();
    metadata_.clear();
    selections_.clear();
    cursor_ = {};
    sync_runtime_lifecycle_state_if_configured();
    return {};
}

Result<void> Editor::save(std::string_view path_value, SaveTrigger trigger) {
    const std::string normalized_path = path::normalize(path_value);
    const auto write_result = io::write_text_file(normalized_path, document_.full_text());

    SaveAuditEntry entry;
    entry.file_path = normalized_path;
    entry.trigger = trigger;
    entry.version_saved = document_.version();
    entry.size_bytes = document_.size_bytes();
    entry.line_count = document_.line_count();
    entry.success = write_result.ok();
    entry.detail = write_result.ok() ? "saved" : write_result.error().to_string();
    audit_log_.record(std::move(entry));

    if (!write_result.ok()) {
        return write_result.error();
    }

    document_.set_file_path(normalized_path);
    dirty_tracker_.mark_saved();
    sync_runtime_lifecycle_state_if_configured();
    return {};
}

Status Editor::serialize(hola::JsonWriter& writer) const {
    writer.begin_object();
    writer.write("id", id_.to_string());
    writer.write("mode", editor_mode_name(mode_));
    writer.write("cursor_line", static_cast<i64>(cursor_.line));
    writer.write("cursor_col", static_cast<i64>(cursor_.col));

    writer.key("document");
    HOLA_TRY(document_.serialize(writer));

    writer.key("dirty_tracker");
    HOLA_TRY(dirty_tracker_.serialize(writer));

    writer.key("audit_log");
    HOLA_TRY(audit_log_.serialize(writer));

    writer.key("metadata");
    writer.begin_object();
    for (const auto& [key, value] : metadata_) {
        writer.write(key, value);
    }
    writer.end_object();

    writer.key("selections");
    writer.begin_array();
    for (const auto& selection : selections_) {
        writer.begin_object();
        writer.write("start_line", static_cast<i64>(selection.start_line));
        writer.write("start_col", static_cast<i64>(selection.start_col));
        writer.write("end_line", static_cast<i64>(selection.end_line));
        writer.write("end_col", static_cast<i64>(selection.end_col));
        writer.end_object();
    }
    writer.end_array();

    writer.end_object();
    return {};
}

Result<Editor> Editor::deserialize(hola::JsonReader& reader) {
    using Token = hola::JsonReader::Token;

    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("Editor: expected '{'", std::string(kDomain));
    }

    Editor editor;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            return editor;
        }
        if (token != Token::Key) {
            return Status::parse_error("Editor: expected key", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        if (key == "id") {
            if (reader.next() != Token::String) {
                return Status::parse_error("Editor: id must be string", std::string(kDomain));
            }
            auto parsed = EditorId::parse(reader.string_value());
            if (!parsed.ok()) {
                return parsed.error();
            }
            editor.id_ = parsed.value();
        } else if (key == "mode") {
            if (reader.next() != Token::String) {
                return Status::parse_error("Editor: mode must be string", std::string(kDomain));
            }
            editor.mode_ = editor_mode_from_name(reader.string_value());
        } else if (key == "cursor_line") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("Editor: cursor_line must be numeric", std::string(kDomain));
            }
            editor.cursor_.line = static_cast<u32>(reader.integer_value());
        } else if (key == "cursor_col") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("Editor: cursor_col must be numeric", std::string(kDomain));
            }
            editor.cursor_.col = static_cast<u32>(reader.integer_value());
        } else if (key == "document") {
            auto document = DocumentModel::deserialize(reader);
            if (!document.ok()) {
                return document.error();
            }
            editor.document_ = std::move(document.value());
        } else if (key == "dirty_tracker") {
            auto tracker = DirtyTracker::deserialize(reader);
            if (!tracker.ok()) {
                return tracker.error();
            }
            editor.dirty_tracker_ = std::move(tracker.value());
        } else if (key == "audit_log") {
            auto audit = SaveAuditLog::deserialize(reader);
            if (!audit.ok()) {
                return audit.error();
            }
            editor.audit_log_ = std::move(audit.value());
        } else if (key == "metadata") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("Editor: metadata must be object", std::string(kDomain));
            }
            editor.metadata_.clear();
            while (true) {
                const auto metadata_token = reader.next();
                if (metadata_token == Token::ObjectEnd) {
                    break;
                }
                if (metadata_token != Token::Key) {
                    return Status::parse_error("Editor: metadata expected key", std::string(kDomain));
                }
                const std::string metadata_key(reader.string_value());
                if (reader.next() != Token::String) {
                    return Status::parse_error("Editor: metadata value must be string",
                                               std::string(kDomain));
                }
                editor.metadata_[metadata_key] = std::string(reader.string_value());
            }
        } else if (key == "selections") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("Editor: selections must be array", std::string(kDomain));
            }
            editor.selections_.clear();
            while (true) {
                const auto selection_token = reader.next();
                if (selection_token == Token::ArrayEnd) {
                    break;
                }
                if (selection_token != Token::ObjectBegin) {
                    return Status::parse_error("Editor: selection must be object",
                                               std::string(kDomain));
                }
                EditorSelection selection;
                while (true) {
                    const auto field_token = reader.next();
                    if (field_token == Token::ObjectEnd) {
                        normalize_selection(selection);
                        editor.selections_.push_back(selection);
                        break;
                    }
                    if (field_token != Token::Key) {
                        return Status::parse_error("Editor: selection expected key",
                                                   std::string(kDomain));
                    }
                    const std::string field(reader.string_value());
                    if (reader.next() != Token::Number) {
                        return Status::parse_error("Editor: selection field must be numeric",
                                                   std::string(kDomain));
                    }
                    const auto value = static_cast<u32>(reader.integer_value());
                    if (field == "start_line") {
                        selection.start_line = value;
                    } else if (field == "start_col") {
                        selection.start_col = value;
                    } else if (field == "end_line") {
                        selection.end_line = value;
                    } else if (field == "end_col") {
                        selection.end_col = value;
                    }
                }
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
}

Result<void> Editor::apply_forward(const EditRecord& record) {
    switch (record.op) {
        case EditOperation::Insert:
        case EditOperation::Paste:
            HOLA_TRY(document_.insert_text(record.line, record.col, record.new_text));
            cursor_ = advance_cursor(EditorCursor{record.line, record.col}, record.new_text);
            break;
        case EditOperation::Delete:
        case EditOperation::Cut:
            HOLA_TRY(document_.delete_range(record.line, record.col, record.end_line, record.end_col));
            cursor_ = {record.line, record.col};
            break;
        case EditOperation::Replace:
            HOLA_TRY(document_.delete_range(record.line, record.col, record.end_line, record.end_col));
            HOLA_TRY(document_.insert_text(record.line, record.col, record.new_text));
            cursor_ = advance_cursor(EditorCursor{record.line, record.col}, record.new_text);
            break;
        default:
            return Status::unsupported("unsupported edit replay operation", std::string(kDomain));
    }
    clear_selection_internal(false);
    return {};
}

Result<void> Editor::apply_inverse(const EditRecord& record) {
    switch (record.op) {
        case EditOperation::Insert:
        case EditOperation::Paste:
            HOLA_TRY(document_.delete_range(record.line, record.col, record.end_line, record.end_col));
            cursor_ = {record.line, record.col};
            break;
        case EditOperation::Delete:
        case EditOperation::Cut:
            HOLA_TRY(document_.insert_text(record.line, record.col, record.old_text));
            cursor_ = advance_cursor(EditorCursor{record.line, record.col}, record.old_text);
            break;
        case EditOperation::Replace: {
            const auto replacement_end =
                advance_cursor(EditorCursor{record.line, record.col}, record.new_text);
            HOLA_TRY(document_.delete_range(record.line, record.col, replacement_end.line, replacement_end.col));
            HOLA_TRY(document_.insert_text(record.line, record.col, record.old_text));
            cursor_ = advance_cursor(EditorCursor{record.line, record.col}, record.old_text);
            break;
        }
        default:
            return Status::unsupported("unsupported inverse edit replay operation",
                                       std::string(kDomain));
    }
    clear_selection_internal(false);
    return {};
}

void Editor::clear_selection_internal(bool sync_runtime) {
    selections_.clear();
    if (sync_runtime) {
        sync_runtime_lifecycle_state_if_configured();
    }
}

std::string Editor::text_in_selection(const EditorSelection& selection) const {
    if (selection.start_line == selection.end_line) {
        const auto& line = document_.line_at(selection.start_line).content;
        const u32 start = std::min<u32>(selection.start_col, static_cast<u32>(line.size()));
        const u32 end = std::min<u32>(selection.end_col, static_cast<u32>(line.size()));
        return line.substr(start, end - start);
    }

    std::string text;
    for (u32 line = selection.start_line; line <= selection.end_line; ++line) {
        const auto& content = document_.line_at(line).content;
        if (line == selection.start_line) {
            const u32 start = std::min<u32>(selection.start_col, static_cast<u32>(content.size()));
            text += content.substr(start);
        } else if (line == selection.end_line) {
            const u32 end = std::min<u32>(selection.end_col, static_cast<u32>(content.size()));
            text += content.substr(0, end);
        } else {
            text += content;
        }
        if (line != selection.end_line) {
            text += '\n';
        }
    }
    return text;
}

EditorCursor Editor::advance_cursor(const EditorCursor& start, std::string_view text) {
    EditorCursor cursor = start;
    for (char ch : text) {
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            ++cursor.line;
            cursor.col = 0;
        } else {
            ++cursor.col;
        }
    }
    return cursor;
}

void Editor::normalize_selection(EditorSelection& selection) {
    if (selection.start_line > selection.end_line ||
        (selection.start_line == selection.end_line && selection.start_col > selection.end_col)) {
        std::swap(selection.start_line, selection.end_line);
        std::swap(selection.start_col, selection.end_col);
    }
}

} // namespace hola::ide
