// hola/ide/debugger.cpp - 调试器与断点系统实现
#include "hola/ide/debugger.h"
#include "hola/core/logger.h"

#include <chrono>
#include <algorithm>
#include <unordered_map>

namespace hola::ide {

// ---- 工具函数 ----
static i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static const char* debug_state_str(DebugState s) {
    switch (s) {
        case DebugState::Idle:     return "Idle";
        case DebugState::Starting: return "Starting";
        case DebugState::Running:  return "Running";
        case DebugState::Paused:   return "Paused";
        case DebugState::Stepping: return "Stepping";
        case DebugState::Stopped:  return "Stopped";
        case DebugState::Error:    return "Error";
    }
    return "Unknown";
}

static const char* bp_type_str(BreakpointType t) {
    switch (t) {
        case BreakpointType::Line:        return "Line";
        case BreakpointType::Conditional: return "Conditional";
        case BreakpointType::Logpoint:    return "Logpoint";
        case BreakpointType::Exception:   return "Exception";
        case BreakpointType::DataWatch:   return "DataWatch";
    }
    return "Unknown";
}

Result<Breakpoint> deserialize_breakpoint_impl(hola::JsonReader& reader,
                                               bool object_begin_consumed);
Result<StackFrame> deserialize_stack_frame_impl(hola::JsonReader& reader,
                                                bool object_begin_consumed);
Result<CallStackArchive> deserialize_call_stack_archive_impl(hola::JsonReader& reader,
                                                             bool object_begin_consumed);
Result<DebugRecoveryReport> deserialize_debug_recovery_report_impl(
    hola::JsonReader& reader,
    bool object_begin_consumed);

Result<Breakpoint> deserialize_breakpoint_impl(hola::JsonReader& reader,
                                               bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != hola::JsonReader::Token::ObjectBegin)
        return Status::parse_error("Breakpoint: expected '{'");

    Breakpoint bp;
    while (true) {
        const auto tok = reader.next();
        if (tok == hola::JsonReader::Token::ObjectEnd) break;
        if (tok != hola::JsonReader::Token::Key)
            return Status::parse_error("Breakpoint: expected key");

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "id") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("Breakpoint.id: expected string");
            auto res = BreakpointId::parse(reader.string_value());
            if (!res) return res.error();
            bp.id = res.value();
        } else if (key == "type") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("Breakpoint.type: expected number");
            bp.type = static_cast<BreakpointType>(reader.integer_value());
        } else if (key == "file_path") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("Breakpoint.file_path: expected string");
            bp.file_path = std::string(reader.string_value());
        } else if (key == "line_number") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("Breakpoint.line_number: expected number");
            bp.line_number = static_cast<u32>(reader.integer_value());
        } else if (key == "condition") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("Breakpoint.condition: expected string");
            bp.condition = std::string(reader.string_value());
        } else if (key == "log_message") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("Breakpoint.log_message: expected string");
            bp.log_message = std::string(reader.string_value());
        } else if (key == "enabled") {
            if (value_token != hola::JsonReader::Token::Bool)
                return Status::parse_error("Breakpoint.enabled: expected bool");
            bp.enabled = reader.bool_value();
        } else if (key == "hit_count") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("Breakpoint.hit_count: expected number");
            bp.hit_count = static_cast<u32>(reader.integer_value());
        } else if (key == "ignore_count") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("Breakpoint.ignore_count: expected number");
            bp.ignore_count = static_cast<u32>(reader.integer_value());
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return bp;
}

