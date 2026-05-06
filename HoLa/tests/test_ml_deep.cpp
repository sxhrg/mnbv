// tests/test_ml_deep.cpp - Deep ML module tests (layers + serialize)
#include "test_framework.h"
#include "hola/ml/layers.h"
#include "hola/ml/serialize.h"
#include "hola/ml/ops.h"
#include <cmath>
#include <cstdio>

using namespace hola;
using namespace hola::ml;

// ---- Conv2D tests ----

TEST(ml_conv2d_create) {
    Conv2DParams p;
    p.in_channels = 3;
    p.out_channels = 16;
    p.kernel_size = 3;
    auto r = Conv2D::create(p);
    ASSERT_TRUE(r.ok());
    auto& conv = r.value();
    ASSERT_EQ(conv.params().in_channels, 3);
    ASSERT_EQ(conv.params().out_channels, 16);
    // weights shape: [16, 3, 3, 3]
    ASSERT_EQ(conv.weights().ndim(), 4);
    ASSERT_EQ(conv.weights().dim(0), 16);
    ASSERT_EQ(conv.weights().dim(1), 3);
    ASSERT_EQ(conv.weights().dim(2), 3);
    ASSERT_EQ(conv.weights().dim(3), 3);
    return true;
}

TEST(ml_conv2d_1x1_channel_scaling) {
    // 1x1 conv with 1 in_channel, 1 out_channel = scalar multiply per pixel
    Conv2DParams p;
    p.in_channels = 1;
    p.out_channels = 1;
    p.kernel_size = 1;
    p.stride = 1;
    p.padding = 0;
    p.bias = false;
    auto r = Conv2D::create(p);
    ASSERT_TRUE(r.ok());
    auto& conv = r.value();

    // Set weight to 2.0
    conv.weights().fill(2.0f);

    // Input [1, 1, 3, 3] filled with 1.0
    auto input = Tensor::ones({1, 1, 3, 3});
    auto out_r = conv.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_EQ(out.dim(0), 1);
    ASSERT_EQ(out.dim(1), 1);
    ASSERT_EQ(out.dim(2), 3);
    ASSERT_EQ(out.dim(3), 3);
    for (i64 i = 0; i < out.numel(); ++i)
        ASSERT_NEAR(out.flat(i), 2.0f, 1e-5f);
    return true;
}

TEST(ml_conv2d_3x3_output_size) {
    // Input [1, 1, 5, 5], kernel 3, stride 1, padding 0 -> output [1, 1, 3, 3]
    Conv2DParams p;
    p.in_channels = 1;
    p.out_channels = 1;
    p.kernel_size = 3;
    p.stride = 1;
    p.padding = 0;
    p.bias = false;
    auto r = Conv2D::create(p);
    ASSERT_TRUE(r.ok());
    auto& conv = r.value();
    conv.weights().fill(1.0f);

    auto input = Tensor::ones({1, 1, 5, 5});
    auto out_r = conv.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_EQ(out.dim(2), 3);
    ASSERT_EQ(out.dim(3), 3);
    // Each output pixel = sum of 3x3 ones = 9.0
    for (i64 i = 0; i < out.numel(); ++i)
        ASSERT_NEAR(out.flat(i), 9.0f, 1e-5f);
    return true;
}

TEST(ml_conv2d_padding_same) {
    // padding=-1 (same): output spatial dims should match input / stride
    Conv2DParams p;
    p.in_channels = 1;
    p.out_channels = 1;
    p.kernel_size = 3;
    p.stride = 1;
    p.padding = -1;
    p.bias = false;
    auto r = Conv2D::create(p);
    ASSERT_TRUE(r.ok());
    auto& conv = r.value();
    conv.weights().fill(0.0f);
    // Set center weight to 1.0 -> identity-like
    conv.weights().set({0, 0, 1, 1}, 1.0f);

    auto input = Tensor::ones({1, 1, 5, 5});
    auto out_r = conv.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_EQ(out.dim(2), 5);
    ASSERT_EQ(out.dim(3), 5);
    // Center pixels should be 1.0 (identity conv)
    ASSERT_NEAR(out.at({0, 0, 2, 2}), 1.0f, 1e-5f);
    return true;
}

