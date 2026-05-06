// hola/ml/quantize.cpp - Tensor quantization implementation
#include "hola/ml/quantize.h"
#include "hola/ml/ops.h"
#include <cmath>
#include <algorithm>
#include <limits>

namespace hola::ml {

static void get_dtype_range(DataType dt, f32& out_min, f32& out_max) {
    switch (dt) {
        case DataType::Int8:
            out_min = -128.0f;
            out_max = 127.0f;
            break;
        case DataType::UInt8:
            out_min = 0.0f;
            out_max = 255.0f;
            break;
        default:
            out_min = 0.0f;
            out_max = 1.0f;
            break;
    }
}

QuantizeInfo compute_quantize_info(const Tensor& input, DataType target) {
    QuantizeInfo info;
    if (input.dtype() != DataType::Float32 || input.numel() == 0) {
        return info;
    }

    const f32* p = input.data_f32();
    i64 n = input.numel();

    f32 fmin = std::numeric_limits<f32>::infinity();
    f32 fmax = -std::numeric_limits<f32>::infinity();
    for (i64 i = 0; i < n; ++i) {
        if (p[i] < fmin) fmin = p[i];
        if (p[i] > fmax) fmax = p[i];
    }

    info.min_val = fmin;
    info.max_val = fmax;

    f32 t_min, t_max;
    get_dtype_range(target, t_min, t_max);

    f32 range = fmax - fmin;
    if (range < 1e-10f) range = 1e-10f;

    info.scale = range / (t_max - t_min);
    if (info.scale < 1e-10f) info.scale = 1e-10f;

    info.zero_point = static_cast<i32>(std::round(-fmin / info.scale + t_min));
    // Clamp zero_point to target range
    info.zero_point = std::max(static_cast<i32>(t_min),
                               std::min(static_cast<i32>(t_max), info.zero_point));

    return info;
}

Result<Tensor> quantize(const Tensor& input, const QuantizeParams& params) {
    if (input.dtype() != DataType::Float32) {
        return Status::invalid_argument("quantize: input must be Float32", "ml");
    }
    if (params.target_dtype != DataType::Int8 && params.target_dtype != DataType::UInt8) {
        return Status::invalid_argument("quantize: target must be Int8 or UInt8", "ml");
    }
    if (input.numel() == 0) {
        return Status::invalid_argument("quantize: input is empty", "ml");
    }

    f32 t_min, t_max;
    get_dtype_range(params.target_dtype, t_min, t_max);

    const f32* src = input.data_f32();
    i64 n = input.numel();

    auto r = Tensor::create(input.shape(), params.target_dtype);
    if (!r.ok()) return r.error();
    auto& out = r.value();

    if (params.per_channel && input.ndim() >= 1) {
        // Per-channel quantization along first dimension
        i32 channels = input.dim(0);
        i64 channel_size = n / channels;

        for (i32 c = 0; c < channels; ++c) {
            const f32* ch_src = src + c * channel_size;

            // Compute per-channel min/max
            f32 fmin = std::numeric_limits<f32>::infinity();
            f32 fmax = -std::numeric_limits<f32>::infinity();
            for (i64 i = 0; i < channel_size; ++i) {
                if (ch_src[i] < fmin) fmin = ch_src[i];
                if (ch_src[i] > fmax) fmax = ch_src[i];
            }

            f32 range = fmax - fmin;
            if (range < 1e-10f) range = 1e-10f;
            f32 scale = range / (t_max - t_min);
            if (scale < 1e-10f) scale = 1e-10f;
            i32 zp = static_cast<i32>(std::round(-fmin / scale + t_min));
            zp = std::max(static_cast<i32>(t_min), std::min(static_cast<i32>(t_max), zp));

            if (params.target_dtype == DataType::Int8) {
                auto* dst = reinterpret_cast<i8*>(out.data()) + c * channel_size;
                for (i64 i = 0; i < channel_size; ++i) {
                    f32 v = std::round(ch_src[i] / scale) + static_cast<f32>(zp);
                    v = std::max(t_min, std::min(t_max, v));
                    dst[i] = static_cast<i8>(v);
                }
            } else {
                auto* dst = reinterpret_cast<u8*>(out.data()) + c * channel_size;
                for (i64 i = 0; i < channel_size; ++i) {
                    f32 v = std::round(ch_src[i] / scale) + static_cast<f32>(zp);
                    v = std::max(t_min, std::min(t_max, v));
                    dst[i] = static_cast<u8>(v);
                }
            }
        }
    } else {
        // Global quantization
        QuantizeInfo info = compute_quantize_info(input, params.target_dtype);

        if (params.target_dtype == DataType::Int8) {
            auto* dst = reinterpret_cast<i8*>(out.data());
            for (i64 i = 0; i < n; ++i) {
                f32 v = std::round(src[i] / info.scale) + static_cast<f32>(info.zero_point);
                v = std::max(t_min, std::min(t_max, v));
                dst[i] = static_cast<i8>(v);
            }
        } else {
            auto* dst = reinterpret_cast<u8*>(out.data());
            for (i64 i = 0; i < n; ++i) {
                f32 v = std::round(src[i] / info.scale) + static_cast<f32>(info.zero_point);
                v = std::max(t_min, std::min(t_max, v));
                dst[i] = static_cast<u8>(v);
            }
        }
    }

    return out;
}

Result<Tensor> dequantize(const Tensor& input, const QuantizeInfo& info) {
    if (input.dtype() != DataType::Int8 && input.dtype() != DataType::UInt8) {
        return Status::invalid_argument("dequantize: input must be Int8 or UInt8", "ml");
    }
    if (input.numel() == 0) {
        return Status::invalid_argument("dequantize: input is empty", "ml");
    }

    auto r = Tensor::create(input.shape(), DataType::Float32);
    if (!r.ok()) return r.error();
    auto& out = r.value();
    f32* dst = out.data_f32();
    i64 n = input.numel();

    if (input.dtype() == DataType::Int8) {
        const auto* src = reinterpret_cast<const i8*>(input.data());
        for (i64 i = 0; i < n; ++i) {
            dst[i] = (static_cast<f32>(src[i]) - static_cast<f32>(info.zero_point)) * info.scale;
        }
    } else {
        const auto* src = reinterpret_cast<const u8*>(input.data());
        for (i64 i = 0; i < n; ++i) {
            dst[i] = (static_cast<f32>(src[i]) - static_cast<f32>(info.zero_point)) * info.scale;
        }
    }

    return out;
}

Result<TensorStore> quantize_weights(const TensorStore& weights, const QuantizeParams& params) {
    TensorStore result;
    auto names = weights.names();
    for (auto& name : names) {
        const Tensor* t = weights.get(name);
        if (!t) continue;

        if (t->dtype() == DataType::Float32) {
            auto qr = quantize(*t, params);
            if (!qr.ok()) return qr.error();
            result.add(name, qr.value());
        } else {
            result.add(name, *t);
        }
    }
    return result;
}

QuantizeSavings estimate_savings(const TensorStore& weights, DataType target) {
    QuantizeSavings savings;
    i32 target_elem_size = dtype_size(target);

    auto names = weights.names();
    for (auto& name : names) {
        const Tensor* t = weights.get(name);
        if (!t) continue;
        savings.original_bytes += t->byte_size();
        if (t->dtype() == DataType::Float32) {
            savings.quantized_bytes += t->numel() * target_elem_size;
        } else {
            savings.quantized_bytes += t->byte_size();
        }
    }

    if (savings.quantized_bytes > 0) {
        savings.compression_ratio = static_cast<f64>(savings.original_bytes)
                                  / static_cast<f64>(savings.quantized_bytes);
    }

    return savings;
}

} // namespace hola::ml
