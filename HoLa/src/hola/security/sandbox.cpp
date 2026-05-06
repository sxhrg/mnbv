// hola/security/sandbox.cpp - Plugin sandbox environment
#include "hola/security/sandbox.h"
#include <chrono>
#include <algorithm>

namespace hola::security {

// ============================================================================
// Sandbox
// ============================================================================

Sandbox::Sandbox(std::string name, SecurityContext context, SandboxLimits limits)
    : name_(std::move(name))
    , context_(std::move(context))
    , limits_(std::move(limits))
    , start_time_(std::chrono::steady_clock::now()) {}

Result<void> Sandbox::check_file_read(std::string_view path) {
    if (!context_.check(Permission::FileRead)) {
        record_violation("file_read", std::string(path), Permission::FileRead);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' denied file read: " + std::string(path), "security");
    }
    if (!context_.is_path_allowed(path)) {
        record_violation("file_read", std::string(path), Permission::FileRead);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' path not allowed: " + std::string(path), "security");
    }
    return {};
}

Result<void> Sandbox::check_file_write(std::string_view path) {
    if (!context_.check(Permission::FileWrite)) {
        record_violation("file_write", std::string(path), Permission::FileWrite);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' denied file write: " + std::string(path), "security");
    }
    if (!context_.is_path_allowed(path)) {
        record_violation("file_write", std::string(path), Permission::FileWrite);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' path not allowed: " + std::string(path), "security");
    }
    if (disk_written_ >= limits_.max_disk_write_bytes) {
        record_violation("file_write", std::string(path), Permission::FileWrite);
        return Status::failed_precondition(
            "Sandbox '" + name_ + "' disk write limit exceeded", "security");
    }
    return {};
}

Result<void> Sandbox::check_network(std::string_view host, i32 port) {
    if (!limits_.allow_network) {
        record_violation("network", std::string(host) + ":" + std::to_string(port),
                         Permission::NetworkAccess);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' network access denied", "security");
    }
    if (!context_.check(Permission::NetworkAccess)) {
        record_violation("network", std::string(host) + ":" + std::to_string(port),
                         Permission::NetworkAccess);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' lacks NetworkAccess permission", "security");
    }
    return {};
}

Result<void> Sandbox::check_process_spawn(std::string_view command) {
    if (!limits_.allow_process_spawn) {
        record_violation("process_spawn", std::string(command), Permission::ProcessSpawn);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' process spawn denied", "security");
    }
    if (!context_.check(Permission::ProcessSpawn)) {
        record_violation("process_spawn", std::string(command), Permission::ProcessSpawn);
        return Status::permission_denied(
            "Sandbox '" + name_ + "' lacks ProcessSpawn permission", "security");
    }
    return {};
}

Result<void> Sandbox::check_memory_alloc(i64 bytes) {
    if (memory_used_ + bytes > limits_.max_memory_bytes) {
        record_violation("memory_alloc", std::to_string(bytes) + " bytes",
                         Permission::None);
        return Status::failed_precondition(
            "Sandbox '" + name_ + "' memory limit exceeded: requested " +
            std::to_string(bytes) + " bytes, used " +
            std::to_string(memory_used_) + "/" +
            std::to_string(limits_.max_memory_bytes), "security");
    }
    return {};
}

void Sandbox::track_memory(i64 bytes) {
    memory_used_ += bytes;
}

void Sandbox::track_file_open() {
    ++files_open_;
}

void Sandbox::track_file_close() {
    if (files_open_ > 0) --files_open_;
}

void Sandbox::track_disk_write(i64 bytes) {
    disk_written_ += bytes;
}

bool Sandbox::is_time_expired() const {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start_time_);
    return elapsed >= limits_.max_execution_time;
}

void Sandbox::record_violation(std::string action, std::string resource, Permission perm) {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch());

    Violation v;
    v.action = std::move(action);
    v.resource = std::move(resource);
    v.denied_permission = perm;
    v.timestamp = static_cast<i64>(ms.count());
    v.plugin_name = name_;

    violations_.push_back(v);
    on_violation.emit(v);
}

// ============================================================================
// SandboxManager
// ============================================================================

SandboxManager& SandboxManager::instance() {
    static SandboxManager mgr;
    return mgr;
}

Sandbox& SandboxManager::create_sandbox(std::string name, Permission perms, SandboxLimits limits) {
    SecurityContext ctx(name, perms);
    auto existing = sandboxes_.find(name);
    if (existing != sandboxes_.end()) {
        sandboxes_.erase(existing);
    }
    auto [it, inserted] = sandboxes_.try_emplace(
        name, name, std::move(ctx), std::move(limits));
    (void)inserted;
    return it->second;
}

Sandbox* SandboxManager::find(std::string_view name) {
    auto it = sandboxes_.find(std::string(name));
    if (it == sandboxes_.end()) return nullptr;
    return &it->second;
}

void SandboxManager::destroy(std::string_view name) {
    sandboxes_.erase(std::string(name));
}

std::vector<std::string> SandboxManager::active_sandboxes() const {
    std::vector<std::string> result;
    result.reserve(sandboxes_.size());
    for (const auto& [name, sb] : sandboxes_) {
        result.push_back(name);
    }
    return result;
}

void SandboxManager::clear() {
    sandboxes_.clear();
}

} // namespace hola::security
