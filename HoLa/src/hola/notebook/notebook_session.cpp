// hola/notebook/notebook_session.cpp
#include "hola/notebook/notebook_session.h"

#include "hola/core/logger.h"
#include "hola/core/path_utils.h"
#include "hola/notebook/notebook_session_bridge.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <utility>

namespace hola::notebook {

namespace {

i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool skip_if_nested(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return true;
}

std::string display_name_from_path(std::string_view notebook_path) {
    if (notebook_path.empty()) {
        return {};
    }
    const auto name = path::filename(notebook_path);
    return name.empty() ? std::string(notebook_path) : std::string(name);
}

void serialize_kernel(JsonWriter& writer, const KernelInfo& kernel) {
    writer.begin_object();
    writer.write("type", static_cast<i64>(kernel.type));
    writer.write("name", kernel.name);
    writer.write("version", kernel.version);
    writer.write("display_name", kernel.display_name);
    writer.write("language", kernel.language);
    writer.end_object();
}

KernelInfo deserialize_kernel(JsonReader& reader) {
    KernelInfo kernel;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token == JsonReader::Token::End || token == JsonReader::Token::Error) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            break;
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (key == "type" && value_token == JsonReader::Token::Number) {
            kernel.type = static_cast<KernelType>(reader.integer_value());
        } else if (key == "name" && value_token == JsonReader::Token::String) {
            kernel.name = std::string(reader.string_value());
        } else if (key == "version" && value_token == JsonReader::Token::String) {
            kernel.version = std::string(reader.string_value());
        } else if (key == "display_name" && value_token == JsonReader::Token::String) {
            kernel.display_name = std::string(reader.string_value());
        } else if (key == "language" && value_token == JsonReader::Token::String) {
            kernel.language = std::string(reader.string_value());
        } else {
            skip_if_nested(reader, value_token);
        }
    }
    return kernel;
}

} // namespace

NotebookSession::NotebookSession()
    : id_(SessionId::generate())
    , created_at_us_(now_us())
    , last_activity_us_(created_at_us_)
    , session_cancel_(std::make_shared<CancelToken>()) {
    kernel_.type = KernelType::Native;
    kernel_.name = "native";
    kernel_.version = "1.0.0";
    kernel_.display_name = "Native Kernel";
    kernel_.language = "hola";
    state_ = SessionState::Ready;
}

NotebookSession::NotebookSession(KernelInfo kernel, std::string notebook_path)
    : id_(SessionId::generate())
    , kernel_(std::move(kernel))
    , created_at_us_(now_us())
    , last_activity_us_(created_at_us_)
    , session_cancel_(std::make_shared<CancelToken>()) {
    if (!notebook_path.empty()) {
        notebook_path_ = path::normalize(notebook_path);
        title_ = display_name_from_path(notebook_path_);
    }
    state_ = SessionState::Ready;
}

const RecoveryRecord* NotebookSession::latest_recovery() const {
    if (recovery_records_.empty()) {
        return nullptr;
    }
    return &recovery_records_.back();
}

void NotebookSession::touch() {
    last_activity_us_ = now_us();
}

void NotebookSession::bind_runtime_lifecycle_sync(RuntimeLifecycleSyncContext context) {
    runtime_lifecycle_sync_ = std::move(context);
}

void NotebookSession::clear_runtime_lifecycle_sync() {
    runtime_lifecycle_sync_ = {};
}

void NotebookSession::sync_runtime_lifecycle_state_if_configured() {
    if (runtime_lifecycle_sync_.lifecycle == nullptr ||
        runtime_lifecycle_sync_.fact_prefix.empty()) {
        return;
    }

    NotebookSessionBridge bridge(this, runtime_lifecycle_sync_.lifecycle);
    const auto workspace_status = bridge.sync_workspace_entry(runtime_lifecycle_sync_.binding_key,
                                                              runtime_lifecycle_sync_.surface);
    if (!workspace_status.ok()) {
        HOLA_WARN("Notebook runtime workspace sync failed: %s",
                  workspace_status.error().to_string().c_str());
    }

    const auto facts_status = bridge.sync_session_facts(runtime_lifecycle_sync_.fact_prefix,
                                                        runtime_lifecycle_sync_.binding_key,
                                                        runtime_lifecycle_sync_.surface);
    if (!facts_status.ok()) {
        HOLA_WARN("Notebook runtime fact sync failed: %s",
                  facts_status.error().to_string().c_str());
    }
}