TEST(ml_conv2d_with_bias) {
    Conv2DParams p;
    p.in_channels = 1;
    p.out_channels = 2;
    p.kernel_size = 1;
    p.stride = 1;
    p.padding = 0;
    p.bias = true;
    auto r = Conv2D::create(p);
    ASSERT_TRUE(r.ok());
    auto& conv = r.value();
    conv.weights().fill(1.0f);
    conv.bias_tensor().set_flat(0, 10.0f);
    conv.bias_tensor().set_flat(1, 20.0f);

    auto input = Tensor::ones({1, 1, 2, 2});
    auto out_r = conv.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_EQ(out.dim(1), 2);
    // Channel 0: 1.0 * 1.0 + 10.0 = 11.0
    ASSERT_NEAR(out.at({0, 0, 0, 0}), 11.0f, 1e-5f);
    // Channel 1: 1.0 * 1.0 + 20.0 = 21.0
    ASSERT_NEAR(out.at({0, 1, 0, 0}), 21.0f, 1e-5f);
    return true;
}

// ---- MaxPool2D tests ----

TEST(ml_maxpool2d_basic) {
    // Input [1, 1, 4, 4], pool 2x2, stride 2 -> [1, 1, 2, 2]
    auto input = Tensor::zeros({1, 1, 4, 4});
    // Fill with known pattern:
    // Row 0: 1  2  3  4
    // Row 1: 5  6  7  8
    // Row 2: 9  10 11 12
    // Row 3: 13 14 15 16
    for (i32 h = 0; h < 4; ++h)
        for (i32 w = 0; w < 4; ++w)
            input.set({0, 0, h, w}, static_cast<f32>(h * 4 + w + 1));

    MaxPool2DParams p;
    p.kernel_size = 2;
    p.stride = 2;
    auto r = max_pool_2d(input, p);
    ASSERT_TRUE(r.ok());
    auto& out = r.value();
    ASSERT_EQ(out.dim(2), 2);
    ASSERT_EQ(out.dim(3), 2);
    // Top-left 2x2: max(1,2,5,6) = 6
    ASSERT_NEAR(out.at({0, 0, 0, 0}), 6.0f, 1e-5f);
    // Top-right 2x2: max(3,4,7,8) = 8
    ASSERT_NEAR(out.at({0, 0, 0, 1}), 8.0f, 1e-5f);
    // Bottom-left 2x2: max(9,10,13,14) = 14
    ASSERT_NEAR(out.at({0, 0, 1, 0}), 14.0f, 1e-5f);
    // Bottom-right 2x2: max(11,12,15,16) = 16
    ASSERT_NEAR(out.at({0, 0, 1, 1}), 16.0f, 1e-5f);
    return true;
}

// ---- AvgPool2D tests ----

TEST(ml_avgpool2d_basic) {
    auto input = Tensor::zeros({1, 1, 4, 4});
    for (i32 h = 0; h < 4; ++h)
        for (i32 w = 0; w < 4; ++w)
            input.set({0, 0, h, w}, static_cast<f32>(h * 4 + w + 1));

    MaxPool2DParams p;
    p.kernel_size = 2;
    p.stride = 2;
    auto r = avg_pool_2d(input, p);
    ASSERT_TRUE(r.ok());
    auto& out = r.value();
    ASSERT_EQ(out.dim(2), 2);
    ASSERT_EQ(out.dim(3), 2);
    // Top-left 2x2: avg(1,2,5,6) = 3.5
    ASSERT_NEAR(out.at({0, 0, 0, 0}), 3.5f, 1e-5f);
    // Top-right 2x2: avg(3,4,7,8) = 5.5
    ASSERT_NEAR(out.at({0, 0, 0, 1}), 5.5f, 1e-5f);
    // Bottom-left 2x2: avg(9,10,13,14) = 11.5
    ASSERT_NEAR(out.at({0, 0, 1, 0}), 11.5f, 1e-5f);
    // Bottom-right 2x2: avg(11,12,15,16) = 13.5
    ASSERT_NEAR(out.at({0, 0, 1, 1}), 13.5f, 1e-5f);
    return true;
}

