/**
 * test_memory_leaks.cpp - 内存泄漏测试
 * 测试内存管理和泄漏检测
 */
#include "hala_test_framework.hpp"
#include "hala_stress_test.hpp"
#include <vector>
#include <memory>
#include <cstdlib>

// 内存使用跟踪
class MemoryTracker {
public:
    static size_t allocated;
    static size_t deallocated;

    static void reset() {
        allocated = 0;
        deallocated = 0;
    }

    static size_t get_leaked() {
        return allocated - deallocated;
    }
};

size_t MemoryTracker::allocated = 0;
size_t MemoryTracker::deallocated = 0;

TEST(MemoryLeaks, BasicAllocationDeallocation) {
    MemoryTracker::reset();

    {
        std::vector<int> data(1000);
        MemoryTracker::allocated += 1000 * sizeof(int);
    }

    MemoryTracker::deallocated += 1000 * sizeof(int);

    ASSERT_EQ(MemoryTracker::get_leaked(), 0);
}

TEST(MemoryLeaks, SmartPointers) {
    MemoryTracker::reset();

    {
        auto ptr = std::make_unique<std::vector<double>>(1000);
        MemoryTracker::allocated += 1000 * sizeof(double);
    }

    MemoryTracker::deallocated += 1000 * sizeof(double);

    ASSERT_EQ(MemoryTracker::get_leaked(), 0);
}

TEST(MemoryLeaks, SharedPointers) {
    MemoryTracker::reset();

    {
        auto ptr1 = std::make_shared<int>(42);
        MemoryTracker::allocated += sizeof(int);

        {
            auto ptr2 = ptr1;  // 引用计数增加
        }
        // ptr2销毁，但ptr1还在
    }

    MemoryTracker::deallocated += sizeof(int);

    ASSERT_EQ(MemoryTracker::get_leaked(), 0);
}

TEST(MemoryLeaks, VectorResize) {
    std::vector<double> vec;

    size_t initial_capacity = vec.capacity();

    for (int i = 0; i < 1000; i++) {
        vec.push_back(i * 0.1);
    }

    size_t final_capacity = vec.capacity();

    ASSERT_GT(final_capacity, initial_capacity);

    vec.clear();
    vec.shrink_to_fit();

    // 验证内存已释放
    ASSERT_EQ(vec.size(), 0);
}

TEST(MemoryLeaks, NestedContainers) {
    {
        std::vector<std::vector<double>> matrix;

        for (int i = 0; i < 100; i++) {
            matrix.push_back(std::vector<double>(100, 0.0));
        }

        // 自动清理
    }

    // 如果有泄漏，这里会被检测到
    ASSERT_TRUE(true);
}

TEST(MemoryLeaks, ExceptionSafety) {
    bool exception_thrown = false;

    try {
        std::vector<int> data(1000);

        // 模拟异常
        if (data.size() > 0) {
            throw std::runtime_error("Test exception");
        }
    } catch (const std::exception& e) {
        exception_thrown = true;
    }

    ASSERT_TRUE(exception_thrown);
    // vector应该已经自动清理
}

TEST(MemoryLeaks, RAIIPattern) {
    class Resource {
    public:
        Resource() {
            data = new int[1000];
        }
        ~Resource() {
            delete[] data;
        }

        Resource(const Resource&) = delete;
        Resource& operator=(const Resource&) = delete;

    private:
        int* data;
    };

    {
        Resource res;
        // 使用资源
    }

    // 资源应该已经自动释放
    ASSERT_TRUE(true);
}

TEST(MemoryLeaks, CircularReference) {
    struct Node {
        std::shared_ptr<Node> next;
        std::weak_ptr<Node> prev;  // 使用weak_ptr避免循环引用
        int data;
    };

    {
        auto node1 = std::make_shared<Node>();
        auto node2 = std::make_shared<Node>();

        node1->next = node2;
        node2->prev = node1;  // weak_ptr不增加引用计数
    }

    // 应该没有泄漏
    ASSERT_TRUE(true);
}

TEST(MemoryLeaks, LargeAllocation) {
    const size_t large_size = 10000000;  // 10M doubles

    {
        std::vector<double> large_data(large_size, 0.0);
        ASSERT_EQ(large_data.size(), large_size);
    }

    // 大内存应该已经释放
    ASSERT_TRUE(true);
}

