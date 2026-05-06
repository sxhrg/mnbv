/**
 * hala_bindings.cpp - pybind11 bindings for HaLa C library
 *
 * Exposes HalaArray as a Python type with numpy-like interface.
 */
#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>
#include <pybind11/functional.h>
#include <cstring>
#include <vector>
#include <string>
#include <stdexcept>

extern "C" {
#include "hala.h"
#include "hala_linalg.h"
#include "hala_linalg_foundation.h"
#include "hala_fft.h"
#include "hala_special.h"
#include "hala_ode.h"
#include "hala_optim.h"
#include "hala_signal.h"
#include "hala_image.h"
#include "hala_stats.h"
#include "hala_sparse.h"
}

namespace py = pybind11;

/* ══════════════════════════════════════════════════════════════════
 *  Dtype conversion helpers
 * ══════════════════════════════════════════════════════════════════ */

static hala_dtype_t numpy_to_hala_dtype(py::dtype dt) {
    if (dt.is(py::dtype::of<float>()))    return HALA_F32;
    if (dt.is(py::dtype::of<double>()))   return HALA_F64;
    if (dt.is(py::dtype::of<int32_t>()))  return HALA_I32;
    if (dt.is(py::dtype::of<int64_t>()))  return HALA_I64;
    if (dt.is(py::dtype::of<uint8_t>()))  return HALA_U8;
    if (dt.is(py::dtype::of<bool>()))     return HALA_BOOL;
    throw std::runtime_error("Unsupported numpy dtype");
}

static py::dtype hala_to_numpy_dtype(hala_dtype_t dt) {
    switch (dt) {
        case HALA_F32:  return py::dtype::of<float>();
        case HALA_F64:  return py::dtype::of<double>();
        case HALA_I32:  return py::dtype::of<int32_t>();
        case HALA_I64:  return py::dtype::of<int64_t>();
        case HALA_U8:   return py::dtype::of<uint8_t>();
        case HALA_BOOL: return py::dtype::of<bool>();
        case HALA_C64:  return py::dtype("complex64");
        case HALA_C128: return py::dtype("complex128");
        default: return py::dtype::of<double>();
    }
}

static hala_dtype_t str_to_dtype(const std::string& s) {
    if (s == "float32" || s == "f32") return HALA_F32;
    if (s == "float64" || s == "f64" || s == "float") return HALA_F64;
    if (s == "int32" || s == "i32") return HALA_I32;
    if (s == "int64" || s == "i64" || s == "int") return HALA_I64;
    if (s == "uint8" || s == "u8") return HALA_U8;
    if (s == "bool") return HALA_BOOL;
    if (s == "complex64" || s == "c64") return HALA_C64;
    if (s == "complex128" || s == "c128") return HALA_C128;
    throw std::runtime_error("Unknown dtype: " + s);
}

/* ══════════════════════════════════════════════════════════════════
 *  HalaArray wrapper class
 * ══════════════════════════════════════════════════════════════════ */

class HalaArray {
public:
    hala_array_t* ptr;
    bool owned;

    HalaArray() : ptr(nullptr), owned(false) {}

    HalaArray(hala_array_t* p, bool own = true) : ptr(p), owned(own) {
        if (!ptr) throw std::runtime_error("Failed to create HaLa array");
    }

    ~HalaArray() {
        if (ptr && owned) hala_array_decref(ptr);
    }

    /* Move semantics */
    HalaArray(HalaArray&& other) noexcept : ptr(other.ptr), owned(other.owned) {
        other.ptr = nullptr; other.owned = false;
    }
    HalaArray& operator=(HalaArray&& other) noexcept {
        if (this != &other) {
            if (ptr && owned) hala_array_decref(ptr);
            ptr = other.ptr; owned = other.owned;
            other.ptr = nullptr; other.owned = false;
        }
        return *this;
    }

    /* No copy (use explicit copy()) */
    HalaArray(const HalaArray&) = delete;
    HalaArray& operator=(const HalaArray&) = delete;

    /* ── Properties ─────────────────────────────────────────────── */
    std::vector<int64_t> shape() const {
        return std::vector<int64_t>(ptr->shape, ptr->shape + ptr->ndim);
    }
    int32_t ndim() const { return ptr->ndim; }
    int64_t size() const { return ptr->size; }
    std::string dtype_str() const { return hala_dtype_name(ptr->dtype); }
    int64_t nbytes() const { return hala_array_nbytes(ptr); }

