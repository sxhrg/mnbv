// hola/gpu/gpu_transfer.h - 零拷贝与异步上传抽象
// 家族13"渲染与GPU抽象库"奠基组件C
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <span>
#include <string>
#include <vector>

namespace hola::gpu {

// 传输方向
enum class TransferDirection : i32 {
    HostToDevice,
    DeviceToHost,
    DeviceToDevice,
};

// 传输请求
struct TransferRequest {
    u64               id         = 0;
    TransferDirection direction  = TransferDirection::HostToDevice;
    i64               size_bytes = 0;
    i64               offset     = 0;
    bool              is_async   = true;
};

// 传输状态
enum class TransferStatus : i32 {
    Pending,
    InProgress,
    Completed,
    Failed,
};

// 传输队列虚基类
class ITransferQueue {
public:
    virtual ~ITransferQueue() = default;

    // 提交传输请求，返回请求ID
    virtual Result<u64> submit(TransferRequest req, std::span<const u8> data) = 0;

    // 查询传输状态
    virtual TransferStatus query(u64 id) const = 0;

    // 阻塞等待完成
    virtual Status wait(u64 id) = 0;

    // 取消传输
    virtual Status cancel(u64 id) = 0;

    // 待处理请求数
    virtual i32 pending_count() const = 0;

    // 已完成传输字节数
    virtual i64 completed_bytes() const = 0;
};

// 模拟传输队列（立即完成，用于测试）
class SimulatedTransferQueue final : public ITransferQueue {
public:
    Result<u64> submit(TransferRequest req, std::span<const u8> data) override;
    TransferStatus query(u64 id) const override;
    Status wait(u64 id) override;
    Status cancel(u64 id) override;
    i32 pending_count() const override;
    i64 completed_bytes() const override;

    // 测试辅助：获取某次传输记录的数据
    const std::vector<u8>* get_recorded_data(u64 id) const;

private:
    struct Record {
        TransferRequest  request;
        TransferStatus   status = TransferStatus::Pending;
        std::vector<u8>  data;
    };

    u64 next_id_ = 1;
    i64 completed_bytes_ = 0;
    std::vector<Record> records_;

    Record* find_record(u64 id);
    const Record* find_record(u64 id) const;
};

} // namespace hola::gpu
