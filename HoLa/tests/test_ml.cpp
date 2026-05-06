// tests/test_ml.cpp - ML library tests
#include "test_framework.h"
#include "hola/ml/tensor.h"
#include "hola/ml/ops.h"
#include "hola/ml/model.h"
#include "hola/core/cancel_token.h"
#include <cmath>

using namespace hola;
using namespace hola::ml;

// ---- Tensor tests ----

TEST(ml_tensor_create) {
    auto r = Tensor::create({2, 3, 4});
    ASSERT_TRUE(r.ok());
    auto& t = r.value();
    ASSERT_EQ(t.ndim(), 3);
    ASSERT_EQ(t.dim(0), 2);
    ASSERT_EQ(t.dim(1), 3);
    ASSERT_EQ(t.dim(2), 4);
    ASSERT_EQ(t.numel(), 24);
    ASSERT_EQ(t.byte_size(), 24 * 4); // Float32
    ASSERT_EQ(t.dtype(), DataType::Float32);
    return true;
}

TEST(ml_tensor_create_invalid) {
    auto r1 = Tensor::create({});
    ASSERT_TRUE(!r1.ok());
    auto r2 = Tensor::create({2, -1});
    ASSERT_TRUE(!r2.ok());
    auto r3 = Tensor::create({0, 3});
    ASSERT_TRUE(!r3.ok());
    return true;
}

TEST(ml_tensor_zeros_ones) {
    auto z = Tensor::zeros({3, 4});
    ASSERT_EQ(z.numel(), 12);
    for (i64 i = 0; i < z.numel(); ++i)
        ASSERT_NEAR(z.flat(i), 0.0f, 1e-7f);

    auto o = Tensor::ones({2, 5});
    ASSERT_EQ(o.numel(), 10);
    for (i64 i = 0; i < o.numel(); ++i)
        ASSERT_NEAR(o.flat(i), 1.0f, 1e-7f);
    return true;
}

TEST(ml_tensor_at_set) {
    auto t = Tensor::zeros({2, 3});
    t.set({0, 0}, 1.0f);
    t.set({0, 2}, 3.0f);
    t.set({1, 1}, 5.0f);
    ASSERT_NEAR(t.at({0, 0}), 1.0f, 1e-7f);
    ASSERT_NEAR(t.at({0, 2}), 3.0f, 1e-7f);
    ASSERT_NEAR(t.at({1, 1}), 5.0f, 1e-7f);
    ASSERT_NEAR(t.at({0, 1}), 0.0f, 1e-7f);
    return true;
}

TEST(ml_tensor_flat_access) {
    auto t = Tensor::zeros({6});
    for (i64 i = 0; i < 6; ++i) t.set_flat(i, static_cast<f32>(i) * 2.0f);
    ASSERT_NEAR(t.flat(0), 0.0f, 1e-7f);
    ASSERT_NEAR(t.flat(3), 6.0f, 1e-7f);
    ASSERT_NEAR(t.flat(5), 10.0f, 1e-7f);
    return true;
}

TEST(ml_tensor_fill) {
    auto t = Tensor::zeros({4, 4});
    t.fill(7.5f);
    for (i64 i = 0; i < t.numel(); ++i)
        ASSERT_NEAR(t.flat(i), 7.5f, 1e-7f);
    return true;
}

TEST(ml_tensor_reshape) {
    auto t = Tensor::ones({2, 6});
    auto r = t.reshape({3, 4});
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(r.value().dim(0), 3);
    ASSERT_EQ(r.value().dim(1), 4);
    ASSERT_EQ(r.value().numel(), 12);

    auto bad = t.reshape({5, 5});
    ASSERT_TRUE(!bad.ok());
    return true;
}

