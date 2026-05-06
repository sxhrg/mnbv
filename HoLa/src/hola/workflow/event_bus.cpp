// hola/workflow/event_bus.cpp - 事件总线实现
#include "hola/workflow/event_bus.h"

#include <algorithm>

namespace hola::workflow {

EventBus& EventBus::instance() {
    static EventBus inst;
    return inst;
}

u64 EventBus::subscribe(std::string_view event, EventHandler handler, EventPriority priority) {
    std::lock_guard lock(mutex_);
    u64 id = next_id_++;
    subscriptions_.push_back(Subscription{
        id, std::string(event), priority, std::move(handler)
    });
    return id;
}

Status EventBus::unsubscribe(u64 id) {
    std::lock_guard lock(mutex_);
    auto it = std::find_if(subscriptions_.begin(), subscriptions_.end(),
                           [id](const Subscription& s) { return s.id == id; });
    if (it == subscriptions_.end()) {
        return Status::not_found("subscription not found: " + std::to_string(id), "event_bus");
    }
    subscriptions_.erase(it);
    return {};
}

void EventBus::emit(std::string_view event, ScriptValue data) {
    // 收集匹配的 handler（按优先级降序排列后调用）
    std::vector<Subscription> matched;
    {
        std::lock_guard lock(mutex_);
        for (const auto& s : subscriptions_) {
            if (s.event_name == event) {
                matched.push_back(s);
            }
        }
    }

    // 按优先级降序排序（Critical > High > Normal > Low）
    std::sort(matched.begin(), matched.end(),
              [](const Subscription& a, const Subscription& b) {
                  return static_cast<i32>(a.priority) > static_cast<i32>(b.priority);
              });

    for (const auto& s : matched) {
        s.handler(event, data);
    }
}

bool EventBus::has_subscribers(std::string_view event) const {
    std::lock_guard lock(mutex_);
    for (const auto& s : subscriptions_) {
        if (s.event_name == event) return true;
    }
    return false;
}

i32 EventBus::subscriber_count(std::string_view event) const {
    std::lock_guard lock(mutex_);
    i32 count = 0;
    for (const auto& s : subscriptions_) {
        if (s.event_name == event) ++count;
    }
    return count;
}

void EventBus::clear() {
    std::lock_guard lock(mutex_);
    subscriptions_.clear();
}

} // namespace hola::workflow
