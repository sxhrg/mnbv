#include "hola/expr/asset_binding.h"
#include <algorithm>
#include <mutex>

namespace hola::expr {

Status BindingManager::bind(AssetBinding binding) {
    std::unique_lock lock(mutex_);

    if (binding.source_id.is_nil() || binding.target_id.is_nil()) {
        return Status::invalid_argument("Binding source and target must be non-nil", "expr");
    }
    if (binding.property_name.empty()) {
        return Status::invalid_argument("Binding property_name cannot be empty", "expr");
    }

    // Check for duplicate: same target + property
    for (auto& b : bindings_) {
        if (b.target_id == binding.target_id && b.property_name == binding.property_name) {
            return Status(StatusCode::AlreadyExists,
                          "Property already bound: " + binding.property_name, "expr");
        }
    }

    bindings_.push_back(std::move(binding));
    return {};
}

Status BindingManager::unbind(StableId source, StableId target, std::string_view property) {
    std::unique_lock lock(mutex_);

    auto it = std::find_if(bindings_.begin(), bindings_.end(),
        [&](const AssetBinding& b) {
            return b.source_id == source && b.target_id == target
                   && b.property_name == property;
        });

    if (it == bindings_.end()) {
        return Status::not_found("Binding not found", "expr");
    }

    bindings_.erase(it);
    return {};
}

std::vector<const AssetBinding*> BindingManager::get_bindings_for(StableId target) const {
    std::shared_lock lock(mutex_);
    std::vector<const AssetBinding*> result;
    for (auto& b : bindings_) {
        if (b.target_id == target) result.push_back(&b);
    }
    return result;
}

std::vector<const AssetBinding*> BindingManager::get_references_to(StableId source) const {
    std::shared_lock lock(mutex_);
    std::vector<const AssetBinding*> result;
    for (auto& b : bindings_) {
        if (b.source_id == source) result.push_back(&b);
    }
    return result;
}

bool BindingManager::is_bound(StableId target, std::string_view property) const {
    std::shared_lock lock(mutex_);
    for (auto& b : bindings_) {
        if (b.target_id == target && b.property_name == property) return true;
    }
    return false;
}

Result<StableId> BindingManager::resolve(StableId target, std::string_view property) const {
    std::shared_lock lock(mutex_);
    for (auto& b : bindings_) {
        if (b.target_id == target && b.property_name == property) {
            return b.source_id;
        }
    }
    return Status::not_found("No binding for property: " + std::string(property), "expr");
}

i32 BindingManager::count() const {
    std::shared_lock lock(mutex_);
    return static_cast<i32>(bindings_.size());
}

void BindingManager::clear() {
    std::unique_lock lock(mutex_);
    bindings_.clear();
}

} // namespace hola::expr
