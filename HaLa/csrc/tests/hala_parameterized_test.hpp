/**
 * hala_parameterized_test.hpp - Parameterized Testing Framework
 *
 * Features:
 * - Value-parameterized tests
 * - Type-parameterized tests
 * - Test case generation
 * - Data-driven testing
 */
#ifndef HALA_PARAMETERIZED_TEST_HPP
#define HALA_PARAMETERIZED_TEST_HPP

#include "hala_test_framework.hpp"
#include <tuple>
#include <type_traits>

namespace hala {
namespace test {

// Parameter holder
template<typename T>
class TestWithParam : public TestCase {
public:
    using ParamType = T;

    const T& GetParam() const { return param_; }
    void SetParam(const T& param) { param_ = param; }

protected:
    T param_;
};

// Parameter generator interface
template<typename T>
class ParamGenerator {
public:
    virtual ~ParamGenerator() = default;
    virtual std::vector<T> Generate() const = 0;
};

// Range generator
template<typename T>
class RangeGenerator : public ParamGenerator<T> {
public:
    RangeGenerator(T start, T end, T step = T(1))
        : start_(start), end_(end), step_(step) {}

    std::vector<T> Generate() const override {
        std::vector<T> values;
        for (T val = start_; val < end_; val += step_) {
            values.push_back(val);
        }
        return values;
    }

private:
    T start_;
    T end_;
    T step_;
};

// Values generator
template<typename T>
class ValuesGenerator : public ParamGenerator<T> {
public:
    template<typename... Args>
    ValuesGenerator(Args&&... args) {
        AddValues(std::forward<Args>(args)...);
    }

    std::vector<T> Generate() const override {
        return values_;
    }

private:
    template<typename First, typename... Rest>
    void AddValues(First&& first, Rest&&... rest) {
        values_.push_back(std::forward<First>(first));
        AddValues(std::forward<Rest>(rest)...);
    }

    void AddValues() {}

    std::vector<T> values_;
};

// Bool generator
class BoolGenerator : public ParamGenerator<bool> {
public:
    std::vector<bool> Generate() const override {
        return {false, true};
    }
};

// Combine generator for multiple parameters
template<typename... Ts>
class CombineGenerator : public ParamGenerator<std::tuple<Ts...>> {
public:
    template<typename... Gens>
    CombineGenerator(Gens&&... gens) {
        generators_ = std::make_tuple(std::forward<Gens>(gens)...);
    }

    std::vector<std::tuple<Ts...>> Generate() const override {
        return GenerateImpl(std::index_sequence_for<Ts...>{});
    }

private:
    template<size_t... Is>
    std::vector<std::tuple<Ts...>> GenerateImpl(std::index_sequence<Is...>) const {
        return CombineValues(std::get<Is>(generators_).Generate()...);
    }

    template<typename T>
    std::vector<std::tuple<T>> CombineValues(const std::vector<T>& values) const {
        std::vector<std::tuple<T>> result;
        for (const auto& v : values) {
            result.push_back(std::make_tuple(v));
        }
        return result;
    }

    template<typename T1, typename T2, typename... Rest>
    std::vector<std::tuple<T1, T2, Rest...>> CombineValues(
        const std::vector<T1>& v1,
        const std::vector<T2>& v2,
        const std::vector<Rest>&... rest) const {

        std::vector<std::tuple<T1, T2, Rest...>> result;
        for (const auto& val1 : v1) {
            auto partial = CombineValues(v2, rest...);
            for (const auto& p : partial) {
                result.push_back(std::tuple_cat(std::make_tuple(val1), p));
            }
        }
        return result;
    }

    std::tuple<ParamGenerator<Ts>...> generators_;
};

// Helper functions
template<typename T>
std::shared_ptr<ParamGenerator<T>> Range(T start, T end, T step = T(1)) {
    return std::make_shared<RangeGenerator<T>>(start, end, step);
}

template<typename T, typename... Args>
std::shared_ptr<ParamGenerator<T>> Values(Args&&... args) {
    return std::make_shared<ValuesGenerator<T>>(std::forward<Args>(args)...);
}

inline std::shared_ptr<ParamGenerator<bool>> Bool() {
    return std::make_shared<BoolGenerator>();
}

template<typename... Ts, typename... Gens>
std::shared_ptr<ParamGenerator<std::tuple<Ts...>>> Combine(Gens&&... gens) {
    return std::make_shared<CombineGenerator<Ts...>>(std::forward<Gens>(gens)...);
}

} // namespace test
} // namespace hala

// Parameterized test macros
#define TEST_P(test_suite, test_name) \
    class test_suite##_##test_name##_Test : public test_suite { \
    public: \
        void TestBody() override; \
    }; \
    void test_suite##_##test_name##_Test::TestBody()

#define INSTANTIATE_TEST_SUITE_P(prefix, test_suite, generator) \
    namespace { \
    struct prefix##_##test_suite##_Instantiator { \
        prefix##_##test_suite##_Instantiator() { \
            auto gen = generator; \
            auto values = gen->Generate(); \
            int index = 0; \
            for (const auto& param : values) { \
                std::string test_name = #prefix "/" #test_suite "/" + std::to_string(index); \
                hala::test::TestRegistry::Instance().RegisterTest( \
                    #test_suite, test_name, \
                    [param]() -> std::unique_ptr<hala::test::TestCase> { \
                        auto test = std::make_unique<test_suite##_Test>(); \
                        test->SetParam(param); \
                        return test; \
                    }, \
                    __FILE__, __LINE__); \
                index++; \
            } \
        } \
    }; \
    static prefix##_##test_suite##_Instantiator \
        prefix##_##test_suite##_instantiator_instance; \
    }

#endif // HALA_PARAMETERIZED_TEST_HPP