void NotebookSession::mark_modified() {
    modified_ = true;
    touch();
    sync_runtime_lifecycle_state_if_configured();
}

Result<CellId> NotebookSession::add_cell(CellType type, std::string source) {
    auto cell = std::make_shared<Cell>(type, std::move(source));
    const CellId id = cell->id();
    cells_.emplace(id, std::move(cell));
    cell_order_.push_back(id);
    mark_modified();
    return id;
}

Result<void> NotebookSession::remove_cell(CellId id) {
    const auto it = cells_.find(id);
    if (it == cells_.end()) {
        return Status::not_found("Cell not found: " + id.to_string(), "notebook");
    }

    cells_.erase(it);
    cell_order_.erase(std::remove(cell_order_.begin(), cell_order_.end(), id), cell_order_.end());
    mark_modified();
    return {};
}

Result<void> NotebookSession::move_cell(CellId id, u32 new_index) {
    const auto it = std::find(cell_order_.begin(), cell_order_.end(), id);
    if (it == cell_order_.end()) {
        return Status::not_found("Cell not found in order: " + id.to_string(), "notebook");
    }

    const auto current_index = static_cast<size_t>(std::distance(cell_order_.begin(), it));
    if (cell_order_.size() <= 1u || current_index == static_cast<size_t>(new_index)) {
        touch();
        return {};
    }

    CellId moving = *it;
    cell_order_.erase(it);
    const size_t clamped =
        std::min<size_t>(new_index, static_cast<size_t>(cell_order_.size()));
    cell_order_.insert(cell_order_.begin() + static_cast<std::ptrdiff_t>(clamped), moving);
    mark_modified();
    return {};
}

Cell* NotebookSession::get_cell(CellId id) {
    const auto it = cells_.find(id);
    return it == cells_.end() ? nullptr : it->second.get();
}

const Cell* NotebookSession::get_cell(CellId id) const {
    const auto it = cells_.find(id);
    return it == cells_.end() ? nullptr : it->second.get();
}

Result<CellExecutionTrace> NotebookSession::execute_cell(CellId id, CancelTokenPtr cancel) {
    if (state_ != SessionState::Ready) {
        return Status::failed_precondition("Session is not Ready", "notebook");
    }

    Cell* cell = get_cell(id);
    if (cell == nullptr) {
        return Status::not_found("Cell not found: " + id.to_string(), "notebook");
    }
    if (cell->type() != CellType::Code) {
        return Status::invalid_argument("Only Code cells can be executed", "notebook");
    }

    cell->set_state(CellState::Running);
    state_ = SessionState::Busy;
    ++global_execution_count_;

    CellExecutionTrace trace;
    trace.cell_id = id;
    trace.execution_count = global_execution_count_;
    trace.start_time_us = now_us();
    trace.kernel_name = kernel_.name;

    const bool cancelled = (cancel && cancel->is_cancelled()) || session_cancel_->is_cancelled();
    if (cancelled) {
        trace.end_time_us = now_us();
        trace.final_state = CellState::Cancelled;
        cell->record_trace(trace);
        execution_history_.push_back(trace);
        state_ = SessionState::Ready;
        mark_modified();
        return Status::cancelled("Execution cancelled", "notebook");
    }

    cell->clear_outputs();
    const std::string& source = cell->source();
    const std::string preview = source.size() > 50 ? source.substr(0, 50) : source;

    CellOutput output;
    output.mime_type = "text/plain";
    output.data = "[Simulated] Executed: " + preview;
    output.stream_name = "stdout";
    cell->append_output(output);
    trace.outputs.push_back(output);

    trace.end_time_us = now_us();
    trace.final_state = CellState::Success;
    cell->record_trace(trace);
    execution_history_.push_back(trace);

    state_ = SessionState::Ready;
    mark_modified();

    HOLA_INFO("Executed cell %s (exec #%llu) in %lld us",
              id.to_string().c_str(),
              static_cast<unsigned long long>(global_execution_count_),
              static_cast<long long>(trace.duration_us()));
    return trace;
}

Result<void> NotebookSession::interrupt_execution() {
    session_cancel_->cancel();
    session_cancel_ = std::make_shared<CancelToken>();
    touch();
    HOLA_INFO("Session %s interrupted", id_.to_string().c_str());
    return {};
}

