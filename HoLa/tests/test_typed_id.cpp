// tests/test_typed_id.cpp
#include "test_framework.h"

#include "hola/core/typed_id.h"
#include "hola/core/object_registry.h"

#include <unordered_set>
#include <unordered_map>
#include <string>

using namespace hola;

// --- TypedId tests ---

TEST(typed_id_generation_unique) {
    auto a = NodeId::generate();
    auto b = NodeId::generate();
    ASSERT_TRUE(!a.is_nil());
    ASSERT_TRUE(!b.is_nil());
    ASSERT_TRUE(!(a == b));
    return true;
}

TEST(typed_id_type_safety_coexist) {
    // NodeId and ClipId are distinct types that can coexist
    auto node = NodeId::generate();
    auto clip = ClipId::generate();
    ASSERT_TRUE(!node.is_nil());
    ASSERT_TRUE(!clip.is_nil());
    // They wrap different tags - cannot be compared at compile time,
    // but we verify they independently function
    ASSERT_EQ(node.raw().is_nil(), false);
    ASSERT_EQ(clip.raw().is_nil(), false);
    return true;
}

TEST(typed_id_parse_roundtrip) {
    auto id = TrackId::generate();
    auto text = id.to_string();
    auto parsed = TrackId::parse(text);
    ASSERT_TRUE(parsed);
    ASSERT_EQ(parsed.value(), id);
    return true;
}

TEST(typed_id_comparison_operators) {
    auto a = NodeId::generate();
    auto b = NodeId::generate();
    // Equality with self
    ASSERT_TRUE(a == a);
    ASSERT_TRUE(b == b);
    // Two different IDs should not be equal
    ASSERT_TRUE(!(a == b));
    // Ordering: one must be less than the other
    ASSERT_TRUE((a < b) || (b < a));
    return true;
}

TEST(typed_id_hash_in_containers) {
    std::unordered_set<NodeId> set;
    for (int i = 0; i < 100; ++i) {
        set.insert(NodeId::generate());
    }
    ASSERT_EQ(set.size(), static_cast<size_t>(100));

    std::unordered_map<ClipId, std::string> map;
    auto cid = ClipId::generate();
    map[cid] = "hello";
    ASSERT_EQ(map[cid], std::string("hello"));
    return true;
}

// --- ObjectRegistry tests ---

namespace {
struct DummyObject {
    int value = 0;
    explicit DummyObject(int v) : value(v) {}
};

struct OtherObject {
    std::string name;
    explicit OtherObject(std::string n) : name(std::move(n)) {}
};
} // namespace

TEST(object_registry_register_and_find) {
    auto& reg = ObjectRegistry::instance();
    reg.clear();

    auto id = StableId::generate();
    auto obj = std::make_shared<DummyObject>(42);
    reg.register_object(id, obj);

    auto found = reg.find<DummyObject>(id);
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->value, 42);
    return true;
}

TEST(object_registry_find_wrong_type_returns_nullptr) {
    auto& reg = ObjectRegistry::instance();
    reg.clear();

    auto id = StableId::generate();
    auto obj = std::make_shared<DummyObject>(10);
    reg.register_object(id, obj);

    auto found = reg.find<OtherObject>(id);
    ASSERT_TRUE(found == nullptr);
    return true;
}

TEST(object_registry_unregister) {
    auto& reg = ObjectRegistry::instance();
    reg.clear();

    auto id = StableId::generate();
    auto obj = std::make_shared<DummyObject>(7);
    reg.register_object(id, obj);
    ASSERT_TRUE(reg.find<DummyObject>(id) != nullptr);

    reg.unregister(id);
    ASSERT_TRUE(reg.find<DummyObject>(id) == nullptr);
    return true;
}

TEST(object_registry_gc_removes_sole_references) {
    auto& reg = ObjectRegistry::instance();
    reg.clear();

    auto id1 = StableId::generate();
    auto id2 = StableId::generate();

    {
        auto obj1 = std::make_shared<DummyObject>(1);
        reg.register_object(id1, obj1);
        // obj1 goes out of scope after this block but shared_ptr in registry keeps it alive
    }
    // id1 entry: only registry holds it -> use_count == 1

    auto obj2 = std::make_shared<DummyObject>(2);
    reg.register_object(id2, obj2);
    // id2 entry: registry + obj2 local -> use_count == 2

    ASSERT_EQ(reg.size(), static_cast<size_t>(2));

    size_t removed = reg.gc();
    ASSERT_EQ(removed, static_cast<size_t>(1));
    ASSERT_EQ(reg.size(), static_cast<size_t>(1));

    // id1 should be gone, id2 should remain
    ASSERT_TRUE(reg.find<DummyObject>(id1) == nullptr);
    ASSERT_TRUE(reg.find<DummyObject>(id2) != nullptr);
    return true;
}

TEST(object_registry_contains_size_clear) {
    auto& reg = ObjectRegistry::instance();
    reg.clear();
    ASSERT_EQ(reg.size(), static_cast<size_t>(0));

    auto id1 = StableId::generate();
    auto id2 = StableId::generate();
    auto obj1 = std::make_shared<DummyObject>(1);
    auto obj2 = std::make_shared<OtherObject>("test");

    reg.register_object(id1, obj1);
    reg.register_object(id2, obj2);

    ASSERT_TRUE(reg.contains(id1));
    ASSERT_TRUE(reg.contains(id2));
    ASSERT_TRUE(!reg.contains(StableId::generate()));
    ASSERT_EQ(reg.size(), static_cast<size_t>(2));

    reg.clear();
    ASSERT_EQ(reg.size(), static_cast<size_t>(0));
    ASSERT_TRUE(!reg.contains(id1));
    return true;
}
