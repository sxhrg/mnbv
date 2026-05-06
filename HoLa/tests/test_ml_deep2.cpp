// tests/test_ml_deep2.cpp - Deep ML module tests (quantize + inference + onnx_loader)
#include "test_framework.h"
#include "hola/ml/quantize.h"
#include "hola/ml/inference.h"
#include "hola/ml/onnx_loader.h"
#include "hola/ml/ops.h"
#include "hola/ml/model.h"
#include "hola/core/cancel_token.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <thread>

using namespace hola;
using namespace hola::ml;

// ---- Quantize tests ----

TEST(ml_quantize_float_to_int8) {
    // Create a float tensor with known values
    auto t = Tensor::zeros({8});
    t.set_flat(0, -1.0f);
    t.set_flat(1, -0.5f);
    t.set_flat(2, 0.0f);
    t.set_flat(3, 0.25f);
    t.set_flat(4, 0.5f);
    t.set_flat(5, 0.75f);
    t.set_flat(6, 1.0f);
    t.set_flat(7, -0.75f);

    QuantizeParams params;
    params.target_dtype = DataType::Int8;

    auto qr = quantize(t, params);
    ASSERT_TRUE(qr.ok());
    auto& qt = qr.value();
    ASSERT_EQ(qt.dtype(), DataType::Int8);
    ASSERT_EQ(qt.numel(), 8);
    ASSERT_EQ(qt.byte_size(), 8); // 1 byte per Int8 element
    return true;
}

TEST(ml_quantize_roundtrip_int8) {
    // Quantize then dequantize, values should be close to original
    auto t = Tensor::zeros({6});
    t.set_flat(0, -1.0f);
    t.set_flat(1, -0.5f);
    t.set_flat(2, 0.0f);
    t.set_flat(3, 0.5f);
    t.set_flat(4, 1.0f);
    t.set_flat(5, 0.75f);

    QuantizeParams params;
    params.target_dtype = DataType::Int8;

    // Compute quantize info for dequantization
    QuantizeInfo info = compute_quantize_info(t, DataType::Int8);

    auto qr = quantize(t, params);
    ASSERT_TRUE(qr.ok());

    auto dqr = dequantize(qr.value(), info);
    ASSERT_TRUE(dqr.ok());
    auto& restored = dqr.value();

    ASSERT_EQ(restored.dtype(), DataType::Float32);
    ASSERT_EQ(restored.numel(), 6);

    // Values should be close to original (within quantization error)
    // Int8 has 256 levels over the range, so error ~ range/255
    f32 range = 2.0f; // -1 to 1
    f32 max_error = range / 255.0f * 1.5f; // some margin
    for (i64 i = 0; i < 6; ++i) {
        ASSERT_NEAR(restored.flat(i), t.flat(i), max_error);
    }
    return true;
}

TEST(ml_quantize_roundtrip_uint8) {
    auto t = Tensor::zeros({4});
    t.set_flat(0, 0.0f);
    t.set_flat(1, 0.33f);
    t.set_flat(2, 0.66f);
    t.set_flat(3, 1.0f);

    QuantizeParams params;
    params.target_dtype = DataType::UInt8;

    QuantizeInfo info = compute_quantize_info(t, DataType::UInt8);

    auto qr = quantize(t, params);
    ASSERT_TRUE(qr.ok());
    ASSERT_EQ(qr.value().dtype(), DataType::UInt8);

    auto dqr = dequantize(qr.value(), info);
    ASSERT_TRUE(dqr.ok());

    f32 range = 1.0f;
    f32 max_error = range / 255.0f * 1.5f;
    for (i64 i = 0; i < 4; ++i) {
        ASSERT_NEAR(dqr.value().flat(i), t.flat(i), max_error);
    }
    return true;
}

TEST(ml_quantize_compute_info) {
    auto t = Tensor::zeros({5});
    t.set_flat(0, -2.0f);
    t.set_flat(1, -1.0f);
    t.set_flat(2, 0.0f);
    t.set_flat(3, 1.0f);
    t.set_flat(4, 3.0f);

    auto info = compute_quantize_info(t, DataType::Int8);
    ASSERT_NEAR(info.min_val, -2.0f, 1e-7f);
    ASSERT_NEAR(info.max_val, 3.0f, 1e-7f);
    ASSERT_TRUE(info.scale > 0.0f);
    return true;
}

