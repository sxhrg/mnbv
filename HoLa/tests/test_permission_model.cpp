// tests/test_permission_model.cpp - Tests for hola::security::PermissionManager
#include "test_framework.h"
#include "hola/security/permission_model.h"
#include <cstring>

using namespace hola;
using namespace hola::security;

// ============================================================================
// PermLevel name tests
// ============================================================================

TEST(perm_level_names) {
    ASSERT_EQ(std::strcmp(perm_level_name(PermLevel::None), "None"), 0);
    ASSERT_EQ(std::strcmp(perm_level_name(PermLevel::Read), "Read"), 0);
    ASSERT_EQ(std::strcmp(perm_level_name(PermLevel::Write), "Write"), 0);
    ASSERT_EQ(std::strcmp(perm_level_name(PermLevel::Execute), "Execute"), 0);
    ASSERT_EQ(std::strcmp(perm_level_name(PermLevel::Admin), "Admin"), 0);
    return true;
}

// ============================================================================
// Grant / Revoke / Check
// ============================================================================

TEST(perm_grant_and_check) {
    PermissionManager mgr;
    auto s = mgr.grant("alice", "/project/data", PermLevel::Write);
    ASSERT_TRUE(s.ok());

    ASSERT_TRUE(mgr.check("alice", "/project/data", PermLevel::Read));
    ASSERT_TRUE(mgr.check("alice", "/project/data", PermLevel::Write));
    ASSERT_TRUE(!mgr.check("alice", "/project/data", PermLevel::Execute));
    ASSERT_TRUE(!mgr.check("alice", "/project/data", PermLevel::Admin));
    return true;
}

TEST(perm_grant_none_rejected) {
    PermissionManager mgr;
    auto s = mgr.grant("bob", "/res", PermLevel::None);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(perm_grant_empty_subject_rejected) {
    PermissionManager mgr;
    auto s = mgr.grant("", "/res", PermLevel::Read);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(perm_grant_empty_resource_rejected) {
    PermissionManager mgr;
    auto s = mgr.grant("alice", "", PermLevel::Read);
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(perm_revoke_existing) {
    PermissionManager mgr;
    mgr.grant("alice", "/data", PermLevel::Admin);
    ASSERT_EQ(mgr.count(), 1);

    auto s = mgr.revoke("alice", "/data");
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(mgr.count(), 0);
    ASSERT_TRUE(!mgr.check("alice", "/data", PermLevel::Read));
    return true;
}

TEST(perm_revoke_nonexistent) {
    PermissionManager mgr;
    auto s = mgr.revoke("nobody", "/nothing");
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::NotFound);
    return true;
}

TEST(perm_check_unknown_subject) {
    PermissionManager mgr;
    mgr.grant("alice", "/data", PermLevel::Read);
    ASSERT_TRUE(!mgr.check("bob", "/data", PermLevel::Read));
    return true;
}

TEST(perm_check_unknown_resource) {
    PermissionManager mgr;
    mgr.grant("alice", "/data", PermLevel::Read);
    ASSERT_TRUE(!mgr.check("alice", "/other", PermLevel::Read));
    return true;
}

// ============================================================================
// Level comparison (hierarchical)
// ============================================================================

TEST(perm_level_hierarchy) {
    PermissionManager mgr;
    mgr.grant("admin_user", "/sys", PermLevel::Admin);

    // Admin >= all levels
    ASSERT_TRUE(mgr.check("admin_user", "/sys", PermLevel::Read));
    ASSERT_TRUE(mgr.check("admin_user", "/sys", PermLevel::Write));
    ASSERT_TRUE(mgr.check("admin_user", "/sys", PermLevel::Execute));
    ASSERT_TRUE(mgr.check("admin_user", "/sys", PermLevel::Admin));
    return true;
}

TEST(perm_get_level) {
    PermissionManager mgr;
    mgr.grant("alice", "/a", PermLevel::Execute);
    ASSERT_EQ(mgr.get_level("alice", "/a"), PermLevel::Execute);
    ASSERT_EQ(mgr.get_level("alice", "/b"), PermLevel::None);
    ASSERT_EQ(mgr.get_level("bob", "/a"), PermLevel::None);
    return true;
}

TEST(perm_grant_overwrite) {
    PermissionManager mgr;
    mgr.grant("alice", "/data", PermLevel::Read);
    ASSERT_EQ(mgr.get_level("alice", "/data"), PermLevel::Read);

    mgr.grant("alice", "/data", PermLevel::Admin);
    ASSERT_EQ(mgr.get_level("alice", "/data"), PermLevel::Admin);
    ASSERT_EQ(mgr.count(), 1);
    return true;
}

// ============================================================================
// List queries
// ============================================================================

TEST(perm_list_for_subject) {
    PermissionManager mgr;
    mgr.grant("alice", "/a", PermLevel::Read);
    mgr.grant("alice", "/b", PermLevel::Write);
    mgr.grant("bob", "/a", PermLevel::Admin);

    auto alice_perms = mgr.list_for_subject("alice");
    ASSERT_EQ(static_cast<i32>(alice_perms.size()), 2);
    for (auto& e : alice_perms) {
        ASSERT_EQ(e.subject, "alice");
    }

    auto bob_perms = mgr.list_for_subject("bob");
    ASSERT_EQ(static_cast<i32>(bob_perms.size()), 1);
    ASSERT_EQ(bob_perms[0].resource, "/a");
    ASSERT_EQ(bob_perms[0].level, PermLevel::Admin);
    return true;
}

TEST(perm_list_for_resource) {
    PermissionManager mgr;
    mgr.grant("alice", "/shared", PermLevel::Read);
    mgr.grant("bob", "/shared", PermLevel::Write);
    mgr.grant("alice", "/private", PermLevel::Admin);

    auto shared = mgr.list_for_resource("/shared");
    ASSERT_EQ(static_cast<i32>(shared.size()), 2);

    auto priv = mgr.list_for_resource("/private");
    ASSERT_EQ(static_cast<i32>(priv.size()), 1);

    auto empty = mgr.list_for_resource("/nonexistent");
    ASSERT_EQ(static_cast<i32>(empty.size()), 0);
    return true;
}

// ============================================================================
// Count / Clear
// ============================================================================

TEST(perm_count_and_clear) {
    PermissionManager mgr;
    ASSERT_EQ(mgr.count(), 0);

    mgr.grant("a", "/1", PermLevel::Read);
    mgr.grant("b", "/2", PermLevel::Write);
    mgr.grant("c", "/3", PermLevel::Execute);
    ASSERT_EQ(mgr.count(), 3);

    mgr.clear();
    ASSERT_EQ(mgr.count(), 0);
    ASSERT_TRUE(!mgr.check("a", "/1", PermLevel::Read));
    return true;
}
