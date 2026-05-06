// tests/test_tensor2.cpp - Tensor2 扩展张量测试
#include "test_framework.h"
#include "hola/ml/tensor2.h"
#include <cmath>

using namespace hola;
using namespace hola::ml;

TEST(tensor2_create_basic) {
    TensorShape shape{{2, 3, 4}};
    Tensor2 t(shape, TensorDType::Float32);
    ASSERT_EQ(t.rank(), 3);
    ASSERT_EQ(t.shape().dims[0], 2);
    ASSERT_EQ(t.shape().dims[1], 3);
    ASSERT_EQ(t.shape().dims[2], 4);
    ASSERT_EQ(t.numel(), 24);
    ASSERT_EQ(t.size_bytes(), 24 * 4);
    ASSERT_EQ(t.dtype(), TensorDType::Float32);
    ASSERT_TRUE(t.is_contiguous());
    return true;
}

TEST(tensor2_dtype_sizes) {
    ASSERT_EQ(tensor_dtype_size(TensorDType::Float32), 4);
    ASSERT_EQ(tensor_dtype_size(TensorDType::Float16), 2);
    ASSERT_EQ(tensor_dtype_size(TensorDType::Int32), 4);
    ASSERT_EQ(tensor_dtype_size(TensorDType::Int8), 1);
    ASSERT_EQ(tensor_dtype_size(TensorDType::UInt8), 1);
    ASSERT_EQ(tensor_dtype_size(TensorDType::Bool), 1);
    return true;
}

TEST(tensor2_zeros) {
    auto t = Tensor2::zeros(TensorShape{{3, 4}}, TensorDType::Float32);
    ASSERT_EQ(t.numel(), 12);
    auto* p = t.data<f32>();
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_NEAR(p[i], 0.0f, 1e-7f);
    }
    return true;
}

TEST(tensor2_ones) {
    auto t = Tensor2::ones(TensorShape{{2, 5}}, TensorDType::Float32);
    ASSERT_EQ(t.numel(), 10);
    auto* p = t.data<f32>();
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_NEAR(p[i], 1.0f, 1e-7f);
    }
    return true;
}

TEST(tensor2_ones_int32) {
    auto t = Tensor2::ones(TensorShape{{4}}, TensorDType::Int32);
    ASSERT_EQ(t.numel(), 4);
    auto* p = t.data<i32>();
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_EQ(p[i], 1);
    }
    return true;
}

TEST(tensor2_fill) {
    Tensor2 t(TensorShape{{2, 3}}, TensorDType::Float32);
    t.fill(3.14f);
    auto* p = t.data<f32>();
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_NEAR(p[i], 3.14f, 1e-5f);
    }
    return true;
}

TEST(tensor2_fill_bool) {
    Tensor2 t(TensorShape{{5}}, TensorDType::Bool);
    t.fill(1.0f);
    auto* p = t.data<u8>();
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_EQ(p[i], 1);
    }
    t.fill(0.0f);
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_EQ(p[i], 0);
    }
    return true;
}

TEST(tensor2_clone) {
    auto t = Tensor2::ones(TensorShape{{2, 3}}, TensorDType::Float32);
    t.fill(7.0f);
    auto c = t.clone();
    ASSERT_EQ(c.shape(), t.shape());
    ASSERT_EQ(c.dtype(), t.dtype());
    ASSERT_EQ(c.numel(), t.numel());
    auto* p1 = t.data<f32>();
    auto* p2 = c.data<f32>();
    for (i64 i = 0; i < t.numel(); ++i) {
        ASSERT_NEAR(p1[i], p2[i], 1e-7f);
    }
    // 修改clone不影响原始
    c.fill(0.0f);
    ASSERT_NEAR(p1[0], 7.0f, 1e-7f);
    ASSERT_NEAR(p2[0], 0.0f, 1e-7f);
    return true;
}

TEST(tensor2_reshape_ok) {
    Tensor2 t(TensorShape{{2, 3, 4}}, TensorDType::Float32);
    t.fill(1.0f);
    auto s = t.reshape(TensorShape{{6, 4}});
    ASSERT_TRUE(s.ok());
    ASSERT_EQ(t.rank(), 2);
    ASSERT_EQ(t.shape().dims[0], 6);
    ASSERT_EQ(t.shape().dims[1], 4);
    ASSERT_EQ(t.numel(), 24);
    ASSERT_TRUE(t.is_contiguous());
    return true;
}

