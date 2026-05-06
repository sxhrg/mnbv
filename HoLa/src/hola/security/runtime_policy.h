#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/status.h"
#include "hola/security/permissions.h"

#include <string>
#include <vector>

namespace hola::security {

struct RuntimeSecurityContext {
    std::string name;
    Permission permissions = Permission::None;
    std::vector<std::string> allowed_paths;
};

struct RuntimePolicySnapshot {
    bool initialized = false;
    bool safe_mode = false;
    bool headless = false;
    i32 context_count = 0;
    std::vector<std::string> context_names;
    std::vector<std::string> allowed_paths;
    std::string summary;

    std::string context_names_csv() const;
    std::string to_json() const;
};

class RuntimePolicy {
public:
    Result<void> initialize(const core::RuntimePaths& paths, bool safe_mode, bool headless);
    void shutdown();

    const std::vector<RuntimeSecurityContext>& contexts() const { return contexts_; }
    bool safe_mode() const { return safe_mode_; }
    bool headless() const { return headless_; }
    bool initialized() const { return initialized_; }

    std::string summary() const;
    RuntimePolicySnapshot snapshot() const;

private:
    void register_context(const RuntimeSecurityContext& context);

    std::vector<RuntimeSecurityContext> contexts_;
    bool safe_mode_ = false;
    bool headless_ = false;
    bool initialized_ = false;
};

} // namespace hola::security
