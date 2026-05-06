// hola/workflow/event_bus.h - 事件订阅与自动触发
// 单例事件总线，支持优先级排序、订阅/退订/触发
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/workflow/script_bridge.h"

#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace hola::workflow {

// ---- 事件优先级 ----
enum class EventPriority : i32 {
    Low,
    Normal,
    High,
    Critical,
};

// ---- 事件处理器 ----
using EventHandler = std::function<void(std::string_view event_name, const ScriptValue& data)>;

// ---- 订阅 ----
struct Subscription {
    u64 id;
    std::string event_name;
    EventPriority priority;
    EventHandler handler;
};

// ---- 事件总线（单例，mutex 线程安全） ----
class EventBus {
public:
    static EventBus& instance();

    u64 subscribe(std::string_view event, EventHandler handler,
                  EventPriority priority = EventPriority::Normal);
    Status unsubscribe(u64 id);
    void emit(std::string_view event, ScriptValue data = {});
    bool has_subscribers(std::string_view event) const;
    i32 subscriber_count(std::string_view event) const;
    void clear();

    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

private:
    EventBus() = default;

    mutable std::mutex mutex_;
    std::vector<Subscription> subscriptions_;
    u64 next_id_ = 1;
};

} // namespace hola::workflow
