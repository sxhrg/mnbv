// hola/ide/dirty_tracker.cpp - dirty state tracker implementation
#include "hola/ide/dirty_tracker.h"
#include "hola/core/logger.h"

#include <chrono>

namespace hola::ide {

static i64 now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

// ---- EditRecord serialization ----

Status EditRecord::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("op",           static_cast<i64>(op));
    w.write("line",         static_cast<i64>(line));
    w.write("col",          static_cast<i64>(col));
    w.write("end_line",     static_cast<i64>(end_line));
    w.write("end_col",      static_cast<i64>(end_col));
    w.write("old_text",     old_text);
    w.write("new_text",     new_text);
    w.write("timestamp_us", timestamp_us);
    w.end_object();
    return {};
}

Result<EditRecord> EditRecord::deserialize(hola::JsonReader& r) {
    using Token = hola::JsonReader::Token;

    if (r.next() != Token::ObjectBegin)
        return Status::parse_error("EditRecord: expected '{'");

    EditRecord rec;
    while (true) {
        Token t = r.next();
        if (t == Token::ObjectEnd) break;
        if (t != Token::Key)
            return Status::parse_error("EditRecord: expected key");

        std::string key{r.string_value()};
        if (key == "op") {
            r.next();
            rec.op = static_cast<EditOperation>(r.integer_value());
        } else if (key == "line") {
            r.next();
            rec.line = static_cast<u32>(r.integer_value());
        } else if (key == "col") {
            r.next();
            rec.col = static_cast<u32>(r.integer_value());
        } else if (key == "end_line") {
            r.next();
            rec.end_line = static_cast<u32>(r.integer_value());
        } else if (key == "end_col") {
            r.next();
            rec.end_col = static_cast<u32>(r.integer_value());
        } else if (key == "old_text") {
            r.next();
            rec.old_text = std::string{r.string_value()};
        } else if (key == "new_text") {
            r.next();
            rec.new_text = std::string{r.string_value()};
        } else if (key == "timestamp_us") {
            r.next();
            rec.timestamp_us = r.integer_value();
        } else {
            r.skip_value();
        }
    }
    return rec;
}

// ---- DirtyTracker constructors ----

DirtyTracker::DirtyTracker() {
    id_ = DirtyRecordId::generate();
}

DirtyTracker::DirtyTracker(DocumentId doc_id)
    : DirtyTracker()
{
    document_id_ = doc_id;
}

// ---- record_edit ----

void DirtyTracker::record_edit(EditRecord rec) {
    redo_stack_.clear();

    if (rec.timestamp_us == 0)
        rec.timestamp_us = now_us();

    undo_stack_.push_back(std::move(rec));

    // Trim to max depth
    while (undo_stack_.size() > max_undo_depth_)
        undo_stack_.erase(undo_stack_.begin());

    ++current_version_;
    is_dirty_ = (current_version_ != save_version_);
}

// ---- undo ----

Result<EditRecord> DirtyTracker::undo() {
    if (undo_stack_.empty())
        return Status::failed_precondition("undo stack is empty");

    EditRecord rec = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    redo_stack_.push_back(rec);

    // version tracks logical position; decrement toward save_version
    if (current_version_ > 0)
        --current_version_;
    is_dirty_ = (current_version_ != save_version_);
    return rec;
}

// ---- redo ----

Result<EditRecord> DirtyTracker::redo() {
    if (redo_stack_.empty())
        return Status::failed_precondition("redo stack is empty");

    EditRecord rec = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    undo_stack_.push_back(rec);

    ++current_version_;
    is_dirty_ = (current_version_ != save_version_);
    return rec;
}

// ---- mark_saved ----

void DirtyTracker::mark_saved() {
    save_version_ = current_version_;
    is_dirty_     = false;
    last_save_us_ = now_us();
}

// ---- clear_history ----

void DirtyTracker::clear_history() {
    undo_stack_.clear();
    redo_stack_.clear();
}

// ---- serialize ----

