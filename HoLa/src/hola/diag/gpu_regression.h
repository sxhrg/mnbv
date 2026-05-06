// hola/diag/gpu_regression.h - GPU regression matrix (golden sample management)
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <string>
#include <string_view>
#include <vector>
#include <span>
#include <functional>

namespace hola::diag {

struct GoldenSample {
    std::string name;
    std::string description;
    std::vector<u8> expected_data;
    std::string checksum;
    i64 tolerance_bytes = 0;
};

enum class RegressionResult : i32 {
    Match = 0,
    Mismatch,
    Missing,
    Error
};

const char* regression_result_name(RegressionResult r);

RegressionResult compare_golden(const GoldenSample& golden, std::span<const u8> actual);

class RegressionMatrix {
public:
    Status add_sample(GoldenSample sample);
    const GoldenSample* find(std::string_view name) const;
    RegressionResult run_check(std::string_view name, std::span<const u8> actual);
    std::vector<std::pair<std::string, RegressionResult>> run_all(
        std::function<std::vector<u8>(std::string_view name)> producer);
    i32 count() const;
    void clear();

private:
    std::vector<GoldenSample> samples_;
};

} // namespace hola::diag