Result<VariableSnapshot> NotebookSession::capture_snapshot() {
    CellId source_cell;
    for (auto it = cell_order_.rbegin(); it != cell_order_.rend(); ++it) {
        const Cell* cell = get_cell(*it);
        if (cell != nullptr && cell->type() == CellType::Code &&
            cell->state() == CellState::Success) {
            source_cell = *it;
            break;
        }
    }

    VariableSnapshot snapshot(source_cell, global_execution_count_);
    for (const auto& cell_id : cell_order_) {
        const Cell* cell = get_cell(cell_id);
        if (cell == nullptr || cell->type() != CellType::Code ||
            cell->state() != CellState::Success) {
            continue;
        }

        VariableInfo info;
        info.name = "cell_result_" + std::to_string(cell->execution_count());
        info.type = VariableType::String;
        info.type_name = "str";
        info.size_bytes = cell->source().size();
        info.preview = cell->source().size() > 32
            ? cell->source().substr(0, 32) + "..."
            : cell->source();
        snapshot.add_variable(std::move(info));
    }

    snapshots_.push_back(snapshot);
    mark_modified();
    return snapshot;
}

Result<RecoveryRecord> NotebookSession::create_recovery(RecoveryReason reason) {
    RecoveryRecord record(id_, reason);
    record.set_notebook_path(notebook_path_);

    u64 total_size = 0;
    for (const auto& cell_id : cell_order_) {
        const Cell* cell = get_cell(cell_id);
        if (cell == nullptr) {
            continue;
        }

        RecoveryCellEntry entry;
        entry.cell_id = cell->id();
        entry.source = cell->source();
        entry.type = cell->type();
        entry.execution_count = cell->execution_count();
        entry.outputs = cell->outputs();

        total_size += cell->source().size();
        record.add_cell(std::move(entry));
    }

    record.set_file_size_bytes(total_size);
    record.mark_committed();
    recovery_records_.push_back(record);
    last_recovery_at_us_ = now_us();
    mark_modified();

    HOLA_INFO("Created recovery record %s for session %s",
              record.id().to_string().c_str(),
              id_.to_string().c_str());
    return record;
}

Result<void> NotebookSession::apply_recovery(RecoveryId id) {
    auto it = std::find_if(recovery_records_.begin(),
                           recovery_records_.end(),
                           [&](const RecoveryRecord& record) { return record.id() == id; });
    if (it == recovery_records_.end()) {
        return Status::not_found("RecoveryRecord not found: " + id.to_string(), "notebook");
    }
    if (it->state() != RecoveryState::Committed) {
        return Status::failed_precondition("RecoveryRecord is not Committed", "notebook");
    }

    cells_.clear();
    cell_order_.clear();

    for (const auto& entry : it->cells()) {
        auto cell = std::make_shared<Cell>(entry.type, entry.source);
        for (const auto& output : entry.outputs) {
            cell->append_output(output);
        }
        const CellId cell_id = cell->id();
        cells_.emplace(cell_id, std::move(cell));
        cell_order_.push_back(cell_id);
    }

    it->mark_applied();
    last_recovery_at_us_ = now_us();
    mark_modified();

    HOLA_INFO("Applied recovery record %s to session %s",
              id.to_string().c_str(),
              this->id_.to_string().c_str());
    return {};
}

void NotebookSession::set_title(std::string title) {
    if (title_ == title) {
        return;
    }
    title_ = std::move(title);
    mark_modified();
}

void NotebookSession::set_notebook_path(std::string path_text) {
    const std::string normalized = path_text.empty() ? std::string{} : path::normalize(path_text);
    if (notebook_path_ == normalized) {
        return;
    }
    notebook_path_ = normalized;
    if (title_.empty() && !notebook_path_.empty()) {
        title_ = display_name_from_path(notebook_path_);
    }
    mark_modified();
}

void NotebookSession::set_metadata(std::string key, std::string value) {
    auto it = metadata_.find(key);
    if (it != metadata_.end() && it->second == value) {
        return;
    }
    metadata_[std::move(key)] = std::move(value);
    mark_modified();
}

void NotebookSession::remove_metadata(std::string_view key) {
    if (key.empty()) {
        return;
    }
    const auto erased = metadata_.erase(std::string(key));
    if (erased > 0u) {
        mark_modified();
    }
}

void NotebookSession::set_state(SessionState state) {
    if (state_ == state) {
        return;
    }
    state_ = state;
    touch();
    sync_runtime_lifecycle_state_if_configured();
}

