// hola/core/task_graph.cpp - DAG-based task scheduler implementation
#include "hola/core/task_graph.h"

#include <queue>

namespace hola {

TaskGraph::TaskGraph(ThreadPool* pool)
    : pool_(pool) {}

TaskGraph::TaskId TaskGraph::add_task(std::string name, TaskFunc func) {
    TaskId id = static_cast<TaskId>(tasks_.size());
    tasks_.push_back(Task{id, std::move(name), std::move(func), {}, {}});
    return id;
}

Result<void> TaskGraph::add_dependency(TaskId task, TaskId depends_on) {
    if (task >= tasks_.size()) {
        return Status::invalid_argument("task ID out of range", "task_graph");
    }
    if (depends_on >= tasks_.size()) {
        return Status::invalid_argument("depends_on ID out of range", "task_graph");
    }
    if (task == depends_on) {
        return Status::invalid_argument("task cannot depend on itself", "task_graph");
    }

    tasks_[task].dependencies.push_back(depends_on);
    tasks_[depends_on].dependents.push_back(task);
    return {};
}

bool TaskGraph::has_cycle() const {
    auto result = topological_sort();
    return !result.ok();
}

void TaskGraph::reset() {
    tasks_.clear();
}

i32 TaskGraph::task_count() const {
    return static_cast<i32>(tasks_.size());
}

Result<std::vector<TaskGraph::TaskId>> TaskGraph::topological_sort() const {
    const auto n = static_cast<TaskId>(tasks_.size());
    std::vector<i32> in_degree(n, 0);

    for (TaskId i = 0; i < n; ++i) {
        in_degree[i] = static_cast<i32>(tasks_[i].dependencies.size());
    }

    std::queue<TaskId> ready;
    for (TaskId i = 0; i < n; ++i) {
        if (in_degree[i] == 0) {
            ready.push(i);
        }
    }

    std::vector<TaskId> order;
    order.reserve(n);

    while (!ready.empty()) {
        TaskId current = ready.front();
        ready.pop();
        order.push_back(current);

        for (auto dependent : tasks_[current].dependents) {
            if (--in_degree[dependent] == 0) {
                ready.push(dependent);
            }
        }
    }

    if (order.size() != n) {
        return Status::failed_precondition("cycle detected in task graph", "task_graph");
    }

    return order;
}

Result<void> TaskGraph::execute(CancelTokenPtr cancel) {
    if (tasks_.empty()) {
        return {};
    }

    auto sort_result = topological_sort();
    if (!sort_result.ok()) {
        return sort_result.error();
    }

    const auto& order = sort_result.value();

    // Sequential execution (no pool)
    if (!pool_) {
        for (auto id : order) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("task graph execution cancelled", "task_graph");
            }
            if (cancel) {
                cancel->set_recovery_point(tasks_[id].name, "starting");
            }
            if (tasks_[id].func) {
                tasks_[id].func();
            }
            if (cancel) {
                cancel->set_recovery_point(tasks_[id].name, "completed");
            }
        }
        return {};
    }

    // Parallel execution with thread pool
    const auto n = static_cast<TaskId>(tasks_.size());
    std::vector<std::atomic<i32>> pending_deps(n);
    for (TaskId i = 0; i < n; ++i) {
        pending_deps[i].store(static_cast<i32>(tasks_[i].dependencies.size()),
                              std::memory_order_relaxed);
    }

    std::mutex mtx;
    std::condition_variable cv;
    std::atomic<i32> completed{0};
    std::atomic<bool> cancelled_flag{
        cancel && cancel->is_cancelled()
    };

    // Recursive-safe submission via shared_ptr to std::function
    auto submit_fn = std::make_shared<std::function<void(TaskId)>>();
    auto finish_task = [&](TaskId id) {
        // Even when a task is skipped because of cancellation, it still resolves the
        // dependency edge for downstream tasks so the graph can drain cleanly.
        for (auto dependent : tasks_[id].dependents) {
            if (pending_deps[dependent].fetch_sub(1, std::memory_order_acq_rel) == 1) {
                (*submit_fn)(dependent);
            }
        }

        completed.fetch_add(1, std::memory_order_acq_rel);
        cv.notify_one();
    };

    *submit_fn = [&, submit_fn](TaskId id) {
        pool_->submit([&, id, submit_fn]() {
            if (cancelled_flag.load(std::memory_order_acquire) ||
                (cancel && cancel->is_cancelled())) {
                cancelled_flag.store(true, std::memory_order_release);
                finish_task(id);
                return;
            }

            if (cancel) {
                cancel->set_recovery_point(tasks_[id].name, "starting");
            }
            if (tasks_[id].func) {
                tasks_[id].func();
            }
            if (cancel) {
                cancel->set_recovery_point(tasks_[id].name, "completed");
            }

            // Check cancellation after task execution
            if (cancel && cancel->is_cancelled()) {
                cancelled_flag.store(true, std::memory_order_release);
            }

            finish_task(id);
        });
    };

    // Submit all root tasks (no dependencies)
    for (TaskId i = 0; i < n; ++i) {
        if (pending_deps[i].load(std::memory_order_relaxed) == 0) {
            (*submit_fn)(i);
        }
    }

    // Wait for all tasks to complete
    {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [&]() {
            return completed.load(std::memory_order_acquire) >= static_cast<i32>(n);
        });
    }

    // Break the shared_ptr cycle
    *submit_fn = nullptr;

    if (cancelled_flag.load(std::memory_order_acquire) ||
        (cancel && cancel->is_cancelled())) {
        return Status::cancelled("task graph execution cancelled", "task_graph");
    }

    return {};
}

} // namespace hola
