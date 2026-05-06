#ifndef HALA_DISTRIBUTED_NCCL_BACKEND_H
#define HALA_DISTRIBUTED_NCCL_BACKEND_H

#include "backend.h"
#include <nccl.h>
#include <cuda_runtime.h>
#include <vector>

namespace hala {
namespace distributed {

class NCCLBackend : public Backend {
public:
    NCCLBackend();
    ~NCCLBackend() override;

    void initialize(int* argc, char*** argv) override;
    void finalize() override;

    int get_rank() const override { return rank_; }
    int get_world_size() const override { return world_size_; }

    void barrier() override;

    void all_reduce(Tensor& tensor, ReduceOp op) override;
    void all_gather(const Tensor& send_tensor, std::vector<Tensor>& recv_tensors) override;
    void reduce_scatter(const std::vector<Tensor>& send_tensors, Tensor& recv_tensor, ReduceOp op) override;
    void broadcast(Tensor& tensor, int root) override;
    void send(const Tensor& tensor, int dest, int tag) override;
    void recv(Tensor& tensor, int source, int tag) override;

    std::shared_ptr<CommunicationRequest> all_reduce_async(Tensor& tensor, ReduceOp op) override;
    std::shared_ptr<CommunicationRequest> broadcast_async(Tensor& tensor, int root) override;

    void wait(std::shared_ptr<CommunicationRequest> req) override;
    bool test(std::shared_ptr<CommunicationRequest> req) override;

    BackendType get_type() const override { return BackendType::NCCL; }
    std::string get_name() const override { return "NCCL"; }

    void set_stream(cudaStream_t stream) { stream_ = stream; }
    cudaStream_t get_stream() const { return stream_; }

private:
    int rank_;
    int world_size_;
    bool initialized_;

    ncclComm_t comm_;
    ncclUniqueId id_;
    cudaStream_t stream_;

    ncclRedOp_t get_nccl_op(ReduceOp op) const;
    ncclDataType_t get_nccl_datatype(const Tensor& tensor) const;

    void check_nccl_error(ncclResult_t result, const char* msg);
    void check_cuda_error(cudaError_t result, const char* msg);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_NCCL_BACKEND_H
