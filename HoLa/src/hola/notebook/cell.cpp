// hola/notebook/cell.cpp - Cell, CellOutput, and CellExecutionTrace.
#include "hola/notebook/cell.h"
#include "hola/core/logger.h"

#include <algorithm>
#include <chrono>

namespace hola::notebook {

namespace {

static i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// Skip nested values that the current reader does not understand.
static bool skip_if_nested(JsonReader& r, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin) {
        auto s = r.skip_value();
        return s.ok();
    }
    return true;
}

} // namespace

Status CellOutput::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("mime_type", mime_type);
    w.write("data", data);
    w.write("is_error", is_error);
    w.write("stream_name", stream_name);
    w.end_object();
    return {};
}

Result<CellOutput> CellOutput::deserialize(JsonReader& r) {
    CellOutput out;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error) {
            return Status::parse_error("CellOutput: unexpected end", "notebook");
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("CellOutput: expected key", "notebook");
        }

        std::string key(r.string_value());
        tok = r.next();

        if (key == "mime_type") {
            if (tok == JsonReader::Token::String) {
                out.mime_type = std::string(r.string_value());
            }
        } else if (key == "data") {
            if (tok == JsonReader::Token::String) {
                out.data = std::string(r.string_value());
            }
        } else if (key == "is_error") {
            if (tok == JsonReader::Token::Bool) {
                out.is_error = r.bool_value();
            }
        } else if (key == "stream_name") {
            if (tok == JsonReader::Token::String) {
                out.stream_name = std::string(r.string_value());
            }
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "notebook");
    }

    return out;
}

Status CellExecutionTrace::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("cell_id", cell_id.to_string());
    w.write("execution_count", static_cast<i64>(execution_count));
    w.write("start_time_us", start_time_us);
    w.write("end_time_us", end_time_us);
    w.write("final_state", static_cast<i64>(final_state));

    w.key("outputs");
    w.begin_array();
    for (const auto& o : outputs) {
        w.begin_object();
        w.write("mime_type", o.mime_type);
        w.write("data", o.data);
        w.write("is_error", o.is_error);
        w.write("stream_name", o.stream_name);
        w.end_object();
    }
    w.end_array();

    w.write("error_name", error_name);
    w.write("error_message", error_message);
    w.write("error_traceback", error_traceback);
    w.write("memory_peak_bytes", static_cast<i64>(memory_peak_bytes));
    w.write("kernel_name", kernel_name);
    w.end_object();
    return {};
}

Result<CellExecutionTrace> CellExecutionTrace::deserialize(JsonReader& r) {
    CellExecutionTrace t;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error) {
            return Status::parse_error("CellExecutionTrace: unexpected end", "notebook");
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("CellExecutionTrace: expected key", "notebook");
        }

        std::string key(r.string_value());
        tok = r.next();

        if (key == "cell_id") {
            if (tok == JsonReader::Token::String) {
                auto res = CellId::parse(r.string_value());
                if (res.ok()) {
                    t.cell_id = res.value();
                }
            }
        } else if (key == "execution_count") {
            if (tok == JsonReader::Token::Number) {
                t.execution_count = static_cast<u64>(r.integer_value());
            }
        } else if (key == "start_time_us") {
            if (tok == JsonReader::Token::Number) {
                t.start_time_us = r.integer_value();
            }
        } else if (key == "end_time_us") {
            if (tok == JsonReader::Token::Number) {
                t.end_time_us = r.integer_value();
            }
        } else if (key == "final_state") {
            if (tok == JsonReader::Token::Number) {
                t.final_state = static_cast<CellState>(r.integer_value());
            }
        } else if (key == "outputs") {
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("CellExecutionTrace: outputs must be array",
                                           "notebook");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error(
                        "CellExecutionTrace: output item must be object", "notebook");
                }
                auto res = CellOutput::deserialize(r);
                if (!res.ok()) {
                    return res.error();
                }
                t.outputs.push_back(std::move(res.value()));
            }
        } else if (key == "error_name") {
            if (tok == JsonReader::Token::String) {
                t.error_name = std::string(r.string_value());
            }
        } else if (key == "error_message") {
            if (tok == JsonReader::Token::String) {
                t.error_message = std::string(r.string_value());
            }
        } else if (key == "error_traceback") {
            if (tok == JsonReader::Token::String) {
                t.error_traceback = std::string(r.string_value());
            }
        } else if (key == "memory_peak_bytes") {
            if (tok == JsonReader::Token::Number) {
                t.memory_peak_bytes = static_cast<u64>(r.integer_value());
            }
        } else if (key == "kernel_name") {
            if (tok == JsonReader::Token::String) {
                t.kernel_name = std::string(r.string_value());
            }
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "notebook");
    }

    return t;
}

