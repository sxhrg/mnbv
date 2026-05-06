#include "test_framework.h"

#include "hola/algo/descriptors.h"
#include "hola/core/buffer.h"

#include <cstddef>
#include <limits>
#include <type_traits>

using namespace hola;

static_assert(std::is_trivially_copyable_v<algo::ShapeDescriptor>);
static_assert(std::is_trivially_copyable_v<algo::LayoutDescriptor>);
static_assert(std::is_trivially_copyable_v<algo::ViewDescriptor>);
static_assert(std::is_trivially_copyable_v<algo::BufferViewDesc>);
static_assert(std::is_trivially_copyable_v<algo::BatchDescriptor>);
static_assert(std::is_trivially_copyable_v<algo::DenseDescriptor>);
static_assert(std::is_trivially_copyable_v<algo::SparseDescriptor>);
static_assert(std::is_standard_layout_v<algo::ShapeDescriptor>);
static_assert(std::is_standard_layout_v<algo::LayoutDescriptor>);
static_assert(std::is_standard_layout_v<algo::ViewDescriptor>);
static_assert(std::is_standard_layout_v<algo::BufferViewDesc>);
static_assert(std::is_standard_layout_v<algo::BatchDescriptor>);
static_assert(std::is_standard_layout_v<algo::DenseDescriptor>);
static_assert(std::is_standard_layout_v<algo::SparseDescriptor>);

TEST(algo_runtime_descriptor_contract_is_frozen) {
    ASSERT_EQ(algo::kDescriptorAbiVersion, 1);
    ASSERT_EQ(algo::ShapeDescriptor{}.abi_version, algo::kDescriptorAbiVersion);
    ASSERT_EQ(algo::LayoutDescriptor{}.abi_version, algo::kDescriptorAbiVersion);
    ASSERT_EQ(algo::ViewDescriptor{}.abi_version, algo::kDescriptorAbiVersion);
    ASSERT_EQ(algo::BufferViewDesc{}.abi_version, algo::kDescriptorAbiVersion);
    ASSERT_EQ(algo::BatchDescriptor{}.abi_version, algo::kDescriptorAbiVersion);
    ASSERT_EQ(algo::DenseDescriptor{}.abi_version, algo::kDescriptorAbiVersion);
    ASSERT_EQ(algo::SparseDescriptor{}.abi_version, algo::kDescriptorAbiVersion);
    return true;
}

TEST(algo_shape_descriptor_counts_scalar_and_tensor_elements) {
    const auto scalar = algo::ShapeDescriptor::scalar();
    ASSERT_TRUE(scalar.is_valid());
    ASSERT_EQ(scalar.element_count(), 1);

    const auto shape = algo::ShapeDescriptor::from_dims({2, 3, 4});
    ASSERT_TRUE(shape.is_valid());
    ASSERT_EQ(shape.rank, 3);
    ASSERT_EQ(shape.element_count(), 24);
    return true;
}

TEST(algo_shape_descriptor_rejects_non_positive_extents) {
    algo::ShapeDescriptor invalid;
    invalid.rank = 2;
    invalid.extents[0] = 2;
    invalid.extents[1] = 0;

    ASSERT_TRUE(!invalid.is_valid());
    ASSERT_EQ(invalid.element_count(), 0);
    return true;
}

TEST(algo_layout_descriptor_freezes_contiguous_row_major_semantics) {
    const auto shape = algo::ShapeDescriptor::from_dims({2, 3, 4});
    const auto layout = algo::LayoutDescriptor::contiguous_row_major(shape);

    ASSERT_TRUE(layout.is_valid());
    ASSERT_TRUE(layout.is_contiguous());
    ASSERT_EQ(layout.strides[0], 12);
    ASSERT_EQ(layout.strides[1], 4);
    ASSERT_EQ(layout.strides[2], 1);
    ASSERT_EQ(layout.required_elements(), 24);
    ASSERT_EQ(layout.required_bytes(4), 96);
    return true;
}

