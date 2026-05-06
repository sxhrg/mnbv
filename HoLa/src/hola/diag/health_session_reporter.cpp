#include "hola/diag/health_session_reporter.h"

#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <cctype>

namespace hola::diag {

namespace {

Status first_error(Status current, const Status& candidate) {
    return current.ok() ? candidate : current;
}

std::string cache_report_path(const core::RuntimePaths& paths) {
    return path::join(path::join(paths.cache_dir, "diag"), "session_health.json");
}

std::string health_check_status_name(HealthCheck::Status status) {
    switch (status) {
        case HealthCheck::Status::Ok:
            return "ok";
        case HealthCheck::Status::Warning:
            return "warning";
        case HealthCheck::Status::Error:
            return "error";
        case HealthCheck::Status::Unknown:
            return "unknown";
        default:
            return "unknown";
    }
}

std::string health_check_fact_segment(std::string_view name) {
    std::string sanitized;
    sanitized.reserve(name.size());
    for (const char ch : name) {
        const auto uch = static_cast<unsigned char>(ch);
        if (std::isalnum(uch) || ch == '_' || ch == '-') {
            sanitized.push_back(ch);
        } else {
            sanitized.push_back('_');
        }
    }
    return sanitized.empty() ? std::string("unnamed") : sanitized;
}

size_t parse_count_fact(std::string_view text) {
    size_t value = 0;
    for (const char ch : text) {
        if (ch < '0' || ch > '9') {
            break;
        }
        value = value * 10u + static_cast<size_t>(ch - '0');
    }
    return value;
}

std::vector<std::string> split_csv(std::string_view text) {
    std::vector<std::string> values;
    std::string current;
    for (const char ch : text) {
        if (ch == ',') {
            if (!current.empty()) {
                values.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(ch);
    }
    if (!current.empty()) {
        values.push_back(current);
    }
    return values;
}

std::string join_csv(const std::vector<std::string>& values) {
    std::string joined;
    for (const auto& value : values) {
        if (!joined.empty()) {
            joined += ",";
        }
        joined += value;
    }
    return joined;
}

} // namespace

HealthSessionReporter::HealthSessionReporter(core::LifecycleKernel* lifecycle)
    : bridge_(lifecycle) {}

void HealthSessionReporter::attach_lifecycle(core::LifecycleKernel* lifecycle) {
    bridge_.attach(lifecycle);
}

core::LifecycleKernel* HealthSessionReporter::lifecycle() const {
    return bridge_.lifecycle();
}

void HealthSessionReporter::register_default_checks(const core::RuntimePaths& paths) {
    if (default_checks_registered_) {
        return;
    }

    const std::string runtime_root = paths.runtime_root;
    const std::string cache_dir = paths.cache_dir;
    const std::string recovery_dir = paths.recovery_dir;

    checker_.register_check("memory_usage", "memory", [] {
        return HealthChecker::check_memory_usage();
    });
    checker_.register_check("cpu_count", "cpu", [] {
        return HealthChecker::check_cpu_count();
    });
    checker_.register_check("runtime_root_disk", "disk", [runtime_root] {
        return HealthChecker::check_disk_space(runtime_root);
    });
    checker_.register_check("cache_disk", "disk", [cache_dir] {
        return HealthChecker::check_disk_space(cache_dir);
    });
    checker_.register_check("recovery_disk", "disk", [recovery_dir] {
        return HealthChecker::check_disk_space(recovery_dir);
    });

    default_checks_registered_ = true;
}

HealthSessionSnapshot HealthSessionReporter::publish(std::string_view component_key,
                                                     bool required) {
    HealthSessionSnapshot snapshot;
    snapshot.report = checker_.run_all();
    snapshot.summary = make_summary(snapshot.report);
    snapshot.module_state = resolve_module_state(snapshot.report);

    if (auto* lifecycle = bridge_.lifecycle()) {
        if (snapshot.report.app_version.empty()) {
            snapshot.report.app_version = "Hola";
        }
        if (snapshot.report.os_info.empty()) {
            snapshot.report.os_info = lifecycle->environment().os_name;
        }

        const auto report_dir = path::join(lifecycle->paths().cache_dir, "diag");
        const auto create_dir_result = path::create_directories(report_dir);
        if (!create_dir_result.ok()) {
            snapshot.publish_status = first_error(snapshot.publish_status, create_dir_result.error());
        } else {
            snapshot.report_path = cache_report_path(lifecycle->paths());
            const auto write_result =
                io::write_text_file(snapshot.report_path, snapshot.report.to_json());
            if (!write_result.ok()) {
                snapshot.publish_status = first_error(snapshot.publish_status, write_result.error());
                snapshot.report_path.clear();
            }
        }

        core::LifecycleComponentDescriptor descriptor;
        descriptor.key = component_key.empty() ? "diag.health" : std::string(component_key);
        descriptor.module = "diag";
        descriptor.component = "health_session_reporter";
        descriptor.required = required;
        descriptor.service_name = descriptor.key;
        descriptor.service_contract = "hola.diag.health";
        descriptor.service_endpoint = snapshot.report_path.empty()
            ? "runtime://diag/health"
            : snapshot.report_path;
        descriptor.service_capabilities = {"diagnostics", "health", "report"};
        if (const auto component_result =
                bridge_.set_component_state(descriptor, snapshot.module_state, snapshot.summary);
            !component_result.ok()) {
            snapshot.publish_status = first_error(snapshot.publish_status, component_result.error());
        }

        auto publish_fact = [&](std::string_view key, const std::string& value) {
            const auto result = bridge_.set_session_fact(key, value);
            if (!result.ok()) {
                snapshot.publish_status = first_error(snapshot.publish_status, result.error());
            }
        };
        auto clear_fact = [&](std::string_view key) {
            const auto result = bridge_.clear_session_fact(key);
            if (!result.ok()) {
                snapshot.publish_status = first_error(snapshot.publish_status, result.error());
            }
        };
        auto clear_check_facts = [&](const std::string& prefix) {
            clear_fact(prefix + ".index");
            clear_fact(prefix + ".name");
            clear_fact(prefix + ".category");
            clear_fact(prefix + ".status");
            clear_fact(prefix + ".message");
            clear_fact(prefix + ".value");
            clear_fact(prefix + ".unit");
        };

        publish_fact("diag.health.summary", snapshot.summary);
        publish_fact("diag.health.total_count",
                     std::to_string(static_cast<i32>(snapshot.report.checks.size())));
        publish_fact("diag.health.ok_count", std::to_string(snapshot.report.ok_count()));
        publish_fact("diag.health.warning_count", std::to_string(snapshot.report.warning_count()));
        publish_fact("diag.health.error_count", std::to_string(snapshot.report.error_count()));
        if (!snapshot.report_path.empty()) {
            publish_fact("diag.health.report_path", snapshot.report_path);
        } else {
            clear_fact("diag.health.report_path");
        }

        const size_t previous_check_count =
            parse_count_fact(lifecycle->session_fact("diag.health.check_count"));
        const std::vector<std::string> previous_check_names =
            split_csv(lifecycle->session_fact("diag.health.check_names"));

        std::vector<std::string> check_names;
        check_names.reserve(snapshot.report.checks.size());
        for (const auto& check : snapshot.report.checks) {
            check_names.push_back(health_check_fact_segment(check.name));
        }

        for (size_t index = snapshot.report.checks.size(); index < previous_check_count; ++index) {
            clear_check_facts("diag.health.checks." + std::to_string(index));
        }
        for (const auto& previous_name : previous_check_names) {
            if (std::find(check_names.begin(), check_names.end(), previous_name) ==
                check_names.end()) {
                clear_check_facts("diag.health.check." + previous_name);
            }
        }

        publish_fact("diag.health.check_count",
                     std::to_string(static_cast<i32>(snapshot.report.checks.size())));
        publish_fact("diag.health.check_names", join_csv(check_names));

        for (size_t index = 0; index < snapshot.report.checks.size(); ++index) {
            const auto& check = snapshot.report.checks[index];
            const std::string status = health_check_status_name(check.status);
            const std::string value = std::to_string(check.value);
            const std::string indexed_prefix = "diag.health.checks." + std::to_string(index);
            const std::string named_prefix = "diag.health.check." + check_names[index];

            publish_fact(indexed_prefix + ".name", check.name);
            publish_fact(indexed_prefix + ".category", check.category);
            publish_fact(indexed_prefix + ".status", status);
            publish_fact(indexed_prefix + ".message", check.message);
            publish_fact(indexed_prefix + ".value", value);
            publish_fact(indexed_prefix + ".unit", check.unit);

            publish_fact(named_prefix + ".index", std::to_string(index));
            publish_fact(named_prefix + ".name", check.name);
            publish_fact(named_prefix + ".category", check.category);
            publish_fact(named_prefix + ".status", status);
            publish_fact(named_prefix + ".message", check.message);
            publish_fact(named_prefix + ".value", value);
            publish_fact(named_prefix + ".unit", check.unit);
        }
    } else {
        if (snapshot.report.app_version.empty()) {
            snapshot.report.app_version = "Hola";
        }
        if (snapshot.report.os_info.empty()) {
            snapshot.report.os_info = "unknown";
        }
    }

    return snapshot;
}

std::string HealthSessionReporter::make_summary(const DiagnosticsReport& report) {
    return "checks=" + std::to_string(static_cast<i32>(report.checks.size())) +
           " ok=" + std::to_string(report.ok_count()) +
           " warning=" + std::to_string(report.warning_count()) +
           " error=" + std::to_string(report.error_count());
}

core::ModuleAssemblyState HealthSessionReporter::resolve_module_state(
    const DiagnosticsReport& report) {
    if (report.checks.empty()) {
        return core::ModuleAssemblyState::Disabled;
    }
    if (report.error_count() > 0 || report.warning_count() > 0) {
        return core::ModuleAssemblyState::Degraded;
    }
    return core::ModuleAssemblyState::Ready;
}

} // namespace hola::diag