TEST(ml_tensor_clone) {
    auto t = Tensor::zeros({3});
    t.set_flat(0, 1.0f);
    t.set_flat(1, 2.0f);
    t.set_flat(2, 3.0f);
    auto c = t.clone();
    ASSERT_NEAR(c.flat(0), 1.0f, 1e-7f);
    ASSERT_NEAR(c.flat(1), 2.0f, 1e-7f);
    c.set_flat(0, 99.0f);
    ASSERT_NEAR(t.flat(0), 1.0f, 1e-7f); // original unchanged
    return true;
}

TEST(ml_tensor_describe) {
    auto t = Tensor::zeros({2, 3});
    auto desc = t.describe();
    ASSERT_TRUE(desc.find("2,3") != std::string::npos);
    ASSERT_TRUE(desc.find("Float32") != std::string::npos);
    return true;
}

TEST(ml_tensor_byte_size_dtypes) {
    ASSERT_EQ(dtype_size(DataType::Float32), 4);
    ASSERT_EQ(dtype_size(DataType::Float16), 2);
    ASSERT_EQ(dtype_size(DataType::Int32), 4);
    ASSERT_EQ(dtype_size(DataType::Int8), 1);
    ASSERT_EQ(dtype_size(DataType::UInt8), 1);

    auto r = Tensor::create({10}, DataType::Int8);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(r.value().byte_size(), 10);
    return true;
}

// ---- Ops tests ----

TEST(ml_ops_add) {
    auto a = Tensor::ones({3});
    auto b = Tensor::ones({3});
    b.fill(2.0f);
    auto r = add(a, b);
    ASSERT_TRUE(r.ok());
    for (i64 i = 0; i < 3; ++i)
        ASSERT_NEAR(r.value().flat(i), 3.0f, 1e-7f);
    return true;
}

TEST(ml_ops_subtract) {
    auto a = Tensor::ones({4});
    a.fill(5.0f);
    auto b = Tensor::ones({4});
    b.fill(2.0f);
    auto r = subtract(a, b);
    ASSERT_TRUE(r.ok());
    for (i64 i = 0; i < 4; ++i)
        ASSERT_NEAR(r.value().flat(i), 3.0f, 1e-7f);
    return true;
}

TEST(ml_ops_multiply) {
    auto a = Tensor::ones({3});
    a.fill(3.0f);
    auto b = Tensor::ones({3});
    b.fill(4.0f);
    auto r = multiply(a, b);
    ASSERT_TRUE(r.ok());
    for (i64 i = 0; i < 3; ++i)
        ASSERT_NEAR(r.value().flat(i), 12.0f, 1e-7f);
    return true;
}

TEST(ml_ops_divide) {
    auto a = Tensor::ones({3});
    a.fill(6.0f);
    auto b = Tensor::ones({3});
    b.fill(2.0f);
    auto r = divide(a, b);
    ASSERT_TRUE(r.ok());
    for (i64 i = 0; i < 3; ++i)
        ASSERT_NEAR(r.value().flat(i), 3.0f, 1e-7f);
    return true;
}

