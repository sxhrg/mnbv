#pragma once

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace hola::ide {

enum class SaveTrigger : i32 {
    Manual = 0,
    AutoSave,
    Recovery,
};

struct SaveAuditEntry {
    StableId entry_id;
    std::string file_path;
    SaveTrigger trigger = SaveTrigger::Manual;
    bool success = false;
    u64 version_saved = 0;
    u64 size_bytes = 0;
    u32 line_count = 0;
    i64 started_at_us = 0;
    i64 completed_at_us = 0;
    std::string detail;

    Status serialize(JsonWriter& writer) const;
    static Result<SaveAuditEntry> deserialize(JsonReader& reader);
};

class SaveAuditLog {
public:
    const std::vector<SaveAuditEntry>& entries() const { return entries_; }
    u32 size() const { return static_cast<u32>(entries_.size()); }
    u32 max_entries() const { return max_entries_; }

    void set_max_entries(u32 max_entries);
    void record(SaveAuditEntry entry);
    void clear();

    const SaveAuditEntry* last_entry() const;
    const SaveAuditEntry* last_successful_save() const;

    Status serialize(JsonWriter& writer) const;
    static Result<SaveAuditLog> deserialize(JsonReader& reader);

private:
    void trim_to_limit();

    std::vector<SaveAuditEntry> entries_;
    u32 max_entries_ = 64;
};

namespace detail {

inline constexpr std::string_view kSaveAuditDomain = "ide.save_audit";

inline Result<SaveAuditEntry> parse_save_audit_entry_object(JsonReader& reader) {
    using Token = JsonReader::Token;

    SaveAuditEntry entry;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("SaveAuditEntry: expected key",
                                       std::string(kSaveAuditDomain));
        }

        const std::string key(reader.string_value());
        if (key == "entry_id") {
            if (reader.next() != Token::String) {
                return Status::parse_error("SaveAuditEntry: entry_id must be a string",
                                           std::string(kSaveAuditDomain));
            }
            auto parsed = StableId::parse(reader.string_value());
            if (!parsed.ok()) {
                return parsed.error();
            }
            entry.entry_id = parsed.value();
        } else if (key == "file_path") {
            if (reader.next() != Token::String) {
                return Status::parse_error("SaveAuditEntry: file_path must be a string",
                                           std::string(kSaveAuditDomain));
            }
            entry.file_path = std::string(reader.string_value());
        } else if (key == "trigger") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditEntry: trigger must be numeric",
                                           std::string(kSaveAuditDomain));
            }
            entry.trigger = static_cast<SaveTrigger>(reader.integer_value());
        } else if (key == "success") {
            if (reader.next() != Token::Bool) {
                return Status::parse_error("SaveAuditEntry: success must be boolean",
                                           std::string(kSaveAuditDomain));
            }
            entry.success = reader.bool_value();
        } else if (key == "version_saved") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditEntry: version_saved must be numeric",
                                           std::string(kSaveAuditDomain));
            }
            entry.version_saved = static_cast<u64>(reader.integer_value());
        } else if (key == "size_bytes") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditEntry: size_bytes must be numeric",
                                           std::string(kSaveAuditDomain));
            }
            entry.size_bytes = static_cast<u64>(reader.integer_value());
        } else if (key == "line_count") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditEntry: line_count must be numeric",
                                           std::string(kSaveAuditDomain));
            }
            entry.line_count = static_cast<u32>(reader.integer_value());
        } else if (key == "started_at_us") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditEntry: started_at_us must be numeric",
                                           std::string(kSaveAuditDomain));
            }
            entry.started_at_us = reader.integer_value();
        } else if (key == "completed_at_us") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditEntry: completed_at_us must be numeric",
                                           std::string(kSaveAuditDomain));
            }
            entry.completed_at_us = reader.integer_value();
        } else if (key == "detail") {
            if (reader.next() != Token::String) {
                return Status::parse_error("SaveAuditEntry: detail must be a string",
                                           std::string(kSaveAuditDomain));
            }
            entry.detail = std::string(reader.string_value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return entry;
}

} // namespace detail

