// hola/gpu/gpu_transfer.cpp - 模拟传输队列实现
#include "hola/gpu/gpu_transfer.h"

#include <algorithm>

namespace hola::gpu {

// ---- SimulatedTransferQueue ----

Result<u64> SimulatedTransferQueue::submit(TransferRequest req, std::span<const u8> data) {
    if (req.size_bytes < 0) {
        return Status::invalid_argument("size_bytes is negative", "gpu_transfer");
    }
    if (static_cast<i64>(data.size()) < req.size_bytes) {
        return Status::invalid_argument("data buffer smaller than size_bytes", "gpu_transfer");
    }

    u64 id = next_id_++;
    req.id = id;

    Record rec;
    rec.request = req;
    // 模拟实现：立即完成
    rec.status = TransferStatus::Completed;
    rec.data.assign(data.begin(), data.begin() + req.size_bytes);

    completed_bytes_ += req.size_bytes;
    records_.push_back(std::move(rec));
    return id;
}

TransferStatus SimulatedTransferQueue::query(u64 id) const {
    auto* rec = find_record(id);
    if (!rec) return TransferStatus::Failed;
    return rec->status;
}

Status SimulatedTransferQueue::wait(u64 id) {
    auto* rec = find_record(id);
    if (!rec) {
        return Status::not_found("transfer id not found", "gpu_transfer");
    }
    // 模拟实现：已经完成，直接返回
    if (rec->status == TransferStatus::Failed) {
        return Status::internal("transfer failed", "gpu_transfer");
    }
    return {};
}

Status SimulatedTransferQueue::cancel(u64 id) {
    auto* rec = find_record(id);
    if (!rec) {
        return Status::not_found("transfer id not found", "gpu_transfer");
    }
    if (rec->status == TransferStatus::Completed) {
        return Status::failed_precondition("transfer already completed", "gpu_transfer");
    }
    rec->status = TransferStatus::Failed;
    return {};
}

i32 SimulatedTransferQueue::pending_count() const {
    i32 count = 0;
    for (auto& r : records_) {
        if (r.status == TransferStatus::Pending || r.status == TransferStatus::InProgress) {
            ++count;
        }
    }
    return count;
}

i64 SimulatedTransferQueue::completed_bytes() const {
    return completed_bytes_;
}

const std::vector<u8>* SimulatedTransferQueue::get_recorded_data(u64 id) const {
    auto* rec = find_record(id);
    if (!rec) return nullptr;
    return &rec->data;
}

SimulatedTransferQueue::Record* SimulatedTransferQueue::find_record(u64 id) {
    for (auto& r : records_) {
        if (r.request.id == id) return &r;
    }
    return nullptr;
}

const SimulatedTransferQueue::Record* SimulatedTransferQueue::find_record(u64 id) const {
    for (auto& r : records_) {
        if (r.request.id == id) return &r;
    }
    return nullptr;
}

} // namespace hola::gpu
