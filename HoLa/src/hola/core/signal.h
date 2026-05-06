// hola/core/signal.h - 轻量信号槽系统（零Qt依赖）
// 用于节点图变更通知、缓存失效传播等
#pragma once

#include <functional>
#include <vector>
#include <mutex>
#include <algorithm>
#include <cstdint>

namespace hola {

using ConnectionId = uint64_t;

template <typename... Args>
class Signal {
public:
    using Slot = std::function<void(Args...)>;

    ConnectionId connect(Slot slot) {
        std::lock_guard<std::mutex> lock(mutex_);
        ConnectionId id = next_id_++;
        slots_.push_back({id, std::move(slot)});
        return id;
    }

    void disconnect(ConnectionId id) {
        std::lock_guard<std::mutex> lock(mutex_);
        slots_.erase(
            std::remove_if(slots_.begin(), slots_.end(),
                [id](const Entry& e) { return e.id == id; }),
            slots_.end());
    }

    void disconnect_all() {
        std::lock_guard<std::mutex> lock(mutex_);
        slots_.clear();
    }

    void emit(Args... args) const {
        // 拷贝一份避免回调中修改 slots_
        std::vector<Entry> copy;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            copy = slots_;
        }
        for (auto& e : copy) {
            e.slot(args...);
        }
    }

    void operator()(Args... args) const { emit(args...); }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return slots_.empty();
    }

private:
    struct Entry {
        ConnectionId id;
        Slot slot;
    };

    mutable std::mutex mutex_;
    std::vector<Entry> slots_;
    ConnectionId next_id_ = 1;
};

} // namespace hola
