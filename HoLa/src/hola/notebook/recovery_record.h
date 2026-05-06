// hola/notebook/recovery_record.h - 恢复记录对象（冻结对象）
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

// ---- RecoveryId ----
struct RecoveryIdTag {};
using RecoveryId = TypedId<RecoveryIdTag>;

// ---- SessionId（前向声明用，完整定义在 notebook_session.h）----
struct SessionIdTag {};
using SessionId = TypedId<SessionIdTag>;

// ---- RecoveryReason ----
enum class RecoveryReason : i32 {
    NormalSave    = 0,
    AutoSave      = 1,
    CrashRecovery = 2,
    Checkpoint    = 3,
    BeforeRiskyOp = 4,
};

// ---- RecoveryState ----
enum class RecoveryState : i32 {
    Pending   = 0,
    Committed = 1,
    Applied   = 2,
    Discarded = 3,
    Corrupted = 4,
};

// ---- RecoveryCellEntry ----
// 单个单元格在恢复记录中的条目
struct RecoveryCellEntry {
    CellId                  cell_id;
    std::string             source;
    CellType                type            = CellType::Code;
    u32                     execution_count = 0;
    std::vector<CellOutput> outputs;  // 可选，大输出可省略

    Status serialize(JsonWriter& w) const;
    static Result<RecoveryCellEntry> deserialize(JsonReader& r);
};

// ---- RecoveryRecord ----
// 恢复记录（冻结对象），保存某时刻 Notebook 的完整状态
class RecoveryRecord {
public:
    RecoveryRecord();
    RecoveryRecord(SessionId session_id, RecoveryReason reason);

    // ---- Getters ----
    RecoveryId         id()              const { return id_; }
    SessionId          session_id()      const { return session_id_; }
    RecoveryReason     reason()          const { return reason_; }
    RecoveryState      state()           const { return state_; }
    i64                created_at_us()   const { return created_at_us_; }
    i64                applied_at_us()   const { return applied_at_us_; }  // 0 表示未应用
    const std::string& notebook_path()   const { return notebook_path_; }
    u64                file_size_bytes() const { return file_size_bytes_; }
    const std::string& checksum()        const { return checksum_; }
    u32                cell_count()      const { return static_cast<u32>(cells_.size()); }

    const std::vector<RecoveryCellEntry>& cells() const { return cells_; }

    // ---- Mutators ----
    void add_cell(RecoveryCellEntry entry);
    void mark_committed();
    void mark_applied();
    void mark_discarded();
    void mark_corrupted();

    void set_notebook_path(std::string path)   { notebook_path_   = std::move(path); }
    void set_file_size_bytes(u64 bytes)         { file_size_bytes_ = bytes; }
    void set_checksum(std::string checksum)     { checksum_        = std::move(checksum); }

    // ---- Serialization ----
    Status serialize(JsonWriter& w) const;
    static Result<RecoveryRecord> deserialize(JsonReader& r);

private:
    RecoveryId     id_;
    SessionId      session_id_;
    RecoveryReason reason_          = RecoveryReason::NormalSave;
    RecoveryState  state_           = RecoveryState::Pending;
    i64            created_at_us_   = 0;
    i64            applied_at_us_   = 0;
    std::vector<RecoveryCellEntry> cells_;
    std::string    notebook_path_;
    u64            file_size_bytes_ = 0;
    std::string    checksum_;  // SHA-256
};

} // namespace hola::notebook
