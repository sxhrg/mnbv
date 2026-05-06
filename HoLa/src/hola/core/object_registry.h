// hola/core/object_registry.h - central object registry for StableId -> object lookup
#pragma once

#include "hola/core/stable_id.h"
#include "hola/core/types.h"

#include <memory>
#include <mutex>
#include <typeindex>
#include <unordered_map>

namespace hola {

class ObjectRegistry {
public:
    static ObjectRegistry& instance();

    // Register an object with its StableId
    template <typename T>
    void register_object(const StableId& id, std::shared_ptr<T> obj) {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.insert_or_assign(id, Entry{std::move(obj), std::type_index(typeid(T))});
    }

    // Unregister an object
    void unregister(const StableId& id);

    // Find an object by StableId, returns nullptr if not found or type mismatch
    template <typename T>
    std::shared_ptr<T> find(const StableId& id) const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.find(id);
        if (it == entries_.end()) return nullptr;
        if (it->second.type != std::type_index(typeid(T))) return nullptr;
        return std::static_pointer_cast<T>(it->second.ptr);
    }

    // Check if an ID is registered
    bool contains(const StableId& id) const;

    // Number of registered objects
    size_t size() const;

    // Remove entries where only the registry holds a reference (use_count == 1)
    size_t gc();

    // Clear all entries
    void clear();

private:
    ObjectRegistry() = default;

    struct Entry {
        std::shared_ptr<void> ptr;
        std::type_index type;
    };

    std::unordered_map<StableId, Entry, StableIdHash> entries_;
    mutable std::mutex mutex_;
};

} // namespace hola
