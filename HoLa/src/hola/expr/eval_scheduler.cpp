#include "hola/expr/eval_scheduler.h"
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>

namespace hola::expr {

EvalOrder topological_sort(std::span<const EvalNode> nodes) {
    EvalOrder result;

    // Build adjacency: id -> set of dependents, and in-degree map
    std::unordered_map<i32, std::vector<i32>> dependents;
    std::unordered_map<i32, i32> in_degree;
    std::unordered_set<i32> all_ids;

    for (auto& n : nodes) {
        all_ids.insert(n.id);
        in_degree[n.id]; // ensure entry exists
        dependents[n.id]; // ensure entry exists
    }

    for (auto& n : nodes) {
        for (i32 dep : n.dependencies) {
            if (all_ids.count(dep)) {
                dependents[dep].push_back(n.id);
                in_degree[n.id]++;
            }
        }
    }

    // Kahn's algorithm
    std::queue<i32> ready;
    for (auto& [id, deg] : in_degree) {
        if (deg == 0) ready.push(id);
    }

    while (!ready.empty()) {
        i32 cur = ready.front();
        ready.pop();
        result.order.push_back(cur);

        for (i32 dep : dependents[cur]) {
            if (--in_degree[dep] == 0) {
                ready.push(dep);
            }
        }
    }

    if (result.order.size() != all_ids.size()) {
        result.has_cycle = true;
        result.order.clear();
    }

    return result;
}

std::vector<std::vector<i32>> parallel_levels(std::span<const EvalNode> nodes) {
    std::vector<std::vector<i32>> levels;

    std::unordered_map<i32, std::vector<i32>> dependents;
    std::unordered_map<i32, i32> in_degree;
    std::unordered_set<i32> all_ids;

    for (auto& n : nodes) {
        all_ids.insert(n.id);
        in_degree[n.id];
        dependents[n.id];
    }

    for (auto& n : nodes) {
        for (i32 dep : n.dependencies) {
            if (all_ids.count(dep)) {
                dependents[dep].push_back(n.id);
                in_degree[n.id]++;
            }
        }
    }

    std::queue<i32> ready;
    for (auto& [id, deg] : in_degree) {
        if (deg == 0) ready.push(id);
    }

    while (!ready.empty()) {
        std::vector<i32> level;
        i32 level_size = static_cast<i32>(ready.size());
        for (i32 i = 0; i < level_size; ++i) {
            i32 cur = ready.front();
            ready.pop();
            level.push_back(cur);
        }

        for (i32 cur : level) {
            for (i32 dep : dependents[cur]) {
                if (--in_degree[dep] == 0) {
                    ready.push(dep);
                }
            }
        }

        levels.push_back(std::move(level));
    }

    return levels;
}

std::vector<i32> find_cycle(std::span<const EvalNode> nodes) {
    // DFS-based cycle detection returning one cycle path
    std::unordered_map<i32, const EvalNode*> node_map;
    std::unordered_set<i32> all_ids;
    for (auto& n : nodes) {
        node_map[n.id] = &n;
        all_ids.insert(n.id);
    }

    enum class Color { White, Gray, Black };
    std::unordered_map<i32, Color> color;
    std::unordered_map<i32, i32> parent;
    for (i32 id : all_ids) color[id] = Color::White;

    std::vector<i32> cycle;

    // DFS iterative with explicit stack
    for (i32 start : all_ids) {
        if (color[start] != Color::White) continue;

        struct Frame { i32 id; i32 dep_idx; };
        std::vector<Frame> stack;
        stack.push_back({start, 0});
        color[start] = Color::Gray;

        while (!stack.empty()) {
            auto& frame = stack.back();
            auto it = node_map.find(frame.id);
            if (it == node_map.end()) {
                color[frame.id] = Color::Black;
                stack.pop_back();
                continue;
            }

            auto& deps = it->second->dependencies;
            bool pushed = false;

            while (frame.dep_idx < static_cast<i32>(deps.size())) {
                i32 dep = deps[frame.dep_idx];
                frame.dep_idx++;

                if (!all_ids.count(dep)) continue;

                if (color[dep] == Color::Gray) {
                    // Found cycle: trace back from current node to dep
                    cycle.push_back(dep);
                    for (auto rit = stack.rbegin(); rit != stack.rend(); ++rit) {
                        cycle.push_back(rit->id);
                        if (rit->id == dep) break;
                    }
                    std::reverse(cycle.begin(), cycle.end());
                    return cycle;
                }

                if (color[dep] == Color::White) {
                    color[dep] = Color::Gray;
                    parent[dep] = frame.id;
                    stack.push_back({dep, 0});
                    pushed = true;
                    break;
                }
            }

            if (!pushed) {
                color[frame.id] = Color::Black;
                stack.pop_back();
            }
        }
    }

    return cycle; // empty = no cycle
}

// --- EvalCache ---

void EvalCache::set(i32 node_id, const std::string& key, i64 value) {
    cache_[node_id][key] = value;
}

std::optional<i64> EvalCache::get(i32 node_id, const std::string& key) const {
    auto nit = cache_.find(node_id);
    if (nit == cache_.end()) return std::nullopt;
    auto kit = nit->second.find(key);
    if (kit == nit->second.end()) return std::nullopt;
    return kit->second;
}

void EvalCache::invalidate(i32 node_id) {
    cache_.erase(node_id);
}

void EvalCache::invalidate_downstream(i32 node_id, std::span<const EvalNode> nodes) {
    // Build dependents map
    std::unordered_map<i32, std::vector<i32>> dependents;
    std::unordered_set<i32> all_ids;
    for (auto& n : nodes) {
        all_ids.insert(n.id);
        for (i32 dep : n.dependencies) {
            if (all_ids.count(dep) || dep == node_id) {
                dependents[dep].push_back(n.id);
            }
        }
    }
    // Rebuild dependents with full id set
    dependents.clear();
    for (auto& n : nodes) {
        for (i32 dep : n.dependencies) {
            dependents[dep].push_back(n.id);
        }
    }

    // BFS from node_id
    std::queue<i32> queue;
    std::unordered_set<i32> visited;
    queue.push(node_id);
    visited.insert(node_id);

    while (!queue.empty()) {
        i32 cur = queue.front();
        queue.pop();
        cache_.erase(cur);

        auto it = dependents.find(cur);
        if (it != dependents.end()) {
            for (i32 d : it->second) {
                if (visited.insert(d).second) {
                    queue.push(d);
                }
            }
        }
    }
}

void EvalCache::clear() {
    cache_.clear();
}

} // namespace hola::expr
