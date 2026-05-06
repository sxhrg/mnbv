// tests/test_offline_policy.cpp - Tests for hola::security::OfflinePolicyManager
#include "test_framework.h"
#include "hola/security/offline_policy.h"
#include <cstring>

using namespace hola;
using namespace hola::security;

// ============================================================================
// OfflineCapability name strings
// ============================================================================

TEST(offline_capability_names) {
    ASSERT_EQ(std::strcmp(offline_capability_name(OfflineCapability::Full), "Full"), 0);
    ASSERT_EQ(std::strcmp(offline_capability_name(OfflineCapability::ReadOnly), "ReadOnly"), 0);
    ASSERT_EQ(std::strcmp(offline_capability_name(OfflineCapability::Disabled), "Disabled"), 0);
    return true;
}

// ============================================================================
// set_policy / get_policy
// ============================================================================

TEST(offline_set_and_get) {
    OfflinePolicyManager mgr;
    OfflinePolicy p;
    p.feature_name = "editor";
    p.capability = OfflineCapability::Full;
    p.max_offline_days = 30;
    p.requires_sync_on_reconnect = true;

    auto s = mgr.set_policy(p);
    ASSERT_TRUE(s.ok());

    auto* got = mgr.get_policy("editor");
    ASSERT_TRUE(got != nullptr);
    ASSERT_EQ(got->feature_name, "editor");
    ASSERT_EQ(got->capability, OfflineCapability::Full);
    ASSERT_EQ(got->max_offline_days, 30);
    ASSERT_TRUE(got->requires_sync_on_reconnect);
    return true;
}

TEST(offline_get_nonexistent) {
    OfflinePolicyManager mgr;
    auto* got = mgr.get_policy("nothing");
    ASSERT_TRUE(got == nullptr);
    return true;
}