Status DirtyTracker::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("id",              id_.to_string());
    w.write("document_id",     document_id_.to_string());
    w.write("is_dirty",        is_dirty_);
    w.write("save_version",    static_cast<i64>(save_version_));
    w.write("current_version", static_cast<i64>(current_version_));
    w.write("last_save_us",    last_save_us_);
    w.write("max_undo_depth",  static_cast<i64>(max_undo_depth_));

    w.key("undo_stack");
    w.begin_array();
    for (auto& rec : undo_stack_) {
        auto s = rec.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();

    w.key("redo_stack");
    w.begin_array();
    for (auto& rec : redo_stack_) {
        auto s = rec.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();

    w.end_object();
    return {};
}

// ---- deserialize ----

Result<DirtyTracker> DirtyTracker::deserialize(hola::JsonReader& r) {
    using Token = hola::JsonReader::Token;

    if (r.next() != Token::ObjectBegin)
        return Status::parse_error("DirtyTracker: expected '{'");

    DirtyTracker dt;
    while (true) {
        Token t = r.next();
        if (t == Token::ObjectEnd) break;
        if (t != Token::Key)
            return Status::parse_error("DirtyTracker: expected key");

        std::string key{r.string_value()};
        if (key == "id") {
            r.next();
            auto res = DirtyRecordId::parse(r.string_value());
            if (!res) return res.error();
            dt.id_ = res.value();
        } else if (key == "document_id") {
            r.next();
            auto res = DocumentId::parse(r.string_value());
            if (!res) return res.error();
            dt.document_id_ = res.value();
        } else if (key == "is_dirty") {
            r.next();
            dt.is_dirty_ = r.bool_value();
        } else if (key == "save_version") {
            r.next();
            dt.save_version_ = static_cast<u64>(r.integer_value());
        } else if (key == "current_version") {
            r.next();
            dt.current_version_ = static_cast<u64>(r.integer_value());
        } else if (key == "last_save_us") {
            r.next();
            dt.last_save_us_ = r.integer_value();
        } else if (key == "max_undo_depth") {
            r.next();
            dt.max_undo_depth_ = static_cast<u32>(r.integer_value());
        } else if (key == "undo_stack" || key == "redo_stack") {
            if (r.next() != Token::ArrayBegin)
                return Status::parse_error("DirtyTracker: expected '[' for stack");
            auto& stack = (key == "undo_stack") ? dt.undo_stack_ : dt.redo_stack_;
            while (true) {
                // peek
                Token pt = r.next();
                if (pt == Token::ArrayEnd) break;
                // EditRecord::deserialize expects to call r.next() itself for '{'
                // but we already consumed the '{' token — reconstruct by checking
                if (pt != Token::ObjectBegin)
                    return Status::parse_error("DirtyTracker: expected '{' in stack");

                // We need to parse the object manually since we already consumed '{'
                EditRecord rec;
                while (true) {
                    Token ft = r.next();
                    if (ft == Token::ObjectEnd) break;
                    if (ft != Token::Key)
                        return Status::parse_error("EditRecord: expected key");
                    std::string fk{r.string_value()};
                    if (fk == "op") {
                        r.next(); rec.op = static_cast<EditOperation>(r.integer_value());
                    } else if (fk == "line") {
                        r.next(); rec.line = static_cast<u32>(r.integer_value());
                    } else if (fk == "col") {
                        r.next(); rec.col = static_cast<u32>(r.integer_value());
                    } else if (fk == "end_line") {
                        r.next(); rec.end_line = static_cast<u32>(r.integer_value());
                    } else if (fk == "end_col") {
                        r.next(); rec.end_col = static_cast<u32>(r.integer_value());
                    } else if (fk == "old_text") {
                        r.next(); rec.old_text = std::string{r.string_value()};
                    } else if (fk == "new_text") {
                        r.next(); rec.new_text = std::string{r.string_value()};
                    } else if (fk == "timestamp_us") {
                        r.next(); rec.timestamp_us = r.integer_value();
                    } else {
                        r.skip_value();
                    }
                }
                stack.push_back(std::move(rec));
            }
        } else {
            r.skip_value();
        }
    }
    return dt;
}

} // namespace hola::ide
