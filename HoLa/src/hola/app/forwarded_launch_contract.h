#pragma once

#include <string>

namespace hola::app {

struct ForwardedLaunchContract {
    bool compatible = false;
    std::string compatibility;
    std::string incompatible_detail;
};

struct ForwardedLaunchDecision {
    bool accepted = false;
    std::string status;
    std::string action;
    std::string detail;
};

ForwardedLaunchContract evaluate_forwarded_launch_contract(bool requested_safe_mode,
                                                          bool requested_headless,
                                                          bool primary_safe_mode,
                                                          bool primary_headless);

ForwardedLaunchDecision reject_forwarded_launch_incompatible_semantics(
    const ForwardedLaunchContract& contract);

ForwardedLaunchDecision accept_forwarded_launch_foreground_activation_requested();

ForwardedLaunchDecision reject_forwarded_launch_no_project_activation_unavailable();

} // namespace hola::app
