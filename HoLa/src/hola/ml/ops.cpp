// hola/ml/ops.cpp - Basic tensor operations implementation
#include "hola/ml/ops.h"
#include <cmath>
#include <algorithm>
#include <cassert>
#include <limits>

namespace hola::ml {

static Status shape_mismatch() {
    return Status::invalid_argument("Tensor shapes do not match", "ml");
}

static Status not_f32() {
    return Status::invalid_argument("Operation requires Float32 tensors", "ml");
}

static Status check_elementwise(const Tensor& a, const Tensor& b) {
    if (a.dtype() != DataType::Float32 || b.dtype() != DataType::Float32)
        return not_f32();
    if (a.shape() != b.shape())
        return shape_mismatch();
    return {};
}

Result<Tensor> add(const Tensor& a, const Tensor& b) {
    auto s = check_elementwise(a, b);
    if (!s.ok()) return s;
    auto out = Tensor::zeros(a.shape());
    auto* pa = a.data_f32();
    auto* pb = b.data_f32();
    auto* po = out.data_f32();
    for (i64 i = 0; i < a.numel(); ++i) po[i] = pa[i] + pb[i];
    return out;
}

Result<Tensor> subtract(const Tensor& a, const Tensor& b) {
    auto s = check_elementwise(a, b);
    if (!s.ok()) return s;
    auto out = Tensor::zeros(a.shape());
    auto* pa = a.data_f32();
    auto* pb = b.data_f32();
    auto* po = out.data_f32();
    for (i64 i = 0; i < a.numel(); ++i) po[i] = pa[i] - pb[i];
    return out;
}

Result<Tensor> multiply(const Tensor& a, const Tensor& b) {
    auto s = check_elementwise(a, b);
    if (!s.ok()) return s;
    auto out = Tensor::zeros(a.shape());
    auto* pa = a.data_f32();
    auto* pb = b.data_f32();
    auto* po = out.data_f32();
    for (i64 i = 0; i < a.numel(); ++i) po[i] = pa[i] * pb[i];
    return out;
}

Result<Tensor> divide(const Tensor& a, const Tensor& b) {
    auto s = check_elementwise(a, b);
    if (!s.ok()) return s;
    auto out = Tensor::zeros(a.shape());
    auto* pa = a.data_f32();
    auto* pb = b.data_f32();
    auto* po = out.data_f32();
    for (i64 i = 0; i < a.numel(); ++i) po[i] = pa[i] / pb[i];
    return out;
}

Tensor add_scalar(const Tensor& a, f32 scalar) {
    assert(a.dtype() == DataType::Float32);
    auto out = a.clone();
    auto* p = out.data_f32();
    for (i64 i = 0; i < out.numel(); ++i) p[i] += scalar;
    return out;
}

Tensor multiply_scalar(const Tensor& a, f32 scalar) {
    assert(a.dtype() == DataType::Float32);
    auto out = a.clone();
    auto* p = out.data_f32();
    for (i64 i = 0; i < out.numel(); ++i) p[i] *= scalar;
    return out;
}

f32 sum(const Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    f32 s = 0.0f;
    for (i64 i = 0; i < t.numel(); ++i) s += p[i];
    return s;
}

f32 mean(const Tensor& t) {
    return sum(t) / static_cast<f32>(t.numel());
}

f32 max_val(const Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    f32 m = -std::numeric_limits<f32>::infinity();
    for (i64 i = 0; i < t.numel(); ++i) {
        if (p[i] > m) m = p[i];
    }
    return m;
}

f32 min_val(const Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    f32 m = std::numeric_limits<f32>::infinity();
    for (i64 i = 0; i < t.numel(); ++i) {
        if (p[i] < m) m = p[i];
    }
    return m;
}

i64 argmax(const Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    i64 idx = 0;
    f32 m = -std::numeric_limits<f32>::infinity();
    for (i64 i = 0; i < t.numel(); ++i) {
        if (p[i] > m) { m = p[i]; idx = i; }
    }
    return idx;
}

i64 argmin(const Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    i64 idx = 0;
    f32 m = std::numeric_limits<f32>::infinity();
    for (i64 i = 0; i < t.numel(); ++i) {
        if (p[i] < m) { m = p[i]; idx = i; }
    }
    return idx;
}

Result<Tensor> matmul(const Tensor& a, const Tensor& b) {
    if (a.dtype() != DataType::Float32 || b.dtype() != DataType::Float32)
        return not_f32();
    if (a.ndim() != 2 || b.ndim() != 2)
        return Status::invalid_argument("matmul requires 2D tensors", "ml");
    i32 M = a.dim(0), K = a.dim(1);
    i32 K2 = b.dim(0), N = b.dim(1);
    if (K != K2)
        return Status::invalid_argument("matmul: inner dimensions mismatch", "ml");

    auto out = Tensor::zeros({M, N});
    auto* pa = a.data_f32();
    auto* pb = b.data_f32();
    auto* po = out.data_f32();
    for (i32 i = 0; i < M; ++i) {
        for (i32 k = 0; k < K; ++k) {
            f32 aik = pa[i * K + k];
            for (i32 j = 0; j < N; ++j) {
                po[i * N + j] += aik * pb[k * N + j];
            }
        }
    }
    return out;
}

Result<Tensor> transpose(const Tensor& t) {
    if (t.dtype() != DataType::Float32)
        return not_f32();
    if (t.ndim() != 2)
        return Status::invalid_argument("transpose requires 2D tensor", "ml");
    i32 R = t.dim(0), C = t.dim(1);
    auto out = Tensor::zeros({C, R});
    auto* ps = t.data_f32();
    auto* pd = out.data_f32();
    for (i32 i = 0; i < R; ++i) {
        for (i32 j = 0; j < C; ++j) {
            pd[j * R + i] = ps[i * C + j];
        }
    }
    return out;
}

void relu(Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    for (i64 i = 0; i < t.numel(); ++i) {
        if (p[i] < 0.0f) p[i] = 0.0f;
    }
}

void sigmoid(Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    for (i64 i = 0; i < t.numel(); ++i) {
        p[i] = 1.0f / (1.0f + std::exp(-p[i]));
    }
}

void tanh_activation(Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    for (i64 i = 0; i < t.numel(); ++i) {
        p[i] = std::tanh(p[i]);
    }
}

void softmax(Tensor& t) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    i64 n = t.numel();
    if (n == 0) return;

