#include "hola/app/forwarded_launch_contract.h"

#include <cstddef>
#include <string>
#include <vector>

namespace hola::app {

namespace {

std::string bool_text(bool value) {
    return value ? "true" : "false";
}

std::string forwarded_launch_semantics_text(bool safe_mode, bool headless) {
    return "safe_mode=" + bool_text(safe_mode) + ", headless=" + bool_text(headless);
}

std::string forwarded_launch_compatibility_text(bool requested_safe_mode,
                                                bool requested_headless,
                                                bool primary_safe_mode,
                                                bool primary_headless) {
    std::vector<std::string> mismatches;
    if (requested_safe_mode != primary_safe_mode) {
        mismatches.emplace_back("safe_mode_mismatch");
    }
    if (requested_headless != primary_headless) {
        mismatches.emplace_back("headless_mismatch");
    }
    if (mismatches.empty()) {
        return "compatible";
    }

    std::string compatibility = "incompatible:";
    for (std::size_t index = 0; index < mismatches.size(); ++index) {
        if (index > 0) {
            compatibility += ",";
        }
        compatibility += mismatches[index];
    }
    return compatibility;
}

std::string incompatible_forwarded_launch_detail(bool requested_safe_mode,
                                                 bool requested_headless,
                                                 bool primary_safe_mode,
                                                 bool primary_headless) {
    std::string detail =
        "forwarded launch rejected because the primary instance is running with different launch "
        "semantics (requested ";
    detail += forwarded_launch_semantics_text(requested_safe_mode, requested_headless);
    detail += ", primary ";
    detail += forwarded_launch_semantics_text(primary_safe_mode, primary_headless);
    detail += "); close the current instance and restart with ";
    detail += forwarded_launch_semantics_text(requested_safe_mode, requested_headless);
    return detail;
}

} // namespace

ForwardedLaunchContract evaluate_forwarded_launch_contract(bool requested_safe_mode,
                                                          bool requested_headless,
                                                          bool primary_safe_mode,
                                                          bool primary_headless) {
    ForwardedLaunchContract contract;
    contract.compatibility = forwarded_launch_compatibility_text(requested_safe_mode,
                                                                 requested_headless,
                                                                 primary_safe_mode,
                                                                 primary_headless);
    contract.compatible = contract.compatibility == "compatible";
    if (!contract.compatible) {
        contract.incompatible_detail =
            incompatible_forwarded_launch_detail(requested_safe_mode,
                                                 requested_headless,
                                                 primary_safe_mode,
                                                 primary_headless);
    }
    return contract;
}

ForwardedLaunchDecision reject_forwarded_launch_incompatible_semantics(
    const ForwardedLaunchContract& contract) {
    ForwardedLaunchDecision decision;
    decision.accepted = false;
    decision.status = "rejected:incompatible_launch_semantics";
    decision.action = "launch.forwarded.rejected_incompatible_semantics";
    decision.detail = contract.incompatible_detail;
    return decision;
}

ForwardedLaunchDecision accept_forwarded_launch_foreground_activation_requested() {
    ForwardedLaunchDecision decision;
    decision.accepted = true;
    decision.status = "accepted:foreground_activation_queued";
    decision.action = "launch.forwarded.queued_foreground_activation";
    decision.detail =
        "forwarded launch queued foreground activation for the primary instance";
    return decision;
}

ForwardedLaunchDecision reject_forwarded_launch_no_project_activation_unavailable() {
    ForwardedLaunchDecision decision;
    decision.accepted = false;
    decision.status = "rejected:no_project_path_activation_unavailable";
    decision.action = "launch.forwarded.rejected_no_project_path_activation_unavailable";
    decision.detail =
        "forwarded launch rejected because no project path was requested and foreground "
        "activation is unavailable in the current application shell";
    return decision;
}

} // namespace hola::app