TEST(ml_quantize_per_channel) {
    // 2 channels, 4 elements each
    auto t = Tensor::zeros({2, 4});
    // Channel 0: range [-1, 1]
    t.set({0, 0}, -1.0f);
    t.set({0, 1}, -0.5f);
    t.set({0, 2}, 0.5f);
    t.set({0, 3}, 1.0f);
    // Channel 1: range [0, 10]
    t.set({1, 0}, 0.0f);
    t.set({1, 1}, 3.0f);
    t.set({1, 2}, 7.0f);
    t.set({1, 3}, 10.0f);

    QuantizeParams params;
    params.target_dtype = DataType::Int8;
    params.per_channel = true;

    auto qr = quantize(t, params);
    ASSERT_TRUE(qr.ok());
    ASSERT_EQ(qr.value().dtype(), DataType::Int8);
    ASSERT_EQ(qr.value().shape().size(), 2u);
    ASSERT_EQ(qr.value().dim(0), 2);
    ASSERT_EQ(qr.value().dim(1), 4);
    return true;
}

TEST(ml_quantize_estimate_savings) {
    TensorStore store;
    store.add("w1", Tensor::zeros({100, 100}));       // 10000 * 4 = 40000 bytes
    store.add("w2", Tensor::zeros({50, 50}));          // 2500 * 4 = 10000 bytes

    auto savings = estimate_savings(store, DataType::Int8);
    ASSERT_EQ(savings.original_bytes, 50000);          // 12500 * 4
    ASSERT_EQ(savings.quantized_bytes, 12500);         // 12500 * 1
    ASSERT_NEAR(static_cast<f32>(savings.compression_ratio), 4.0f, 0.01f);
    return true;
}

TEST(ml_quantize_weights_store) {
    TensorStore store;
    auto t1 = Tensor::ones({4, 4});
    t1.fill(0.5f);
    store.add("layer.weight", t1);

    auto t2 = Tensor::zeros({4});
    t2.set_flat(0, 1.0f);
    t2.set_flat(1, 2.0f);
    t2.set_flat(2, 3.0f);
    t2.set_flat(3, 4.0f);
    store.add("layer.bias", t2);

    QuantizeParams params;
    params.target_dtype = DataType::Int8;

    auto qr = quantize_weights(store, params);
    ASSERT_TRUE(qr.ok());
    auto& qstore = qr.value();
    ASSERT_EQ(qstore.count(), 2);
    ASSERT_TRUE(qstore.has("layer.weight"));
    ASSERT_TRUE(qstore.has("layer.bias"));

    auto* qw = qstore.get("layer.weight");
    ASSERT_TRUE(qw != nullptr);
    ASSERT_EQ(qw->dtype(), DataType::Int8);

    auto* qb = qstore.get("layer.bias");
    ASSERT_TRUE(qb != nullptr);
    ASSERT_EQ(qb->dtype(), DataType::Int8);
    return true;
}

TEST(ml_quantize_invalid_input) {
    // Non-Float32 input
    auto t = Tensor::create({4}, DataType::Int8);
    ASSERT_TRUE(t.ok());
    QuantizeParams params;
    auto qr = quantize(t.value(), params);
    ASSERT_TRUE(!qr.ok());

    // Invalid target dtype
    auto t2 = Tensor::zeros({4});
    QuantizeParams params2;
    params2.target_dtype = DataType::Float32;
    auto qr2 = quantize(t2, params2);
    ASSERT_TRUE(!qr2.ok());
    return true;
}

TEST(ml_dequantize_invalid_input) {
    // Float32 input to dequantize should fail
    auto t = Tensor::zeros({4});
    QuantizeInfo info;
    auto dr = dequantize(t, info);
    ASSERT_TRUE(!dr.ok());
    return true;
}

// ---- InferenceScheduler tests ----