    // If 1D or treat as flat: softmax over all elements
    if (t.ndim() <= 1) {
        f32 mx = *std::max_element(p, p + n);
        f32 s = 0.0f;
        for (i64 i = 0; i < n; ++i) {
            p[i] = std::exp(p[i] - mx);
            s += p[i];
        }
        for (i64 i = 0; i < n; ++i) p[i] /= s;
        return;
    }

    // For nD: softmax along last dimension
    i32 last_dim = t.dim(t.ndim() - 1);
    i64 outer = n / last_dim;
    for (i64 o = 0; o < outer; ++o) {
        f32* row = p + o * last_dim;
        f32 mx = *std::max_element(row, row + last_dim);
        f32 s = 0.0f;
        for (i32 j = 0; j < last_dim; ++j) {
            row[j] = std::exp(row[j] - mx);
            s += row[j];
        }
        for (i32 j = 0; j < last_dim; ++j) row[j] /= s;
    }
}

void clamp(Tensor& t, f32 lo, f32 hi) {
    assert(t.dtype() == DataType::Float32);
    auto* p = t.data_f32();
    for (i64 i = 0; i < t.numel(); ++i) {
        if (p[i] < lo) p[i] = lo;
        else if (p[i] > hi) p[i] = hi;
    }
}

} // namespace hola::ml
