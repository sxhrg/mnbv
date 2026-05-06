// hola/expr/asset_binding.h - 资产绑定与外部引用
#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/stable_id.h"
#include <string>
#include <string_view>
#include <vector>
#include <shared_mutex>

namespace hola::expr {

enum class BindingType : i32 {
    Direct,
    Reference,
    Expression
};

struct AssetBinding {
    StableId source_id;
    StableId target_id;
    std::string property_name;
    BindingType type = BindingType::Direct;
    std::string expression;
};

class BindingManager {
public:
    Status bind(AssetBinding binding);
    Status unbind(StableId source, StableId target, std::string_view property);

    std::vector<const AssetBinding*> get_bindings_for(StableId target) const;
    std::vector<const AssetBinding*> get_references_to(StableId source) const;

    bool is_bound(StableId target, std::string_view property) const;
    Result<StableId> resolve(StableId target, std::string_view property) const;

    i32 count() const;
    void clear();

private:
    mutable std::shared_mutex mutex_;
    std::vector<AssetBinding> bindings_;
};

} // namespace hola::expr
