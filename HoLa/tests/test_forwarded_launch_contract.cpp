#include "test_framework.h"

#include "hola/app/forwarded_launch_contract.h"

namespace {

using hola::app::ForwardedLaunchContract;
using hola::app::ForwardedLaunchDecision;

ForwardedLaunchContract evaluate(bool requested_safe_mode,
                                 bool requested_headless,
                                 bool primary_safe_mode,
                                 bool primary_headless) {
    return hola::app::evaluate_forwarded_launch_contract(requested_safe_mode,
                                                         requested_headless,
                                                         primary_safe_mode,
                                                         primary_headless);
}

ForwardedLaunchDecision reject_no_project_activation_unavailable() {
    return hola::app::reject_forwarded_launch_no_project_activation_unavailable();
}

} // namespace

TEST(forwarded_launch_contract_safe_mode_mismatch) {
    const ForwardedLaunchContract contract = evaluate(true, false, false, false);
    ASSERT_TRUE(!contract.compatible);
    ASSERT_EQ(contract.compatibility, "incompatible:safe_mode_mismatch");
    ASSERT_EQ(contract.incompatible_detail,
              "forwarded launch rejected because the primary instance is running with different "
              "launch semantics (requested safe_mode=true, headless=false, primary "
              "safe_mode=false, headless=false); close the current instance and restart with "
              "safe_mode=true, headless=false");
    return true;
}

TEST(forwarded_launch_contract_headless_mismatch) {
    const ForwardedLaunchContract contract = evaluate(false, true, false, false);
    ASSERT_TRUE(!contract.compatible);
    ASSERT_EQ(contract.compatibility, "incompatible:headless_mismatch");
    ASSERT_EQ(contract.incompatible_detail,
              "forwarded launch rejected because the primary instance is running with different "
              "launch semantics (requested safe_mode=false, headless=true, primary "
              "safe_mode=false, headless=false); close the current instance and restart with "
              "safe_mode=false, headless=true");
    return true;
}

TEST(forwarded_launch_contract_double_mismatch) {
    const ForwardedLaunchContract contract = evaluate(true, true, false, false);
    ASSERT_TRUE(!contract.compatible);
    ASSERT_EQ(contract.compatibility,
              "incompatible:safe_mode_mismatch,headless_mismatch");
    ASSERT_EQ(contract.incompatible_detail,
              "forwarded launch rejected because the primary instance is running with different "
              "launch semantics (requested safe_mode=true, headless=true, primary "
              "safe_mode=false, headless=false); close the current instance and restart with "
              "safe_mode=true, headless=true");
    return true;
}

TEST(forwarded_launch_contract_compatible) {
    const ForwardedLaunchContract contract = evaluate(false, true, false, true);
    ASSERT_TRUE(contract.compatible);
    ASSERT_EQ(contract.compatibility, "compatible");
    ASSERT_EQ(contract.incompatible_detail, "");
    return true;
}

TEST(forwarded_launch_contract_no_project_activation_unavailable_rejected) {
    const ForwardedLaunchDecision decision = reject_no_project_activation_unavailable();
    ASSERT_TRUE(!decision.accepted);
    ASSERT_EQ(decision.status, "rejected:no_project_path_activation_unavailable");
    ASSERT_EQ(decision.action,
              "launch.forwarded.rejected_no_project_path_activation_unavailable");
    ASSERT_EQ(decision.detail,
              "forwarded launch rejected because no project path was requested and foreground "
              "activation is unavailable in the current application shell");
    return true;
}
