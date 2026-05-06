#include "../../csrc/numeric/blas1.h"
#include "../../csrc/numeric/simd/dispatch.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#ifndef HALA_NUMERIC_COMPILE_AVX2
#define HALA_NUMERIC_COMPILE_AVX2 1
#endif

namespace {

struct benchmark_result_t {
    const char* isa_name;
    int iterations;
    double millis;
    double ns_per_element;
    double checksum;
};

hala_dense_vector_view_mut_t make_mut_view(
    double* data,
    int64_t length,
    hala_dtype_t dtype = HALA_F64
) {
    hala_dense_vector_view_mut_t view = {data, length, dtype};
    return view;
}

std::vector<double> make_input(int64_t length) {
    std::vector<double> data(static_cast<size_t>(length));
    for (int64_t i = 0; i < length; ++i) {
        // Keep inputs finite and normal so repeated *0.5/*2.0 restores them exactly.
        data[static_cast<size_t>(i)] = 0.5 + static_cast<double>((i % 17) - 8) / 32.0;
    }
    return data;
}

int benchmark_iterations(int64_t length) {
    const int64_t target_elements = 16LL * 1024LL * 1024LL;
    int64_t iterations = target_elements / (length > 0 ? length : 1);
    if (iterations < 64) {
        iterations = 64;
    }
    if (iterations > 131072) {
        iterations = 131072;
    }
    if ((iterations & 1LL) != 0) {
        ++iterations;
    }
    return static_cast<int>(iterations);
}

double checksum(const std::vector<double>& data) {
    if (data.empty()) {
        return 0.0;
    }
    const size_t mid = data.size() / 2;
    return data.front() + data[mid] + data.back();
}

bool run_scal_kernel(
    hala_numeric_simd_mode_t mode,
    int64_t length,
    benchmark_result_t* result
) {
    if (result == nullptr) {
        return false;
    }

    std::vector<double> data = make_input(length);
    const hala_dense_vector_view_mut_t view =
        make_mut_view(data.data(), static_cast<int64_t>(data.size()));
    const int iterations = benchmark_iterations(length);

    hala_numeric_set_simd_mode(mode);
    const char* isa_name = hala_accel_cpu_isa_name(hala_numeric_active_cpu_isa());
    if (isa_name == nullptr) {
        isa_name = "unknown";
    }

    for (int i = 0; i < 16; ++i) {
        const double alpha = (i & 1) == 0 ? 0.5 : 2.0;
        if (hala_dense_vector_scal(alpha, &view) != HALA_OK) {
            return false;
        }
    }

    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i) {
        const double alpha = (i & 1) == 0 ? 0.5 : 2.0;
        if (hala_dense_vector_scal(alpha, &view) != HALA_OK) {
            return false;
        }
    }
    const auto stop = std::chrono::steady_clock::now();

    const std::chrono::duration<double, std::milli> elapsed = stop - start;
    const double touched_elements =
        static_cast<double>(iterations) * static_cast<double>(length);

    result->isa_name = isa_name;
    result->iterations = iterations;
    result->millis = elapsed.count();
    result->ns_per_element =
        touched_elements > 0.0 ? (elapsed.count() * 1000000.0 / touched_elements) : 0.0;
    result->checksum = checksum(data);
    return std::isfinite(result->checksum);
}

void print_header(void) {
    std::printf("Starter kernel: hala_dense_vector_scal\n");
    std::printf("Build AVX2 enabled: %s\n", HALA_NUMERIC_COMPILE_AVX2 ? "yes" : "no");
    std::printf(
        "| length | iterations | auto_isa | auto_ms | scalar_ms | speedup | auto_ns_per_elem | scalar_ns_per_elem |\n"
    );
    std::printf(
        "| ---: | ---: | :--- | ---: | ---: | ---: | ---: | ---: |\n"
    );
}

void print_row(
    int64_t length,
    const benchmark_result_t& auto_result,
    const benchmark_result_t& scalar_result
) {
    const double speedup =
        (auto_result.millis > 0.0) ? (scalar_result.millis / auto_result.millis) : 0.0;
    std::printf(
        "| %lld | %d | %s | %.3f | %.3f | %.2fx | %.3f | %.3f |\n",
        static_cast<long long>(length),
        auto_result.iterations,
        auto_result.isa_name,
        auto_result.millis,
        scalar_result.millis,
        speedup,
        auto_result.ns_per_element,
        scalar_result.ns_per_element
    );
}

}  // namespace

int main(void) {
    const int64_t lengths[] = {16, 64, 256, 4096, 1000000};

    print_header();

    for (int64_t length : lengths) {
        benchmark_result_t auto_result = {};
        benchmark_result_t scalar_result = {};
        if (!run_scal_kernel(HALA_NUMERIC_SIMD_MODE_AUTO, length, &auto_result)) {
            std::fprintf(stderr, "AUTO benchmark failed at length=%lld\n", static_cast<long long>(length));
            return 1;
        }
        if (!run_scal_kernel(HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR, length, &scalar_result)) {
            std::fprintf(stderr, "FORCE_SCALAR benchmark failed at length=%lld\n", static_cast<long long>(length));
            return 1;
        }
        print_row(length, auto_result, scalar_result);
    }

    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);
    return 0;
}