// ---- GlobalAvgPool tests ----

TEST(ml_global_avg_pool) {
    // Input [1, 2, 3, 3]
    auto input = Tensor::zeros({1, 2, 3, 3});
    // Channel 0: all 1.0
    for (i32 h = 0; h < 3; ++h)
        for (i32 w = 0; w < 3; ++w)
            input.set({0, 0, h, w}, 1.0f);
    // Channel 1: all 4.0
    for (i32 h = 0; h < 3; ++h)
        for (i32 w = 0; w < 3; ++w)
            input.set({0, 1, h, w}, 4.0f);

    auto r = global_avg_pool(input);
    ASSERT_TRUE(r.ok());
    auto& out = r.value();
    ASSERT_EQ(out.dim(0), 1);
    ASSERT_EQ(out.dim(1), 2);
    ASSERT_EQ(out.dim(2), 1);
    ASSERT_EQ(out.dim(3), 1);
    ASSERT_NEAR(out.at({0, 0, 0, 0}), 1.0f, 1e-5f);
    ASSERT_NEAR(out.at({0, 1, 0, 0}), 4.0f, 1e-5f);
    return true;
}

// ---- BatchNorm tests ----

TEST(ml_batchnorm_identity) {
    // gamma=1, beta=0, running_mean=0, running_var=1 -> output ~= input (eval mode)
    auto r = BatchNorm::create(2);
    ASSERT_TRUE(r.ok());
    auto& bn = r.value();
    bn.set_eval_mode();
    // defaults: gamma=1, beta=0, running_mean=0, running_var=1

    auto input = Tensor::zeros({1, 2, 2, 2});
    input.fill(3.0f);
    auto out_r = bn.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    // (3.0 - 0) / sqrt(1 + 1e-5) * 1 + 0 ~= 3.0
    for (i64 i = 0; i < out.numel(); ++i)
        ASSERT_NEAR(out.flat(i), 3.0f, 1e-3f);
    return true;
}

TEST(ml_batchnorm_eval_running_stats) {
    auto r = BatchNorm::create(1);
    ASSERT_TRUE(r.ok());
    auto& bn = r.value();

    // Set running_mean=2, running_var=4, gamma=1, beta=0
    bn.gamma().fill(1.0f);
    bn.beta().fill(0.0f);

    // First do a training forward to set running stats, then manually override
    // Actually, let's just run training forward to update running stats
    // and then check eval mode uses them.

    // Manually set running stats by doing training pass
    auto input_train = Tensor::zeros({2, 1, 2, 2});
    // batch 0: all 0.0, batch 1: all 4.0 -> mean=2.0, var=4.0
    for (i32 h = 0; h < 2; ++h)
        for (i32 w = 0; w < 2; ++w) {
            input_train.set({0, 0, h, w}, 0.0f);
            input_train.set({1, 0, h, w}, 4.0f);
        }

    auto train_r = bn.forward(input_train, true);
    ASSERT_TRUE(train_r.ok());

    // Now eval mode: running_mean should be updated toward 2.0, running_var toward 4.0
    bn.set_eval_mode();
    auto input_eval = Tensor::zeros({1, 1, 2, 2});
    input_eval.fill(2.0f);
    auto eval_r = bn.forward(input_eval);
    ASSERT_TRUE(eval_r.ok());
    // With running stats close to mean=0.2, var=1.3 (after one momentum step from 0,1)
    // running_mean = 0.9*0 + 0.1*2 = 0.2
    // running_var = 0.9*1 + 0.1*4 = 1.3
    // output = (2.0 - 0.2) / sqrt(1.3 + 1e-5) * 1 + 0
    f32 expected = (2.0f - 0.2f) / std::sqrt(1.3f + 1e-5f);
    auto& eval_out = eval_r.value();
    for (i64 i = 0; i < eval_out.numel(); ++i)
        ASSERT_NEAR(eval_out.flat(i), expected, 1e-3f);
    return true;
}

