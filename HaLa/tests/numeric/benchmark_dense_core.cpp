#include "../../csrc/numeric/blas1.h"
#include "../../csrc/numeric/reduction.h"
#include "../../csrc/numeric/simd/dispatch.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {

constexpr int64_t kBenchmarkSizes[] = {16, 64, 256, 4096, 1000000};
constexpr const char* kDefaultCsvPath = "ops/benchmarks/p1_numeric_dense_core_windows.csv";

enum class kernel_kind_t {
    sum,
    asum,
    dot,
    nrm2,
    copy,
    scal,
    axpy,
};

struct benchmark_row_t {
    std::string simd_mode;
    std::string active_isa;
    std::string kernel;
    int64_t size = 0;
    int warmup_iterations = 0;
    int measured_iterations = 0;
    double total_seconds = 0.0;
    double ns_per_call = 0.0;
    double ns_per_element = 0.0;
};

double g_scalar_sink = 0.0;
double g_vector_sink = 0.0;

hala_dense_vector_view_t make_view(const std::vector<double>& data) {
    hala_dense_vector_view_t view = {data.data(), static_cast<int64_t>(data.size()), HALA_F64};
    return view;
}

hala_dense_vector_view_mut_t make_mut_view(std::vector<double>* data) {
    hala_dense_vector_view_mut_t view = {
        data == nullptr ? nullptr : data->data(),
        data == nullptr ? 0 : static_cast<int64_t>(data->size()),
        HALA_F64,
    };
    return view;
}

void fill_inputs(std::vector<double>* x, std::vector<double>* y) {
    if (x == nullptr || y == nullptr) {
        return;
    }

    for (size_t i = 0; i < x->size(); ++i) {
        const double x_base = static_cast<double>(static_cast<int>(i % 29) - 14);
        const double y_base = static_cast<double>(static_cast<int>(i % 31) - 15);
        (*x)[i] = (x_base * 0.25) + (static_cast<double>(i % 8) * 0.125);
        (*y)[i] = (y_base * -0.5) + (static_cast<double>(i % 4) * 0.25);
    }
}

int choose_warmup_iterations(int64_t size) {
    if (size <= 64) {
        return 32;
    }
    if (size <= 4096) {
        return 12;
    }
    return 4;
}

int choose_measured_iterations(int64_t size) {
    if (size <= 64) {
        return 50000;
    }
    if (size <= 256) {
        return 12000;
    }
    if (size <= 4096) {
        return 1000;
    }
    return 16;
}

#if defined(_WIN32)
double qpc_seconds() {
    static LARGE_INTEGER frequency = [] {
        LARGE_INTEGER value = {};
        QueryPerformanceFrequency(&value);
        return value;
    }();
    LARGE_INTEGER counter = {};
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) / static_cast<double>(frequency.QuadPart);
}
#else
double qpc_seconds() {
    return 0.0;
}
#endif

std::string mode_name(hala_numeric_simd_mode_t mode) {
    return mode == HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR ? "force_scalar" : "auto";
}

std::string kernel_name(kernel_kind_t kernel) {
    switch (kernel) {
        case kernel_kind_t::sum:
            return "sum";
        case kernel_kind_t::asum:
            return "asum";
        case kernel_kind_t::dot:
            return "dot";
        case kernel_kind_t::nrm2:
            return "nrm2";
        case kernel_kind_t::copy:
            return "copy";
        case kernel_kind_t::scal:
            return "scal";
        case kernel_kind_t::axpy:
            return "axpy";
        default:
            return "unknown";
    }
}

void run_kernel_iteration(
    kernel_kind_t kernel,
    const hala_dense_vector_view_t& x,
    const hala_dense_vector_view_t& y_const,
    const hala_dense_vector_view_mut_t& y_mut,
    const hala_dense_vector_view_mut_t& work_mut,
    double* scalar_out
) {
    switch (kernel) {
        case kernel_kind_t::sum:
            hala_dense_vector_sum(&x, scalar_out);
            g_scalar_sink += *scalar_out;
            break;
        case kernel_kind_t::asum:
            hala_dense_vector_asum(&x, scalar_out);
            g_scalar_sink += *scalar_out;
            break;
        case kernel_kind_t::dot:
            hala_dense_vector_dot(&x, &y_const, scalar_out);
            g_scalar_sink += *scalar_out;
            break;
        case kernel_kind_t::nrm2:
            hala_dense_vector_nrm2(&x, scalar_out);
            g_scalar_sink += *scalar_out;
            break;
        case kernel_kind_t::copy:
            hala_dense_vector_copy(&x, &work_mut);
            g_vector_sink += work_mut.data[0];
            break;
        case kernel_kind_t::scal:
            hala_dense_vector_scal(0.5, &work_mut);
            hala_dense_vector_scal(2.0, &work_mut);
            g_vector_sink += work_mut.data[0];
            break;
        case kernel_kind_t::axpy:
            hala_dense_vector_axpy(0.5, &x, &y_mut);
            hala_dense_vector_axpy(-0.5, &x, &y_mut);
            g_vector_sink += y_mut.data[0];
            break;
    }
}