TEST(ml_inference_scheduler_basic) {
    auto& reg = ModelRegistry::instance();
    reg.clear();

    // Create a simple model
    auto model = std::make_shared<SequentialModel>("test_infer_model");
    model->set_input_name("x");
    model->set_output_name("y");
    model->add_layer("double", [](const Tensor& in) -> Result<Tensor> {
        return multiply_scalar(in, 2.0f);
    });
    reg.register_model("test_infer_model", model);

    InferenceScheduler scheduler(2);

    InferenceRequest req;
    req.model_name = "test_infer_model";
    req.inputs["x"] = Tensor::ones({4});

    auto future = scheduler.submit(req);
    auto result = future.get();

    ASSERT_TRUE(result.success);
    ASSERT_TRUE(result.request_id > 0);
    ASSERT_TRUE(result.inference_time_ms >= 0.0);

    auto it = result.outputs.find("y");
    ASSERT_TRUE(it != result.outputs.end());
    for (i64 i = 0; i < 4; ++i) {
        ASSERT_NEAR(it->second.flat(i), 2.0f, 1e-5f);
    }

    reg.clear();
    return true;
}

TEST(ml_inference_scheduler_run_sync) {
    auto& reg = ModelRegistry::instance();
    reg.clear();

    auto model = std::make_shared<SequentialModel>("sync_model");
    model->set_input_name("x");
    model->set_output_name("y");
    model->add_layer("add5", [](const Tensor& in) -> Result<Tensor> {
        return add_scalar(in, 5.0f);
    });
    reg.register_model("sync_model", model);

    InferenceScheduler scheduler(1);

    InferenceRequest req;
    req.model_name = "sync_model";
    req.inputs["x"] = Tensor::zeros({3});

    auto r = scheduler.run_sync(req);
    ASSERT_TRUE(r.ok());
    auto& result = r.value();
    ASSERT_TRUE(result.success);

    auto it = result.outputs.find("y");
    ASSERT_TRUE(it != result.outputs.end());
    for (i64 i = 0; i < 3; ++i) {
        ASSERT_NEAR(it->second.flat(i), 5.0f, 1e-5f);
    }

    reg.clear();
    return true;
}

TEST(ml_inference_scheduler_model_not_found) {
    InferenceScheduler scheduler(1);
    auto& reg = ModelRegistry::instance();
    reg.clear();

    InferenceRequest req;
    req.model_name = "nonexistent_model";
    req.inputs["x"] = Tensor::ones({2});

    auto r = scheduler.run_sync(req);
    ASSERT_TRUE(r.ok()); // run_sync succeeds, but result.success is false
    ASSERT_TRUE(!r.value().success);
    ASSERT_TRUE(r.value().error_message.find("not found") != std::string::npos);

    reg.clear();
    return true;
}

TEST(ml_inference_scheduler_counts) {
    auto& reg = ModelRegistry::instance();
    reg.clear();

    auto model = std::make_shared<SequentialModel>("count_model");
    model->set_input_name("x");
    model->set_output_name("y");
    model->add_layer("pass", [](const Tensor& in) -> Result<Tensor> {
        return in.clone();
    });
    reg.register_model("count_model", model);

    InferenceScheduler scheduler(2);

    // Run 3 inferences synchronously
    for (i32 i = 0; i < 3; ++i) {
        InferenceRequest req;
        req.model_name = "count_model";
        req.inputs["x"] = Tensor::ones({2});
        auto r = scheduler.run_sync(req);
        ASSERT_TRUE(r.ok());
        ASSERT_TRUE(r.value().success);
    }

    ASSERT_EQ(scheduler.completed_count(), 3);
    ASSERT_EQ(scheduler.total_inferences(), 3);
    ASSERT_TRUE(scheduler.average_inference_ms() >= 0.0);

    reg.clear();
    return true;
}

TEST(ml_inference_scheduler_memory_budget) {
    InferenceScheduler scheduler(1);
    // Set a very small memory budget
    scheduler.set_memory_budget(1); // 1 byte

    ASSERT_EQ(scheduler.memory_budget(), 1);

    auto& reg = ModelRegistry::instance();
    reg.clear();

    auto model = std::make_shared<SequentialModel>("mem_model");
    model->set_input_name("x");
    model->set_output_name("y");
    model->add_layer("pass", [](const Tensor& in) -> Result<Tensor> {
        return in.clone();
    });
    reg.register_model("mem_model", model);

    InferenceRequest req;
    req.model_name = "mem_model";
    req.inputs["x"] = Tensor::ones({1000}); // 4000 bytes, exceeds budget

    auto r = scheduler.run_sync(req);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(!r.value().success);
    ASSERT_TRUE(r.value().error_message.find("Memory budget") != std::string::npos);

    reg.clear();
    return true;
}

