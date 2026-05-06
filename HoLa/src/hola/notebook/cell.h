// hola/notebook/cell.h - Notebook cell model.
#pragma once

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/core/typed_id.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace hola::notebook {

struct CellIdTag {};
using CellId = TypedId<CellIdTag>;

enum class CellType : i32 {
    Code = 0,
    Markdown = 1,
    Raw = 2,
    Query = 3,
    Visualization = 4,
};

enum class CellState : i32 {
    Idle = 0,
    Queued = 1,
    Running = 2,
    Success = 3,
    Error = 4,
    Cancelled = 5,
};

struct CellOutput {
    std::string mime_type;
    std::string data;
    bool is_error = false;
    std::string stream_name;

    Status serialize(JsonWriter& w) const;
    static Result<CellOutput> deserialize(JsonReader& r);
};

// Immutable record of one cell execution.
struct CellExecutionTrace {
    CellId cell_id;
    u64 execution_count = 0;
    i64 start_time_us = 0;
    i64 end_time_us = 0;
    CellState final_state = CellState::Idle;
    std::vector<CellOutput> outputs;
    std::string error_name;
    std::string error_message;
    std::string error_traceback;
    u64 memory_peak_bytes = 0;
    std::string kernel_name;

    i64 duration_us() const { return end_time_us - start_time_us; }
    bool has_error() const { return final_state == CellState::Error; }

    Status serialize(JsonWriter& w) const;
    static Result<CellExecutionTrace> deserialize(JsonReader& r);
};

class Cell {
public:
    Cell();
    explicit Cell(CellType type, std::string source = {});

    CellId id() const { return id_; }
    CellType type() const { return type_; }
    CellState state() const { return state_; }
    const std::string& source() const { return source_; }
    u32 execution_count() const { return execution_count_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }

    const std::vector<CellOutput>& outputs() const { return outputs_; }
    const CellExecutionTrace& last_trace() const { return last_trace_; }

    const std::unordered_map<std::string, std::string>& metadata() const { return metadata_; }
    std::string get_metadata(const std::string& key,
                             const std::string& default_val = {}) const;

    void set_type(CellType t);
    void set_state(CellState s);
    void set_source(std::string src);
    void set_metadata(std::string key, std::string value);
    void remove_metadata(const std::string& key);

    void append_output(CellOutput out);
    void clear_outputs();

    void record_trace(CellExecutionTrace trace);

    Status serialize(JsonWriter& w) const;
    static Result<Cell> deserialize(JsonReader& r);

private:
    void touch();

    CellId id_;
    CellType type_ = CellType::Code;
    CellState state_ = CellState::Idle;
    std::string source_;
    std::vector<CellOutput> outputs_;
    CellExecutionTrace last_trace_;
    u32 execution_count_ = 0;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    std::unordered_map<std::string, std::string> metadata_;
};

} // namespace hola::notebook
