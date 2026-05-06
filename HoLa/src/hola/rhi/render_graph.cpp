#include "hola/rhi/render_graph.h"
#include <algorithm>
#include <unordered_set>
#include <queue>
#include <chrono>

namespace hola::rhi {

// ---- RenderPass ----

RenderPass::RenderPass(std::string name, ExecuteFunc func)
    : name_(std::move(name)), func_(std::move(func)) {}

void RenderPass::reads(std::string_view resource_name) {
    reads_.emplace_back(resource_name);
}

void RenderPass::writes(std::string_view resource_name) {
    writes_.emplace_back(resource_name);
}

// ---- RenderGraph ----

RenderPass& RenderGraph::add_pass(std::string name, RenderPass::ExecuteFunc func) {
    passes_.push_back(std::make_unique<RenderPass>(std::move(name), std::move(func)));
    compiled_ = false;
    return *passes_.back();
}

void RenderGraph::declare_resource(std::string name, i32 width, i32 height, PixelFormat format) {
    ResourceDesc desc;
    desc.name = name;
    desc.width = width;
    desc.height = height;
    desc.format = format;
    resources_[std::move(name)] = std::move(desc);
    compiled_ = false;
}

Result<void> RenderGraph::compile() {
    const i32 n = static_cast<i32>(passes_.size());
    if (n == 0) {
        compiled_ = true;
        execution_order_.clear();
        return {};
    }

    // Build adjacency: for each resource, find writer->reader edges.
    // If pass A writes resource R and pass B reads resource R, then A must run before B.
    // Build a map: resource_name -> index of pass that writes it
    std::unordered_map<std::string, i32> writer_of; // resource -> pass index
    for (i32 i = 0; i < n; ++i) {
        for (const auto& w : passes_[i]->write_resources()) {
            writer_of[w] = i;
        }
    }

    // Build adjacency list and in-degree for topological sort
    std::vector<std::vector<i32>> adj(n);
    std::vector<i32> in_degree(n, 0);

    for (i32 i = 0; i < n; ++i) {
        for (const auto& r : passes_[i]->read_resources()) {
            auto it = writer_of.find(r);
            if (it != writer_of.end() && it->second != i) {
                adj[it->second].push_back(i);
                ++in_degree[i];
            }
        }
    }

    // Kahn's algorithm for topological sort
    std::queue<i32> q;
    for (i32 i = 0; i < n; ++i) {
        if (in_degree[i] == 0) {
            q.push(i);
        }
    }

    execution_order_.clear();
    execution_order_.reserve(n);

    while (!q.empty()) {
        i32 u = q.front();
        q.pop();
        execution_order_.push_back(u);
        for (i32 v : adj[u]) {
            if (--in_degree[v] == 0) {
                q.push(v);
            }
        }
    }

    if (static_cast<i32>(execution_order_.size()) != n) {
        return Status::invalid_argument("Render graph contains a cycle", "rhi");
    }

    compiled_ = true;
    return {};
}

void RenderGraph::optimize() {
    if (!compiled_) {
        auto r = compile();
        if (!r.ok()) return;
    }

    const i32 n = static_cast<i32>(passes_.size());
    if (n == 0) return;

    // Collect all resources that are read by any pass
    std::unordered_set<std::string> needed_resources;
    for (const auto& pass : passes_) {
        for (const auto& r : pass->read_resources()) {
            needed_resources.insert(r);
        }
    }

    // Walk backwards through execution order. A pass is skippable if none of
    // its written resources are in the needed set.
    // We iterate multiple times until stable, since removing a pass may make
    // its input resources unneeded, which may make upstream passes skippable.
    skipped_passes_.clear();

    bool changed = true;
    while (changed) {
        changed = false;

        // Rebuild needed resources excluding skipped passes
        needed_resources.clear();
        for (i32 i = 0; i < n; ++i) {
            if (skipped_passes_.count(i)) continue;
            for (const auto& r : passes_[i]->read_resources()) {
                needed_resources.insert(r);
            }
        }

        for (i32 i = 0; i < n; ++i) {
            if (skipped_passes_.count(i)) continue;

            bool any_output_needed = false;
            for (const auto& w : passes_[i]->write_resources()) {
                if (needed_resources.count(w)) {
                    any_output_needed = true;
                    break;
                }
            }

            // If the pass writes no resources at all, keep it (side-effect pass)
            if (passes_[i]->write_resources().empty()) {
                continue;
            }

            if (!any_output_needed) {
                skipped_passes_.insert(i);
                changed = true;
            }
        }
    }
}

Result<void> RenderGraph::execute() {
    if (!compiled_) {
        HOLA_TRY(compile());
    }

    last_stats_ = ExecutionStats{};
    auto total_t0 = std::chrono::high_resolution_clock::now();

    // Allocate transient resources that haven't been created yet
    for (auto& [name, desc] : resources_) {
        if (!desc.image) {
            auto result = img::Image::create(desc.width, desc.height, desc.format);
            if (!result.ok()) return result.error();
            desc.image = result.value();
            ++last_stats_.resources_allocated;
        } else {
            ++last_stats_.resources_reused;
        }
    }

    // Execute passes in topological order
    for (i32 idx : execution_order_) {
        if (skipped_passes_.count(idx)) {
            ++last_stats_.passes_skipped;
            continue;
        }

        auto pass_t0 = std::chrono::high_resolution_clock::now();
        HOLA_TRY(passes_[idx]->execute());
        auto pass_t1 = std::chrono::high_resolution_clock::now();

        f64 pass_ms = std::chrono::duration<f64, std::milli>(pass_t1 - pass_t0).count();
        last_stats_.pass_times.emplace_back(passes_[idx]->name(), pass_ms);
        ++last_stats_.passes_executed;
    }

    auto total_t1 = std::chrono::high_resolution_clock::now();
    last_stats_.total_time_ms = std::chrono::duration<f64, std::milli>(total_t1 - total_t0).count();

    return {};
}

RenderGraph::ExecutionStats RenderGraph::last_stats() const {
    return last_stats_;
}

std::shared_ptr<img::Image> RenderGraph::get_resource(std::string_view name) const {
    auto it = resources_.find(std::string(name));
    if (it == resources_.end()) return nullptr;
    return it->second.image;
}

void RenderGraph::reset() {
    passes_.clear();
    resources_.clear();
    execution_order_.clear();
    skipped_passes_.clear();
    compiled_ = false;
    last_stats_ = ExecutionStats{};
}

i32 RenderGraph::pass_count() const {
    return static_cast<i32>(passes_.size());
}

} // namespace hola::rhi
