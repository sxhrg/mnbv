#include "test_framework.h"

#include "hola/algo/descriptors.h"
#include "hola/algo/vector_ops.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace hola;

TEST(algo_vector_sum_and_dot_match_expected_values) {
    const std::vector<algo::f32> lhs = {1.0f, 2.0f, 3.0f};
    const std::vector<algo::f32> rhs = {4.0f, 5.0f, 6.0f};

    ASSERT_NEAR(algo::sum(std::span<const algo::f32>(lhs.data(), lhs.size())), 6.0, 1e-12);
    ASSERT_NEAR(
        algo::sum(std::span<const algo::f32>(lhs.data(), lhs.size()), algo::DispatchMode::Scalar),
        6.0,
        1e-12);
    ASSERT_NEAR(algo::dot(std::span<const algo::f32>(lhs.data(), lhs.size()),
                          std::span<const algo::f32>(rhs.data(), rhs.size())),
                32.0,
                1e-12);
    ASSERT_NEAR(
        algo::dot(
            std::span<const algo::f32>(lhs.data(), lhs.size()),
            std::span<const algo::f32>(rhs.data(), rhs.size()),
            algo::DispatchMode::Scalar),
        32.0,
        1e-12);
    return true;
}

TEST(algo_vector_l2_norm_matches_three_four_five_triangle) {
    const std::vector<algo::f64> values = {3.0, 4.0};
    ASSERT_NEAR(algo::l2_norm(std::span<const algo::f64>(values.data(), values.size())), 5.0, 1e-12);
    return true;
}

TEST(algo_vector_axpy_updates_target_in_place) {
    const std::vector<algo::f32> x = {1.0f, 2.0f, 3.0f};
    std::vector<algo::f32> y = {10.0f, 20.0f, 30.0f};

    algo::axpy(
        2.0f,
        std::span<const algo::f32>(x.data(), x.size()),
        std::span<algo::f32>(y.data(), y.size()));

    ASSERT_NEAR(y[0], 12.0f, 1e-6f);
    ASSERT_NEAR(y[1], 24.0f, 1e-6f);
    ASSERT_NEAR(y[2], 36.0f, 1e-6f);
    return true;
}

TEST(algo_vector_empty_reductions_are_zero_and_empty_axpy_is_noop) {
    const std::vector<algo::f64> empty;
    std::vector<algo::f64> target;

    ASSERT_NEAR(algo::sum(std::span<const algo::f64>(empty.data(), empty.size())), 0.0, 1e-12);
    ASSERT_NEAR(
        algo::dot(
            std::span<const algo::f64>(empty.data(), empty.size()),
            std::span<const algo::f64>(empty.data(), empty.size())),
        0.0,
        1e-12);
    ASSERT_NEAR(algo::l2_norm(std::span<const algo::f64>(empty.data(), empty.size())), 0.0, 1e-12);

    algo::axpy(
        1.0,
        std::span<const algo::f64>(empty.data(), empty.size()),
        std::span<algo::f64>(target.data(), target.size()));

    ASSERT_TRUE(target.empty());
    return true;
}

TEST(algo_vector_descriptor_backed_ops_support_strided_views) {
    std::vector<algo::f64> lhs_storage = {1.0, -1.0, 2.0, -1.0, 3.0, -1.0};
    std::vector<algo::f64> rhs_storage = {4.0, -1.0, 5.0, -1.0, 6.0, -1.0};
    std::vector<algo::f64> y_storage = {10.0, -1.0, 20.0, -1.0, 30.0, -1.0};

    algo::ViewDescriptor view;
    view.scalar = algo::ScalarType::F64;
    view.element_size = sizeof(algo::f64);
    view.alignment = alignof(algo::f64);
    view.byte_capacity = static_cast<algo::i64>(lhs_storage.size() * sizeof(algo::f64));
    view.layout.shape = algo::ShapeDescriptor::from_dims({3});
    view.layout.order = algo::LayoutOrder::Explicit;
    view.layout.strides[0] = 2;

    ASSERT_NEAR(algo::sum(lhs_storage.data(), view), 6.0, 1e-12);
    ASSERT_NEAR(algo::dot(lhs_storage.data(), view, rhs_storage.data(), view), 32.0, 1e-12);

    algo::axpy(2.0, lhs_storage.data(), view, y_storage.data(), view);
    ASSERT_NEAR(y_storage[0], 12.0, 1e-12);
    ASSERT_NEAR(y_storage[2], 24.0, 1e-12);
    ASSERT_NEAR(y_storage[4], 36.0, 1e-12);
    return true;
}