Cell::Cell()
    : id_(CellId::generate())
    , type_(CellType::Code)
    , state_(CellState::Idle)
    , execution_count_(0)
    , created_at_us_(now_us())
    , modified_at_us_(created_at_us_) {}

Cell::Cell(CellType type, std::string source)
    : id_(CellId::generate())
    , type_(type)
    , state_(CellState::Idle)
    , source_(std::move(source))
    , execution_count_(0)
    , created_at_us_(now_us())
    , modified_at_us_(created_at_us_) {
    HOLA_DEBUG("Cell created id=%s type=%d", id_.to_string().c_str(), static_cast<int>(type_));
}

void Cell::touch() {
    modified_at_us_ = now_us();
}

void Cell::set_type(CellType t) {
    type_ = t;
    touch();
}

void Cell::set_state(CellState s) {
    state_ = s;
}

void Cell::set_source(std::string src) {
    source_ = std::move(src);
    touch();
}

void Cell::set_metadata(std::string key, std::string value) {
    metadata_[std::move(key)] = std::move(value);
    touch();
}

void Cell::remove_metadata(const std::string& key) {
    metadata_.erase(key);
    touch();
}

std::string Cell::get_metadata(const std::string& key, const std::string& default_val) const {
    auto it = metadata_.find(key);
    if (it == metadata_.end()) {
        return default_val;
    }
    return it->second;
}

void Cell::append_output(CellOutput out) {
    outputs_.push_back(std::move(out));
}

void Cell::clear_outputs() {
    outputs_.clear();
}

void Cell::record_trace(CellExecutionTrace trace) {
    ++execution_count_;
    trace.execution_count = execution_count_;
    state_ = trace.final_state;
    last_trace_ = std::move(trace);
    touch();
}

Status Cell::serialize(JsonWriter& w) const {
    w.begin_object();
    w.write("id", id_.to_string());
    w.write("type", static_cast<i64>(type_));
    w.write("state", static_cast<i64>(state_));
    w.write("source", source_);
    w.write("execution_count", static_cast<i64>(execution_count_));
    w.write("created_at_us", created_at_us_);
    w.write("modified_at_us", modified_at_us_);

    w.key("outputs");
    w.begin_array();
    for (const auto& o : outputs_) {
        w.begin_object();
        w.write("mime_type", o.mime_type);
        w.write("data", o.data);
        w.write("is_error", o.is_error);
        w.write("stream_name", o.stream_name);
        w.end_object();
    }
    w.end_array();

    // Always emit last_trace, even when it is still default-initialized.
    w.key("last_trace");
    {
        const auto& t = last_trace_;
        w.begin_object();
        w.write("cell_id", t.cell_id.to_string());
        w.write("execution_count", static_cast<i64>(t.execution_count));
        w.write("start_time_us", t.start_time_us);
        w.write("end_time_us", t.end_time_us);
        w.write("final_state", static_cast<i64>(t.final_state));
        w.key("outputs");
        w.begin_array();
        for (const auto& o : t.outputs) {
            w.begin_object();
            w.write("mime_type", o.mime_type);
            w.write("data", o.data);
            w.write("is_error", o.is_error);
            w.write("stream_name", o.stream_name);
            w.end_object();
        }
        w.end_array();
        w.write("error_name", t.error_name);
        w.write("error_message", t.error_message);
        w.write("error_traceback", t.error_traceback);
        w.write("memory_peak_bytes", static_cast<i64>(t.memory_peak_bytes));
        w.write("kernel_name", t.kernel_name);
        w.end_object();
    }

    w.key("metadata");
    w.begin_object();
    for (const auto& [k, v] : metadata_) {
        w.write(k, v);
    }
    w.end_object();

    w.end_object();
    return {};
}