TEST(ml_batchnorm_scale_shift) {
    auto r = BatchNorm::create(1);
    ASSERT_TRUE(r.ok());
    auto& bn = r.value();
    bn.set_eval_mode();
    // running_mean=0, running_var=1 (defaults)
    bn.gamma().fill(2.0f);
    bn.beta().fill(5.0f);

    auto input = Tensor::ones({1, 1, 2, 2});
    auto out_r = bn.forward(input);
    ASSERT_TRUE(out_r.ok());
    // (1.0 - 0) / sqrt(1 + 1e-5) * 2 + 5 ~= 7.0
    auto& out = out_r.value();
    for (i64 i = 0; i < out.numel(); ++i)
        ASSERT_NEAR(out.flat(i), 7.0f, 1e-3f);
    return true;
}

// ---- Linear tests ----

TEST(ml_linear_identity) {
    // 3 -> 3, weights = identity, bias = 0 -> passthrough
    auto r = Linear::create(3, 3, true);
    ASSERT_TRUE(r.ok());
    auto& linear = r.value();

    // Set weights to identity
    linear.weights().fill(0.0f);
    linear.weights().set({0, 0}, 1.0f);
    linear.weights().set({1, 1}, 1.0f);
    linear.weights().set({2, 2}, 1.0f);
    linear.bias_tensor().fill(0.0f);

    auto input = Tensor::zeros({2, 3});
    input.set({0, 0}, 1.0f); input.set({0, 1}, 2.0f); input.set({0, 2}, 3.0f);
    input.set({1, 0}, 4.0f); input.set({1, 1}, 5.0f); input.set({1, 2}, 6.0f);

    auto out_r = linear.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_EQ(out.dim(0), 2);
    ASSERT_EQ(out.dim(1), 3);
    ASSERT_NEAR(out.at({0, 0}), 1.0f, 1e-5f);
    ASSERT_NEAR(out.at({0, 1}), 2.0f, 1e-5f);
    ASSERT_NEAR(out.at({0, 2}), 3.0f, 1e-5f);
    ASSERT_NEAR(out.at({1, 0}), 4.0f, 1e-5f);
    ASSERT_NEAR(out.at({1, 1}), 5.0f, 1e-5f);
    ASSERT_NEAR(out.at({1, 2}), 6.0f, 1e-5f);
    return true;
}

TEST(ml_linear_bias_adds) {
    auto r = Linear::create(2, 2, true);
    ASSERT_TRUE(r.ok());
    auto& linear = r.value();

    // weights = identity, bias = [10, 20]
    linear.weights().fill(0.0f);
    linear.weights().set({0, 0}, 1.0f);
    linear.weights().set({1, 1}, 1.0f);
    linear.bias_tensor().set_flat(0, 10.0f);
    linear.bias_tensor().set_flat(1, 20.0f);

    auto input = Tensor::ones({1, 2});
    auto out_r = linear.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_NEAR(out.at({0, 0}), 11.0f, 1e-5f);
    ASSERT_NEAR(out.at({0, 1}), 21.0f, 1e-5f);
    return true;
}

TEST(ml_linear_no_bias) {
    auto r = Linear::create(2, 3, false);
    ASSERT_TRUE(r.ok());
    auto& linear = r.value();

    // weights: [3, 2], all 1.0
    linear.weights().fill(1.0f);

    auto input = Tensor::zeros({1, 2});
    input.set({0, 0}, 2.0f);
    input.set({0, 1}, 3.0f);

    auto out_r = linear.forward(input);
    ASSERT_TRUE(out_r.ok());
    auto& out = out_r.value();
    ASSERT_EQ(out.dim(0), 1);
    ASSERT_EQ(out.dim(1), 3);
    // Each output = 2 + 3 = 5
    for (i32 j = 0; j < 3; ++j)
        ASSERT_NEAR(out.at({0, j}), 5.0f, 1e-5f);
    return true;
}