benchmark_row_t benchmark_kernel(
    hala_numeric_simd_mode_t mode,
    kernel_kind_t kernel,
    int64_t size
) {
    std::vector<double> x_data(static_cast<size_t>(size));
    std::vector<double> y_data(static_cast<size_t>(size));
    fill_inputs(&x_data, &y_data);
    std::vector<double> work_data = x_data;

    const hala_dense_vector_view_t x = make_view(x_data);
    const hala_dense_vector_view_t y_const = make_view(y_data);
    const hala_dense_vector_view_mut_t y_mut = make_mut_view(&y_data);
    const hala_dense_vector_view_mut_t work_mut = make_mut_view(&work_data);

    hala_numeric_set_simd_mode(mode);
    const char* isa_name = hala_accel_cpu_isa_name(hala_numeric_active_cpu_isa());

    double scalar_out = 0.0;
    const int warmup_iterations = choose_warmup_iterations(size);
    const int measured_iterations = choose_measured_iterations(size);

    for (int i = 0; i < warmup_iterations; ++i) {
        run_kernel_iteration(kernel, x, y_const, y_mut, work_mut, &scalar_out);
    }

    const double started = qpc_seconds();
    for (int i = 0; i < measured_iterations; ++i) {
        run_kernel_iteration(kernel, x, y_const, y_mut, work_mut, &scalar_out);
    }
    const double elapsed = qpc_seconds() - started;

    const double operation_scale = (kernel == kernel_kind_t::scal || kernel == kernel_kind_t::axpy)
        ? 2.0
        : 1.0;
    const double calls = static_cast<double>(measured_iterations) * operation_scale;
    const double ns_per_call = (elapsed * 1.0e9) / calls;
    const double ns_per_element = (elapsed * 1.0e9) / (calls * static_cast<double>(size));

    benchmark_row_t row = {};
    row.simd_mode = mode_name(mode);
    row.active_isa = isa_name == nullptr ? "unknown" : isa_name;
    row.kernel = kernel_name(kernel);
    row.size = size;
    row.warmup_iterations = warmup_iterations;
    row.measured_iterations = measured_iterations;
    row.total_seconds = elapsed;
    row.ns_per_call = ns_per_call;
    row.ns_per_element = ns_per_element;
    return row;
}

std::string resolve_output_path(int argc, char** argv) {
    std::string output = kDefaultCsvPath;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--csv") == 0 && (i + 1) < argc) {
            output = argv[i + 1];
            ++i;
        }
    }
    return output;
}

void write_csv(const std::string& output_path, const std::vector<benchmark_row_t>& rows) {
    const std::filesystem::path csv_path(output_path);
    if (csv_path.has_parent_path()) {
        std::filesystem::create_directories(csv_path.parent_path());
    }

    std::ofstream out(csv_path, std::ios::out | std::ios::trunc);
    out << "simd_mode,active_isa,kernel,size,warmup_iterations,measured_iterations,total_seconds,ns_per_call,ns_per_element\n";
    out << std::fixed << std::setprecision(6);
    for (const benchmark_row_t& row : rows) {
        out
            << row.simd_mode << ','
            << row.active_isa << ','
            << row.kernel << ','
            << row.size << ','
            << row.warmup_iterations << ','
            << row.measured_iterations << ','
            << row.total_seconds << ','
            << row.ns_per_call << ','
            << row.ns_per_element << '\n';
    }
}

}  // namespace

int main(int argc, char** argv) {
#if !defined(_WIN32)
    std::cerr << "benchmark_dense_core is Windows-only because it requires QueryPerformanceCounter.\n";
    return 0;
#else
    const std::string output_path = resolve_output_path(argc, argv);
    const hala_numeric_simd_mode_t modes[] = {
        HALA_NUMERIC_SIMD_MODE_AUTO,
        HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR,
    };
    const kernel_kind_t kernels[] = {
        kernel_kind_t::sum,
        kernel_kind_t::asum,
        kernel_kind_t::dot,
        kernel_kind_t::nrm2,
        kernel_kind_t::copy,
        kernel_kind_t::scal,
        kernel_kind_t::axpy,
    };

    std::vector<benchmark_row_t> rows;
    rows.reserve(static_cast<size_t>(std::size(modes) * std::size(kernels) * std::size(kBenchmarkSizes)));

    for (hala_numeric_simd_mode_t mode : modes) {
        for (kernel_kind_t kernel : kernels) {
            for (int64_t size : kBenchmarkSizes) {
                benchmark_row_t row = benchmark_kernel(mode, kernel, size);
                std::cout
                    << row.simd_mode << ' '
                    << row.active_isa << ' '
                    << row.kernel << " n=" << row.size
                    << " ns/elem=" << std::fixed << std::setprecision(3) << row.ns_per_element
                    << '\n';
                rows.push_back(row);
            }
        }
    }

    write_csv(output_path, rows);
    std::cout << "CSV: " << output_path << '\n';
    std::cout << "scalar_sink=" << g_scalar_sink << " vector_sink=" << g_vector_sink << '\n';
    return 0;
#endif
}