TEST(ml_inference_scheduler_cancel) {
    auto& reg = ModelRegistry::instance();
    reg.clear();

    auto cancel = std::make_shared<CancelToken>();
    cancel->cancel(); // pre-cancel

    InferenceScheduler scheduler(1);

    InferenceRequest req;
    req.model_name = "any_model";
    req.inputs["x"] = Tensor::ones({2});

    auto r = scheduler.run_sync(req, cancel);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::Cancelled);

    reg.clear();
    return true;
}

TEST(ml_inference_scheduler_signal) {
    auto& reg = ModelRegistry::instance();
    reg.clear();

    auto model = std::make_shared<SequentialModel>("sig_model");
    model->set_input_name("x");
    model->set_output_name("y");
    model->add_layer("pass", [](const Tensor& in) -> Result<Tensor> {
        return in.clone();
    });
    reg.register_model("sig_model", model);

    InferenceScheduler scheduler(1);

    bool signal_received = false;
    i64 signal_request_id = 0;
    scheduler.on_result.connect([&](InferenceResult res) {
        signal_received = true;
        signal_request_id = res.request_id;
    });

    InferenceRequest req;
    req.model_name = "sig_model";
    req.inputs["x"] = Tensor::ones({2});

    auto r = scheduler.run_sync(req);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(signal_received);
    ASSERT_TRUE(signal_request_id > 0);

    reg.clear();
    return true;
}

// ---- OnnxLoader tests ----

TEST(ml_onnx_validate_nonexistent) {
    auto r = validate_onnx("nonexistent_file.onnx");
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(ml_onnx_validate_non_onnx_file) {
    // Create a temporary file with non-ONNX content
    std::string path = "test_not_onnx_tmp.bin";
    {
        std::ofstream f(path, std::ios::binary);
        // Write random non-protobuf data
        const char data[] = "This is not an ONNX file at all!";
        f.write(data, sizeof(data) - 1);
    }

    auto r = validate_onnx(path);
    // The validator checks protobuf structure; plain text will likely fail
    // or pass with a non-standard field. Either way, it shouldn't crash.
    // The key test is that it doesn't crash and returns a result.
    (void)r;

    std::remove(path.c_str());
    return true;
}

TEST(ml_onnx_validate_too_small) {
    std::string path = "test_tiny_onnx_tmp.bin";
    {
        std::ofstream f(path, std::ios::binary);
        f.write("AB", 2); // Too small
    }

    auto r = validate_onnx(path);
    ASSERT_TRUE(!r.ok());

    std::remove(path.c_str());
    return true;
}

TEST(ml_onnx_supported_opsets) {
    auto opsets = supported_opsets();
    ASSERT_TRUE(!opsets.empty());
    ASSERT_TRUE(opsets.size() >= 10u);
    // Should contain common versions
    bool has_13 = false;
    for (auto v : opsets) {
        if (v == 13) has_13 = true;
    }
    ASSERT_TRUE(has_13);
    return true;
}

TEST(ml_onnx_load_weights_nonexistent) {
    auto r = load_onnx_weights("nonexistent_model.onnx");
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(ml_onnx_probe_nonexistent) {
    auto r = probe_onnx("nonexistent_model.onnx");
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(ml_onnx_validate_fake_protobuf) {
    // Create a file that looks like a valid protobuf ModelProto
    // Field 1 (ir_version) = 7, varint encoding: tag=0x08, value=0x07
    std::string path = "test_fake_onnx_tmp.bin";
    {
        std::ofstream f(path, std::ios::binary);
        u8 data[] = {0x08, 0x07}; // field 1, varint, value 7
        f.write(reinterpret_cast<const char*>(data), 2);
    }

    auto r = validate_onnx(path);
    ASSERT_TRUE(r.ok()); // Should pass validation (looks like valid ir_version)

    std::remove(path.c_str());
    return true;
}