// ---- Flatten tests ----

TEST(ml_flatten_4d) {
    auto input = Tensor::ones({1, 3, 4, 4});
    auto r = flatten(input);
    ASSERT_TRUE(r.ok());
    auto& out = r.value();
    ASSERT_EQ(out.ndim(), 2);
    ASSERT_EQ(out.dim(0), 1);
    ASSERT_EQ(out.dim(1), 48);
    // All values should still be 1.0
    for (i64 i = 0; i < out.numel(); ++i)
        ASSERT_NEAR(out.flat(i), 1.0f, 1e-7f);
    return true;
}

TEST(ml_flatten_batch) {
    auto input = Tensor::ones({4, 2, 3, 3});
    auto r = flatten(input);
    ASSERT_TRUE(r.ok());
    auto& out = r.value();
    ASSERT_EQ(out.dim(0), 4);
    ASSERT_EQ(out.dim(1), 18);
    return true;
}

// ---- Dropout tests ----

TEST(ml_dropout_no_training) {
    auto input = Tensor::ones({10});
    auto r = dropout(input, 0.5f, false);
    ASSERT_TRUE(r.ok());
    // Not training -> output = input
    for (i64 i = 0; i < 10; ++i)
        ASSERT_NEAR(r.value().flat(i), 1.0f, 1e-7f);
    return true;
}

TEST(ml_dropout_zero_prob) {
    auto input = Tensor::ones({10});
    auto r = dropout(input, 0.0f, true);
    ASSERT_TRUE(r.ok());
    // p=0 -> no dropout
    for (i64 i = 0; i < 10; ++i)
        ASSERT_NEAR(r.value().flat(i), 1.0f, 1e-7f);
    return true;
}

TEST(ml_dropout_training) {
    auto input = Tensor::ones({1000});
    auto r = dropout(input, 0.5f, true);
    ASSERT_TRUE(r.ok());
    auto& out = r.value();
    // Some elements should be zero, some should be scaled by 2.0
    i32 zeros = 0;
    for (i64 i = 0; i < out.numel(); ++i) {
        f32 v = out.flat(i);
        if (std::abs(v) < 1e-7f) ++zeros;
        else ASSERT_NEAR(v, 2.0f, 1e-5f); // scaled by 1/(1-0.5) = 2
    }
    // Roughly 50% should be zero (allow wide margin)
    ASSERT_TRUE(zeros > 200);
    ASSERT_TRUE(zeros < 800);
    return true;
}

// ---- TensorStore tests ----

TEST(ml_tensorstore_add_get) {
    TensorStore store;
    auto t1 = Tensor::ones({2, 3});
    t1.fill(42.0f);
    auto t2 = Tensor::zeros({4});
    t2.set_flat(0, 1.0f);
    t2.set_flat(1, 2.0f);
    t2.set_flat(2, 3.0f);
    t2.set_flat(3, 4.0f);

    store.add("weights", t1);
    store.add("bias", t2);

    ASSERT_EQ(store.count(), 2);
    ASSERT_TRUE(store.has("weights"));
    ASSERT_TRUE(store.has("bias"));
    ASSERT_TRUE(!store.has("nonexistent"));

    auto* w = store.get("weights");
    ASSERT_TRUE(w != nullptr);
    ASSERT_EQ(w->ndim(), 2);
    ASSERT_EQ(w->dim(0), 2);
    ASSERT_EQ(w->dim(1), 3);
    ASSERT_NEAR(w->flat(0), 42.0f, 1e-7f);

    auto* b = store.get("bias");
    ASSERT_TRUE(b != nullptr);
    ASSERT_NEAR(b->flat(2), 3.0f, 1e-7f);
    return true;
}

