// hola/notebook/notebook_session.h - notebook session model
#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/notebook/cell.h"
#include "hola/notebook/recovery_record.h"
#include "hola/notebook/variable_snapshot.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::core {
class LifecycleKernel;
}

namespace hola::notebook {

class NotebookSessionBridge;

enum class SessionState : i32 {
    Initializing = 0,
    Ready = 1,
    Busy = 2,
    ShuttingDown = 3,
    Closed = 4,
    Error = 5,
};

enum class KernelType : i32 {
    Native = 0,
    Python = 1,
    R = 2,
    Julia = 3,
    Lua = 4,
    Custom = 5,
};

struct KernelInfo {
    KernelType type = KernelType::Native;
    std::string name;
    std::string version;
    std::string display_name;
    std::string language;
};

class NotebookSession {
public:
    NotebookSession();
    NotebookSession(KernelInfo kernel, std::string notebook_path = {});

    SessionId id() const { return id_; }
    SessionState state() const { return state_; }
    const KernelInfo& kernel_info() const { return kernel_; }
    const std::string& notebook_path() const { return notebook_path_; }
    const std::string& title() const { return title_; }
    u64 execution_count() const { return global_execution_count_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 last_activity_us() const { return last_activity_us_; }
    i64 last_saved_at_us() const { return last_saved_at_us_; }
    i64 last_recovery_at_us() const { return last_recovery_at_us_; }
    bool modified() const { return modified_; }
    u32 cell_count() const { return static_cast<u32>(cell_order_.size()); }

    const std::vector<CellId>& cell_order() const { return cell_order_; }
    const std::vector<CellExecutionTrace>& execution_history() const {
        return execution_history_;
    }
    const std::vector<VariableSnapshot>& snapshots() const { return snapshots_; }
    const std::vector<RecoveryRecord>& recovery_records() const { return recovery_records_; }
    const std::unordered_map<std::string, std::string>& metadata() const { return metadata_; }
    const RecoveryRecord* latest_recovery() const;

    Result<CellId> add_cell(CellType type, std::string source = {});
    Result<void> remove_cell(CellId id);
    Result<void> move_cell(CellId id, u32 new_index);
    Cell* get_cell(CellId id);
    const Cell* get_cell(CellId id) const;

    Result<CellExecutionTrace> execute_cell(CellId id, CancelTokenPtr cancel = {});
    Result<void> interrupt_execution();

    Result<VariableSnapshot> capture_snapshot();

    Result<RecoveryRecord> create_recovery(RecoveryReason reason);
    Result<void> apply_recovery(RecoveryId id);

    void set_title(std::string title);
    void set_notebook_path(std::string path);
    void set_metadata(std::string key, std::string value);
    void remove_metadata(std::string_view key);
    void set_state(SessionState s);
    void note_saved(std::string path = {});

    Status serialize(JsonWriter& w) const;
    static Result<NotebookSession> deserialize(JsonReader& r);

    Status save_to_file(const std::string& path);
    static Result<NotebookSession> load_from_file(const std::string& path);

private:
    friend class NotebookSessionBridge;

    struct RuntimeLifecycleSyncContext {
        core::LifecycleKernel* lifecycle = nullptr;
        std::string binding_key;
        std::string surface = "hola.notebook";
        std::string fact_prefix;
    };

    void touch();
    void mark_modified();
    void bind_runtime_lifecycle_sync(RuntimeLifecycleSyncContext context);
    void clear_runtime_lifecycle_sync();
    void sync_runtime_lifecycle_state_if_configured();

    SessionId id_;
    SessionState state_ = SessionState::Initializing;
    KernelInfo kernel_;
    std::string notebook_path_;
    std::string title_;
    u64 global_execution_count_ = 0;
    i64 created_at_us_ = 0;
    i64 last_activity_us_ = 0;
    i64 last_saved_at_us_ = 0;
    i64 last_recovery_at_us_ = 0;
    bool modified_ = false;

    std::vector<CellId> cell_order_;
    std::unordered_map<CellId, std::shared_ptr<Cell>, TypedIdHash<CellIdTag>> cells_;
    std::vector<CellExecutionTrace> execution_history_;
    std::vector<VariableSnapshot> snapshots_;
    std::vector<RecoveryRecord> recovery_records_;
    std::unordered_map<std::string, std::string> metadata_;

    CancelTokenPtr session_cancel_;
    RuntimeLifecycleSyncContext runtime_lifecycle_sync_;
};

class NotebookSessionContextHost {
public:
    Result<void> attach_notebook(std::string_view binding_key, NotebookSession* session);
    Result<void> take_over_panel(std::string_view binding_key, std::string_view panel_host);
    Result<void> remove_notebook(std::string_view binding_key);

    NotebookSession* current_notebook_target();
    const NotebookSession* current_notebook_target() const;
    std::string_view current_notebook_context() const { return active_binding_key_; }
    std::string_view active_panel_host() const { return active_panel_host_; }

private:
    struct TargetEntry {
        std::string binding_key;
        NotebookSession* session = nullptr;
    };

    NotebookSession* find_notebook(std::string_view binding_key) const;
    void clear_active_context();

    std::vector<TargetEntry> targets_;
    std::string active_binding_key_;
    std::string active_panel_host_;
};

} // namespace hola::notebook
