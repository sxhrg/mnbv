// test_event_bus.cpp - EventBus 单元测试
#include "test_framework.h"
#include "hola/workflow/event_bus.h"

using namespace hola;
using namespace hola::workflow;

TEST(EventBus_subscribe_and_emit) {
    auto& bus = EventBus::instance();
    bus.clear();

    int count = 0;
    bus.subscribe("test_event", [&](std::string_view name, const ScriptValue& data) {
        (void)name;
        (void)data;
        ++count;
    });

    bus.emit("test_event");
    ASSERT_EQ(count, 1);

    bus.emit("test_event");
    ASSERT_EQ(count, 2);

    // 不匹配的事件不触发
    bus.emit("other_event");
    ASSERT_EQ(count, 2);
    return true;
}

TEST(EventBus_emit_with_data) {
    auto& bus = EventBus::instance();
    bus.clear();

    i64 received = 0;
    bus.subscribe("data_event", [&](std::string_view, const ScriptValue& data) {
        received = std::get<i64>(data);
    });

    bus.emit("data_event", ScriptValue{i64(42)});
    ASSERT_EQ(received, i64(42));
    return true;
}

TEST(EventBus_unsubscribe) {
    auto& bus = EventBus::instance();
    bus.clear();

    int count = 0;
    u64 id = bus.subscribe("evt", [&](std::string_view, const ScriptValue&) {
        ++count;
    });

    bus.emit("evt");
    ASSERT_EQ(count, 1);

    auto st = bus.unsubscribe(id);
    ASSERT_TRUE(st.ok());

    bus.emit("evt");
    ASSERT_EQ(count, 1);  // 不再触发
    return true;
}

TEST(EventBus_unsubscribe_not_found) {
    auto& bus = EventBus::instance();
    bus.clear();

    auto st = bus.unsubscribe(99999);
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::NotFound);
    return true;
}

TEST(EventBus_priority_order) {
    auto& bus = EventBus::instance();
    bus.clear();

    std::vector<std::string> order;

    bus.subscribe("prio", [&](std::string_view, const ScriptValue&) {
        order.push_back("low");
    }, EventPriority::Low);

    bus.subscribe("prio", [&](std::string_view, const ScriptValue&) {
        order.push_back("critical");
    }, EventPriority::Critical);

    bus.subscribe("prio", [&](std::string_view, const ScriptValue&) {
        order.push_back("normal");
    }, EventPriority::Normal);

    bus.subscribe("prio", [&](std::string_view, const ScriptValue&) {
        order.push_back("high");
    }, EventPriority::High);

    bus.emit("prio");

    ASSERT_EQ(static_cast<i32>(order.size()), 4);
    ASSERT_EQ(order[0], std::string("critical"));
    ASSERT_EQ(order[1], std::string("high"));
    ASSERT_EQ(order[2], std::string("normal"));
    ASSERT_EQ(order[3], std::string("low"));
    return true;
}

TEST(EventBus_has_subscribers) {
    auto& bus = EventBus::instance();
    bus.clear();

    ASSERT_TRUE(!bus.has_subscribers("x"));

    bus.subscribe("x", [](std::string_view, const ScriptValue&) {});
    ASSERT_TRUE(bus.has_subscribers("x"));
    ASSERT_TRUE(!bus.has_subscribers("y"));
    return true;
}

TEST(EventBus_subscriber_count) {
    auto& bus = EventBus::instance();
    bus.clear();

    ASSERT_EQ(bus.subscriber_count("ch"), 0);

    bus.subscribe("ch", [](std::string_view, const ScriptValue&) {});
    bus.subscribe("ch", [](std::string_view, const ScriptValue&) {});
    bus.subscribe("other", [](std::string_view, const ScriptValue&) {});

    ASSERT_EQ(bus.subscriber_count("ch"), 2);
    ASSERT_EQ(bus.subscriber_count("other"), 1);
    return true;
}

TEST(EventBus_multiple_events) {
    auto& bus = EventBus::instance();
    bus.clear();

    int a_count = 0, b_count = 0;

    bus.subscribe("event_a", [&](std::string_view, const ScriptValue&) { ++a_count; });
    bus.subscribe("event_b", [&](std::string_view, const ScriptValue&) { ++b_count; });

    bus.emit("event_a");
    bus.emit("event_a");
    bus.emit("event_b");

    ASSERT_EQ(a_count, 2);
    ASSERT_EQ(b_count, 1);
    return true;
}

TEST(EventBus_clear) {
    auto& bus = EventBus::instance();
    bus.clear();

    bus.subscribe("e1", [](std::string_view, const ScriptValue&) {});
    bus.subscribe("e2", [](std::string_view, const ScriptValue&) {});

    ASSERT_TRUE(bus.has_subscribers("e1"));
    bus.clear();
    ASSERT_TRUE(!bus.has_subscribers("e1"));
    ASSERT_TRUE(!bus.has_subscribers("e2"));
    ASSERT_EQ(bus.subscriber_count("e1"), 0);
    return true;
}

TEST(EventBus_emit_no_subscribers) {
    auto& bus = EventBus::instance();
    bus.clear();

    // 无订阅者时 emit 不崩溃
    bus.emit("nobody_listens", ScriptValue{std::string("hello")});
    ASSERT_TRUE(!bus.has_subscribers("nobody_listens"));
    return true;
}

TEST(EventBus_handler_receives_event_name) {
    auto& bus = EventBus::instance();
    bus.clear();

    std::string captured_name;
    bus.subscribe("named_event", [&](std::string_view name, const ScriptValue&) {
        captured_name = std::string(name);
    });

    bus.emit("named_event");
    ASSERT_EQ(captured_name, std::string("named_event"));
    return true;
}
