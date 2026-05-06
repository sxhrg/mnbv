// hola/workflow/audit_trail.cpp - 审计追踪实现
#include "hola/workflow/audit_trail.h"

#include <algorithm>
#include <chrono>

namespace hola::workflow {

static i64 now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(
        steady_clock::now().time_since_epoch()).count();
}

Status AuditTrail::record(AuditLevel level, std::string actor, std::string action,
                          std::string target, std::string detail) {
    if (actor.empty()) {
        return Status::invalid_argument("actor cannot be empty", "audit_trail");
    }
    if (action.empty()) {
        return Status::invalid_argument("action cannot be empty", "audit_trail");
    }

    AuditEntry entry;
    entry.timestamp_ms = now_ms();
    entry.level = level;
    entry.actor = std::move(actor);
    entry.action = std::move(action);
    entry.target = std::move(target);
    entry.detail = std::move(detail);

    std::lock_guard lock(mutex_);
    entries_.push_back(std::move(entry));

    // 超出上限时丢弃最旧的
    if (max_entries > 0 && static_cast<i32>(entries_.size()) > max_entries) {
        i32 excess = static_cast<i32>(entries_.size()) - max_entries;
        entries_.erase(entries_.begin(), entries_.begin() + excess);
    }

    return {};
}

std::vector<AuditEntry> AuditTrail::entries() const {
    std::lock_guard lock(mutex_);
    return entries_;
}

std::vector<AuditEntry> AuditTrail::entries_since(i64 timestamp_ms) const {
    std::lock_guard lock(mutex_);
    std::vector<AuditEntry> result;
    for (const auto& e : entries_) {
        if (e.timestamp_ms >= timestamp_ms) {
            result.push_back(e);
        }
    }
    return result;
}

std::vector<AuditEntry> AuditTrail::entries_by_level(AuditLevel level) const {
    std::lock_guard lock(mutex_);
    std::vector<AuditEntry> result;
    for (const auto& e : entries_) {
        if (e.level == level) {
            result.push_back(e);
        }
    }
    return result;
}

std::vector<AuditEntry> AuditTrail::entries_by_actor(std::string_view actor) const {
    std::lock_guard lock(mutex_);
    std::vector<AuditEntry> result;
    for (const auto& e : entries_) {
        if (e.actor == actor) {
            result.push_back(e);
        }
    }
    return result;
}

i32 AuditTrail::count() const {
    std::lock_guard lock(mutex_);
    return static_cast<i32>(entries_.size());
}

void AuditTrail::clear() {
    std::lock_guard lock(mutex_);
    entries_.clear();
}

} // namespace hola::workflow
