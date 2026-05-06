#include "hola/algo/vector_ops.h"

#include <cstddef>
#include <cstdint>
#include <cmath>
#include <stdexcept>

namespace hola::algo {

namespace {

template <typename T>
struct VectorView {
    const T* data = nullptr;
    i64 length = 0;
    i64 stride = 1;
};

template <typename T>
struct MutableVectorView {
    T* data = nullptr;
    i64 length = 0;
    i64 stride = 1;
};

template <typename T>
constexpr ScalarType scalar_type_of();

template <>
constexpr ScalarType scalar_type_of<f32>() {
    return ScalarType::F32;
}

template <>
constexpr ScalarType scalar_type_of<f64>() {
    return ScalarType::F64;
}

SimdBackend host_simd_backend() {
#if defined(__AVX512F__)
    return SimdBackend::Avx512;
#elif defined(__AVX2__)
    return SimdBackend::Avx2;
#elif defined(__SSE2__) || defined(_M_X64) || (_M_IX86_FP >= 2)
    return SimdBackend::Sse2;
#else
    return SimdBackend::Scalar;
#endif
}

i64 lane_count_for(ScalarType scalar, SimdBackend backend) {
    switch (backend) {
        case SimdBackend::Avx512:
            return scalar == ScalarType::F32 ? 16 : scalar == ScalarType::F64 ? 8 : 0;
        case SimdBackend::Avx2:
            return scalar == ScalarType::F32 ? 8 : scalar == ScalarType::F64 ? 4 : 0;
        case SimdBackend::Sse2:
            return scalar == ScalarType::F32 ? 4 : scalar == ScalarType::F64 ? 2 : 0;
        case SimdBackend::Scalar:
        default:
            return scalar_type_size(scalar) > 0 ? 1 : 0;
    }
}

i64 alignment_for_backend(SimdBackend backend, ScalarType scalar) {
    switch (backend) {
        case SimdBackend::Avx512:
            return 64;
        case SimdBackend::Avx2:
            return 32;
        case SimdBackend::Sse2:
            return 16;
        case SimdBackend::Scalar:
        default:
            return scalar_type_size(scalar);
    }
}

template <typename T>
bool is_aligned_pointer(const T* data, i64 alignment_bytes) {
    return alignment_bytes > 0
        && (reinterpret_cast<std::uintptr_t>(data) % static_cast<std::uintptr_t>(alignment_bytes)) == 0;
}

template <typename T>
const T* typed_data_with_offset(const T* data, const ViewDescriptor& view) {
    const auto* bytes = reinterpret_cast<const std::byte*>(data);
    return reinterpret_cast<const T*>(bytes + view.layout.byte_offset);
}

template <typename T>
T* typed_data_with_offset(T* data, const ViewDescriptor& view) {
    auto* bytes = reinterpret_cast<std::byte*>(data);
    return reinterpret_cast<T*>(bytes + view.layout.byte_offset);
}

template <typename T>
VectorView<T> validate_vector_view(const T* data, const ViewDescriptor& view, const char* op_name) {
    if (data == nullptr) {
        throw std::invalid_argument(std::string(op_name) + " requires non-null data");
    }
    if (!view.is_valid()) {
        throw std::invalid_argument(std::string(op_name) + " requires a valid view descriptor");
    }
    if (view.device != DeviceType::Host || view.scalar != scalar_type_of<T>()) {
        throw std::invalid_argument(std::string(op_name) + " requires a host view with matching scalar type");
    }
    if (view.layout.shape.rank != 1) {
        throw std::invalid_argument(std::string(op_name) + " requires a rank-1 vector view");
    }
    if (view.layout.byte_offset % sizeof(T) != 0) {
        throw std::invalid_argument(std::string(op_name) + " requires byte offsets aligned to the element size");
    }

    const i64 length = view.layout.shape.extents[0];
    const i64 stride = view.layout.strides[0];
    if (length <= 0 || stride <= 0) {
        throw std::invalid_argument(std::string(op_name) + " requires positive vector extents and strides");
    }

    const T* typed_data = typed_data_with_offset(data, view);
    if (!is_aligned_pointer(typed_data, view.alignment)) {
        throw std::invalid_argument(std::string(op_name) + " requires runtime pointer alignment to match the view");
    }

    return {typed_data, length, stride};
}

template <typename T>
MutableVectorView<T> validate_mutable_vector_view(T* data, const ViewDescriptor& view, const char* op_name) {
    if (view.read_only) {
        throw std::invalid_argument(std::string(op_name) + " cannot write through a read-only view");
    }

    const auto validated = validate_vector_view(data, view, op_name);
    return {typed_data_with_offset(data, view), validated.length, validated.stride};
}

template <typename T>
void fallback_packet_contract_to_scalar(NumericPacketContract& contract) {
    contract.backend = SimdBackend::Scalar;
    contract.lane_count = 1;
    contract.alignment_bytes = sizeof(T);
}

template <typename T>
bool can_use_packet_path(
    const NumericPacketContract& contract,
    const ViewDescriptor& view,
    const T* data,
    i64 stride) {
    return contract.uses_packet_path()
        && stride == 1
        && view.alignment >= contract.alignment_bytes
        && is_aligned_pointer(data, contract.alignment_bytes);
}

template <typename T>
NumericPacketContract resolve_unary_packet_contract(
    DispatchMode mode,
    const ViewDescriptor& view,
    const VectorView<T>& values) {
    auto contract = packet_contract(scalar_type_of<T>(), mode);
    if (!can_use_packet_path(contract, view, values.data, values.stride)) {
        fallback_packet_contract_to_scalar<T>(contract);
    }
    return contract;
}

template <typename T>
NumericPacketContract resolve_binary_packet_contract(
    DispatchMode mode,
    const ViewDescriptor& lhs_view,
    const VectorView<T>& lhs,
    const ViewDescriptor& rhs_view,
    const T* rhs_data,
    i64 rhs_stride) {
    auto contract = packet_contract(scalar_type_of<T>(), mode);
    if (!(can_use_packet_path(contract, lhs_view, lhs.data, lhs.stride)
            && can_use_packet_path(contract, rhs_view, rhs_data, rhs_stride))) {
        fallback_packet_contract_to_scalar<T>(contract);
    }
    return contract;
}

template <typename T>
f64 accumulate_sum(const VectorView<T>& values, const NumericPacketContract& packet) {
    f64 total = 0.0;
    i64 index = 0;

    if (packet.uses_packet_path() && values.stride == 1) {
        for (; index + packet.lane_count <= values.length; index += packet.lane_count) {
            for (i64 lane = 0; lane < packet.lane_count; ++lane) {
                total += static_cast<f64>(values.data[index + lane]);
            }
        }
    }

    for (; index < values.length; ++index) {
        total += static_cast<f64>(values.data[index * values.stride]);
    }
    return total;
}

template <typename T>
f64 accumulate_dot(
    const VectorView<T>& lhs,
    const VectorView<T>& rhs,
    const NumericPacketContract& packet) {
    if (lhs.length != rhs.length) {
        throw std::invalid_argument("algo::dot requires matching vector lengths");
    }

    f64 total = 0.0;
    i64 index = 0;

    if (packet.uses_packet_path() && lhs.stride == 1 && rhs.stride == 1) {
        for (; index + packet.lane_count <= lhs.length; index += packet.lane_count) {
            for (i64 lane = 0; lane < packet.lane_count; ++lane) {
                total += static_cast<f64>(lhs.data[index + lane]) * static_cast<f64>(rhs.data[index + lane]);
            }
        }
    }

    for (; index < lhs.length; ++index) {
        total += static_cast<f64>(lhs.data[index * lhs.stride])
            * static_cast<f64>(rhs.data[index * rhs.stride]);
    }
    return total;
}

template <typename T>
void accumulate_axpy(
    T alpha,
    const VectorView<T>& x,
    MutableVectorView<T>& y,
    const NumericPacketContract& packet) {
    if (x.length != y.length) {
        throw std::invalid_argument("algo::axpy requires matching vector lengths");
    }

    i64 index = 0;

    if (packet.uses_packet_path() && x.stride == 1 && y.stride == 1) {
        for (; index + packet.lane_count <= x.length; index += packet.lane_count) {
            for (i64 lane = 0; lane < packet.lane_count; ++lane) {
                y.data[index + lane] += alpha * x.data[index + lane];
            }
        }
    }

    for (; index < x.length; ++index) {
        y.data[index * y.stride] += alpha * x.data[index * x.stride];
    }
}

template <typename T>
ViewDescriptor contiguous_view_for_span(std::span<const T> values) {
    ViewDescriptor view;
    view.scalar = scalar_type_of<T>();
    view.layout = LayoutDescriptor::contiguous_row_major(
        ShapeDescriptor::from_dims({static_cast<i64>(values.size())}));
    view.element_size = sizeof(T);
    view.alignment = alignof(T);
    view.byte_capacity = static_cast<i64>(values.size() * sizeof(T));
    view.read_only = true;
    return view;
}

template <typename T>
ViewDescriptor mutable_contiguous_view_for_span(std::span<T> values) {
    ViewDescriptor view;
    view.scalar = scalar_type_of<T>();
    view.layout = LayoutDescriptor::contiguous_row_major(
        ShapeDescriptor::from_dims({static_cast<i64>(values.size())}));
    view.element_size = sizeof(T);
    view.alignment = alignof(T);
    view.byte_capacity = static_cast<i64>(values.size() * sizeof(T));
    view.read_only = false;
    return view;
}

} // namespace

bool NumericPacketContract::is_valid() const {
    return abi_version == kDescriptorAbiVersion
        && device == DeviceType::Host
        && scalar_type_size(scalar) > 0
        && lane_count > 0
        && alignment_bytes >= scalar_type_size(scalar);
}

bool NumericPacketContract::uses_packet_path() const {
    return is_valid() && backend != SimdBackend::Scalar && lane_count > 1;
}

NumericPacketContract packet_contract(ScalarType scalar, DispatchMode mode) {
    NumericPacketContract contract;
    contract.scalar = scalar;

    const SimdBackend backend = mode == DispatchMode::Scalar
        ? SimdBackend::Scalar
        : host_simd_backend();
    contract.backend = backend;
    contract.lane_count = lane_count_for(scalar, backend);
    contract.alignment_bytes = alignment_for_backend(backend, scalar);

    if (!contract.is_valid()) {
        contract.backend = SimdBackend::Scalar;
        contract.lane_count = scalar_type_size(scalar) > 0 ? 1 : 0;
        contract.alignment_bytes = scalar_type_size(scalar);
    }

    return contract;
}

f64 sum(const f32* data, const ViewDescriptor& view, DispatchMode mode) {
    const auto values = validate_vector_view(data, view, "algo::sum");
    return accumulate_sum(values, resolve_unary_packet_contract(mode, view, values));
}

f64 sum(const f64* data, const ViewDescriptor& view, DispatchMode mode) {
    const auto values = validate_vector_view(data, view, "algo::sum");
    return accumulate_sum(values, resolve_unary_packet_contract(mode, view, values));
}

f64 dot(
    const f32* lhs_data,
    const ViewDescriptor& lhs_view,
    const f32* rhs_data,
    const ViewDescriptor& rhs_view,
    DispatchMode mode) {
    const auto lhs = validate_vector_view(lhs_data, lhs_view, "algo::dot");
    const auto rhs = validate_vector_view(rhs_data, rhs_view, "algo::dot");
    return accumulate_dot(lhs, rhs, resolve_binary_packet_contract(mode, lhs_view, lhs, rhs_view, rhs.data, rhs.stride));
}

f64 dot(
    const f64* lhs_data,
    const ViewDescriptor& lhs_view,
    const f64* rhs_data,
    const ViewDescriptor& rhs_view,
    DispatchMode mode) {
    const auto lhs = validate_vector_view(lhs_data, lhs_view, "algo::dot");
    const auto rhs = validate_vector_view(rhs_data, rhs_view, "algo::dot");
    return accumulate_dot(lhs, rhs, resolve_binary_packet_contract(mode, lhs_view, lhs, rhs_view, rhs.data, rhs.stride));
}

f64 l2_norm(const f32* data, const ViewDescriptor& view, DispatchMode mode) {
    const auto values = validate_vector_view(data, view, "algo::l2_norm");
    return std::sqrt(accumulate_dot(values, values, resolve_binary_packet_contract(mode, view, values, view, values.data, values.stride)));
}

f64 l2_norm(const f64* data, const ViewDescriptor& view, DispatchMode mode) {
    const auto values = validate_vector_view(data, view, "algo::l2_norm");
    return std::sqrt(accumulate_dot(values, values, resolve_binary_packet_contract(mode, view, values, view, values.data, values.stride)));
}

void axpy(
    f32 alpha,
    const f32* x_data,
    const ViewDescriptor& x_view,
    f32* y_data,
    const ViewDescriptor& y_view,
    DispatchMode mode) {
    const auto x = validate_vector_view(x_data, x_view, "algo::axpy");
    auto y = validate_mutable_vector_view(y_data, y_view, "algo::axpy");
    accumulate_axpy(alpha, x, y, resolve_binary_packet_contract(mode, x_view, x, y_view, y.data, y.stride));
}

void axpy(
    f64 alpha,
    const f64* x_data,
    const ViewDescriptor& x_view,
    f64* y_data,
    const ViewDescriptor& y_view,
    DispatchMode mode) {
    const auto x = validate_vector_view(x_data, x_view, "algo::axpy");
    auto y = validate_mutable_vector_view(y_data, y_view, "algo::axpy");
    accumulate_axpy(alpha, x, y, resolve_binary_packet_contract(mode, x_view, x, y_view, y.data, y.stride));
}

f64 sum(std::span<const f32> values, DispatchMode mode) {
    if (values.empty()) {
        return 0.0;
    }
    const auto view = contiguous_view_for_span(values);
    return sum(values.data(), view, mode);
}

f64 sum(std::span<const f64> values, DispatchMode mode) {
    if (values.empty()) {
        return 0.0;
    }
    const auto view = contiguous_view_for_span(values);
    return sum(values.data(), view, mode);
}

f64 dot(std::span<const f32> lhs, std::span<const f32> rhs, DispatchMode mode) {
    if (lhs.empty() && rhs.empty()) {
        return 0.0;
    }
    const auto lhs_view = contiguous_view_for_span(lhs);
    const auto rhs_view = contiguous_view_for_span(rhs);
    return dot(lhs.data(), lhs_view, rhs.data(), rhs_view, mode);
}

f64 dot(std::span<const f64> lhs, std::span<const f64> rhs, DispatchMode mode) {
    if (lhs.empty() && rhs.empty()) {
        return 0.0;
    }
    const auto lhs_view = contiguous_view_for_span(lhs);
    const auto rhs_view = contiguous_view_for_span(rhs);
    return dot(lhs.data(), lhs_view, rhs.data(), rhs_view, mode);
}

f64 l2_norm(std::span<const f32> values, DispatchMode mode) {
    if (values.empty()) {
        return 0.0;
    }
    const auto view = contiguous_view_for_span(values);
    return l2_norm(values.data(), view, mode);
}

f64 l2_norm(std::span<const f64> values, DispatchMode mode) {
    if (values.empty()) {
        return 0.0;
    }
    const auto view = contiguous_view_for_span(values);
    return l2_norm(values.data(), view, mode);
}

void axpy(f32 alpha, std::span<const f32> x, std::span<f32> y, DispatchMode mode) {
    if (x.empty() && y.empty()) {
        return;
    }
    const auto x_view = contiguous_view_for_span(x);
    const auto y_view = mutable_contiguous_view_for_span(y);
    axpy(alpha, x.data(), x_view, y.data(), y_view, mode);
}

void axpy(f64 alpha, std::span<const f64> x, std::span<f64> y, DispatchMode mode) {
    if (x.empty() && y.empty()) {
        return;
    }
    const auto x_view = contiguous_view_for_span(x);
    const auto y_view = mutable_contiguous_view_for_span(y);
    axpy(alpha, x.data(), x_view, y.data(), y_view, mode);
}

} // namespace hola::algo
