#include "hola/algo/descriptors.h"

#include <cstddef>
#include <limits>

namespace hola::algo {

namespace {

constexpr i64 kI64Max = std::numeric_limits<i64>::max();

bool is_power_of_two(i64 value) {
    return value > 0 && (value & (value - 1)) == 0;
}

bool checked_add_non_negative(i64 lhs, i64 rhs, i64& out) {
    if (lhs < 0 || rhs < 0 || lhs > kI64Max - rhs) {
        return false;
    }
    out = lhs + rhs;
    return true;
}

bool checked_mul_non_negative(i64 lhs, i64 rhs, i64& out) {
    if (lhs < 0 || rhs < 0) {
        return false;
    }
    if (lhs == 0 || rhs == 0) {
        out = 0;
        return true;
    }
    if (lhs > kI64Max / rhs) {
        return false;
    }
    out = lhs * rhs;
    return true;
}

bool is_valid_layout_order(LayoutOrder order) {
    switch (order) {
        case LayoutOrder::Explicit:
        case LayoutOrder::RowMajor:
        case LayoutOrder::ColumnMajor:
            return true;
        default:
            return false;
    }
}

bool is_valid_ownership_model(OwnershipModel ownership) {
    switch (ownership) {
        case OwnershipModel::Borrowed:
        case OwnershipModel::Shared:
        case OwnershipModel::Owned:
            return true;
        default:
            return false;
    }
}

bool is_valid_device_type(DeviceType device) {
    switch (device) {
        case DeviceType::Host:
        case DeviceType::Vulkan:
        case DeviceType::D3D12:
        case DeviceType::Metal:
            return true;
        default:
            return false;
    }
}

bool is_valid_access_mode(AccessMode access) {
    switch (access) {
        case AccessMode::ReadOnly:
        case AccessMode::ReadWrite:
            return true;
        default:
            return false;
    }
}

bool strides_match(
    const std::array<i64, kMaxDescriptorRank>& lhs,
    const std::array<i64, kMaxDescriptorRank>& rhs,
    i32 rank) {
    for (i32 axis = 0; axis < rank; ++axis) {
        if (lhs[axis] != rhs[axis]) {
            return false;
        }
    }
    return true;
}

} // namespace

ShapeDescriptor ShapeDescriptor::from_dims(std::initializer_list<i64> dims) {
    ShapeDescriptor shape;
    if (dims.size() > static_cast<size_t>(kMaxDescriptorRank)) {
        shape.rank = -1;
        return shape;
    }

    shape.rank = static_cast<i32>(dims.size());
    i32 axis = 0;
    for (i64 dim : dims) {
        shape.extents[axis++] = dim;
    }
    return shape;
}

bool ShapeDescriptor::is_valid() const {
    if (abi_version != kDescriptorAbiVersion) {
        return false;
    }
    if (rank < 0 || rank > kMaxDescriptorRank) {
        return false;
    }

    for (i32 axis = 0; axis < rank; ++axis) {
        if (extents[axis] <= 0) {
            return false;
        }
    }

    return true;
}

i64 ShapeDescriptor::element_count() const {
    if (!is_valid()) {
        return 0;
    }

    i64 total = 1;
    for (i32 axis = 0; axis < rank; ++axis) {
        if (!checked_mul_non_negative(total, extents[axis], total)) {
            return 0;
        }
    }
    return total;
}

bool LayoutDescriptor::is_valid() const {
    if (abi_version != kDescriptorAbiVersion || !is_valid_layout_order(order)
        || !shape.is_valid() || byte_offset < 0) {
        return false;
    }

    for (i32 axis = 0; axis < shape.rank; ++axis) {
        if (shape.extents[axis] > 1 && strides[axis] <= 0) {
            return false;
        }
        if (shape.extents[axis] == 1 && strides[axis] < 0) {
            return false;
        }
    }

    return true;
}

bool LayoutDescriptor::is_contiguous() const {
    if (!is_valid()) {
        return false;
    }

    const auto row_major = LayoutDescriptor::contiguous(shape, LayoutOrder::RowMajor);
    const auto column_major = LayoutDescriptor::contiguous(shape, LayoutOrder::ColumnMajor);

    if (order == LayoutOrder::RowMajor) {
        return row_major.is_valid() && strides_match(strides, row_major.strides, shape.rank);
    }
    if (order == LayoutOrder::ColumnMajor) {
        return column_major.is_valid()
            && strides_match(strides, column_major.strides, shape.rank);
    }
    return (row_major.is_valid() && strides_match(strides, row_major.strides, shape.rank))
        || (column_major.is_valid() && strides_match(strides, column_major.strides, shape.rank));
}

i64 LayoutDescriptor::required_elements() const {
    if (!is_valid()) {
        return 0;
    }

    if (shape.rank == 0) {
        return 1;
    }

    i64 max_index = 0;
    for (i32 axis = 0; axis < shape.rank; ++axis) {
        const i64 axis_span = shape.extents[axis] - 1;
        i64 contribution = 0;
        if (!checked_mul_non_negative(axis_span, strides[axis], contribution)) {
            return 0;
        }
        if (!checked_add_non_negative(max_index, contribution, max_index)) {
            return 0;
        }
    }

    i64 required = 0;
    return checked_add_non_negative(max_index, 1, required) ? required : 0;
}

i64 LayoutDescriptor::required_bytes(i64 element_size) const {
    if (!is_valid() || element_size <= 0) {
        return 0;
    }

    const i64 elements = required_elements();
    if (elements <= 0) {
        return 0;
    }

    i64 payload_bytes = 0;
    i64 total_bytes = 0;
    if (!checked_mul_non_negative(elements, element_size, payload_bytes)) {
        return 0;
    }
    return checked_add_non_negative(byte_offset, payload_bytes, total_bytes) ? total_bytes : 0;
}

LayoutDescriptor LayoutDescriptor::contiguous(const ShapeDescriptor& shape, LayoutOrder order) {
    LayoutDescriptor layout;
    layout.order = order;
    layout.shape = shape;

    if (!is_valid_layout_order(order) || !shape.is_valid()) {
        return layout;
    }

    if (order == LayoutOrder::ColumnMajor) {
        i64 stride = 1;
        for (i32 axis = 0; axis < shape.rank; ++axis) {
            layout.strides[axis] = stride;
            if (!checked_mul_non_negative(stride, shape.extents[axis], stride)) {
                layout.abi_version = 0;
                return layout;
            }
        }
        return layout;
    }

    i64 stride = 1;
    for (i32 axis = shape.rank - 1; axis >= 0; --axis) {
        layout.strides[axis] = stride;
        if (!checked_mul_non_negative(stride, shape.extents[axis], stride)) {
            layout.abi_version = 0;
            return layout;
        }
    }

    return layout;
}

LayoutDescriptor LayoutDescriptor::contiguous_row_major(const ShapeDescriptor& shape) {
    return contiguous(shape, LayoutOrder::RowMajor);
}

bool ViewDescriptor::is_valid() const {
    if (abi_version != kDescriptorAbiVersion || !layout.is_valid() || !is_power_of_two(alignment)
        || element_size <= 0) {
        return false;
    }

    if (!is_valid_ownership_model(ownership) || !is_valid_device_type(device)) {
        return false;
    }

    const i64 canonical_size = scalar_type_size(scalar);
    if (canonical_size == 0 || canonical_size != element_size) {
        return false;
    }

    if (byte_capacity < 0) {
        return false;
    }

    return fits_capacity();
}

i64 ViewDescriptor::required_bytes() const {
    return layout.required_bytes(element_size);
}

bool ViewDescriptor::fits_capacity() const {
    const i64 required = required_bytes();
    return required > 0 && (byte_capacity == 0 || required <= byte_capacity);
}

bool BufferViewDesc::is_valid() const {
    if (abi_version != kDescriptorAbiVersion) {
        return false;
    }
    if (!is_valid_device_type(device) || !is_valid_access_mode(access)) {
        return false;
    }
    return byte_offset >= 0 && byte_size >= 0;
}

i64 BufferViewDesc::end_offset() const {
    if (!is_valid()) {
        return 0;
    }

    i64 end_offset = 0;
    return checked_add_non_negative(byte_offset, byte_size, end_offset) ? end_offset : 0;
}

bool BatchDescriptor::is_valid() const {
    if (abi_version != kDescriptorAbiVersion) {
        return false;
    }
    if (batch_count <= 0) {
        return false;
    }

    if (batch_count > 1 && item_stride_bytes <= 0) {
        return false;
    }

    return item_stride_bytes >= 0;
}

bool DenseDescriptor::is_valid() const {
    if (abi_version != kDescriptorAbiVersion || !view.is_valid() || !batch.is_valid()) {
        return false;
    }

    const i64 item_bytes = view.required_bytes();
    if (item_bytes <= 0 || (batch.batch_count > 1 && batch.item_stride_bytes < item_bytes)) {
        return false;
    }

    const i64 total_bytes = required_bytes();
    if (total_bytes <= 0) {
        return false;
    }

    if (view.byte_capacity > 0 && total_bytes > view.byte_capacity) {
        return false;
    }

    return true;
}

i64 DenseDescriptor::logical_element_count() const {
    if (!view.layout.shape.is_valid() || !batch.is_valid()) {
        return 0;
    }

    const i64 item_elements = view.layout.shape.element_count();
    i64 total_elements = 0;
    return item_elements > 0
            && checked_mul_non_negative(item_elements, batch.batch_count, total_elements)
        ? total_elements
        : 0;
}

i64 DenseDescriptor::required_bytes() const {
    if (!view.layout.is_valid() || !batch.is_valid()) {
        return 0;
    }

    const i64 item_bytes = view.required_bytes();
    if (item_bytes <= 0) {
        return 0;
    }
    if (batch.batch_count <= 1) {
        return item_bytes;
    }

    i64 batch_prefix = 0;
    i64 total_bytes = 0;
    return checked_mul_non_negative(batch.batch_count - 1, batch.item_stride_bytes, batch_prefix)
            && checked_add_non_negative(batch_prefix, item_bytes, total_bytes)
        ? total_bytes
        : 0;
}

bool SparseDescriptor::is_valid() const {
    if (abi_version != kDescriptorAbiVersion) {
        return false;
    }
    if (rows <= 0 || cols <= 0 || nonzeros < 0 || index_count != nonzeros) {
        return false;
    }

    if (scalar_type_size(value_type) <= 0) {
        return false;
    }

    if (index_type != ScalarType::I32 && index_type != ScalarType::I64) {
        return false;
    }

    if (outer_count != pointer_count()) {
        return false;
    }

    const i64 pointer_bytes = required_pointer_bytes();
    const i64 index_bytes = required_index_bytes();
    const i64 value_bytes = required_value_bytes();
    if (pointer_bytes <= 0 || index_bytes < 0 || value_bytes < 0) {
        return false;
    }

    if (pointer_capacity_bytes > 0 && pointer_capacity_bytes < pointer_bytes) {
        return false;
    }
    if (index_capacity_bytes > 0 && index_capacity_bytes < index_bytes) {
        return false;
    }
    if (value_capacity_bytes > 0 && value_capacity_bytes < value_bytes) {
        return false;
    }

    return true;
}

i64 SparseDescriptor::pointer_count() const {
    i64 count = 0;
    switch (format) {
        case SparseFormat::Csr:
            return checked_add_non_negative(rows, 1, count) ? count : 0;
        case SparseFormat::Csc:
            return checked_add_non_negative(cols, 1, count) ? count : 0;
        case SparseFormat::Coo:
            return nonzeros;
        default:
            return 0;
    }
}

i64 SparseDescriptor::required_pointer_bytes() const {
    const i64 index_size = scalar_type_size(index_type);
    const i64 count = pointer_count();
    i64 required_bytes = 0;
    return index_size > 0 && count > 0 && checked_mul_non_negative(count, index_size, required_bytes)
        ? required_bytes
        : 0;
}

i64 SparseDescriptor::required_index_bytes() const {
    const i64 index_size = scalar_type_size(index_type);
    if (index_size <= 0) {
        return 0;
    }
    i64 required_bytes = 0;
    return checked_mul_non_negative(nonzeros, index_size, required_bytes) ? required_bytes : -1;
}

i64 SparseDescriptor::required_value_bytes() const {
    const i64 value_size = scalar_type_size(value_type);
    if (value_size <= 0) {
        return 0;
    }
    i64 required_bytes = 0;
    return checked_mul_non_negative(nonzeros, value_size, required_bytes) ? required_bytes : -1;
}

RuntimeDescriptorContract runtime_descriptor_contract() {
    RuntimeDescriptorContract contract;
    contract.shape_descriptor_size = static_cast<i32>(sizeof(ShapeDescriptor));
    contract.shape_rank_offset = static_cast<i32>(offsetof(ShapeDescriptor, rank));
    contract.layout_descriptor_size = static_cast<i32>(sizeof(LayoutDescriptor));
    contract.layout_shape_offset = static_cast<i32>(offsetof(LayoutDescriptor, shape));
    contract.layout_strides_offset = static_cast<i32>(offsetof(LayoutDescriptor, strides));
    contract.view_descriptor_size = static_cast<i32>(sizeof(ViewDescriptor));
    contract.view_layout_offset = static_cast<i32>(offsetof(ViewDescriptor, layout));
    contract.buffer_view_descriptor_size = static_cast<i32>(sizeof(BufferViewDesc));
    contract.buffer_view_offset_field = static_cast<i32>(offsetof(BufferViewDesc, byte_offset));
    contract.dense_descriptor_size = static_cast<i32>(sizeof(DenseDescriptor));
    contract.dense_batch_offset = static_cast<i32>(offsetof(DenseDescriptor, batch));
    contract.sparse_descriptor_size = static_cast<i32>(sizeof(SparseDescriptor));
    contract.sparse_pointer_capacity_offset =
        static_cast<i32>(offsetof(SparseDescriptor, pointer_capacity_bytes));
    contract.batch_descriptor_size = static_cast<i32>(sizeof(BatchDescriptor));
    return contract;
}

} // namespace hola::algo
