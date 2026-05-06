// hola/diag/gpu_regression.cpp - GPU regression matrix implementation
#include "hola/diag/gpu_regression.h"

#include <algorithm>
#include <numeric>
#include <cstring>

namespace hola::diag {

const char* regression_result_name(RegressionResult r) {
    switch (r) {
        case RegressionResult::Match:    return "MATCH";
        case RegressionResult::Mismatch: return "MISMATCH";
        case RegressionResult::Missing:  return "MISSING";
        case RegressionResult::Error:    return "ERROR";
    }
    return "UNKNOWN";
}

RegressionResult compare_golden(const GoldenSample& golden, std::span<const u8> actual) {
    if (golden.expected_data.empty()) {
        return RegressionResult::Missing;
    }

    if (golden.tolerance_bytes == 0) {
        // Exact match required
        if (actual.size() != golden.expected_data.size()) {
            return RegressionResult::Mismatch;
        }
        if (std::memcmp(actual.data(), golden.expected_data.data(), actual.size()) != 0) {
            return RegressionResult::Mismatch;
        }
        return RegressionResult::Match;
    }

    // Tolerance-based comparison: count differing bytes
    i64 max_len = static_cast<i64>(std::max(actual.size(), golden.expected_data.size()));
    i64 min_len = static_cast<i64>(std::min(actual.size(), golden.expected_data.size()));
    i64 diff_count = max_len - min_len; // size difference counts as diffs

    for (i64 i = 0; i < min_len; ++i) {
        if (actual[static_cast<size_t>(i)] != golden.expected_data[static_cast<size_t>(i)]) {
            ++diff_count;
        }
    }

    if (diff_count <= golden.tolerance_bytes) {
        return RegressionResult::Match;
    }
    return RegressionResult::Mismatch;
}

Status RegressionMatrix::add_sample(GoldenSample sample) {
    if (sample.name.empty()) {
        return Status::invalid_argument("Sample name cannot be empty", "gpu_regression");
    }
    for (const auto& s : samples_) {
        if (s.name == sample.name) {
            return Status::already_exists("Sample already exists: " + sample.name, "gpu_regression");
        }
    }
    samples_.push_back(std::move(sample));
    return {};
}

const GoldenSample* RegressionMatrix::find(std::string_view name) const {
    for (const auto& s : samples_) {
        if (s.name == name) return &s;
    }
    return nullptr;
}

RegressionResult RegressionMatrix::run_check(std::string_view name, std::span<const u8> actual) {
    const auto* sample = find(name);
    if (!sample) return RegressionResult::Missing;
    return compare_golden(*sample, actual);
}

std::vector<std::pair<std::string, RegressionResult>> RegressionMatrix::run_all(
    std::function<std::vector<u8>(std::string_view name)> producer)
{
    std::vector<std::pair<std::string, RegressionResult>> results;
    results.reserve(samples_.size());
    for (const auto& sample : samples_) {
        RegressionResult rr = RegressionResult::Error;
        try {
            auto actual = producer(sample.name);
            rr = compare_golden(sample, actual);
        } catch (...) {
            rr = RegressionResult::Error;
        }
        results.emplace_back(sample.name, rr);
    }
    return results;
}

i32 RegressionMatrix::count() const {
    return static_cast<i32>(samples_.size());
}

void RegressionMatrix::clear() {
    samples_.clear();
}

} // namespace hola::diag