TEST(algo_layout_descriptor_contiguous_rejects_invalid_inputs_and_overflow) {
    algo::ShapeDescriptor invalid_rank;
    invalid_rank.rank = algo::kMaxDescriptorRank + 1;

    const auto invalid_layout =
        algo::LayoutDescriptor::contiguous(invalid_rank, algo::LayoutOrder::RowMajor);
    ASSERT_TRUE(!invalid_layout.is_valid());
    ASSERT_EQ(invalid_layout.required_elements(), 0);
    ASSERT_EQ(invalid_layout.required_bytes(4), 0);

    const auto invalid_order_layout = algo::LayoutDescriptor::contiguous(
        algo::ShapeDescriptor::from_dims({2, 4}),
        static_cast<algo::LayoutOrder>(99));
    ASSERT_TRUE(!invalid_order_layout.is_valid());
    ASSERT_TRUE(!invalid_order_layout.is_contiguous());

    const auto huge_extent = (std::numeric_limits<algo::i64>::max() / 2) + 1;
    const auto overflow_shape = algo::ShapeDescriptor::from_dims({huge_extent, 2});
    ASSERT_TRUE(overflow_shape.is_valid());
    ASSERT_EQ(overflow_shape.element_count(), 0);

    const auto overflow_layout = algo::LayoutDescriptor::contiguous_row_major(overflow_shape);
    ASSERT_TRUE(!overflow_layout.is_valid());
    ASSERT_EQ(overflow_layout.required_elements(), 0);
    ASSERT_EQ(overflow_layout.required_bytes(4), 0);
    return true;
}

TEST(algo_view_descriptor_validates_alignment_and_capacity) {
    const auto shape = algo::ShapeDescriptor::from_dims({2, 4});

    algo::ViewDescriptor view;
    view.scalar = algo::ScalarType::F32;
    view.layout = algo::LayoutDescriptor::contiguous_row_major(shape);
    view.element_size = 4;
    view.alignment = 16;
    view.byte_capacity = 32;

    ASSERT_TRUE(view.is_valid());
    ASSERT_EQ(view.required_bytes(), 32);
    ASSERT_TRUE(view.fits_capacity());

    view.byte_capacity = 31;
    ASSERT_TRUE(!view.is_valid());
    return true;
}

TEST(algo_view_descriptor_rejects_overflowed_byte_requirements) {
    algo::ViewDescriptor view;
    view.scalar = algo::ScalarType::F32;
    view.layout.order = algo::LayoutOrder::Explicit;
    view.layout.shape = algo::ShapeDescriptor::from_dims({2});
    view.layout.strides[0] = 1;
    view.layout.byte_offset = std::numeric_limits<algo::i64>::max() - 3;
    view.element_size = 4;
    view.alignment = 4;
    view.byte_capacity = std::numeric_limits<algo::i64>::max();

    ASSERT_TRUE(view.layout.is_valid());
    ASSERT_EQ(view.layout.required_elements(), 2);
    ASSERT_EQ(view.required_bytes(), 0);
    ASSERT_TRUE(!view.fits_capacity());
    ASSERT_TRUE(!view.is_valid());
    return true;
}

TEST(algo_runtime_descriptor_contract_reports_all_descriptor_sizes) {
    const auto contract = algo::runtime_descriptor_contract();

    ASSERT_EQ(contract.shape_descriptor_size, static_cast<i32>(sizeof(algo::ShapeDescriptor)));
    ASSERT_EQ(contract.shape_rank_offset, static_cast<i32>(offsetof(algo::ShapeDescriptor, rank)));
    ASSERT_EQ(contract.layout_descriptor_size, static_cast<i32>(sizeof(algo::LayoutDescriptor)));
    ASSERT_EQ(contract.layout_shape_offset, static_cast<i32>(offsetof(algo::LayoutDescriptor, shape)));
    ASSERT_EQ(
        contract.layout_strides_offset,
        static_cast<i32>(offsetof(algo::LayoutDescriptor, strides)));
    ASSERT_EQ(contract.view_descriptor_size, static_cast<i32>(sizeof(algo::ViewDescriptor)));
    ASSERT_EQ(contract.view_layout_offset, static_cast<i32>(offsetof(algo::ViewDescriptor, layout)));
    ASSERT_EQ(
        contract.buffer_view_descriptor_size,
        static_cast<i32>(sizeof(algo::BufferViewDesc)));
    ASSERT_EQ(
        contract.buffer_view_offset_field,
        static_cast<i32>(offsetof(algo::BufferViewDesc, byte_offset)));
    ASSERT_EQ(contract.dense_descriptor_size, static_cast<i32>(sizeof(algo::DenseDescriptor)));
    ASSERT_EQ(contract.dense_batch_offset, static_cast<i32>(offsetof(algo::DenseDescriptor, batch)));
    ASSERT_EQ(contract.sparse_descriptor_size, static_cast<i32>(sizeof(algo::SparseDescriptor)));
    ASSERT_EQ(
        contract.sparse_pointer_capacity_offset,
        static_cast<i32>(offsetof(algo::SparseDescriptor, pointer_capacity_bytes)));
    ASSERT_EQ(contract.batch_descriptor_size, static_cast<i32>(sizeof(algo::BatchDescriptor)));
    return true;
}