TEST(ml_ops_shape_mismatch) {
    auto a = Tensor::ones({3});
    auto b = Tensor::ones({4});
    auto r = add(a, b);
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(ml_ops_add_scalar) {
    auto a = Tensor::ones({4});
    auto r = add_scalar(a, 10.0f);
    for (i64 i = 0; i < 4; ++i)
        ASSERT_NEAR(r.flat(i), 11.0f, 1e-7f);
    return true;
}

TEST(ml_ops_multiply_scalar) {
    auto a = Tensor::ones({3});
    a.fill(3.0f);
    auto r = multiply_scalar(a, 5.0f);
    for (i64 i = 0; i < 3; ++i)
        ASSERT_NEAR(r.flat(i), 15.0f, 1e-7f);
    return true;
}

TEST(ml_ops_sum_mean) {
    auto t = Tensor::ones({4});
    t.set_flat(0, 1.0f);
    t.set_flat(1, 2.0f);
    t.set_flat(2, 3.0f);
    t.set_flat(3, 4.0f);
    ASSERT_NEAR(sum(t), 10.0f, 1e-6f);
    ASSERT_NEAR(mean(t), 2.5f, 1e-6f);
    return true;
}

TEST(ml_ops_max_min) {
    auto t = Tensor::zeros({5});
    t.set_flat(0, -3.0f);
    t.set_flat(1, 7.0f);
    t.set_flat(2, 2.0f);
    t.set_flat(3, -1.0f);
    t.set_flat(4, 5.0f);
    ASSERT_NEAR(max_val(t), 7.0f, 1e-7f);
    ASSERT_NEAR(min_val(t), -3.0f, 1e-7f);
    return true;
}

TEST(ml_ops_argmax) {
    auto t = Tensor::zeros({4});
    t.set_flat(0, 1.0f);
    t.set_flat(1, 5.0f);
    t.set_flat(2, 3.0f);
    t.set_flat(3, 2.0f);
    ASSERT_EQ(argmax(t), 1);
    ASSERT_EQ(argmin(t), 0);
    return true;
}

TEST(ml_ops_matmul) {
    // a = [[1,2,3],[4,5,6]] (2x3)
    // b = [[7,8],[9,10],[11,12]] (3x2)
    // c = [[58,64],[139,154]] (2x2)
    auto a = Tensor::zeros({2, 3});
    a.set({0,0}, 1); a.set({0,1}, 2); a.set({0,2}, 3);
    a.set({1,0}, 4); a.set({1,1}, 5); a.set({1,2}, 6);

    auto b = Tensor::zeros({3, 2});
    b.set({0,0}, 7);  b.set({0,1}, 8);
    b.set({1,0}, 9);  b.set({1,1}, 10);
    b.set({2,0}, 11); b.set({2,1}, 12);

    auto r = matmul(a, b);
    ASSERT_TRUE(r.ok());
    auto& c = r.value();
    ASSERT_EQ(c.dim(0), 2);
    ASSERT_EQ(c.dim(1), 2);
    ASSERT_NEAR(c.at({0,0}), 58.0f, 1e-5f);
    ASSERT_NEAR(c.at({0,1}), 64.0f, 1e-5f);
    ASSERT_NEAR(c.at({1,0}), 139.0f, 1e-5f);
    ASSERT_NEAR(c.at({1,1}), 154.0f, 1e-5f);
    return true;
}

TEST(ml_ops_transpose) {
    auto t = Tensor::zeros({2, 3});
    t.set({0,0}, 1); t.set({0,1}, 2); t.set({0,2}, 3);
    t.set({1,0}, 4); t.set({1,1}, 5); t.set({1,2}, 6);

    auto r = transpose(t);
    ASSERT_TRUE(r.ok());
    auto& tr = r.value();
    ASSERT_EQ(tr.dim(0), 3);
    ASSERT_EQ(tr.dim(1), 2);
    ASSERT_NEAR(tr.at({0,0}), 1.0f, 1e-7f);
    ASSERT_NEAR(tr.at({0,1}), 4.0f, 1e-7f);
    ASSERT_NEAR(tr.at({2,0}), 3.0f, 1e-7f);
    ASSERT_NEAR(tr.at({2,1}), 6.0f, 1e-7f);
    return true;
}

TEST(ml_ops_relu) {
    auto t = Tensor::zeros({5});
    t.set_flat(0, -2.0f);
    t.set_flat(1, -0.5f);
    t.set_flat(2, 0.0f);
    t.set_flat(3, 0.5f);
    t.set_flat(4, 3.0f);
    relu(t);
    ASSERT_NEAR(t.flat(0), 0.0f, 1e-7f);
    ASSERT_NEAR(t.flat(1), 0.0f, 1e-7f);
    ASSERT_NEAR(t.flat(2), 0.0f, 1e-7f);
    ASSERT_NEAR(t.flat(3), 0.5f, 1e-7f);
    ASSERT_NEAR(t.flat(4), 3.0f, 1e-7f);
    return true;
}

TEST(ml_ops_sigmoid) {
    auto t = Tensor::zeros({1});
    t.set_flat(0, 0.0f);
    sigmoid(t);
    ASSERT_NEAR(t.flat(0), 0.5f, 1e-5f);
    return true;
}

TEST(ml_ops_softmax) {
    auto t = Tensor::zeros({3});
    t.set_flat(0, 1.0f);
    t.set_flat(1, 2.0f);
    t.set_flat(2, 3.0f);
    softmax(t);
    f32 s = t.flat(0) + t.flat(1) + t.flat(2);
    ASSERT_NEAR(s, 1.0f, 1e-5f);
    ASSERT_TRUE(t.flat(2) > t.flat(1));
    ASSERT_TRUE(t.flat(1) > t.flat(0));
    return true;
}

// ---- Model tests ----

TEST(ml_sequential_model_infer) {
    auto model = std::make_shared<SequentialModel>("test_model");
    model->set_input_name("x");
    model->set_output_name("y");

    // Layer 1: multiply by 2
    model->add_layer("scale", [](const Tensor& in) -> Result<Tensor> {
        return multiply_scalar(in, 2.0f);
    });

    // Layer 2: relu
    model->add_layer("relu", [](const Tensor& in) -> Result<Tensor> {
        auto out = in.clone();
        relu(out);
        return out;
    });

    ASSERT_EQ(model->info().name, "test_model");
    ASSERT_EQ(model->info().format, "sequential");

    auto input = Tensor::zeros({4});
    input.set_flat(0, -1.0f);
    input.set_flat(1, 2.0f);
    input.set_flat(2, -3.0f);
    input.set_flat(3, 4.0f);

    std::unordered_map<std::string, Tensor> inputs;
    inputs.emplace("x", std::move(input));

    auto r = model->infer(inputs);
    ASSERT_TRUE(r.ok());
    auto& outputs = r.value();
    auto it = outputs.find("y");
    ASSERT_TRUE(it != outputs.end());
    auto& y = it->second;
    ASSERT_NEAR(y.flat(0), 0.0f, 1e-7f);  // -1*2=-2 -> relu -> 0
    ASSERT_NEAR(y.flat(1), 4.0f, 1e-7f);  // 2*2=4 -> relu -> 4
    ASSERT_NEAR(y.flat(2), 0.0f, 1e-7f);  // -3*2=-6 -> relu -> 0
    ASSERT_NEAR(y.flat(3), 8.0f, 1e-7f);  // 4*2=8 -> relu -> 8
    return true;
}

TEST(ml_sequential_model_cancel) {
    auto model = std::make_shared<SequentialModel>("cancel_test");
    model->set_input_name("x");
    model->set_output_name("y");

    model->add_layer("pass", [](const Tensor& in) -> Result<Tensor> {
        return in.clone();
    });
    model->add_layer("pass2", [](const Tensor& in) -> Result<Tensor> {
        return in.clone();
    });

    auto cancel = std::make_shared<CancelToken>();
    cancel->cancel();

    auto input = Tensor::ones({2});
    std::unordered_map<std::string, Tensor> inputs;
    inputs.emplace("x", std::move(input));

    auto r = model->infer(inputs, cancel);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::Cancelled);
    return true;
}

TEST(ml_model_registry) {
    auto& reg = ModelRegistry::instance();
    reg.clear();

    auto m1 = std::make_shared<SequentialModel>("model_a");
    auto m2 = std::make_shared<SequentialModel>("model_b");

    reg.register_model("model_a", m1);
    reg.register_model("model_b", m2);

    ASSERT_TRUE(reg.find("model_a") != nullptr);
    ASSERT_TRUE(reg.find("model_b") != nullptr);
    ASSERT_TRUE(reg.find("model_c") == nullptr);

    auto names = reg.model_names();
    ASSERT_EQ(static_cast<i32>(names.size()), 2);

    reg.clear();
    ASSERT_TRUE(reg.find("model_a") == nullptr);
    auto names2 = reg.model_names();
    ASSERT_EQ(static_cast<i32>(names2.size()), 0);
    return true;
}