Result<StackFrame> deserialize_stack_frame_impl(hola::JsonReader& reader,
                                                bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != hola::JsonReader::Token::ObjectBegin)
        return Status::parse_error("StackFrame: expected '{'");

    StackFrame frame;
    while (true) {
        const auto tok = reader.next();
        if (tok == hola::JsonReader::Token::ObjectEnd) break;
        if (tok != hola::JsonReader::Token::Key)
            return Status::parse_error("StackFrame: expected key");

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "frame_index") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("StackFrame.frame_index: expected number");
            frame.frame_index = static_cast<u32>(reader.integer_value());
        } else if (key == "function_name") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("StackFrame.function_name: expected string");
            frame.function_name = std::string(reader.string_value());
        } else if (key == "file_path") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("StackFrame.file_path: expected string");
            frame.file_path = std::string(reader.string_value());
        } else if (key == "line_number") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("StackFrame.line_number: expected number");
            frame.line_number = static_cast<u32>(reader.integer_value());
        } else if (key == "column_number") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("StackFrame.column_number: expected number");
            frame.column_number = static_cast<u32>(reader.integer_value());
        } else if (key == "module_name") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("StackFrame.module_name: expected string");
            frame.module_name = std::string(reader.string_value());
        } else if (key == "locals") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("StackFrame.locals: expected '['");
            while (true) {
                const auto at = reader.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error("StackFrame.locals[]: expected '{'");

                std::string local_name;
                std::string local_value;
                while (true) {
                    const auto lt = reader.next();
                    if (lt == hola::JsonReader::Token::ObjectEnd) break;
                    if (lt != hola::JsonReader::Token::Key)
                        return Status::parse_error("StackFrame.locals[]: expected key");

                    const std::string local_key(reader.string_value());
                    const auto local_value_token = reader.next();
                    if (local_key == "name") {
                        if (local_value_token != hola::JsonReader::Token::String)
                            return Status::parse_error("StackFrame.locals[].name: expected string");
                        local_name = std::string(reader.string_value());
                    } else if (local_key == "value") {
                        if (local_value_token != hola::JsonReader::Token::String)
                            return Status::parse_error("StackFrame.locals[].value: expected string");
                        local_value = std::string(reader.string_value());
                    } else {
                        auto skip = reader.skip_value();
                        if (!skip.ok()) return skip.error();
                    }
                }
                frame.locals.emplace_back(std::move(local_name), std::move(local_value));
            }
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return frame;
}

Result<CallStackArchive> deserialize_call_stack_archive_impl(hola::JsonReader& reader,
                                                             bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != hola::JsonReader::Token::ObjectBegin)
        return Status::parse_error("CallStackArchive: expected '{'");

    CallStackArchive archive;
    while (true) {
        const auto tok = reader.next();
        if (tok == hola::JsonReader::Token::ObjectEnd) break;
        if (tok != hola::JsonReader::Token::Key)
            return Status::parse_error("CallStackArchive: expected key");

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "thread_id") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("CallStackArchive.thread_id: expected string");
            archive.thread_id = std::string(reader.string_value());
        } else if (key == "thread_name") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("CallStackArchive.thread_name: expected string");
            archive.thread_name = std::string(reader.string_value());
        } else if (key == "state_at_capture") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("CallStackArchive.state_at_capture: expected number");
            archive.state_at_capture = static_cast<DebugState>(reader.integer_value());
        } else if (key == "captured_at_us") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("CallStackArchive.captured_at_us: expected number");
            archive.captured_at_us = reader.integer_value();
        } else if (key == "stop_reason") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("CallStackArchive.stop_reason: expected string");
            archive.stop_reason = std::string(reader.string_value());
        } else if (key == "frames") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("CallStackArchive.frames: expected '['");
            while (true) {
                const auto at = reader.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error("CallStackArchive.frames[]: expected '{'");
                auto frame = deserialize_stack_frame_impl(reader, true);
                if (!frame) return frame.error();
                archive.frames.push_back(std::move(frame.value()));
            }
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return archive;
}

