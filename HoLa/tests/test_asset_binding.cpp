// tests/test_asset_binding.cpp - bind/unbind/resolve、get_bindings_for/get_references_to
#include "test_framework.h"
#include "hola/expr/asset_binding.h"

using namespace hola;
using namespace hola::expr;

static StableId make_id(u64 h, u64 l) { return StableId(h, l); }

TEST(AssetBinding_BindAndResolve) {
    BindingManager mgr;

    AssetBinding b;
    b.source_id = make_id(1, 1);
    b.target_id = make_id(2, 2);
    b.property_name = "opacity";
    b.type = BindingType::Direct;

    auto st = mgr.bind(b);
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(mgr.count(), 1);

    ASSERT_TRUE(mgr.is_bound(make_id(2, 2), "opacity"));
    ASSERT_TRUE(!mgr.is_bound(make_id(2, 2), "color"));

    auto res = mgr.resolve(make_id(2, 2), "opacity");
    ASSERT_TRUE(res.ok());
    ASSERT_TRUE(res.value() == make_id(1, 1));
    return true;
}

TEST(AssetBinding_Unbind) {
    BindingManager mgr;

    AssetBinding b;
    b.source_id = make_id(1, 1);
    b.target_id = make_id(2, 2);
    b.property_name = "scale";
    b.type = BindingType::Reference;
    mgr.bind(b);

    ASSERT_TRUE(mgr.is_bound(make_id(2, 2), "scale"));

    auto st = mgr.unbind(make_id(1, 1), make_id(2, 2), "scale");
    ASSERT_TRUE(st.ok());
    ASSERT_EQ(mgr.count(), 0);
    ASSERT_TRUE(!mgr.is_bound(make_id(2, 2), "scale"));
    return true;
}

TEST(AssetBinding_UnbindNotFound) {
    BindingManager mgr;
    auto st = mgr.unbind(make_id(1, 1), make_id(2, 2), "missing");
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::NotFound);
    return true;
}

TEST(AssetBinding_DuplicateReject) {
    BindingManager mgr;

    AssetBinding b;
    b.source_id = make_id(1, 1);
    b.target_id = make_id(2, 2);
    b.property_name = "color";
    b.type = BindingType::Direct;
    ASSERT_TRUE(mgr.bind(b).ok());

    // Same target + property, different source
    AssetBinding b2;
    b2.source_id = make_id(3, 3);
    b2.target_id = make_id(2, 2);
    b2.property_name = "color";
    b2.type = BindingType::Direct;
    auto st = mgr.bind(b2);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::AlreadyExists);
    return true;
}

TEST(AssetBinding_NilIdReject) {
    BindingManager mgr;

    AssetBinding b;
    b.source_id = StableId(); // nil
    b.target_id = make_id(2, 2);
    b.property_name = "x";
    auto st = mgr.bind(b);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(AssetBinding_EmptyPropertyReject) {
    BindingManager mgr;

    AssetBinding b;
    b.source_id = make_id(1, 1);
    b.target_id = make_id(2, 2);
    b.property_name = "";
    auto st = mgr.bind(b);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(AssetBinding_GetBindingsFor) {
    BindingManager mgr;

    StableId target = make_id(10, 10);

    AssetBinding b1;
    b1.source_id = make_id(1, 1);
    b1.target_id = target;
    b1.property_name = "opacity";
    b1.type = BindingType::Direct;
    mgr.bind(b1);

    AssetBinding b2;
    b2.source_id = make_id(2, 2);
    b2.target_id = target;
    b2.property_name = "scale";
    b2.type = BindingType::Reference;
    mgr.bind(b2);

    AssetBinding b3;
    b3.source_id = make_id(3, 3);
    b3.target_id = make_id(99, 99);
    b3.property_name = "other";
    b3.type = BindingType::Direct;
    mgr.bind(b3);

    auto bindings = mgr.get_bindings_for(target);
    ASSERT_EQ(static_cast<i32>(bindings.size()), 2);
    return true;
}

TEST(AssetBinding_GetReferencesTo) {
    BindingManager mgr;

    StableId source = make_id(5, 5);

    AssetBinding b1;
    b1.source_id = source;
    b1.target_id = make_id(10, 10);
    b1.property_name = "a";
    b1.type = BindingType::Direct;
    mgr.bind(b1);

    AssetBinding b2;
    b2.source_id = source;
    b2.target_id = make_id(20, 20);
    b2.property_name = "b";
    b2.type = BindingType::Expression;
    b2.expression = "source.value * 2";
    mgr.bind(b2);

    AssetBinding b3;
    b3.source_id = make_id(99, 99);
    b3.target_id = make_id(30, 30);
    b3.property_name = "c";
    b3.type = BindingType::Direct;
    mgr.bind(b3);

    auto refs = mgr.get_references_to(source);
    ASSERT_EQ(static_cast<i32>(refs.size()), 2);
    return true;
}

TEST(AssetBinding_ResolveNotFound) {
    BindingManager mgr;
    auto res = mgr.resolve(make_id(1, 1), "missing");
    ASSERT_TRUE(!res.ok());
    ASSERT_EQ(res.error().code(), StatusCode::NotFound);
    return true;
}

TEST(AssetBinding_ExpressionBinding) {
    BindingManager mgr;

    AssetBinding b;
    b.source_id = make_id(1, 1);
    b.target_id = make_id(2, 2);
    b.property_name = "position";
    b.type = BindingType::Expression;
    b.expression = "source.x + 10";
    ASSERT_TRUE(mgr.bind(b).ok());

    auto bindings = mgr.get_bindings_for(make_id(2, 2));
    ASSERT_EQ(static_cast<i32>(bindings.size()), 1);
    ASSERT_EQ(bindings[0]->type, BindingType::Expression);
    ASSERT_EQ(bindings[0]->expression, "source.x + 10");
    return true;
}

TEST(AssetBinding_ClearAll) {
    BindingManager mgr;

    AssetBinding b1;
    b1.source_id = make_id(1, 1);
    b1.target_id = make_id(2, 2);
    b1.property_name = "a";
    mgr.bind(b1);

    AssetBinding b2;
    b2.source_id = make_id(3, 3);
    b2.target_id = make_id(4, 4);
    b2.property_name = "b";
    mgr.bind(b2);

    ASSERT_EQ(mgr.count(), 2);
    mgr.clear();
    ASSERT_EQ(mgr.count(), 0);
    return true;
}