    /* ── Conversion to/from numpy ───────────────────────────────── */
    static HalaArray from_numpy(py::array arr) {
        py::array contiguous = py::module_::import("numpy").attr("ascontiguousarray")(arr).cast<py::array>();
        py::buffer_info buf = contiguous.request();
        hala_dtype_t dt = numpy_to_hala_dtype(contiguous.dtype());

        std::vector<int64_t> shape(buf.ndim);
        for (int i = 0; i < buf.ndim; i++) shape[i] = buf.shape[i];

        hala_array_t* ha = hala_array_from_data(buf.ptr, (int32_t)buf.ndim, shape.data(), dt);
        return HalaArray(ha);
    }

    py::array to_numpy() const {
        if (!ptr) throw std::runtime_error("Null array");

        /* Ensure contiguous */
        hala_array_t* c = hala_array_contiguous(ptr);
        if (!c) throw std::runtime_error("Failed to make contiguous");

        py::dtype ndt = hala_to_numpy_dtype(ptr->dtype);
        std::vector<py::ssize_t> shape(ptr->ndim), strides(ptr->ndim);
        size_t esz = hala_dtype_size(ptr->dtype);
        for (int i = 0; i < ptr->ndim; i++) {
            shape[i] = (py::ssize_t)c->shape[i];
            strides[i] = (py::ssize_t)c->strides[i];
        }

        /* Copy data to numpy-owned buffer */
        py::array result(ndt, shape, strides);
        std::memcpy(result.mutable_data(), c->data, c->size * esz);

        if (c != ptr) hala_array_decref(c);
        return result;
    }

    /* ── Array creation ─────────────────────────────────────────── */
    HalaArray copy() const { return HalaArray(hala_array_copy(ptr)); }
    HalaArray astype(const std::string& dt) const {
        return HalaArray(hala_array_astype(ptr, str_to_dtype(dt)));
    }

    /* ── Reshape / transpose ────────────────────────────────────── */
    HalaArray reshape(std::vector<int64_t> new_shape) const {
        return HalaArray(hala_array_reshape(ptr, (int32_t)new_shape.size(), new_shape.data()));
    }

    HalaArray transpose() const {
        return HalaArray(hala_array_transpose(ptr, nullptr));
    }

    HalaArray flatten() const { return HalaArray(hala_array_flatten(ptr)); }
    HalaArray squeeze() const { return HalaArray(hala_array_squeeze(ptr)); }

    /* ── Element access ─────────────────────────────────────────── */
    double getitem(int64_t idx) const { return hala_array_get_f64(ptr, idx); }
    void setitem(int64_t idx, double val) { hala_array_set_f64(ptr, idx, val); }

    /* ── Arithmetic ops ─────────────────────────────────────────── */
    HalaArray add(const HalaArray& other) const { return HalaArray(hala_add(ptr, other.ptr)); }
    HalaArray sub(const HalaArray& other) const { return HalaArray(hala_sub(ptr, other.ptr)); }
    HalaArray mul(const HalaArray& other) const { return HalaArray(hala_mul(ptr, other.ptr)); }
    HalaArray div(const HalaArray& other) const { return HalaArray(hala_div(ptr, other.ptr)); }
    HalaArray matmul(const HalaArray& other) const { return HalaArray(hala_matmul(ptr, other.ptr)); }

    /* ── Reductions ─────────────────────────────────────────────── */
    double sum_all() const { return hala_sum_all(ptr); }
    double mean_all() const { return hala_mean_all(ptr); }
    double min_all() const { return hala_min_all(ptr); }
    double max_all() const { return hala_max_all(ptr); }

    HalaArray sum(int32_t axis, bool keepdims) const {
        return HalaArray(hala_sum(ptr, axis, keepdims));
    }
    HalaArray mean(int32_t axis, bool keepdims) const {
        return HalaArray(hala_mean(ptr, axis, keepdims));
    }

    /* ── Unary ops ──────────────────────────────────────────────── */
    HalaArray neg() const { return HalaArray(hala_neg(ptr)); }
    HalaArray abs() const { return HalaArray(hala_abs(ptr)); }
    HalaArray sqrt() const { return HalaArray(hala_sqrt(ptr)); }
    HalaArray exp() const { return HalaArray(hala_exp(ptr)); }
    HalaArray log() const { return HalaArray(hala_log(ptr)); }
    HalaArray sin() const { return HalaArray(hala_sin(ptr)); }
    HalaArray cos() const { return HalaArray(hala_cos(ptr)); }

    /* ── String repr ────────────────────────────────────────────── */
    std::string repr() const {
        if (!ptr) return "HalaArray(null)";
        std::string s = "HalaArray(shape=[";
        for (int i = 0; i < ptr->ndim; i++) {
            s += std::to_string(ptr->shape[i]);
            if (i < ptr->ndim - 1) s += ", ";
        }
        s += "], dtype=" + std::string(hala_dtype_name(ptr->dtype)) + ")";
        return s;
    }
};