TEST(algo_runtime_descriptor_contract_rejects_unknown_enum_discriminants) {
    auto layout = algo::LayoutDescriptor::contiguous_row_major(
        algo::ShapeDescriptor::from_dims({2, 4}));
    layout.order = static_cast<algo::LayoutOrder>(99);
    ASSERT_TRUE(!layout.is_valid());

    algo::ViewDescriptor view;
    view.scalar = algo::ScalarType::F32;
    view.layout = algo::LayoutDescriptor::contiguous_row_major(
        algo::ShapeDescriptor::from_dims({2, 4}));
    view.element_size = 4;
    view.alignment = 16;
    view.device = static_cast<algo::DeviceType>(99);
    ASSERT_TRUE(!view.is_valid());

    view.device = algo::DeviceType::Host;
    view.ownership = static_cast<algo::OwnershipModel>(99);
    ASSERT_TRUE(!view.is_valid());

    algo::BufferViewDesc buffer_view;
    buffer_view.device = static_cast<algo::DeviceType>(99);
    ASSERT_TRUE(!buffer_view.is_valid());

    buffer_view.device = algo::DeviceType::Host;
    buffer_view.access = static_cast<algo::AccessMode>(99);
    ASSERT_TRUE(!buffer_view.is_valid());
    return true;
}

TEST(algo_dense_descriptor_tracks_batch_bytes_and_elements) {
    const auto shape = algo::ShapeDescriptor::from_dims({2, 3});

    algo::DenseDescriptor dense;
    dense.view.scalar = algo::ScalarType::F64;
    dense.view.layout = algo::LayoutDescriptor::contiguous(shape, algo::LayoutOrder::ColumnMajor);
    dense.view.element_size = algo::scalar_type_size(dense.view.scalar);
    dense.view.byte_capacity = 176;
    dense.batch.batch_count = 3;
    dense.batch.item_stride_bytes = 64;

    ASSERT_TRUE(dense.is_valid());
    ASSERT_TRUE(dense.view.layout.is_contiguous());
    ASSERT_EQ(dense.logical_element_count(), 18);
    ASSERT_EQ(dense.required_bytes(), 176);

    dense.view.byte_capacity = 128;
    ASSERT_TRUE(!dense.is_valid());
    return true;
}

TEST(algo_dense_descriptor_rejects_batch_stride_smaller_than_item_size) {
    algo::DenseDescriptor dense;
    dense.view.scalar = algo::ScalarType::F32;
    dense.view.layout = algo::LayoutDescriptor::contiguous(
        algo::ShapeDescriptor::from_dims({2, 4}),
        algo::LayoutOrder::RowMajor);
    dense.view.element_size = algo::scalar_type_size(dense.view.scalar);
    dense.batch.batch_count = 2;
    dense.batch.item_stride_bytes = 16;

    ASSERT_TRUE(!dense.is_valid());
    return true;
}

TEST(algo_dense_descriptor_rejects_overflowed_batch_requirements) {
    const auto max_i64 = std::numeric_limits<algo::i64>::max();

    algo::DenseDescriptor dense;
    dense.view.scalar = algo::ScalarType::F64;
    dense.view.layout = algo::LayoutDescriptor::contiguous_row_major(
        algo::ShapeDescriptor::from_dims({2, 3}));
    dense.view.element_size = algo::scalar_type_size(dense.view.scalar);
    dense.view.byte_capacity = max_i64;
    dense.batch.batch_count = (max_i64 / 6) + 1;
    dense.batch.item_stride_bytes = 64;

    ASSERT_EQ(dense.view.required_bytes(), 48);
    ASSERT_EQ(dense.logical_element_count(), 0);
    ASSERT_EQ(dense.required_bytes(), 0);
    ASSERT_TRUE(!dense.is_valid());
    return true;
}