Result<DebugRecoveryReport> deserialize_debug_recovery_report_impl(
    hola::JsonReader& reader,
    bool object_begin_consumed) {
    if (!object_begin_consumed && reader.next() != hola::JsonReader::Token::ObjectBegin)
        return Status::parse_error("DebugRecoveryReport: expected '{'");

    DebugRecoveryReport report;
    while (true) {
        const auto tok = reader.next();
        if (tok == hola::JsonReader::Token::ObjectEnd) break;
        if (tok != hola::JsonReader::Token::Key)
            return Status::parse_error("DebugRecoveryReport: expected key");

        const std::string key(reader.string_value());
        const auto value_token = reader.next();

        if (key == "session_id") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("DebugRecoveryReport.session_id: expected string");
            auto res = DebugSessionId::parse(reader.string_value());
            if (!res) return res.error();
            report.session_id = res.value();
        } else if (key == "reason") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("DebugRecoveryReport.reason: expected string");
            report.reason = std::string(reader.string_value());
        } else if (key == "created_at_us") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("DebugRecoveryReport.created_at_us: expected number");
            report.created_at_us = reader.integer_value();
        } else if (key == "core_dump_path") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("DebugRecoveryReport.core_dump_path: expected string");
            report.core_dump_path = std::string(reader.string_value());
        } else if (key == "stack_archives") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("DebugRecoveryReport.stack_archives: expected '['");
            while (true) {
                const auto at = reader.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error("DebugRecoveryReport.stack_archives[]: expected '{'");
                auto archive = deserialize_call_stack_archive_impl(reader, true);
                if (!archive) return archive.error();
                report.stack_archives.push_back(std::move(archive.value()));
            }
        } else if (key == "breakpoints_snapshot") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("DebugRecoveryReport.breakpoints_snapshot: expected '['");
            while (true) {
                const auto at = reader.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error(
                        "DebugRecoveryReport.breakpoints_snapshot[]: expected '{'");
                auto breakpoint = deserialize_breakpoint_impl(reader, true);
                if (!breakpoint) return breakpoint.error();
                report.breakpoints_snapshot.push_back(std::move(breakpoint.value()));
            }
        } else {
            auto skip = reader.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return report;
}

// ============================================================
// Breakpoint
// ============================================================

Status Breakpoint::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("id", id.to_string());
    w.write("type", static_cast<i64>(type));
    w.write("file_path", file_path);
    w.write("line_number", static_cast<i64>(line_number));
    w.write("condition", condition);
    w.write("log_message", log_message);
    w.write("enabled", enabled);
    w.write("hit_count", static_cast<i64>(hit_count));
    w.write("ignore_count", static_cast<i64>(ignore_count));
    w.end_object();
    return {};
}

Result<Breakpoint> Breakpoint::deserialize(hola::JsonReader& r) {
    return deserialize_breakpoint_impl(r, false);
}

// ============================================================
// StackFrame
// ============================================================

Status StackFrame::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("frame_index",   static_cast<i64>(frame_index));
    w.write("function_name", function_name);
    w.write("file_path",     file_path);
    w.write("line_number",   static_cast<i64>(line_number));
    w.write("column_number", static_cast<i64>(column_number));
    w.write("module_name",   module_name);
    w.key("locals");
    w.begin_array();
    for (auto& [name, val] : locals) {
        w.begin_object();
        w.write("name",  name);
        w.write("value", val);
        w.end_object();
    }
    w.end_array();
    w.end_object();
    return {};
}

Result<StackFrame> StackFrame::deserialize(hola::JsonReader& r) {
    return deserialize_stack_frame_impl(r, false);
}

// ============================================================
// CallStackArchive
// ============================================================

Status CallStackArchive::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("thread_id",       thread_id);
    w.write("thread_name",     thread_name);
    w.write("state_at_capture", static_cast<i64>(state_at_capture));
    w.write("captured_at_us",  captured_at_us);
    w.write("stop_reason",     stop_reason);
    w.key("frames");
    w.begin_array();
    for (auto& f : frames) {
        auto s = f.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();
    w.end_object();
    return {};
}

Result<CallStackArchive> CallStackArchive::deserialize(hola::JsonReader& r) {
    return deserialize_call_stack_archive_impl(r, false);
}

// ============================================================
// DebugRecoveryReport
// ============================================================

