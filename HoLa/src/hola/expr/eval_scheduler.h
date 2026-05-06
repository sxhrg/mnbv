// hola/expr/eval_scheduler.h - 求值顺序与调度策略
#pragma once
#include "hola/core/types.h"
#include <string>
#include <vector>
#include <span>
#include <optional>
#include <unordered_map>

namespace hola::expr {

struct EvalNode {
    i32 id = 0;
    std::string name;
    std::vector<i32> dependencies;
};

struct EvalOrder {
    std::vector<i32> order;
    bool has_cycle = false;
};

EvalOrder topological_sort(std::span<const EvalNode> nodes);
std::vector<std::vector<i32>> parallel_levels(std::span<const EvalNode> nodes);
std::vector<i32> find_cycle(std::span<const EvalNode> nodes);

class EvalCache {
public:
    void set(i32 node_id, const std::string& key, i64 value);
    std::optional<i64> get(i32 node_id, const std::string& key) const;
    void invalidate(i32 node_id);
    void invalidate_downstream(i32 node_id, std::span<const EvalNode> nodes);
    void clear();

private:
    // node_id -> (key -> value)
    std::unordered_map<i32, std::unordered_map<std::string, i64>> cache_;
};

} // namespace hola::expr