TEST(ml_tensorstore_names) {
    TensorStore store;
    store.add("alpha", Tensor::zeros({1}));
    store.add("beta", Tensor::zeros({2}));
    store.add("gamma", Tensor::zeros({3}));

    auto n = store.names();
    ASSERT_EQ(static_cast<i32>(n.size()), 3);

    // Check all names present (order not guaranteed)
    bool has_alpha = false, has_beta = false, has_gamma = false;
    for (auto& s : n) {
        if (s == "alpha") has_alpha = true;
        if (s == "beta") has_beta = true;
        if (s == "gamma") has_gamma = true;
    }
    ASSERT_TRUE(has_alpha);
    ASSERT_TRUE(has_beta);
    ASSERT_TRUE(has_gamma);
    return true;
}

TEST(ml_tensorstore_clear) {
    TensorStore store;
    store.add("x", Tensor::zeros({5}));
    ASSERT_EQ(store.count(), 1);
    store.clear();
    ASSERT_EQ(store.count(), 0);
    ASSERT_TRUE(!store.has("x"));
    return true;
}

TEST(ml_tensorstore_save_load) {
    // Create store with several tensors
    TensorStore store;

    auto t1 = Tensor::zeros({2, 3});
    for (i64 i = 0; i < t1.numel(); ++i)
        t1.set_flat(i, static_cast<f32>(i) * 1.5f);
    store.add("layer1.weight", t1);

    auto t2 = Tensor::zeros({4});
    t2.set_flat(0, -1.0f);
    t2.set_flat(1, 0.0f);
    t2.set_flat(2, 1.0f);
    t2.set_flat(3, 2.0f);
    store.add("layer1.bias", t2);

    auto t3 = Tensor::ones({3, 3, 3});
    store.add("conv.weight", t3);

    // Save
    std::string path = "test_tensorstore_tmp.hlat";
    auto save_r = store.save(path);
    ASSERT_TRUE(save_r.ok());

    // Load
    auto load_r = TensorStore::load(path);
    ASSERT_TRUE(load_r.ok());
    auto& loaded = load_r.value();

    ASSERT_EQ(loaded.count(), 3);
    ASSERT_TRUE(loaded.has("layer1.weight"));
    ASSERT_TRUE(loaded.has("layer1.bias"));
    ASSERT_TRUE(loaded.has("conv.weight"));

    // Verify layer1.weight
    auto* lw = loaded.get("layer1.weight");
    ASSERT_TRUE(lw != nullptr);
    ASSERT_EQ(lw->ndim(), 2);
    ASSERT_EQ(lw->dim(0), 2);
    ASSERT_EQ(lw->dim(1), 3);
    for (i64 i = 0; i < lw->numel(); ++i)
        ASSERT_NEAR(lw->flat(i), static_cast<f32>(i) * 1.5f, 1e-6f);

    // Verify layer1.bias
    auto* lb = loaded.get("layer1.bias");
    ASSERT_TRUE(lb != nullptr);
    ASSERT_EQ(lb->ndim(), 1);
    ASSERT_EQ(lb->dim(0), 4);
    ASSERT_NEAR(lb->flat(0), -1.0f, 1e-7f);
    ASSERT_NEAR(lb->flat(1), 0.0f, 1e-7f);
    ASSERT_NEAR(lb->flat(2), 1.0f, 1e-7f);
    ASSERT_NEAR(lb->flat(3), 2.0f, 1e-7f);

    // Verify conv.weight
    auto* cw = loaded.get("conv.weight");
    ASSERT_TRUE(cw != nullptr);
    ASSERT_EQ(cw->ndim(), 3);
    ASSERT_EQ(cw->dim(0), 3);
    ASSERT_EQ(cw->dim(1), 3);
    ASSERT_EQ(cw->dim(2), 3);
    for (i64 i = 0; i < cw->numel(); ++i)
        ASSERT_NEAR(cw->flat(i), 1.0f, 1e-7f);

    // Cleanup
    std::remove(path.c_str());
    return true;
}

TEST(ml_tensorstore_load_invalid) {
    auto r = TensorStore::load("nonexistent_file.hlat");
    ASSERT_TRUE(!r.ok());
    return true;
}