inline Status SaveAuditEntry::serialize(JsonWriter& writer) const {
    writer.begin_object();
    writer.write("entry_id", entry_id.to_string());
    writer.write("file_path", file_path);
    writer.write("trigger", static_cast<i64>(trigger));
    writer.write("success", success);
    writer.write("version_saved", static_cast<i64>(version_saved));
    writer.write("size_bytes", static_cast<i64>(size_bytes));
    writer.write("line_count", static_cast<i64>(line_count));
    writer.write("started_at_us", started_at_us);
    writer.write("completed_at_us", completed_at_us);
    writer.write("detail", detail);
    writer.end_object();
    return {};
}

inline Result<SaveAuditEntry> SaveAuditEntry::deserialize(JsonReader& reader) {
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("SaveAuditEntry: expected '{'",
                                   std::string(detail::kSaveAuditDomain));
    }
    return detail::parse_save_audit_entry_object(reader);
}

inline void SaveAuditLog::set_max_entries(u32 max_entries) {
    max_entries_ = max_entries;
    trim_to_limit();
}

inline void SaveAuditLog::record(SaveAuditEntry entry) {
    if (entry.entry_id.is_nil()) {
        entry.entry_id = StableId::generate();
    }
    entries_.push_back(std::move(entry));
    trim_to_limit();
}

inline void SaveAuditLog::clear() {
    entries_.clear();
}

inline const SaveAuditEntry* SaveAuditLog::last_entry() const {
    return entries_.empty() ? nullptr : &entries_.back();
}

inline const SaveAuditEntry* SaveAuditLog::last_successful_save() const {
    for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
        if (it->success) {
            return &(*it);
        }
    }
    return nullptr;
}

inline Status SaveAuditLog::serialize(JsonWriter& writer) const {
    writer.begin_object();
    writer.write("max_entries", static_cast<i64>(max_entries_));
    writer.key("entries");
    writer.begin_array();
    for (const auto& entry : entries_) {
        const auto status = entry.serialize(writer);
        if (!status.ok()) {
            return status;
        }
    }
    writer.end_array();
    writer.end_object();
    return {};
}

inline Result<SaveAuditLog> SaveAuditLog::deserialize(JsonReader& reader) {
    using Token = JsonReader::Token;

    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("SaveAuditLog: expected '{'",
                                   std::string(detail::kSaveAuditDomain));
    }

    SaveAuditLog log;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("SaveAuditLog: expected key",
                                       std::string(detail::kSaveAuditDomain));
        }

        const std::string key(reader.string_value());
        if (key == "max_entries") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("SaveAuditLog: max_entries must be numeric",
                                           std::string(detail::kSaveAuditDomain));
            }
            log.max_entries_ = static_cast<u32>(reader.integer_value());
        } else if (key == "entries") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("SaveAuditLog: entries must be an array",
                                           std::string(detail::kSaveAuditDomain));
            }
            while (true) {
                const auto entry_token = reader.next();
                if (entry_token == Token::ArrayEnd) {
                    break;
                }
                if (entry_token != Token::ObjectBegin) {
                    return Status::parse_error("SaveAuditLog: entry must be an object",
                                               std::string(detail::kSaveAuditDomain));
                }

                auto entry = detail::parse_save_audit_entry_object(reader);
                if (!entry.ok()) {
                    return entry.error();
                }
                log.entries_.push_back(std::move(entry.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    log.trim_to_limit();
    return log;
}

inline void SaveAuditLog::trim_to_limit() {
    if (max_entries_ == 0) {
        entries_.clear();
        return;
    }
    if (entries_.size() <= max_entries_) {
        return;
    }
    entries_.erase(entries_.begin(),
                   entries_.begin() +
                       static_cast<std::ptrdiff_t>(entries_.size() - max_entries_));
}

} // namespace hola::ide