TEST(tensor2_reshape_fail) {
    Tensor2 t(TensorShape{{2, 3}}, TensorDType::Float32);
    auto s = t.reshape(TensorShape{{5, 5}});
    ASSERT_TRUE(!s.ok());
    return true;
}

TEST(tensor2_slice_dim0) {
    // shape [4, 3], 取 dim=0, [1, 3) -> shape [2, 3]
    Tensor2 t(TensorShape{{4, 3}}, TensorDType::Float32);
    auto* p = t.data<f32>();
    for (i64 i = 0; i < t.numel(); ++i) p[i] = static_cast<f32>(i);

    auto r = t.slice(0, 1, 3);
    ASSERT_TRUE(r.ok());
    auto& s = r.value();
    ASSERT_EQ(s.shape().dims[0], 2);
    ASSERT_EQ(s.shape().dims[1], 3);
    ASSERT_EQ(s.numel(), 6);

    auto* sp = s.data<f32>();
    // 原始 row1: [3,4,5], row2: [6,7,8]
    ASSERT_NEAR(sp[0], 3.0f, 1e-7f);
    ASSERT_NEAR(sp[1], 4.0f, 1e-7f);
    ASSERT_NEAR(sp[2], 5.0f, 1e-7f);
    ASSERT_NEAR(sp[3], 6.0f, 1e-7f);
    ASSERT_NEAR(sp[4], 7.0f, 1e-7f);
    ASSERT_NEAR(sp[5], 8.0f, 1e-7f);
    return true;
}

TEST(tensor2_slice_dim1) {
    // shape [2, 5], 取 dim=1, [1, 4) -> shape [2, 3]
    Tensor2 t(TensorShape{{2, 5}}, TensorDType::Float32);
    auto* p = t.data<f32>();
    for (i64 i = 0; i < t.numel(); ++i) p[i] = static_cast<f32>(i);

    auto r = t.slice(1, 1, 4);
    ASSERT_TRUE(r.ok());
    auto& s = r.value();
    ASSERT_EQ(s.shape().dims[0], 2);
    ASSERT_EQ(s.shape().dims[1], 3);

    auto* sp = s.data<f32>();
    // row0: [1,2,3], row1: [6,7,8]
    ASSERT_NEAR(sp[0], 1.0f, 1e-7f);
    ASSERT_NEAR(sp[1], 2.0f, 1e-7f);
    ASSERT_NEAR(sp[2], 3.0f, 1e-7f);
    ASSERT_NEAR(sp[3], 6.0f, 1e-7f);
    ASSERT_NEAR(sp[4], 7.0f, 1e-7f);
    ASSERT_NEAR(sp[5], 8.0f, 1e-7f);
    return true;
}

TEST(tensor2_slice_invalid) {
    Tensor2 t(TensorShape{{3, 4}}, TensorDType::Float32);
    auto r1 = t.slice(-1, 0, 1);
    ASSERT_TRUE(!r1.ok());
    auto r2 = t.slice(2, 0, 1);
    ASSERT_TRUE(!r2.ok());
    auto r3 = t.slice(0, 2, 1);
    ASSERT_TRUE(!r3.ok());
    auto r4 = t.slice(0, -1, 2);
    ASSERT_TRUE(!r4.ok());
    auto r5 = t.slice(0, 0, 5);
    ASSERT_TRUE(!r5.ok());
    return true;
}

TEST(tensor2_shape_equality) {
    TensorShape a{{2, 3, 4}};
    TensorShape b{{2, 3, 4}};
    TensorShape c{{2, 4, 3}};
    ASSERT_TRUE(a == b);
    ASSERT_TRUE(a != c);
    return true;
}

TEST(tensor2_size_bytes_various_dtypes) {
    Tensor2 f32_t(TensorShape{{10}}, TensorDType::Float32);
    ASSERT_EQ(f32_t.size_bytes(), 40);

    Tensor2 i8_t(TensorShape{{10}}, TensorDType::Int8);
    ASSERT_EQ(i8_t.size_bytes(), 10);

    Tensor2 bool_t(TensorShape{{10}}, TensorDType::Bool);
    ASSERT_EQ(bool_t.size_bytes(), 10);

    Tensor2 f16_t(TensorShape{{10}}, TensorDType::Float16);
    ASSERT_EQ(f16_t.size_bytes(), 20);
    return true;
}