Status DebugRecoveryReport::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("session_id",    session_id.to_string());
    w.write("reason",        reason);
    w.write("created_at_us", created_at_us);
    w.write("core_dump_path", core_dump_path);
    w.key("stack_archives");
    w.begin_array();
    for (auto& a : stack_archives) {
        auto s = a.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();
    w.key("breakpoints_snapshot");
    w.begin_array();
    for (auto& bp : breakpoints_snapshot) {
        auto s = bp.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();
    w.end_object();
    return {};
}

Result<DebugRecoveryReport> DebugRecoveryReport::deserialize(hola::JsonReader& r) {
    return deserialize_debug_recovery_report_impl(r, false);
}

// ============================================================
// DebugSession
// ============================================================

DebugSession::DebugSession()
    : id_(DebugSessionId::generate())
    , cancel_(std::make_shared<hola::CancelToken>())
{}

DebugSession::DebugSession(std::string target_file)
    : id_(DebugSessionId::generate())
    , target_file_(std::move(target_file))
    , cancel_(std::make_shared<hola::CancelToken>())
{}

Result<BreakpointId> DebugSession::add_breakpoint(Breakpoint bp) {
    if (bp.id.is_nil())
        bp.id = BreakpointId::generate();
    BreakpointId id = bp.id;
    breakpoints_.push_back(std::move(bp));
    last_activity_us_ = now_us();
    HOLA_INFO("DebugSession: added breakpoint %s at %s:%u",
              id.to_string().c_str(),
              breakpoints_.back().file_path.c_str(),
              breakpoints_.back().line_number);
    return id;
}

Result<void> DebugSession::remove_breakpoint(BreakpointId id) {
    auto it = std::find_if(breakpoints_.begin(), breakpoints_.end(),
        [&](const Breakpoint& b){ return b.id == id; });
    if (it == breakpoints_.end())
        return Status::not_found("Breakpoint not found: " + id.to_string());
    breakpoints_.erase(it);
    last_activity_us_ = now_us();
    return {};
}

Result<void> DebugSession::toggle_breakpoint(BreakpointId id) {
    auto* bp = find_breakpoint(id);
    if (!bp)
        return Status::not_found("Breakpoint not found: " + id.to_string());
    bp->enabled = !bp->enabled;
    last_activity_us_ = now_us();
    return {};
}

Breakpoint* DebugSession::find_breakpoint(BreakpointId id) {
    auto it = std::find_if(breakpoints_.begin(), breakpoints_.end(),
        [&](const Breakpoint& b){ return b.id == id; });
    return it != breakpoints_.end() ? &*it : nullptr;
}

std::vector<const Breakpoint*> DebugSession::breakpoints_at(const std::string& file, u32 line) const {
    std::vector<const Breakpoint*> result;
    for (auto& bp : breakpoints_) {
        if (bp.file_path == file && bp.line_number == line)
            result.push_back(&bp);
    }
    return result;
}

u32 DebugSession::breakpoint_count() const {
    return static_cast<u32>(breakpoints_.size());
}

Result<void> DebugSession::start() {
    if (state_ != DebugState::Idle && state_ != DebugState::Stopped)
        return Status::failed_precondition("DebugSession::start: not in Idle/Stopped state");
    state_ = DebugState::Starting;
    started_at_us_ = now_us();
    last_activity_us_ = started_at_us_;
    state_ = DebugState::Running;
    HOLA_INFO("DebugSession: started, target=%s", target_file_.c_str());
    return {};
}

Result<void> DebugSession::stop() {
    if (state_ == DebugState::Idle)
        return Status::failed_precondition("DebugSession::stop: session not started");
    cancel_->cancel_with_reason("user stop");
    state_ = DebugState::Stopped;
    last_activity_us_ = now_us();
    HOLA_INFO("DebugSession: stopped");
    return {};
}

Result<void> DebugSession::pause() {
    if (state_ != DebugState::Running)
        return Status::failed_precondition("DebugSession::pause: not Running");
    state_ = DebugState::Paused;
    last_activity_us_ = now_us();
    HOLA_INFO("DebugSession: paused");
    return {};
}

Result<void> DebugSession::step(StepAction action) {
    if (state_ != DebugState::Paused)
        return Status::failed_precondition("DebugSession::step: not Paused");
    state_ = DebugState::Stepping;
    last_activity_us_ = now_us();
    // Simulate step completion
    state_ = DebugState::Paused;
    last_activity_us_ = now_us();
    HOLA_INFO("DebugSession: step action=%d", static_cast<int>(action));
    return {};
}

Result<void> DebugSession::resume() {
    if (state_ != DebugState::Paused)
        return Status::failed_precondition("DebugSession::resume: not Paused");
    state_ = DebugState::Running;
    last_activity_us_ = now_us();
    HOLA_INFO("DebugSession: resumed");
    return {};
}

Result<CallStackArchive> DebugSession::capture_stack() {
    CallStackArchive archive;
    archive.thread_id       = "thread-main";
    archive.thread_name     = "Main Thread";
    archive.state_at_capture = state_;
    archive.captured_at_us  = now_us();
    archive.stop_reason     = (state_ == DebugState::Paused) ? "breakpoint" : "manual";

    // Frame 0 - innermost
    {
        StackFrame f;
        f.frame_index   = 0;
        f.function_name = "hola::ide::DebugSession::capture_stack";
        f.file_path     = target_file_;
        f.line_number   = 42;
        f.column_number = 4;
        f.module_name   = "hola_ide";
        f.locals.emplace_back("this", "0x7fff1234");
        archive.frames.push_back(std::move(f));
    }
    // Frame 1
    {
        StackFrame f;
        f.frame_index   = 1;
        f.function_name = "hola::ide::DebugSession::step";
        f.file_path     = target_file_;
        f.line_number   = 88;
        f.column_number = 4;
        f.module_name   = "hola_ide";
        f.locals.emplace_back("action", "StepOver");
        archive.frames.push_back(std::move(f));
    }
    // Frame 2 - outermost
    {
        StackFrame f;
        f.frame_index   = 2;
        f.function_name = "main";
        f.file_path     = target_file_;
        f.line_number   = 10;
        f.column_number = 1;
        f.module_name   = "hola_ide";
        f.locals.emplace_back("argc", "1");
        f.locals.emplace_back("argv", "0x7fff5678");
        archive.frames.push_back(std::move(f));
    }

    stack_history_.push_back(archive);
    last_activity_us_ = now_us();
    return archive;
}

Result<void> DebugSession::add_watch(std::string expression) {
    if (expression.empty())
        return Status::invalid_argument("Watch expression cannot be empty");
    watches_[expression] = "<not evaluated>";
    last_activity_us_ = now_us();
    return {};
}

Result<void> DebugSession::remove_watch(const std::string& expression) {
    auto it = watches_.find(expression);
    if (it == watches_.end())
        return Status::not_found("Watch expression not found: " + expression);
    watches_.erase(it);
    last_activity_us_ = now_us();
    return {};
}

Result<std::string> DebugSession::evaluate(const std::string& expression) {
    if (expression.empty())
        return Status::invalid_argument("Expression cannot be empty");
    std::string result = "[debug] " + expression + " = <simulated>";
    // Update watch if present
    auto it = watches_.find(expression);
    if (it != watches_.end())
        it->second = result;
    last_activity_us_ = now_us();
    return result;
}

Result<DebugRecoveryReport> DebugSession::create_recovery_report(const std::string& reason) {
    DebugRecoveryReport report;
    report.session_id          = id_;
    report.reason              = reason;
    report.created_at_us       = now_us();
    report.breakpoints_snapshot = breakpoints_;

    // Include up to last 5 stack archives
    if (!stack_history_.empty()) {
        size_t start = stack_history_.size() > 5 ? stack_history_.size() - 5 : 0;
        for (size_t i = start; i < stack_history_.size(); ++i)
            report.stack_archives.push_back(stack_history_[i]);
    }

    recovery_reports_.push_back(report);
    HOLA_WARN("DebugSession: recovery report created, reason=%s", reason.c_str());
    return report;
}

Status DebugSession::serialize(hola::JsonWriter& w) const {
    w.begin_object();
    w.write("id",                 id_.to_string());
    w.write("state",              static_cast<i64>(state_));
    w.write("target_file",        target_file_);
    w.write("working_directory",  working_directory_);
    w.write("started_at_us",      started_at_us_);
    w.write("last_activity_us",   last_activity_us_);

    w.key("arguments");
    w.begin_array();
    for (auto& a : arguments_) w.value_string(a);
    w.end_array();

    w.key("breakpoints");
    w.begin_array();
    for (auto& bp : breakpoints_) {
        auto s = bp.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();

    w.key("stack_history");
    w.begin_array();
    for (auto& a : stack_history_) {
        auto s = a.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();

    w.key("recovery_reports");
    w.begin_array();
    for (auto& rr : recovery_reports_) {
        auto s = rr.serialize(w);
        if (!s.ok()) return s;
    }
    w.end_array();

    w.key("watches");
    w.begin_object();
    for (auto& [expr, val] : watches_) {
        w.write(expr, val);
    }
    w.end_object();

    w.end_object();
    return {};
}

Result<DebugSession> DebugSession::deserialize(hola::JsonReader& r) {
    if (r.next() != hola::JsonReader::Token::ObjectBegin)
        return Status::parse_error("DebugSession: expected '{'");

    DebugSession session;
    while (true) {
        const auto tok = r.next();
        if (tok == hola::JsonReader::Token::ObjectEnd) break;
        if (tok != hola::JsonReader::Token::Key)
            return Status::parse_error("DebugSession: expected key");

        const std::string key(r.string_value());
        const auto value_token = r.next();

        if (key == "id") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("DebugSession.id: expected string");
            auto res = DebugSessionId::parse(r.string_value());
            if (!res) return res.error();
            session.id_ = res.value();
        } else if (key == "state") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("DebugSession.state: expected number");
            session.state_ = static_cast<DebugState>(r.integer_value());
        } else if (key == "target_file") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("DebugSession.target_file: expected string");
            session.target_file_ = std::string(r.string_value());
        } else if (key == "working_directory") {
            if (value_token != hola::JsonReader::Token::String)
                return Status::parse_error("DebugSession.working_directory: expected string");
            session.working_directory_ = std::string(r.string_value());
        } else if (key == "started_at_us") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("DebugSession.started_at_us: expected number");
            session.started_at_us_ = r.integer_value();
        } else if (key == "last_activity_us") {
            if (value_token != hola::JsonReader::Token::Number)
                return Status::parse_error("DebugSession.last_activity_us: expected number");
            session.last_activity_us_ = r.integer_value();
        } else if (key == "arguments") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("DebugSession.arguments: expected '['");
            while (true) {
                const auto at = r.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::String)
                    return Status::parse_error("DebugSession.arguments[]: expected string");
                session.arguments_.push_back(std::string(r.string_value()));
            }
        } else if (key == "breakpoints") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("DebugSession.breakpoints: expected '['");
            while (true) {
                const auto at = r.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error("DebugSession.breakpoints[]: expected '{'");
                auto res = deserialize_breakpoint_impl(r, true);
                if (!res) return res.error();
                session.breakpoints_.push_back(std::move(res.value()));
            }
        } else if (key == "stack_history") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("DebugSession.stack_history: expected '['");
            while (true) {
                const auto at = r.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error("DebugSession.stack_history[]: expected '{'");
                auto res = deserialize_call_stack_archive_impl(r, true);
                if (!res) return res.error();
                session.stack_history_.push_back(std::move(res.value()));
            }
        } else if (key == "recovery_reports") {
            if (value_token != hola::JsonReader::Token::ArrayBegin)
                return Status::parse_error("DebugSession.recovery_reports: expected '['");
            while (true) {
                const auto at = r.next();
                if (at == hola::JsonReader::Token::ArrayEnd) break;
                if (at != hola::JsonReader::Token::ObjectBegin)
                    return Status::parse_error("DebugSession.recovery_reports[]: expected '{'");
                auto res = deserialize_debug_recovery_report_impl(r, true);
                if (!res) return res.error();
                session.recovery_reports_.push_back(std::move(res.value()));
            }
        } else if (key == "watches") {
            if (value_token != hola::JsonReader::Token::ObjectBegin)
                return Status::parse_error("DebugSession.watches: expected '{'");
            while (true) {
                const auto wt = r.next();
                if (wt == hola::JsonReader::Token::ObjectEnd) break;
                if (wt != hola::JsonReader::Token::Key)
                    return Status::parse_error("DebugSession.watches: expected key");
                std::string wk(r.string_value());
                if (r.next() != hola::JsonReader::Token::String)
                    return Status::parse_error("DebugSession.watches values must be strings");
                session.watches_[wk] = std::string(r.string_value());
            }
        } else {
            auto skip = r.skip_value();
            if (!skip.ok()) return skip.error();
        }
    }
    return session;
}

} // namespace hola::ide
