#pragma once

#include "hola/algo/types.h"

#include <array>
#include <initializer_list>

namespace hola::algo {

inline constexpr i32 kDescriptorAbiVersion = 1;
constexpr i32 kMaxDescriptorRank = 8;

enum class ScalarType : i32 {
    Unknown = 0,
    U8,
    U16,
    U32,
    I32,
    I64,
    F16,
    F32,
    F64,
};

enum class OwnershipModel : i32 {
    Borrowed = 0,
    Shared,
    Owned,
};

enum class DeviceType : i32 {
    Host = 0,
    Vulkan,
    D3D12,
    Metal,
};

enum class AccessMode : i32 {
    ReadOnly = 0,
    ReadWrite,
};

enum class SparseFormat : i32 {
    Csr = 0,
    Csc,
    Coo,
};

enum class LayoutOrder : i32 {
    Explicit = 0,
    RowMajor,
    ColumnMajor,
};

constexpr i64 scalar_type_size(ScalarType type) {
    switch (type) {
        case ScalarType::U8:
            return 1;
        case ScalarType::U16:
        case ScalarType::F16:
            return 2;
        case ScalarType::U32:
        case ScalarType::I32:
        case ScalarType::F32:
            return 4;
        case ScalarType::I64:
        case ScalarType::F64:
            return 8;
        case ScalarType::Unknown:
        default:
            return 0;
    }
}

struct ShapeDescriptor {
    i32 abi_version = kDescriptorAbiVersion;
    i32 rank = 0;
    std::array<i64, kMaxDescriptorRank> extents{};

    static constexpr ShapeDescriptor scalar() {
        return {};
    }

    static ShapeDescriptor from_dims(std::initializer_list<i64> dims);

    bool is_valid() const;
    i64 element_count() const;
};

struct LayoutDescriptor {
    i32 abi_version = kDescriptorAbiVersion;
    LayoutOrder order = LayoutOrder::Explicit;
    ShapeDescriptor shape;
    std::array<i64, kMaxDescriptorRank> strides{};
    i64 byte_offset = 0;

    bool is_valid() const;
    bool is_contiguous() const;
    i64 required_elements() const;
    i64 required_bytes(i64 element_size) const;

    static LayoutDescriptor contiguous(
        const ShapeDescriptor& shape,
        LayoutOrder order = LayoutOrder::RowMajor);
    static LayoutDescriptor contiguous_row_major(const ShapeDescriptor& shape);
};

struct ViewDescriptor {
    i32 abi_version = kDescriptorAbiVersion;
    ScalarType scalar = ScalarType::Unknown;
    LayoutDescriptor layout;
    OwnershipModel ownership = OwnershipModel::Borrowed;
    DeviceType device = DeviceType::Host;
    i64 element_size = 0;
    i64 alignment = 1;
    i64 byte_capacity = 0;
    bool read_only = false;

    bool is_valid() const;
    i64 required_bytes() const;
    bool fits_capacity() const;
};

struct BufferViewDesc {
    i32 abi_version = kDescriptorAbiVersion;
    DeviceType device = DeviceType::Host;
    AccessMode access = AccessMode::ReadWrite;
    i64 byte_offset = 0;
    i64 byte_size = 0;

    bool is_valid() const;
    i64 end_offset() const;
};

struct BatchDescriptor {
    i32 abi_version = kDescriptorAbiVersion;
    i64 batch_count = 1;
    i64 item_stride_bytes = 0;

    bool is_valid() const;
};

struct DenseDescriptor {
    i32 abi_version = kDescriptorAbiVersion;
    ViewDescriptor view;
    BatchDescriptor batch;

    bool is_valid() const;
    i64 logical_element_count() const;
    i64 required_bytes() const;
};

struct SparseDescriptor {
    i32 abi_version = kDescriptorAbiVersion;
    SparseFormat format = SparseFormat::Csr;
    i64 rows = 0;
    i64 cols = 0;
    i64 nonzeros = 0;
    i64 outer_count = 0;
    i64 index_count = 0;
    i64 pointer_capacity_bytes = 0;
    i64 index_capacity_bytes = 0;
    i64 value_capacity_bytes = 0;
    ScalarType value_type = ScalarType::Unknown;
    ScalarType index_type = ScalarType::Unknown;

    bool is_valid() const;
    i64 pointer_count() const;
    i64 required_pointer_bytes() const;
    i64 required_index_bytes() const;
    i64 required_value_bytes() const;
};

struct RuntimeDescriptorContract {
    i32 abi_version = kDescriptorAbiVersion;
    i32 max_rank = kMaxDescriptorRank;
    i32 shape_descriptor_size = 0;
    i32 shape_rank_offset = 0;
    i32 layout_descriptor_size = 0;
    i32 layout_shape_offset = 0;
    i32 layout_strides_offset = 0;
    i32 view_descriptor_size = 0;
    i32 view_layout_offset = 0;
    i32 buffer_view_descriptor_size = 0;
    i32 buffer_view_offset_field = 0;
    i32 dense_descriptor_size = 0;
    i32 dense_batch_offset = 0;
    i32 sparse_descriptor_size = 0;
    i32 sparse_pointer_capacity_offset = 0;
    i32 batch_descriptor_size = 0;
};

RuntimeDescriptorContract runtime_descriptor_contract();

} // namespace hola::algo
