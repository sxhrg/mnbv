// hola/notebook/recovery_record.cpp
#include "hola/notebook/recovery_record.h"
#include "hola/core/logger.h"

#include <chrono>

namespace hola::notebook {

// ---------------------------------------------------------------------------
// 内部工具
// ---------------------------------------------------------------------------

static i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static bool skip_if_nested(JsonReader& r, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin)
        return r.skip_value().ok();
    return true;
}

// ---------------------------------------------------------------------------
// RecoveryCellEntry - serialize
// ---------------------------------------------------------------------------

Status RecoveryCellEntry::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("cell_id",         cell_id.to_string());
    w.write("source",          source);
    w.write("type",            static_cast<i64>(type));
    w.write("execution_count", static_cast<i64>(execution_count));
    w.key("outputs");
    w.begin_array();
    for (const auto& o : outputs) {
        auto s = o.serialize(w);
        (void)s;
    }
    w.end_array();
    w.end_object();
    return {};
}

// ---------------------------------------------------------------------------
// RecoveryCellEntry - deserialize
// ---------------------------------------------------------------------------

Result<RecoveryCellEntry> RecoveryCellEntry::deserialize(JsonReader& r) {
    // 调用方已经调用了 r.next() 并得到 ObjectBegin
    RecoveryCellEntry e;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error)
            return Status::parse_error("RecoveryCellEntry: unexpected end", "notebook");
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("RecoveryCellEntry: expected key", "notebook");

        std::string key(r.string_value());
        tok = r.next();

        if (key == "cell_id") {
            if (tok == JsonReader::Token::String) {
                auto res = CellId::parse(r.string_value());
                if (res.ok()) e.cell_id = res.value();
            }
        } else if (key == "source") {
            if (tok == JsonReader::Token::String)
                e.source = std::string(r.string_value());
        } else if (key == "type") {
            if (tok == JsonReader::Token::Number)
                e.type = static_cast<CellType>(r.integer_value());
        } else if (key == "execution_count") {
            if (tok == JsonReader::Token::Number)
                e.execution_count = static_cast<u32>(r.integer_value());
        } else if (key == "outputs") {
            if (tok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("RecoveryCellEntry: outputs must be array", "notebook");
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("RecoveryCellEntry: output item must be object", "notebook");
                auto res = CellOutput::deserialize(r);
                if (!res.ok()) return res.error();
                e.outputs.push_back(std::move(res.value()));
            }
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error())
        return Status::parse_error(r.error_message(), "notebook");

    return e;
}

// ---------------------------------------------------------------------------
// RecoveryRecord - 构造函数
// ---------------------------------------------------------------------------

RecoveryRecord::RecoveryRecord()
    : id_(RecoveryId::generate())
    , created_at_us_(now_us())
{}

RecoveryRecord::RecoveryRecord(SessionId session_id, RecoveryReason reason)
    : id_(RecoveryId::generate())
    , session_id_(session_id)
    , reason_(reason)
    , state_(RecoveryState::Pending)
    , created_at_us_(now_us())
    , applied_at_us_(0)
{}

// ---------------------------------------------------------------------------
// RecoveryRecord - Mutators
// ---------------------------------------------------------------------------

void RecoveryRecord::add_cell(RecoveryCellEntry entry) {
    cells_.push_back(std::move(entry));
}

void RecoveryRecord::mark_committed() {
    state_ = RecoveryState::Committed;
}

void RecoveryRecord::mark_applied() {
    state_         = RecoveryState::Applied;
    applied_at_us_ = now_us();
}

void RecoveryRecord::mark_discarded() {
    state_ = RecoveryState::Discarded;
}

void RecoveryRecord::mark_corrupted() {
    state_ = RecoveryState::Corrupted;
}

// ---------------------------------------------------------------------------
// RecoveryRecord - serialize
// ---------------------------------------------------------------------------

Status RecoveryRecord::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id",              id_.to_string());
    w.write("session_id",      session_id_.to_string());
    w.write("reason",          static_cast<i64>(reason_));
    w.write("state",           static_cast<i64>(state_));
    w.write("created_at_us",   created_at_us_);
    w.write("applied_at_us",   applied_at_us_);
    w.write("notebook_path",   notebook_path_);
    w.write("file_size_bytes", static_cast<i64>(file_size_bytes_));
    w.write("checksum",        checksum_);
    w.key("cells");
    w.begin_array();
    for (const auto& c : cells_) {
        auto s = c.serialize(w);
        (void)s;
    }
    w.end_array();
    w.end_object();
    return {};
}

// ---------------------------------------------------------------------------
// RecoveryRecord - deserialize
// ---------------------------------------------------------------------------

Result<RecoveryRecord> RecoveryRecord::deserialize(JsonReader& r) {
    // 调用方已经调用了 r.next() 并得到 ObjectBegin
    RecoveryRecord rec;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error)
            return Status::parse_error("RecoveryRecord: unexpected end", "notebook");
        if (tok != JsonReader::Token::Key)
            return Status::parse_error("RecoveryRecord: expected key", "notebook");

        std::string key(r.string_value());
        tok = r.next();

        if (key == "id") {
            if (tok == JsonReader::Token::String) {
                auto res = RecoveryId::parse(r.string_value());
                if (res.ok()) rec.id_ = res.value();
            }
        } else if (key == "session_id") {
            if (tok == JsonReader::Token::String) {
                auto res = SessionId::parse(r.string_value());
                if (res.ok()) rec.session_id_ = res.value();
            }
        } else if (key == "reason") {
            if (tok == JsonReader::Token::Number)
                rec.reason_ = static_cast<RecoveryReason>(r.integer_value());
        } else if (key == "state") {
            if (tok == JsonReader::Token::Number)
                rec.state_ = static_cast<RecoveryState>(r.integer_value());
        } else if (key == "created_at_us") {
            if (tok == JsonReader::Token::Number)
                rec.created_at_us_ = r.integer_value();
        } else if (key == "applied_at_us") {
            if (tok == JsonReader::Token::Number)
                rec.applied_at_us_ = r.integer_value();
        } else if (key == "notebook_path") {
            if (tok == JsonReader::Token::String)
                rec.notebook_path_ = std::string(r.string_value());
        } else if (key == "file_size_bytes") {
            if (tok == JsonReader::Token::Number)
                rec.file_size_bytes_ = static_cast<u64>(r.integer_value());
        } else if (key == "checksum") {
            if (tok == JsonReader::Token::String)
                rec.checksum_ = std::string(r.string_value());
        } else if (key == "cells") {
            if (tok != JsonReader::Token::ArrayBegin)
                return Status::parse_error("RecoveryRecord: cells must be array", "notebook");
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("RecoveryRecord: cell item must be object", "notebook");
                auto res = RecoveryCellEntry::deserialize(r);
                if (!res.ok()) return res.error();
                rec.cells_.push_back(std::move(res.value()));
            }
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error())
        return Status::parse_error(r.error_message(), "notebook");

    return rec;
}

} // namespace hola::notebook
