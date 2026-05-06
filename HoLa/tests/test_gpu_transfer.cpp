// tests/test_gpu_transfer.cpp - 模拟传输队列测试
#include "test_framework.h"

#include "hola/gpu/gpu_transfer.h"

#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::gpu;

// ============================================================
// SimulatedTransferQueue submit 测试
// ============================================================

TEST(gpu_transfer_submit_basic) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2, 3, 4, 5};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 5;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value() > 0);
    return true;
}

TEST(gpu_transfer_submit_records_data) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {10, 20, 30, 40};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 4;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());
    u64 id = result.value();

    auto* recorded = q.get_recorded_data(id);
    ASSERT_TRUE(recorded != nullptr);
    ASSERT_EQ(static_cast<i32>(recorded->size()), 4);
    ASSERT_EQ((*recorded)[0], 10);
    ASSERT_EQ((*recorded)[1], 20);
    ASSERT_EQ((*recorded)[2], 30);
    ASSERT_EQ((*recorded)[3], 40);
    return true;
}

TEST(gpu_transfer_submit_partial_data) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2, 3, 4, 5, 6, 7, 8};

    TransferRequest req;
    req.direction = TransferDirection::DeviceToHost;
    req.size_bytes = 4; // only first 4 bytes

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());
    u64 id = result.value();

    auto* recorded = q.get_recorded_data(id);
    ASSERT_TRUE(recorded != nullptr);
    ASSERT_EQ(static_cast<i32>(recorded->size()), 4);
    return true;
}

TEST(gpu_transfer_submit_negative_size_rejected) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2, 3};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = -1;

    auto result = q.submit(req, data);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::InvalidArgument);
    return true;
}

TEST(gpu_transfer_submit_buffer_too_small_rejected) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 10; // bigger than data

    auto result = q.submit(req, data);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::InvalidArgument);
    return true;
}

TEST(gpu_transfer_submit_unique_ids) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 1;

    auto r1 = q.submit(req, data);
    auto r2 = q.submit(req, data);
    auto r3 = q.submit(req, data);
    ASSERT_TRUE(r1.ok() && r2.ok() && r3.ok());
    ASSERT_TRUE(r1.value() != r2.value());
    ASSERT_TRUE(r2.value() != r3.value());
    return true;
}

// ============================================================
// query 测试
// ============================================================

TEST(gpu_transfer_query_completed) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2, 3};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 3;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());

    auto status = q.query(result.value());
    ASSERT_EQ(status, TransferStatus::Completed);
    return true;
}

TEST(gpu_transfer_query_unknown_id) {
    SimulatedTransferQueue q;
    auto status = q.query(9999);
    ASSERT_EQ(status, TransferStatus::Failed);
    return true;
}

// ============================================================
// wait 测试
// ============================================================

TEST(gpu_transfer_wait_completed) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 2;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());

    auto s = q.wait(result.value());
    ASSERT_TRUE(s.ok());
    return true;
}

TEST(gpu_transfer_wait_unknown_id) {
    SimulatedTransferQueue q;
    auto s = q.wait(9999);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::NotFound);
    return true;
}

// ============================================================
// cancel 测试
// ============================================================

TEST(gpu_transfer_cancel_completed_fails) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 1;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());

    // 模拟队列立即完成，cancel应失败
    auto s = q.cancel(result.value());
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(gpu_transfer_cancel_unknown_id) {
    SimulatedTransferQueue q;
    auto s = q.cancel(9999);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::NotFound);
    return true;
}

// ============================================================
// pending_count / completed_bytes 测试
// ============================================================

TEST(gpu_transfer_pending_count_zero_after_submit) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {1, 2, 3};

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 3;

    q.submit(req, data);
    // 模拟队列立即完成，pending应为0
    ASSERT_EQ(q.pending_count(), 0);
    return true;
}

TEST(gpu_transfer_completed_bytes_accumulates) {
    SimulatedTransferQueue q;
    ASSERT_EQ(q.completed_bytes(), 0);

    std::vector<u8> data(100, 0xAB);

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 100;
    q.submit(req, data);
    ASSERT_EQ(q.completed_bytes(), 100);

    req.size_bytes = 50;
    q.submit(req, {data.begin(), data.begin() + 50});
    ASSERT_EQ(q.completed_bytes(), 150);
    return true;
}

TEST(gpu_transfer_get_recorded_data_unknown_id) {
    SimulatedTransferQueue q;
    auto* p = q.get_recorded_data(9999);
    ASSERT_TRUE(p == nullptr);
    return true;
}

TEST(gpu_transfer_device_to_device) {
    SimulatedTransferQueue q;
    std::vector<u8> data = {0xDE, 0xAD, 0xBE, 0xEF};

    TransferRequest req;
    req.direction = TransferDirection::DeviceToDevice;
    req.size_bytes = 4;
    req.offset = 16;
    req.is_async = false;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(q.query(result.value()), TransferStatus::Completed);

    auto* recorded = q.get_recorded_data(result.value());
    ASSERT_TRUE(recorded != nullptr);
    ASSERT_EQ((*recorded)[0], 0xDE);
    ASSERT_EQ((*recorded)[3], 0xEF);
    return true;
}

TEST(gpu_transfer_zero_size) {
    SimulatedTransferQueue q;
    std::vector<u8> data;

    TransferRequest req;
    req.direction = TransferDirection::HostToDevice;
    req.size_bytes = 0;

    auto result = q.submit(req, data);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(q.query(result.value()), TransferStatus::Completed);
    ASSERT_EQ(q.completed_bytes(), 0);
    return true;
}
