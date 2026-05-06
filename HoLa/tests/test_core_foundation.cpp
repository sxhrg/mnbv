// tests/test_core_foundation.cpp
#include "test_framework.h"

#include "hola/core/semantic_version.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"

#include <unordered_set>

using namespace hola;

TEST(semantic_version_parse_and_compare) {
    auto parsed = SemanticVersion::parse("1.24.3");
    ASSERT_TRUE(parsed);
    ASSERT_EQ(parsed.value(), SemanticVersion(1, 24, 3));
    ASSERT_EQ(parsed.value().to_string(), std::string("1.24.3"));
    ASSERT_TRUE(SemanticVersion(0, 9, 9) < SemanticVersion(1, 0, 0));
    return true;
}

TEST(semantic_version_rejects_invalid_input) {
    auto parsed = SemanticVersion::parse("01.2.3");
    ASSERT_TRUE(!parsed);
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    return true;
}

TEST(status_and_result_basic) {
    Status status = Status::io_error("disk full", "project");
    ASSERT_TRUE(!status.ok());
    ASSERT_EQ(status.code(), StatusCode::IoError);
    ASSERT_EQ(status.to_string(), std::string("project: io_error: disk full"));

    Result<i32> ok_value = 42;
    ASSERT_TRUE(ok_value);
    ASSERT_EQ(ok_value.value(), 42);

    Result<i32> err_value = Status::invalid_argument("bad input", "parser");
    ASSERT_TRUE(!err_value);
    ASSERT_EQ(err_value.error().code(), StatusCode::InvalidArgument);

    Result<void> ok_void;
    ASSERT_TRUE(ok_void);
    return true;
}

TEST(stable_id_roundtrip_and_uniqueness) {
    auto id = StableId::generate();
    ASSERT_TRUE(!id.is_nil());

    auto text = id.to_string();
    auto parsed = StableId::parse(text);
    ASSERT_TRUE(parsed);
    ASSERT_EQ(parsed.value(), id);

    std::unordered_set<StableId, StableIdHash> ids;
    for (int i = 0; i < 256; ++i) {
        auto next = StableId::generate();
        ASSERT_TRUE(!next.is_nil());
        ids.insert(next);
    }
    ASSERT_EQ(ids.size(), static_cast<size_t>(256));
    return true;
}

TEST(stable_id_rejects_invalid_input) {
    auto parsed = StableId::parse("xyz");
    ASSERT_TRUE(!parsed);
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    return true;
}
