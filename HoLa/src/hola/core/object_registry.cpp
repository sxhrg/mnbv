// hola/core/object_registry.cpp
#include "hola/core/object_registry.h"

namespace hola {

ObjectRegistry& ObjectRegistry::instance() {
    static ObjectRegistry registry;
    return registry;
}

void ObjectRegistry::unregister(const StableId& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.erase(id);
}

bool ObjectRegistry::contains(const StableId& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.find(id) != entries_.end();
}

size_t ObjectRegistry::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

size_t ObjectRegistry::gc() {
    std::lock_guard<std::mutex> lock(mutex_);
    size_t removed = 0;
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (it->second.ptr.use_count() == 1) {
            it = entries_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

void ObjectRegistry::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
}

} // namespace hola
