#pragma once

#include "hola/algo/descriptors.h"

#include <span>

namespace hola::algo {

enum class DispatchMode : i32 {
    Auto = 0,
    Scalar,
};

enum class SimdBackend : i32 {
    Scalar = 0,
    Sse2,
    Avx2,
    Avx512,
};

struct NumericPacketContract {
    i32 abi_version = kDescriptorAbiVersion;
    ScalarType scalar = ScalarType::Unknown;
    DeviceType device = DeviceType::Host;
    SimdBackend backend = SimdBackend::Scalar;
    i64 lane_count = 0;
    i64 alignment_bytes = 0;

    bool is_valid() const;
    bool uses_packet_path() const;
};

NumericPacketContract packet_contract(
    ScalarType scalar,
    DispatchMode mode = DispatchMode::Auto);

f64 sum(const f32* data, const ViewDescriptor& view, DispatchMode mode = DispatchMode::Auto);
f64 sum(const f64* data, const ViewDescriptor& view, DispatchMode mode = DispatchMode::Auto);

f64 dot(
    const f32* lhs_data,
    const ViewDescriptor& lhs_view,
    const f32* rhs_data,
    const ViewDescriptor& rhs_view,
    DispatchMode mode = DispatchMode::Auto);
f64 dot(
    const f64* lhs_data,
    const ViewDescriptor& lhs_view,
    const f64* rhs_data,
    const ViewDescriptor& rhs_view,
    DispatchMode mode = DispatchMode::Auto);

f64 l2_norm(const f32* data, const ViewDescriptor& view, DispatchMode mode = DispatchMode::Auto);
f64 l2_norm(const f64* data, const ViewDescriptor& view, DispatchMode mode = DispatchMode::Auto);

void axpy(
    f32 alpha,
    const f32* x_data,
    const ViewDescriptor& x_view,
    f32* y_data,
    const ViewDescriptor& y_view,
    DispatchMode mode = DispatchMode::Auto);
void axpy(
    f64 alpha,
    const f64* x_data,
    const ViewDescriptor& x_view,
    f64* y_data,
    const ViewDescriptor& y_view,
    DispatchMode mode = DispatchMode::Auto);

f64 sum(std::span<const f32> values, DispatchMode mode = DispatchMode::Auto);
f64 sum(std::span<const f64> values, DispatchMode mode = DispatchMode::Auto);

f64 dot(std::span<const f32> lhs, std::span<const f32> rhs, DispatchMode mode = DispatchMode::Auto);
f64 dot(std::span<const f64> lhs, std::span<const f64> rhs, DispatchMode mode = DispatchMode::Auto);

f64 l2_norm(std::span<const f32> values, DispatchMode mode = DispatchMode::Auto);
f64 l2_norm(std::span<const f64> values, DispatchMode mode = DispatchMode::Auto);

void axpy(
    f32 alpha,
    std::span<const f32> x,
    std::span<f32> y,
    DispatchMode mode = DispatchMode::Auto);
void axpy(
    f64 alpha,
    std::span<const f64> x,
    std::span<f64> y,
    DispatchMode mode = DispatchMode::Auto);

} // namespace hola::algo
