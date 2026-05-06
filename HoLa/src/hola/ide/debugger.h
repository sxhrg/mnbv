// hola/ide/debugger.h - 调试器与断点系统
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/cancel_token.h"

#include <string>
#include <vector>
#include <unordered_map>
#include <utility>

namespace hola::ide {

// ---- ID 标签 ----
struct DebugSessionIdTag {};
struct BreakpointIdTag {};

using DebugSessionId = hola::TypedId<DebugSessionIdTag>;
using BreakpointId   = hola::TypedId<BreakpointIdTag>;

// ---- 枚举 ----
enum class DebugState : i32 {
    Idle,
    Starting,
    Running,
    Paused,
    Stepping,
    Stopped,
    Error
};

enum class BreakpointType : i32 {
    Line,
    Conditional,
    Logpoint,
    Exception,
    DataWatch
};

enum class StepAction : i32 {
    StepOver,
    StepInto,
    StepOut,
    Continue,
    RunToCursor
};

// ---- 断点 ----
struct Breakpoint {
    BreakpointId id;
    BreakpointType type       = BreakpointType::Line;
    std::string   file_path;
    u32           line_number = 0;
    std::string   condition;
    std::string   log_message;
    bool          enabled      = true;
    u32           hit_count    = 0;
    u32           ignore_count = 0;

    Status                    serialize(hola::JsonWriter& w) const;
    static Result<Breakpoint> deserialize(hola::JsonReader& r);
};

// ---- 调用栈帧 ----
struct StackFrame {
    u32         frame_index   = 0;
    std::string function_name;
    std::string file_path;
    u32         line_number   = 0;
    u32         column_number = 0;
    std::string module_name;
    std::vector<std::pair<std::string, std::string>> locals;

    Status                     serialize(hola::JsonWriter& w) const;
    static Result<StackFrame>  deserialize(hola::JsonReader& r);
};

// ---- 调用栈档案（冻结对象）----
struct CallStackArchive {
    std::string            thread_id;
    std::string            thread_name;
    DebugState             state_at_capture = DebugState::Idle;
    std::vector<StackFrame> frames;
    i64                    captured_at_us   = 0;
    std::string            stop_reason;

    Status                          serialize(hola::JsonWriter& w) const;
    static Result<CallStackArchive> deserialize(hola::JsonReader& r);
};

// ---- 恢复报告（冻结对象）----
struct DebugRecoveryReport {
    DebugSessionId                  session_id;
    std::string                     reason;
    std::vector<CallStackArchive>   stack_archives;
    std::vector<Breakpoint>         breakpoints_snapshot;
    i64                             created_at_us  = 0;
    std::string                     core_dump_path;

    Status                              serialize(hola::JsonWriter& w) const;
    static Result<DebugRecoveryReport>  deserialize(hola::JsonReader& r);
};

// ---- 调试会话（冻结对象）----
class DebugSession {
public:
    DebugSession();
    explicit DebugSession(std::string target_file);

    // 断点管理
    Result<BreakpointId>              add_breakpoint(Breakpoint bp);
    Result<void>                      remove_breakpoint(BreakpointId id);
    Result<void>                      toggle_breakpoint(BreakpointId id);
    Breakpoint*                       find_breakpoint(BreakpointId id);
    std::vector<const Breakpoint*>    breakpoints_at(const std::string& file, u32 line) const;
    u32                               breakpoint_count() const;

    // 执行控制
    Result<void> start();
    Result<void> stop();
    Result<void> pause();
    Result<void> step(StepAction action);
    Result<void> resume();

    // 调用栈
    Result<CallStackArchive> capture_stack();

    // 监视表达式
    Result<void>        add_watch(std::string expression);
    Result<void>        remove_watch(const std::string& expression);
    Result<std::string> evaluate(const std::string& expression);

    // 恢复报告
    Result<DebugRecoveryReport> create_recovery_report(const std::string& reason);

    // 访问器
    DebugState     state()  const { return state_; }
    DebugSessionId id()     const { return id_; }

    // 序列化
    Status                       serialize(hola::JsonWriter& w) const;
    static Result<DebugSession>  deserialize(hola::JsonReader& r);

private:
    static i64 now_us();

    DebugSessionId   id_;
    DebugState       state_              = DebugState::Idle;
    std::string      target_file_;
    std::string      working_directory_;
    std::vector<std::string>             arguments_;
    std::vector<Breakpoint>              breakpoints_;
    std::vector<CallStackArchive>        stack_history_;
    std::vector<DebugRecoveryReport>     recovery_reports_;
    hola::CancelTokenPtr                 cancel_;
    i64              started_at_us_      = 0;
    i64              last_activity_us_   = 0;
    std::unordered_map<std::string, std::string> watches_;
};

} // namespace hola::ide