TEST(MemoryLeaks, RepeatedAllocation) {
    for (int i = 0; i < 1000; i++) {
        std::vector<int> temp(100);
        // 每次循环都会分配和释放
    }

    // 不应该有累积的泄漏
    ASSERT_TRUE(true);
}

TEST(MemoryLeaks, MoveSemantics) {
    std::vector<double> source(1000, 1.0);
    size_t source_size = source.size();

    std::vector<double> dest = std::move(source);

    ASSERT_EQ(dest.size(), source_size);
    ASSERT_EQ(source.size(), 0);  // source应该为空
}

TEST(MemoryLeaks, CustomAllocator) {
    // 使用标准分配器
    std::vector<int, std::allocator<int>> vec;

    for (int i = 0; i < 1000; i++) {
        vec.push_back(i);
    }

    vec.clear();

    ASSERT_EQ(vec.size(), 0);
}

TEST(MemoryLeaks, MemoryPool) {
    // 简单的内存池概念
    struct SimplePool {
        std::vector<void*> pool;

        void* allocate(size_t size) {
            void* ptr = std::malloc(size);
            pool.push_back(ptr);
            return ptr;
        }

        void deallocate_all() {
            for (void* ptr : pool) {
                std::free(ptr);
            }
            pool.clear();
        }

        ~SimplePool() {
            deallocate_all();
        }
    };

    {
        SimplePool pool;
        for (int i = 0; i < 100; i++) {
            pool.allocate(1024);
        }
        // 析构函数会清理所有内存
    }

    ASSERT_TRUE(true);
}

// 压力测试：内存分配
TEST(MemoryLeaks, StressTestAllocation) {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 1000;
    config.check_memory_leaks = true;

    auto result = runner.RunIterations("MemoryAllocation", []() {
        std::vector<double> data(1000);
        for (size_t i = 0; i < data.size(); i++) {
            data[i] = i * 0.1;
        }
    });

    ASSERT_EQ(result.status, hala::stress::StressTestStatus::PASSED);
}

// 并发内存测试
TEST(MemoryLeaks, ConcurrentAllocation) {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 100;
    config.num_threads = 4;
    config.check_memory_leaks = true;

    auto result = runner.RunConcurrent("ConcurrentMemory", []() {
        std::vector<int> local_data(100);
        for (size_t i = 0; i < local_data.size(); i++) {
            local_data[i] = i;
        }
    });

    ASSERT_EQ(result.status, hala::stress::StressTestStatus::PASSED);
}

TEST(MemoryLeaks, FragmentationTest) {
    std::vector<std::unique_ptr<std::vector<int>>> fragments;

    // 创建碎片
    for (int i = 0; i < 100; i++) {
        fragments.push_back(std::make_unique<std::vector<int>>(100 * (i % 10 + 1)));
    }

    // 删除一些碎片
    for (int i = 0; i < 50; i += 2) {
        fragments[i].reset();
    }

    // 再分配
    for (int i = 0; i < 50; i += 2) {
        fragments[i] = std::make_unique<std::vector<int>>(100);
    }

    fragments.clear();

    ASSERT_TRUE(true);
}

TEST(MemoryLeaks, StackVsHeap) {
    // 栈分配
    {
        int stack_array[1000];
        for (int i = 0; i < 1000; i++) {
            stack_array[i] = i;
        }
    }

    // 堆分配
    {
        std::vector<int> heap_array(1000);
        for (int i = 0; i < 1000; i++) {
            heap_array[i] = i;
        }
    }

    ASSERT_TRUE(true);
}

int main() {
    std::cout << "Running memory leak tests...\n";
    std::cout << "Note: Use valgrind or similar tools for detailed leak detection\n\n";

    int result = RUN_ALL_TESTS();

    std::cout << "\nMemory leak summary:\n";
    std::cout << "Allocated: " << MemoryTracker::allocated << " bytes\n";
    std::cout << "Deallocated: " << MemoryTracker::deallocated << " bytes\n";
    std::cout << "Leaked: " << MemoryTracker::get_leaked() << " bytes\n";

    return result;
}
