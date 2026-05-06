// hola/workflow/audit_trail.h - 审计与追踪记录
// 线程安全的操作审计日志，支持按级别/时间/操作者过滤
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace hola::workflow {

// ---- 审计级别 ----
enum class AuditLevel : i32 {
    Info,
    Warning,
    Error,
    Critical,
};

// ---- 审计条目 ----
struct AuditEntry {
    i64 timestamp_ms;
    AuditLevel level;
    std::string actor;
    std::string action;
    std::string target;
    std::string detail;
};

// ---- 审计追踪（mutex 线程安全） ----
class AuditTrail {
public:
    AuditTrail() = default;

    Status record(AuditLevel level, std::string actor, std::string action,
                  std::string target, std::string detail = "");

    std::vector<AuditEntry> entries() const;
    std::vector<AuditEntry> entries_since(i64 timestamp_ms) const;
    std::vector<AuditEntry> entries_by_level(AuditLevel level) const;
    std::vector<AuditEntry> entries_by_actor(std::string_view actor) const;

    i32 count() const;
    void clear();

    i32 max_entries = 10000;

private:
    mutable std::mutex mutex_;
    std::vector<AuditEntry> entries_;
};

} // namespace hola::workflow