/* ══════════════════════════════════════════════════════════════════
 *  Module definition
 * ══════════════════════════════════════════════════════════════════ */

PYBIND11_MODULE(_hala_core, m) {
    m.doc() = "HaLa C core bindings";

    /* Initialize library */
    hala_init();

    /* ── HalaArray class ────────────────────────────────────────── */
    py::class_<HalaArray>(m, "HalaArray")
        .def(py::init(&HalaArray::from_numpy), py::arg("data"))
        .def_property_readonly("shape", &HalaArray::shape)
        .def_property_readonly("ndim", &HalaArray::ndim)
        .def_property_readonly("size", &HalaArray::size)
        .def_property_readonly("dtype", &HalaArray::dtype_str)
        .def_property_readonly("nbytes", &HalaArray::nbytes)
        .def("numpy", &HalaArray::to_numpy, "Convert to numpy array")
        .def("copy", &HalaArray::copy)
        .def("astype", &HalaArray::astype, py::arg("dtype"))
        .def("reshape", &HalaArray::reshape, py::arg("shape"))
        .def("transpose", &HalaArray::transpose)
        .def("flatten", &HalaArray::flatten)
        .def("squeeze", &HalaArray::squeeze)
        .def("__getitem__", &HalaArray::getitem)
        .def("__setitem__", &HalaArray::setitem)
        .def("__add__", &HalaArray::add)
        .def("__sub__", &HalaArray::sub)
        .def("__mul__", &HalaArray::mul)
        .def("__truediv__", &HalaArray::div)
        .def("__matmul__", &HalaArray::matmul)
        .def("__neg__", &HalaArray::neg)
        .def("__abs__", &HalaArray::abs)
        .def("__repr__", &HalaArray::repr)
        .def("sum", &HalaArray::sum, py::arg("axis") = -1, py::arg("keepdims") = false)
        .def("mean", &HalaArray::mean, py::arg("axis") = -1, py::arg("keepdims") = false)
        .def("min", &HalaArray::min_all)
        .def("max", &HalaArray::max_all)
        ;

    /* ── Array creation functions ───────────────────────────────── */
    m.def("array", [](py::array data) { return HalaArray::from_numpy(data); },
          py::arg("data"), "Create HalaArray from numpy array");

    m.def("zeros", [](std::vector<int64_t> shape, std::string dtype) {
        return HalaArray(hala_array_zeros((int32_t)shape.size(), shape.data(), str_to_dtype(dtype)));
    }, py::arg("shape"), py::arg("dtype") = "float64");

    m.def("ones", [](std::vector<int64_t> shape, std::string dtype) {
        return HalaArray(hala_array_ones((int32_t)shape.size(), shape.data(), str_to_dtype(dtype)));
    }, py::arg("shape"), py::arg("dtype") = "float64");

    m.def("eye", [](int64_t n, std::string dtype) {
        return HalaArray(hala_array_eye(n, str_to_dtype(dtype)));
    }, py::arg("n"), py::arg("dtype") = "float64");

    m.def("arange", [](double start, double stop, double step, std::string dtype) {
        return HalaArray(hala_array_arange(start, stop, step, str_to_dtype(dtype)));
    }, py::arg("start"), py::arg("stop"), py::arg("step") = 1.0, py::arg("dtype") = "float64");

    m.def("linspace", [](double start, double stop, int64_t num, std::string dtype) {
        return HalaArray(hala_array_linspace(start, stop, num, str_to_dtype(dtype)));
    }, py::arg("start"), py::arg("stop"), py::arg("num") = 50, py::arg("dtype") = "float64");

    /* ── Math functions ─────────────────────────────────────────── */
    m.def("sqrt", [](const HalaArray& a) { return a.sqrt(); });
    m.def("exp", [](const HalaArray& a) { return a.exp(); });
    m.def("log", [](const HalaArray& a) { return a.log(); });
    m.def("sin", [](const HalaArray& a) { return a.sin(); });
    m.def("cos", [](const HalaArray& a) { return a.cos(); });
    m.def("abs", [](const HalaArray& a) { return a.abs(); });

    m.def("add", [](const HalaArray& a, const HalaArray& b) { return a.add(b); });
    m.def("sub", [](const HalaArray& a, const HalaArray& b) { return a.sub(b); });
    m.def("mul", [](const HalaArray& a, const HalaArray& b) { return a.mul(b); });
    m.def("div", [](const HalaArray& a, const HalaArray& b) { return a.div(b); });
    m.def("matmul", [](const HalaArray& a, const HalaArray& b) { return a.matmul(b); });
    m.def("dot", [](const HalaArray& a, const HalaArray& b) {
        return HalaArray(hala_dot(a.ptr, b.ptr));
    });

    /* ── Reductions ─────────────────────────────────────────────── */
    m.def("sum", [](const HalaArray& a, int32_t axis, bool keepdims) {
        return a.sum(axis, keepdims);
    }, py::arg("a"), py::arg("axis") = -1, py::arg("keepdims") = false);

    m.def("mean", [](const HalaArray& a, int32_t axis, bool keepdims) {
        return a.mean(axis, keepdims);
    }, py::arg("a"), py::arg("axis") = -1, py::arg("keepdims") = false);

    /* ── Linalg submodule ───────────────────────────────────────── */
    auto linalg = m.def_submodule("linalg", "Linear algebra");

    linalg.attr("BUDGET_LU") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_LU));
    linalg.attr("BUDGET_QR") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_QR));
    linalg.attr("BUDGET_CHOLESKY") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_CHOLESKY));
    linalg.attr("BUDGET_SVD") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_SVD));
    linalg.attr("BUDGET_EIG") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_EIG));
    linalg.attr("BUDGET_SOLVE") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_SOLVE));
    linalg.attr("BUDGET_LSTSQ") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_LSTSQ));
    linalg.attr("BUDGET_STRATEGY_AUTO") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_STRATEGY_AUTO));
    linalg.attr("BUDGET_STRATEGY_MINIMAL") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_STRATEGY_MINIMAL));
    linalg.attr("BUDGET_STRATEGY_OPTIMAL") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_STRATEGY_OPTIMAL));
    linalg.attr("BUDGET_STRATEGY_USER") = py::int_(static_cast<int>(HALA_LINALG_BUDGET_STRATEGY_USER));

    linalg.def("foundation_version", &hala_linalg_foundation_version);
    linalg.def(
        "workspace_budget_bytes",
        &hala_linalg_workspace_budget_bytes,
        py::arg("operation"),
        py::arg("m"),
        py::arg("n"),
        py::arg("nrhs") = 1,
        py::arg("strategy") = static_cast<int>(HALA_LINALG_BUDGET_STRATEGY_AUTO));
    linalg.def("validation_max_abs_diff", [](const HalaArray& left, const HalaArray& right) {
        return hala_linalg_validation_max_abs_diff(left.ptr, right.ptr);
    });
    linalg.def("validation_relative_diff", [](const HalaArray& left, const HalaArray& right) {
        return hala_linalg_validation_relative_diff(left.ptr, right.ptr);
    });

    linalg.def("solve", [](const HalaArray& A, const HalaArray& b) {
        return HalaArray(hala_solve(A.ptr, b.ptr));
    });
    linalg.def("inv", [](const HalaArray& A) {
        return HalaArray(hala_inv(A.ptr));
    });
    linalg.def("det", [](const HalaArray& A) {
        return hala_det(A.ptr);
    });
    linalg.def("norm", [](const HalaArray& A, int ord) {
        return hala_norm(A.ptr, ord);
    }, py::arg("A"), py::arg("ord") = 2);
    linalg.def("cholesky", [](const HalaArray& A) {
        return HalaArray(hala_cholesky(A.ptr));
    });
    linalg.def("qr", [](const HalaArray& A) {
        auto r = hala_qr(A.ptr);
        auto Q = HalaArray(r.Q);
        auto R = HalaArray(r.R);
        return py::make_tuple(std::move(Q), std::move(R));
    });
    linalg.def("svd", [](const HalaArray& A) {
        auto r = hala_svd(A.ptr);
        auto U = HalaArray(r.U);
        auto S = HalaArray(r.S);
        auto Vt = HalaArray(r.Vt);
        return py::make_tuple(std::move(U), std::move(S), std::move(Vt));
    });
    linalg.def("eigh", [](const HalaArray& A) {
        auto r = hala_eigh(A.ptr);
        auto vals = HalaArray(r.values);
        auto vecs = HalaArray(r.vectors);
        return py::make_tuple(std::move(vals), std::move(vecs));
    });
    linalg.def("lstsq", [](const HalaArray& A, const HalaArray& b) {
        return HalaArray(hala_lstsq(A.ptr, b.ptr));
    });

    /* ── FFT submodule ──────────────────────────────────────────── */
    auto fft_mod = m.def_submodule("fft", "FFT functions");
    fft_mod.def("fft", [](const HalaArray& x) { return HalaArray(hala_fft(x.ptr)); });
    fft_mod.def("ifft", [](const HalaArray& x) { return HalaArray(hala_ifft(x.ptr)); });
    fft_mod.def("rfft", [](const HalaArray& x) { return HalaArray(hala_rfft(x.ptr)); });
    fft_mod.def("fft2", [](const HalaArray& x) { return HalaArray(hala_fft2(x.ptr)); });
    fft_mod.def("fftfreq", [](int64_t n, double d) { return HalaArray(hala_fftfreq(n, d)); },
                py::arg("n"), py::arg("d") = 1.0);

    /* ── Special submodule ──────────────────────────────────────── */
    auto special = m.def_submodule("special", "Special functions");
    special.def("gamma", &hala_gamma);
    special.def("lgamma", &hala_lgamma);
    special.def("digamma", &hala_digamma);
    special.def("beta", &hala_beta);
    special.def("erf", &hala_erf);
    special.def("erfc", &hala_erfc);
    special.def("erfinv", &hala_erfinv);
    special.def("j0", &hala_j0);
    special.def("j1", &hala_j1);
    special.def("jn", &hala_jn);
    special.def("y0", &hala_y0);
    special.def("y1", &hala_y1);
    special.def("i0", &hala_i0);
    special.def("ellipk", &hala_ellipk);
    special.def("ellipe", &hala_ellipe);

    /* ── Stats submodule ────────────────────────────────────────── */
    auto stats = m.def_submodule("stats", "Statistics");
    stats.def("norm_pdf", &hala_norm_pdf);
    stats.def("norm_cdf", &hala_norm_cdf);
    stats.def("norm_ppf", &hala_norm_ppf);
    stats.def("t_pdf", &hala_t_pdf);
    stats.def("t_cdf", &hala_t_cdf);
    stats.def("chi2_cdf", &hala_chi2_cdf);
    stats.def("median", [](const HalaArray& x) { return hala_median(x.ptr); });
    stats.def("percentile", [](const HalaArray& x, double q) { return hala_percentile(x.ptr, q); });
    stats.def("skewness", [](const HalaArray& x) { return hala_skewness(x.ptr); });
    stats.def("kurtosis", [](const HalaArray& x) { return hala_kurtosis(x.ptr); });
    stats.def("cov", [](const HalaArray& X) { return HalaArray(hala_cov(X.ptr)); });
    stats.def("corrcoef", [](const HalaArray& X) { return HalaArray(hala_corrcoef(X.ptr)); });

    stats.def("ttest_1samp", [](const HalaArray& x, double popmean) {
        auto r = hala_ttest_1samp(x.ptr, popmean);
        return py::make_tuple(r.statistic, r.pvalue);
    });
    stats.def("ttest_ind", [](const HalaArray& x, const HalaArray& y) {
        auto r = hala_ttest_ind(x.ptr, y.ptr);
        return py::make_tuple(r.statistic, r.pvalue);
    });

    /* ── Signal submodule ───────────────────────────────────────── */
    auto signal = m.def_submodule("signal", "Signal processing");
    signal.def("convolve", [](const HalaArray& a, const HalaArray& b, std::string mode) {
        return HalaArray(hala_convolve(a.ptr, b.ptr, mode.c_str()));
    }, py::arg("a"), py::arg("b"), py::arg("mode") = "full");

    signal.def("hamming", [](int64_t n) { return HalaArray(hala_window_hamming(n)); });
    signal.def("hanning", [](int64_t n) { return HalaArray(hala_window_hanning(n)); });
    signal.def("blackman", [](int64_t n) { return HalaArray(hala_window_blackman(n)); });

    /* ── Image submodule ────────────────────────────────────────── */
    auto image = m.def_submodule("image", "Image processing");
    image.def("gaussian_blur", [](const HalaArray& img, double sigma, int32_t ksize) {
        return HalaArray(hala_gaussian_blur(img.ptr, sigma, ksize));
    }, py::arg("img"), py::arg("sigma"), py::arg("ksize") = 0);
    image.def("sobel", [](const HalaArray& img, int32_t axis) {
        return HalaArray(hala_sobel(img.ptr, axis));
    });
    image.def("resize", [](const HalaArray& img, int64_t h, int64_t w, std::string interp) {
        return HalaArray(hala_resize(img.ptr, h, w, interp.c_str()));
    }, py::arg("img"), py::arg("h"), py::arg("w"), py::arg("interp") = "bilinear");

    /* ── Version info ───────────────────────────────────────────── */
    m.def("version", &hala_version);
    m.def("simd_name", &hala_simd_name);
}
