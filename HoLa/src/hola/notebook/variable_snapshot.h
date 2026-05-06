// hola/notebook/variable_snapshot.h - 变量快照对象（冻结对象）
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/notebook/cell.h"

#include <string>
#include <vector>

namespace hola::notebook {

// ---- SnapshotId ----
struct SnapshotIdTag {};
using SnapshotId = TypedId<SnapshotIdTag>;

// ---- VariableType ----
enum class VariableType : i32 {
    Null      = 0,
    Bool      = 1,
    Integer   = 2,
    Float     = 3,
    String    = 4,
    Array     = 5,
    Tensor    = 6,
    DataFrame = 7,
    Object    = 8,
    Function  = 9,
    Module    = 10,
    Unknown   = 11,
};

// ---- VariableInfo ----
// 单个变量的元信息
struct VariableInfo {
    std::string  name;
    VariableType type       = VariableType::Unknown;
    std::string  type_name;   // 具体类型名，如 "numpy.ndarray"
    std::string  shape_desc;  // 形状描述，如 "(3, 224, 224)"
    u64          size_bytes = 0;
    std::string  preview;     // 前 N 个字符的预览
    bool         is_large   = false;  // 是否超过预览阈值

    Status serialize(JsonWriter& w) const;
    static Result<VariableInfo> deserialize(JsonReader& r);
};

// ---- VariableSnapshot ----
// 某次执行后内核命名空间的变量快照（冻结对象）
class VariableSnapshot {
public:
    VariableSnapshot();
    VariableSnapshot(CellId source_cell, u64 execution_count);

    // ---- Getters ----
    SnapshotId         id()                 const { return id_; }
    CellId             source_cell()        const { return source_cell_; }
    u64                execution_count()    const { return execution_count_; }
    i64                timestamp_us()       const { return timestamp_us_; }
    u64                total_memory_bytes() const { return total_memory_bytes_; }
    u32                variable_count()     const { return static_cast<u32>(variables_.size()); }

    const std::vector<VariableInfo>& variables() const { return variables_; }

    // ---- Mutators ----
    void add_variable(VariableInfo info);
    const VariableInfo* find_variable(const std::string& name) const;
    bool remove_variable(const std::string& name);
    void set_total_memory_bytes(u64 bytes) { total_memory_bytes_ = bytes; }

    // ---- Serialization ----
    Status serialize(JsonWriter& w) const;
    static Result<VariableSnapshot> deserialize(JsonReader& r);

private:
    SnapshotId                id_;
    CellId                    source_cell_;
    u64                       execution_count_    = 0;
    i64                       timestamp_us_       = 0;
    u64                       total_memory_bytes_ = 0;
    std::vector<VariableInfo> variables_;
};

} // namespace hola::notebook