TEST(algo_vector_descriptor_ops_reject_invalid_view_contracts) {
    std::vector<algo::f64> values = {1.0, 2.0, 3.0};

    algo::ViewDescriptor base_view;
    base_view.scalar = algo::ScalarType::F64;
    base_view.element_size = sizeof(algo::f64);
    base_view.alignment = alignof(algo::f64);
    base_view.byte_capacity = static_cast<algo::i64>(values.size() * sizeof(algo::f64));
    base_view.layout = algo::LayoutDescriptor::contiguous_row_major(
        algo::ShapeDescriptor::from_dims({static_cast<algo::i64>(values.size())}));

    auto expect_sum_throw = [&](const algo::ViewDescriptor& view) -> bool {
        bool threw = false;
        try {
            (void)algo::sum(values.data(), view);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        return threw;
    };

    auto wrong_scalar = base_view;
    wrong_scalar.scalar = algo::ScalarType::F32;
    wrong_scalar.element_size = sizeof(algo::f32);
    ASSERT_TRUE(expect_sum_throw(wrong_scalar));

    auto non_host = base_view;
    non_host.device = algo::DeviceType::Vulkan;
    ASSERT_TRUE(expect_sum_throw(non_host));

    auto rank_two = base_view;
    rank_two.layout = algo::LayoutDescriptor::contiguous_row_major(algo::ShapeDescriptor::from_dims({3, 1}));
    rank_two.byte_capacity = rank_two.layout.required_bytes(rank_two.element_size);
    ASSERT_TRUE(expect_sum_throw(rank_two));

    auto misaligned_offset = base_view;
    misaligned_offset.layout.byte_offset = 1;
    misaligned_offset.byte_capacity += 1;
    ASSERT_TRUE(expect_sum_throw(misaligned_offset));

    auto read_only_target = base_view;
    read_only_target.read_only = true;
    bool threw = false;
    try {
        algo::axpy(2.0, values.data(), base_view, values.data(), read_only_target);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    ASSERT_TRUE(threw);
    return true;
}

TEST(algo_vector_packet_contract_freezes_scalar_override_and_host_packet_shape) {
    const auto scalar_contract = algo::packet_contract(algo::ScalarType::F32, algo::DispatchMode::Scalar);
    ASSERT_TRUE(scalar_contract.is_valid());
    ASSERT_EQ(scalar_contract.scalar, algo::ScalarType::F32);
    ASSERT_EQ(scalar_contract.backend, algo::SimdBackend::Scalar);
    ASSERT_EQ(scalar_contract.lane_count, 1);
    ASSERT_EQ(scalar_contract.alignment_bytes, static_cast<algo::i64>(sizeof(algo::f32)));

    const auto auto_contract = algo::packet_contract(algo::ScalarType::F64);
    ASSERT_TRUE(auto_contract.is_valid());
    ASSERT_EQ(auto_contract.scalar, algo::ScalarType::F64);
    ASSERT_TRUE(auto_contract.lane_count >= 1);
    ASSERT_TRUE(auto_contract.alignment_bytes >= static_cast<algo::i64>(sizeof(algo::f64)));
    return true;
}

TEST(algo_vector_descriptor_rejects_runtime_alignment_mismatch) {
    std::vector<std::byte> storage(sizeof(algo::f64) * 4 + 32);
    const auto base = reinterpret_cast<std::uintptr_t>(storage.data());
    const auto aligned16 = (base + 15u) & ~static_cast<std::uintptr_t>(15u);
    const auto candidate = aligned16 + 8u;
    ASSERT_TRUE(candidate + sizeof(algo::f64) * 3 <= base + storage.size());

    auto* misaligned = reinterpret_cast<algo::f64*>(candidate);
    misaligned[0] = 1.0;
    misaligned[1] = 2.0;
    misaligned[2] = 3.0;

    algo::ViewDescriptor view;
    view.scalar = algo::ScalarType::F64;
    view.element_size = sizeof(algo::f64);
    view.alignment = 16;
    view.byte_capacity = static_cast<algo::i64>(sizeof(algo::f64) * 3);
    view.layout = algo::LayoutDescriptor::contiguous_row_major(algo::ShapeDescriptor::from_dims({3}));

    bool threw = false;
    try {
        (void)algo::sum(misaligned, view);
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    ASSERT_TRUE(threw);
    return true;
}

TEST(algo_vector_dot_rejects_mismatched_lengths) {
    const std::vector<algo::f64> lhs = {1.0, 2.0, 3.0};
    const std::vector<algo::f64> rhs = {4.0, 5.0};

    bool threw = false;
    try {
        (void)algo::dot(
            std::span<const algo::f64>(lhs.data(), lhs.size()),
            std::span<const algo::f64>(rhs.data(), rhs.size()));
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    ASSERT_TRUE(threw);
    return true;
}

TEST(algo_vector_axpy_rejects_mismatched_lengths) {
    const std::vector<algo::f64> x = {1.0, 2.0, 3.0};
    std::vector<algo::f64> y = {4.0, 5.0};

    bool threw = false;
    try {
        algo::axpy(
            2.0,
            std::span<const algo::f64>(x.data(), x.size()),
            std::span<algo::f64>(y.data(), y.size()));
    } catch (const std::invalid_argument&) {
        threw = true;
    }

    ASSERT_TRUE(threw);
    return true;
}

TEST(algo_vector_axpy_supports_f64_inputs) {
    const std::vector<algo::f64> x = {1.0, 2.0, 3.0};
    std::vector<algo::f64> y = {10.0, 20.0, 30.0};

    algo::axpy(
        0.5,
        std::span<const algo::f64>(x.data(), x.size()),
        std::span<algo::f64>(y.data(), y.size()),
        algo::DispatchMode::Scalar);

    ASSERT_NEAR(y[0], 10.5, 1e-12);
    ASSERT_NEAR(y[1], 21.0, 1e-12);
    ASSERT_NEAR(y[2], 31.5, 1e-12);
    return true;
}
