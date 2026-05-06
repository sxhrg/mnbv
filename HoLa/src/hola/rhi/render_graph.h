#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/img/image.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola::rhi {

// A render pass in the render graph
class RenderPass {
public:
    using ExecuteFunc = std::function<Result<void>()>;

    RenderPass(std::string name, ExecuteFunc func);

    const std::string& name() const { return name_; }

    // Declare resource reads/writes
    void reads(std::string_view resource_name);
    void writes(std::string_view resource_name);

    const std::vector<std::string>& read_resources() const { return reads_; }
    const std::vector<std::string>& write_resources() const { return writes_; }

    Result<void> execute() const { return func_(); }

private:
    std::string name_;
    ExecuteFunc func_;
    std::vector<std::string> reads_;
    std::vector<std::string> writes_;
};

// Render graph - DAG of render passes with automatic resource management
class RenderGraph {
public:
    RenderGraph() = default;

    // Add a render pass
    RenderPass& add_pass(std::string name, RenderPass::ExecuteFunc func);

    // Declare a transient resource (created and destroyed within the graph)
    void declare_resource(std::string name, i32 width, i32 height, PixelFormat format);

    // Compile the graph (topological sort, resource lifetime analysis)
    Result<void> compile();

    // Execute all passes in order
    Result<void> execute();

    // Get a resource image after execution
    std::shared_ptr<img::Image> get_resource(std::string_view name) const;

    // Optimization: remove unused passes (passes whose outputs are never read)
    void optimize();

    // Get execution statistics after execute()
    struct ExecutionStats {
        i32 passes_executed = 0;
        i32 passes_skipped = 0;
        i32 resources_allocated = 0;
        i32 resources_reused = 0;
        f64 total_time_ms = 0;
        std::vector<std::pair<std::string, f64>> pass_times; // name -> ms
    };
    ExecutionStats last_stats() const;

    void reset();
    i32 pass_count() const;

private:
    struct ResourceDesc {
        std::string name;
        i32 width = 0;
        i32 height = 0;
        PixelFormat format = PixelFormat::RGBA8;
        std::shared_ptr<img::Image> image;
    };

    std::vector<std::unique_ptr<RenderPass>> passes_;
    std::unordered_map<std::string, ResourceDesc> resources_;
    std::vector<i32> execution_order_; // indices into passes_
    std::unordered_set<i32> skipped_passes_;
    bool compiled_ = false;
    ExecutionStats last_stats_;
};

} // namespace hola::rhi
