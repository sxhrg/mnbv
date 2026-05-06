// hola/core/task_graph.h - DAG-based task scheduler with dependency tracking
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/core/thread_pool.h"

#include <string>
#include <vector>
#include <functional>
#include <future>
#include <atomic>
#include <mutex>
#include <condition_variable>

namespace hola {

class TaskGraph {
public:
    using TaskId = u32;
    using TaskFunc = std::function<void()>;

    // If pool is nullptr, tasks run sequentially on the calling thread
    explicit TaskGraph(ThreadPool* pool = nullptr);

    // Add a task, returns its ID
    TaskId add_task(std::string name, TaskFunc func);

    // Declare that 'task' depends on 'depends_on' (depends_on must complete first)
    Result<void> add_dependency(TaskId task, TaskId depends_on);

    // Execute all tasks respecting dependencies. Blocks until complete.
    Result<void> execute(CancelTokenPtr cancel = nullptr);

    // Check for cycles (returns true if cycle exists)
    bool has_cycle() const;

    // Reset graph for reuse
    void reset();

    i32 task_count() const;

private:
    struct Task {
        TaskId id;
        std::string name;
        TaskFunc func;
        std::vector<TaskId> dependencies;
        std::vector<TaskId> dependents; // tasks that depend on this one
    };

    Result<std::vector<TaskId>> topological_sort() const;

    std::vector<Task> tasks_;
    ThreadPool* pool_;
};

} // namespace hola
