// hola/security/sandbox.h - Plugin sandbox environment
#pragma once

#include "hola/security/permissions.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <chrono>

namespace hola::security {

// Resource limits for sandboxed execution
struct SandboxLimits {
    i64 max_memory_bytes = 256 * 1024 * 1024;  // 256MB
    i32 max_threads = 4;
    i32 max_open_files = 32;
    std::chrono::seconds max_execution_time{30};
    i64 max_disk_write_bytes = 100 * 1024 * 1024; // 100MB
    bool allow_network = false;
    bool allow_process_spawn = false;
};

// Sandbox violation record
struct Violation {
    std::string action;         // what was attempted
    std::string resource;       // what resource
    Permission denied_permission;
    i64 timestamp = 0;
    std::string plugin_name;
};

// Sandboxed execution environment for plugins/scripts
class Sandbox {
public:
    Sandbox(std::string name, SecurityContext context, SandboxLimits limits = {});

    const std::string& name() const { return name_; }
    const SecurityContext& context() const { return context_; }
    const SandboxLimits& limits() const { return limits_; }

    // Check if an operation is allowed
    Result<void> check_file_read(std::string_view path);
    Result<void> check_file_write(std::string_view path);
    Result<void> check_network(std::string_view host, i32 port);
    Result<void> check_process_spawn(std::string_view command);
    Result<void> check_memory_alloc(i64 bytes);

    // Track resource usage
    void track_memory(i64 bytes);
    void track_file_open();
    void track_file_close();
    void track_disk_write(i64 bytes);

    // Resource usage
    i64 memory_used() const { return memory_used_; }
    i32 files_open() const { return files_open_; }
    i64 disk_written() const { return disk_written_; }
    bool is_time_expired() const;

    // Violations
    const std::vector<Violation>& violations() const { return violations_; }
    i32 violation_count() const { return static_cast<i32>(violations_.size()); }

    // Execute a function within the sandbox
    template <typename Func>
    Result<void> execute(Func&& func) {
        if (is_time_expired()) return Status::failed_precondition("Sandbox time limit exceeded");
        return func();
    }

    Signal<Violation> on_violation;

private:
    std::string name_;
    SecurityContext context_;
    SandboxLimits limits_;
    std::vector<Violation> violations_;
    i64 memory_used_ = 0;
    i32 files_open_ = 0;
    i64 disk_written_ = 0;
    std::chrono::steady_clock::time_point start_time_;

    void record_violation(std::string action, std::string resource, Permission perm);
};

// Sandbox manager
class SandboxManager {
public:
    static SandboxManager& instance();

    Sandbox& create_sandbox(std::string name, Permission perms, SandboxLimits limits = {});
    Sandbox* find(std::string_view name);
    void destroy(std::string_view name);
    std::vector<std::string> active_sandboxes() const;
    void clear();

private:
    SandboxManager() = default;
    std::unordered_map<std::string, Sandbox> sandboxes_;
};

} // namespace hola::security