Result<Cell> Cell::deserialize(JsonReader& r) {
    CellType type = CellType::Code;
    CellState state = CellState::Idle;
    std::string id_str;
    std::string source;
    u32 execution_count = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    std::vector<CellOutput> outputs;
    CellExecutionTrace last_trace;
    bool has_trace = false;
    std::unordered_map<std::string, std::string> metadata;

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok == JsonReader::Token::End || tok == JsonReader::Token::Error) {
            return Status::parse_error("Cell: unexpected end", "notebook");
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Cell: expected key", "notebook");
        }

        std::string key(r.string_value());
        tok = r.next();

        if (key == "id") {
            if (tok == JsonReader::Token::String) {
                id_str = std::string(r.string_value());
            }
        } else if (key == "type") {
            if (tok == JsonReader::Token::Number) {
                type = static_cast<CellType>(r.integer_value());
            }
        } else if (key == "state") {
            if (tok == JsonReader::Token::Number) {
                state = static_cast<CellState>(r.integer_value());
            }
        } else if (key == "source") {
            if (tok == JsonReader::Token::String) {
                source = std::string(r.string_value());
            }
        } else if (key == "execution_count") {
            if (tok == JsonReader::Token::Number) {
                execution_count = static_cast<u32>(r.integer_value());
            }
        } else if (key == "created_at_us") {
            if (tok == JsonReader::Token::Number) {
                created_at_us = r.integer_value();
            }
        } else if (key == "modified_at_us") {
            if (tok == JsonReader::Token::Number) {
                modified_at_us = r.integer_value();
            }
        } else if (key == "outputs") {
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("Cell: outputs must be array", "notebook");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) {
                    break;
                }
                if (tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("Cell: output item must be object", "notebook");
                }
                auto res = CellOutput::deserialize(r);
                if (!res.ok()) {
                    return res.error();
                }
                outputs.push_back(std::move(res.value()));
            }
        } else if (key == "last_trace") {
            if (tok == JsonReader::Token::ObjectBegin) {
                auto res = CellExecutionTrace::deserialize(r);
                if (!res.ok()) {
                    return res.error();
                }
                last_trace = std::move(res.value());
                has_trace = true;
            } else if (tok == JsonReader::Token::Null) {
                // Keep the default trace.
            } else {
                skip_if_nested(r, tok);
            }
        } else if (key == "metadata") {
            if (tok != JsonReader::Token::ObjectBegin) {
                return Status::parse_error("Cell: metadata must be object", "notebook");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ObjectEnd) {
                    break;
                }
                if (tok != JsonReader::Token::Key) {
                    return Status::parse_error("Cell: metadata key expected", "notebook");
                }
                std::string mk(r.string_value());
                tok = r.next();
                if (tok == JsonReader::Token::String) {
                    metadata[mk] = std::string(r.string_value());
                } else {
                    skip_if_nested(r, tok);
                }
            }
        } else {
            skip_if_nested(r, tok);
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "notebook");
    }

    // Build the cell and then hydrate the stored fields.
    Cell cell(type, std::move(source));

    if (!id_str.empty()) {
        auto id_res = CellId::parse(id_str);
        if (id_res.ok()) {
            cell.id_ = id_res.value();
        }
    }

    cell.state_ = state;
    cell.execution_count_ = execution_count;
    if (created_at_us != 0) {
        cell.created_at_us_ = created_at_us;
    }
    if (modified_at_us != 0) {
        cell.modified_at_us_ = modified_at_us;
    }
    cell.outputs_ = std::move(outputs);
    if (has_trace) {
        cell.last_trace_ = std::move(last_trace);
    }
    cell.metadata_ = std::move(metadata);

    return cell;
}

} // namespace hola::notebook