TEST(algo_batch_descriptor_freezes_multi_batch_stride_rules) {
    algo::BatchDescriptor batch;
    batch.batch_count = 6;
    batch.item_stride_bytes = 128;
    ASSERT_TRUE(batch.is_valid());

    batch.item_stride_bytes = 0;
    ASSERT_TRUE(!batch.is_valid());

    batch.batch_count = 1;
    ASSERT_TRUE(batch.is_valid());
    return true;
}

TEST(algo_sparse_descriptor_freezes_csr_contract_counts) {
    algo::SparseDescriptor sparse;
    sparse.format = algo::SparseFormat::Csr;
    sparse.rows = 3;
    sparse.cols = 4;
    sparse.nonzeros = 5;
    sparse.outer_count = 4;
    sparse.index_count = 5;
    sparse.pointer_capacity_bytes = 16;
    sparse.index_capacity_bytes = 20;
    sparse.value_capacity_bytes = 40;
    sparse.value_type = algo::ScalarType::F64;
    sparse.index_type = algo::ScalarType::I32;

    ASSERT_TRUE(sparse.is_valid());
    ASSERT_EQ(sparse.pointer_count(), 4);
    ASSERT_EQ(sparse.required_pointer_bytes(), 16);
    ASSERT_EQ(sparse.required_index_bytes(), 20);
    ASSERT_EQ(sparse.required_value_bytes(), 40);
    return true;
}

TEST(algo_sparse_descriptor_rejects_invalid_outer_count_and_index_type) {
    algo::SparseDescriptor sparse;
    sparse.format = algo::SparseFormat::Csr;
    sparse.rows = 2;
    sparse.cols = 2;
    sparse.nonzeros = 3;
    sparse.outer_count = 2;
    sparse.index_count = 3;
    sparse.value_type = algo::ScalarType::F32;
    sparse.index_type = algo::ScalarType::F32;

    ASSERT_TRUE(!sparse.is_valid());
    sparse.index_type = algo::ScalarType::I64;
    ASSERT_TRUE(!sparse.is_valid());
    sparse.outer_count = 3;
    ASSERT_TRUE(sparse.is_valid());
    return true;
}

TEST(algo_sparse_descriptor_rejects_overflowed_capacity_math) {
    const auto huge_nonzeros = (std::numeric_limits<algo::i64>::max() / 4) + 1;

    algo::SparseDescriptor sparse;
    sparse.format = algo::SparseFormat::Csr;
    sparse.rows = 1;
    sparse.cols = 1;
    sparse.nonzeros = huge_nonzeros;
    sparse.outer_count = 2;
    sparse.index_count = huge_nonzeros;
    sparse.pointer_capacity_bytes = 8;
    sparse.index_capacity_bytes = std::numeric_limits<algo::i64>::max();
    sparse.value_capacity_bytes = std::numeric_limits<algo::i64>::max();
    sparse.value_type = algo::ScalarType::F32;
    sparse.index_type = algo::ScalarType::I32;

    ASSERT_EQ(sparse.pointer_count(), 2);
    ASSERT_EQ(sparse.required_pointer_bytes(), 8);
    ASSERT_EQ(sparse.required_index_bytes(), -1);
    ASSERT_EQ(sparse.required_value_bytes(), -1);
    ASSERT_TRUE(!sparse.is_valid());
    return true;
}

TEST(buffer_describe_view_bridges_runtime_storage_to_descriptor_surface) {
    auto buffer = Buffer::Alloc(64);
    ASSERT_TRUE(static_cast<bool>(buffer));

    auto slice = buffer->slice(16, 24);
    ASSERT_TRUE(static_cast<bool>(slice));

    const auto view = slice->describe_view();
    ASSERT_TRUE(view.is_valid());
    ASSERT_EQ(view.device, algo::DeviceType::Host);
    ASSERT_EQ(view.access, algo::AccessMode::ReadWrite);
    ASSERT_EQ(view.byte_offset, 16);
    ASSERT_EQ(view.byte_size, 24);
    ASSERT_EQ(view.end_offset(), 40);
    return true;
}