void NotebookSession::note_saved(std::string path_text) {
    if (!path_text.empty()) {
        notebook_path_ = path::normalize(path_text);
    }
    if (title_.empty() && !notebook_path_.empty()) {
        title_ = display_name_from_path(notebook_path_);
    }
    last_saved_at_us_ = now_us();
    modified_ = false;
    touch();
    sync_runtime_lifecycle_state_if_configured();
}

Status NotebookSession::serialize(JsonWriter& writer) const {
    writer.begin_object();
    writer.write("id", id_.to_string());
    writer.write("state", static_cast<i64>(state_));

    writer.key("kernel");
    serialize_kernel(writer, kernel_);

    writer.write("notebook_path", notebook_path_);
    writer.write("title", title_);
    writer.write("global_execution_count", static_cast<i64>(global_execution_count_));
    writer.write("created_at_us", created_at_us_);
    writer.write("last_activity_us", last_activity_us_);
    writer.write("last_saved_at_us", last_saved_at_us_);
    writer.write("last_recovery_at_us", last_recovery_at_us_);
    writer.write("modified", modified_);

    writer.key("cell_order");
    writer.begin_array();
    for (const auto& cell_id : cell_order_) {
        writer.value_string(cell_id.to_string());
    }
    writer.end_array();

    writer.key("cells");
    writer.begin_array();
    for (const auto& cell_id : cell_order_) {
        const auto it = cells_.find(cell_id);
        if (it != cells_.end()) {
            HOLA_TRY(it->second->serialize(writer));
        }
    }
    writer.end_array();

    writer.key("execution_history");
    writer.begin_array();
    for (const auto& trace : execution_history_) {
        HOLA_TRY(trace.serialize(writer));
    }
    writer.end_array();

    writer.key("snapshots");
    writer.begin_array();
    for (const auto& snapshot : snapshots_) {
        HOLA_TRY(snapshot.serialize(writer));
    }
    writer.end_array();

    writer.key("recovery_records");
    writer.begin_array();
    for (const auto& record : recovery_records_) {
        HOLA_TRY(record.serialize(writer));
    }
    writer.end_array();

    writer.key("metadata");
    writer.begin_object();
    for (const auto& [key, value] : metadata_) {
        writer.write(key, value);
    }
    writer.end_object();

    writer.end_object();
    return {};
}