TEST(offline_set_empty_name_rejected) {
    OfflinePolicyManager mgr;
    OfflinePolicy p;
    p.feature_name = "";
    auto s = mgr.set_policy(p);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(offline_set_negative_days_rejected) {
    OfflinePolicyManager mgr;
    OfflinePolicy p;
    p.feature_name = "feat";
    p.max_offline_days = -1;
    auto s = mgr.set_policy(p);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(offline_set_overwrite) {
    OfflinePolicyManager mgr;
    OfflinePolicy p1;
    p1.feature_name = "render";
    p1.capability = OfflineCapability::Full;
    p1.max_offline_days = 10;
    mgr.set_policy(p1);

    OfflinePolicy p2;
    p2.feature_name = "render";
    p2.capability = OfflineCapability::ReadOnly;
    p2.max_offline_days = 5;
    mgr.set_policy(p2);

    ASSERT_EQ(mgr.count(), 1);
    auto* got = mgr.get_policy("render");
    ASSERT_TRUE(got != nullptr);
    ASSERT_EQ(got->capability, OfflineCapability::ReadOnly);
    ASSERT_EQ(got->max_offline_days, 5);
    return true;
}

// ============================================================================
// check_access
// ============================================================================

TEST(offline_check_access_online_always_full) {
    OfflinePolicyManager mgr;
    // Default is online
    ASSERT_TRUE(mgr.is_online());

    OfflinePolicy p;
    p.feature_name = "export";
    p.capability = OfflineCapability::Disabled;
    mgr.set_policy(p);

    // Even Disabled policy returns Full when online
    ASSERT_EQ(mgr.check_access("export", 0), OfflineCapability::Full);
    ASSERT_EQ(mgr.check_access("export", 999), OfflineCapability::Full);
    return true;
}

TEST(offline_check_access_offline_basic) {
    OfflinePolicyManager mgr;
    mgr.set_online(false);

    OfflinePolicy p;
    p.feature_name = "editor";
    p.capability = OfflineCapability::Full;
    p.max_offline_days = 0; // unlimited
    mgr.set_policy(p);

    ASSERT_EQ(mgr.check_access("editor", 0), OfflineCapability::Full);
    ASSERT_EQ(mgr.check_access("editor", 365), OfflineCapability::Full);
    return true;
}

TEST(offline_check_access_offline_readonly) {
    OfflinePolicyManager mgr;
    mgr.set_online(false);

    OfflinePolicy p;
    p.feature_name = "viewer";
    p.capability = OfflineCapability::ReadOnly;
    p.max_offline_days = 7;
    mgr.set_policy(p);

    ASSERT_EQ(mgr.check_access("viewer", 3), OfflineCapability::ReadOnly);
    ASSERT_EQ(mgr.check_access("viewer", 7), OfflineCapability::ReadOnly);
    // Expired
    ASSERT_EQ(mgr.check_access("viewer", 8), OfflineCapability::Disabled);
    return true;
}

TEST(offline_check_access_offline_disabled) {
    OfflinePolicyManager mgr;
    mgr.set_online(false);

    OfflinePolicy p;
    p.feature_name = "cloud_sync";
    p.capability = OfflineCapability::Disabled;
    mgr.set_policy(p);

    ASSERT_EQ(mgr.check_access("cloud_sync", 0), OfflineCapability::Disabled);
    return true;
}

TEST(offline_check_access_unknown_feature) {
    OfflinePolicyManager mgr;
    mgr.set_online(false);
    // No policy set for "unknown"
    ASSERT_EQ(mgr.check_access("unknown", 0), OfflineCapability::Disabled);
    return true;
}

TEST(offline_check_access_expiration_boundary) {
    OfflinePolicyManager mgr;
    mgr.set_online(false);

    OfflinePolicy p;
    p.feature_name = "render";
    p.capability = OfflineCapability::Full;
    p.max_offline_days = 30;
    mgr.set_policy(p);

    ASSERT_EQ(mgr.check_access("render", 29), OfflineCapability::Full);
    ASSERT_EQ(mgr.check_access("render", 30), OfflineCapability::Full);
    ASSERT_EQ(mgr.check_access("render", 31), OfflineCapability::Disabled);
    return true;
}

// ============================================================================
// Online / Offline toggle
// ============================================================================

TEST(offline_online_toggle) {
    OfflinePolicyManager mgr;
    ASSERT_TRUE(mgr.is_online());

    mgr.set_online(false);
    ASSERT_TRUE(!mgr.is_online());

    mgr.set_online(true);
    ASSERT_TRUE(mgr.is_online());
    return true;
}

TEST(offline_toggle_affects_check) {
    OfflinePolicyManager mgr;

    OfflinePolicy p;
    p.feature_name = "feat";
    p.capability = OfflineCapability::ReadOnly;
    p.max_offline_days = 1;
    mgr.set_policy(p);

    // Online: Full
    ASSERT_EQ(mgr.check_access("feat", 100), OfflineCapability::Full);

    // Go offline: expired
    mgr.set_online(false);
    ASSERT_EQ(mgr.check_access("feat", 100), OfflineCapability::Disabled);

    // Back online: Full again
    mgr.set_online(true);
    ASSERT_EQ(mgr.check_access("feat", 100), OfflineCapability::Full);
    return true;
}

// ============================================================================
// Enumerate / Count / Clear
// ============================================================================

TEST(offline_enumerate) {
    OfflinePolicyManager mgr;

    OfflinePolicy p1; p1.feature_name = "a"; p1.capability = OfflineCapability::Full;
    OfflinePolicy p2; p2.feature_name = "b"; p2.capability = OfflineCapability::ReadOnly;
    OfflinePolicy p3; p3.feature_name = "c"; p3.capability = OfflineCapability::Disabled;
    mgr.set_policy(p1);
    mgr.set_policy(p2);
    mgr.set_policy(p3);

    auto list = mgr.enumerate();
    ASSERT_EQ(static_cast<i32>(list.size()), 3);
    // All pointers should be non-null
    for (auto* ptr : list) {
        ASSERT_TRUE(ptr != nullptr);
    }
    return true;
}

TEST(offline_count_and_clear) {
    OfflinePolicyManager mgr;
    ASSERT_EQ(mgr.count(), 0);

    OfflinePolicy p1; p1.feature_name = "x";
    OfflinePolicy p2; p2.feature_name = "y";
    mgr.set_policy(p1);
    mgr.set_policy(p2);
    ASSERT_EQ(mgr.count(), 2);

    mgr.clear();
    ASSERT_EQ(mgr.count(), 0);
    ASSERT_TRUE(mgr.get_policy("x") == nullptr);
    ASSERT_TRUE(mgr.get_policy("y") == nullptr);
    return true;
}