Result<NotebookSession> NotebookSession::deserialize(JsonReader& reader) {
    NotebookSession session;
    session.cells_.clear();
    session.cell_order_.clear();
    session.execution_history_.clear();
    session.snapshots_.clear();
    session.recovery_records_.clear();
    session.metadata_.clear();

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token == JsonReader::Token::End || token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), "notebook");
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("NotebookSession: expected key", "notebook");
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "id" && value_token == JsonReader::Token::String) {
            auto result = SessionId::parse(reader.string_value());
            if (result.ok()) {
                session.id_ = result.value();
            }
        } else if (key == "state" && value_token == JsonReader::Token::Number) {
            session.state_ = static_cast<SessionState>(reader.integer_value());
        } else if (key == "kernel" && value_token == JsonReader::Token::ObjectBegin) {
            session.kernel_ = deserialize_kernel(reader);
        } else if (key == "notebook_path" && value_token == JsonReader::Token::String) {
            session.notebook_path_ = std::string(reader.string_value());
        } else if (key == "title" && value_token == JsonReader::Token::String) {
            session.title_ = std::string(reader.string_value());
        } else if (key == "global_execution_count" && value_token == JsonReader::Token::Number) {
            session.global_execution_count_ = static_cast<u64>(reader.integer_value());
        } else if (key == "created_at_us" && value_token == JsonReader::Token::Number) {
            session.created_at_us_ = reader.integer_value();
        } else if (key == "last_activity_us" && value_token == JsonReader::Token::Number) {
            session.last_activity_us_ = reader.integer_value();
        } else if (key == "last_saved_at_us" && value_token == JsonReader::Token::Number) {
            session.last_saved_at_us_ = reader.integer_value();
        } else if (key == "last_recovery_at_us" && value_token == JsonReader::Token::Number) {
            session.last_recovery_at_us_ = reader.integer_value();
        } else if (key == "modified" && value_token == JsonReader::Token::Bool) {
            session.modified_ = reader.bool_value();
        } else if (key == "cell_order") {
            if (value_token != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("NotebookSession: cell_order must be array", "notebook");
            }
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token == JsonReader::Token::String) {
                    auto result = CellId::parse(reader.string_value());
                    if (result.ok()) {
                        session.cell_order_.push_back(result.value());
                    }
                }
            }
        } else if (key == "cells") {
            if (value_token != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("NotebookSession: cells must be array", "notebook");
            }
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("NotebookSession: cell item must be object",
                                               "notebook");
                }
                auto result = Cell::deserialize(reader);
                if (!result.ok()) {
                    return result.error();
                }
                auto cell = std::make_shared<Cell>(std::move(result.value()));
                session.cells_.emplace(cell->id(), std::move(cell));
            }
        } else if (key == "execution_history") {
            if (value_token != JsonReader::Token::ArrayBegin) {
                return Status::parse_error(
                    "NotebookSession: execution_history must be array",
                    "notebook");
            }
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("NotebookSession: trace item must be object",
                                               "notebook");
                }
                auto result = CellExecutionTrace::deserialize(reader);
                if (!result.ok()) {
                    return result.error();
                }
                session.execution_history_.push_back(std::move(result.value()));
            }
        } else if (key == "snapshots") {
            if (value_token != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("NotebookSession: snapshots must be array", "notebook");
            }
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("NotebookSession: snapshot item must be object",
                                               "notebook");
                }
                auto result = VariableSnapshot::deserialize(reader);
                if (!result.ok()) {
                    return result.error();
                }
                session.snapshots_.push_back(std::move(result.value()));
            }
        } else if (key == "recovery_records") {
            if (value_token != JsonReader::Token::ArrayBegin) {
                return Status::parse_error(
                    "NotebookSession: recovery_records must be array",
                    "notebook");
            }
            while (true) {
                const auto item_token = reader.next();
                if (item_token == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (item_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("NotebookSession: recovery item must be object",
                                               "notebook");
                }
                auto result = RecoveryRecord::deserialize(reader);
                if (!result.ok()) {
                    return result.error();
                }
                session.recovery_records_.push_back(std::move(result.value()));
            }
        } else if (key == "metadata") {
            if (value_token != JsonReader::Token::ObjectBegin) {
                return Status::parse_error("NotebookSession: metadata must be object", "notebook");
            }
            while (true) {
                const auto meta_token = reader.next();
                if (meta_token == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (meta_token != JsonReader::Token::Key) {
                    break;
                }
                const std::string meta_key(reader.string_value());
                const auto meta_value = reader.next();
                if (meta_value == JsonReader::Token::String) {
                    session.metadata_[meta_key] = std::string(reader.string_value());
                } else {
                    skip_if_nested(reader, meta_value);
                }
            }
        } else {
            skip_if_nested(reader, value_token);
        }
    }

    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), "notebook");
    }

    if (!session.notebook_path_.empty()) {
        session.notebook_path_ = path::normalize(session.notebook_path_);
    }
    if (session.title_.empty() && !session.notebook_path_.empty()) {
        session.title_ = display_name_from_path(session.notebook_path_);
    }
    return session;
}

Status NotebookSession::save_to_file(const std::string& path_text) {
    if (path_text.empty()) {
        return Status::invalid_argument("NotebookSession path cannot be empty", "notebook");
    }

    const std::string normalized_path = path::normalize(path_text);
    const std::string parent = std::string(path::parent(normalized_path));
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }

    const std::string previous_path = notebook_path_;
    const std::string previous_title = title_;
    const i64 previous_last_saved = last_saved_at_us_;
    const i64 previous_last_activity = last_activity_us_;
    const bool previous_modified = modified_;

    notebook_path_ = normalized_path;
    if (title_.empty()) {
        title_ = display_name_from_path(notebook_path_);
    }
    last_saved_at_us_ = now_us();
    modified_ = false;
    touch();

    JsonWriter writer;
    const auto serialize_status = serialize(writer);
    if (!serialize_status.ok()) {
        notebook_path_ = previous_path;
        title_ = previous_title;
        last_saved_at_us_ = previous_last_saved;
        last_activity_us_ = previous_last_activity;
        modified_ = previous_modified;
        return serialize_status;
    }

    std::ofstream file(normalized_path, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!file.is_open()) {
        notebook_path_ = previous_path;
        title_ = previous_title;
        last_saved_at_us_ = previous_last_saved;
        last_activity_us_ = previous_last_activity;
        modified_ = previous_modified;
        return Status::io_error("Cannot open file for writing: " + normalized_path, "notebook");
    }

    const std::string json = writer.to_string();
    file.write(json.data(), static_cast<std::streamsize>(json.size()));
    if (!file) {
        notebook_path_ = previous_path;
        title_ = previous_title;
        last_saved_at_us_ = previous_last_saved;
        last_activity_us_ = previous_last_activity;
        modified_ = previous_modified;
        return Status::io_error("Write failed: " + normalized_path, "notebook");
    }

    sync_runtime_lifecycle_state_if_configured();
    HOLA_INFO("Saved session %s to %s", id_.to_string().c_str(), normalized_path.c_str());
    return {};
}

Result<NotebookSession> NotebookSession::load_from_file(const std::string& path_text) {
    const std::string normalized_path = path::normalize(path_text);
    std::ifstream file(normalized_path, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file for reading: " + normalized_path, "notebook");
    }

    std::ostringstream stream;
    stream << file.rdbuf();
    if (file.bad()) {
        return Status::io_error("Read failed: " + normalized_path, "notebook");
    }

    JsonReader reader(stream.str());
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("NotebookSession file: expected '{'", "notebook");
    }

    auto session = deserialize(reader);
    if (!session.ok()) {
        return session.error();
    }

    session.value().notebook_path_ = normalized_path;
    if (session.value().title_.empty()) {
        session.value().title_ = display_name_from_path(normalized_path);
    }
    if (session.value().last_saved_at_us_ == 0) {
        session.value().last_saved_at_us_ = now_us();
    }
    session.value().modified_ = false;
    session.value().touch();
    return session;
}

Result<void> NotebookSessionContextHost::attach_notebook(std::string_view binding_key,
                                                         NotebookSession* session) {
    if (binding_key.empty()) {
        return Status::invalid_argument("workspace binding key must not be empty", "notebook");
    }
    if (session == nullptr) {
        return Status::invalid_argument("notebook session target must not be null", "notebook");
    }

    for (auto& entry : targets_) {
        if (entry.binding_key == binding_key) {
            entry.session = session;
            return {};
        }
    }

    TargetEntry entry;
    entry.binding_key = std::string(binding_key);
    entry.session = session;
    targets_.push_back(std::move(entry));
    return {};
}

Result<void> NotebookSessionContextHost::take_over_panel(std::string_view binding_key,
                                                         std::string_view panel_host) {
    if (panel_host.empty()) {
        return Status::invalid_argument("panel host must not be empty", "notebook");
    }

    NotebookSession* session = find_notebook(binding_key);
    if (session == nullptr) {
        return Status::not_found("notebook session target is not registered", "notebook");
    }

    active_binding_key_ = std::string(binding_key);
    active_panel_host_ = std::string(panel_host);
    return {};
}

Result<void> NotebookSessionContextHost::remove_notebook(std::string_view binding_key) {
    if (binding_key.empty()) {
        return Status::invalid_argument("workspace binding key must not be empty", "notebook");
    }

    const auto it = std::find_if(targets_.begin(),
                                 targets_.end(),
                                 [&](const TargetEntry& entry) {
                                     return entry.binding_key == binding_key;
                                 });
    if (it == targets_.end()) {
        return Status::not_found("notebook session target is not registered", "notebook");
    }

    const bool was_active = active_binding_key_ == binding_key;
    targets_.erase(it);
    if (was_active) {
        clear_active_context();
    }
    return {};
}

NotebookSession* NotebookSessionContextHost::current_notebook_target() {
    return find_notebook(active_binding_key_);
}

const NotebookSession* NotebookSessionContextHost::current_notebook_target() const {
    return find_notebook(active_binding_key_);
}

NotebookSession* NotebookSessionContextHost::find_notebook(std::string_view binding_key) const {
    if (binding_key.empty()) {
        return nullptr;
    }

    const auto it = std::find_if(targets_.begin(),
                                 targets_.end(),
                                 [&](const TargetEntry& entry) {
                                     return entry.binding_key == binding_key;
                                 });
    return it == targets_.end() ? nullptr : it->session;
}

void NotebookSessionContextHost::clear_active_context() {
    active_binding_key_.clear();
    active_panel_host_.clear();
}

} // namespace hola::notebook
