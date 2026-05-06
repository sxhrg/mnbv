#include "nccl_backend.h"
#include <stdexcept>
#include <cstring>

namespace hala {
namespace distributed {

NCCLBackend::NCCLBackend()
    : rank_(0), world_size_(1), initialized_(false), stream_(nullptr) {}

NCCLBackend::~NCCLBackend() {
    if (initialized_) {
        finalize();
    }
}

void NCCLBackend::check_nccl_error(ncclResult_t result, const char* msg) {
    if (result != ncclSuccess) {
        throw std::runtime_error(std::string(msg) + ": " + ncclGetErrorString(result));
    }
}

void NCCLBackend::check_cuda_error(cudaError_t result, const char* msg) {
    if (result != cudaSuccess) {
        throw std::runtime_error(std::string(msg) + ": " + cudaGetErrorString(result));
    }
}

void NCCLBackend::initialize(int* argc, char*** argv) {
    if (initialized_) return;

    // Get rank and world size from environment variables
    const char* rank_env = std::getenv("RANK");
    const char* world_size_env = std::getenv("WORLD_SIZE");

    if (!rank_env || !world_size_env) {
        throw std::runtime_error("RANK and WORLD_SIZE environment variables must be set");
    }

    rank_ = std::atoi(rank_env);
    world_size_ = std::atoi(world_size_env);

    // Initialize NCCL unique ID
    if (rank_ == 0) {
        check_nccl_error(ncclGetUniqueId(&id_), "Failed to get NCCL unique ID");
    }

    // Broadcast unique ID (would need MPI or other mechanism in real implementation)
    // For now, assume it's shared via file or environment

    // Set CUDA device
    check_cuda_error(cudaSetDevice(rank_), "Failed to set CUDA device");

    // Create CUDA stream
    check_cuda_error(cudaStreamCreate(&stream_), "Failed to create CUDA stream");

    // Initialize NCCL communicator
    check_nccl_error(ncclCommInitRank(&comm_, world_size_, id_, rank_),
                    "Failed to initialize NCCL communicator");

    initialized_ = true;
}

void NCCLBackend::finalize() {
    if (!initialized_) return;

    ncclCommDestroy(comm_);
    if (stream_) {
        cudaStreamDestroy(stream_);
    }
    initialized_ = false;
}

void NCCLBackend::barrier() {
    // NCCL doesn't have explicit barrier, use allreduce with dummy data
    float dummy = 0.0f;
    check_nccl_error(ncclAllReduce(&dummy, &dummy, 1, ncclFloat, ncclSum, comm_, stream_),
                    "Barrier failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

ncclRedOp_t NCCLBackend::get_nccl_op(ReduceOp op) const {
    switch (op) {
        case ReduceOp::SUM: return ncclSum;
        case ReduceOp::PRODUCT: return ncclProd;
        case ReduceOp::MIN: return ncclMin;
        case ReduceOp::MAX: return ncclMax;
        case ReduceOp::AVERAGE: return ncclAvg;
        default: throw std::runtime_error("Unknown reduce operation");
    }
}

ncclDataType_t NCCLBackend::get_nccl_datatype(const Tensor& tensor) const {
    // Simplified - assume float for now
    return ncclFloat;
}

void NCCLBackend::all_reduce(Tensor& tensor, ReduceOp op) {
    ncclRedOp_t nccl_op = get_nccl_op(op);
    ncclDataType_t dtype = get_nccl_datatype(tensor);
    size_t count = tensor.size();

    check_nccl_error(ncclAllReduce(tensor.data(), tensor.data(), count, dtype,
                                   nccl_op, comm_, stream_),
                    "AllReduce failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

void NCCLBackend::all_gather(const Tensor& send_tensor, std::vector<Tensor>& recv_tensors) {
    size_t count = send_tensor.size();
    ncclDataType_t dtype = get_nccl_datatype(send_tensor);

    // Allocate receive buffer
    recv_tensors.resize(world_size_);
    std::vector<void*> recv_ptrs(world_size_);

    for (int i = 0; i < world_size_; ++i) {
        recv_tensors[i] = Tensor(send_tensor.shape());
        recv_ptrs[i] = recv_tensors[i].data();
    }

    // NCCL allgather
    check_nccl_error(ncclAllGather(send_tensor.data(), recv_ptrs[0], count,
                                   dtype, comm_, stream_),
                    "AllGather failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

void NCCLBackend::reduce_scatter(const std::vector<Tensor>& send_tensors,
                                 Tensor& recv_tensor, ReduceOp op) {
    if (send_tensors.size() != static_cast<size_t>(world_size_)) {
        throw std::runtime_error("Number of send tensors must equal world size");
    }

    size_t count = recv_tensor.size();
    ncclRedOp_t nccl_op = get_nccl_op(op);
    ncclDataType_t dtype = get_nccl_datatype(recv_tensor);

    // Concatenate send tensors
    std::vector<float> send_buffer(count * world_size_);
    for (int i = 0; i < world_size_; ++i) {
        cudaMemcpy(send_buffer.data() + i * count, send_tensors[i].data(),
                  count * sizeof(float), cudaMemcpyDeviceToHost);
    }

    check_nccl_error(ncclReduceScatter(send_buffer.data(), recv_tensor.data(),
                                       count, dtype, nccl_op, comm_, stream_),
                    "ReduceScatter failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

void NCCLBackend::broadcast(Tensor& tensor, int root) {
    size_t count = tensor.size();
    ncclDataType_t dtype = get_nccl_datatype(tensor);

    check_nccl_error(ncclBroadcast(tensor.data(), tensor.data(), count, dtype,
                                   root, comm_, stream_),
                    "Broadcast failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

void NCCLBackend::send(const Tensor& tensor, int dest, int tag) {
    size_t count = tensor.size();
    ncclDataType_t dtype = get_nccl_datatype(tensor);

    check_nccl_error(ncclSend(tensor.data(), count, dtype, dest, comm_, stream_),
                    "Send failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

void NCCLBackend::recv(Tensor& tensor, int source, int tag) {
    size_t count = tensor.size();
    ncclDataType_t dtype = get_nccl_datatype(tensor);

    check_nccl_error(ncclRecv(tensor.data(), count, dtype, source, comm_, stream_),
                    "Recv failed");
    check_cuda_error(cudaStreamSynchronize(stream_), "Stream synchronization failed");
}

std::shared_ptr<CommunicationRequest> NCCLBackend::all_reduce_async(Tensor& tensor, ReduceOp op) {
    auto req = std::make_shared<CommunicationRequest>();
    req->is_completed = false;

    cudaEvent_t* event = new cudaEvent_t;
    check_cuda_error(cudaEventCreate(event), "Failed to create CUDA event");
    req->handle = event;

    ncclRedOp_t nccl_op = get_nccl_op(op);
    ncclDataType_t dtype = get_nccl_datatype(tensor);
    size_t count = tensor.size();

    check_nccl_error(ncclAllReduce(tensor.data(), tensor.data(), count, dtype,
                                   nccl_op, comm_, stream_),
                    "Async AllReduce failed");

    check_cuda_error(cudaEventRecord(*event, stream_), "Failed to record event");

    return req;
}

std::shared_ptr<CommunicationRequest> NCCLBackend::broadcast_async(Tensor& tensor, int root) {
    auto req = std::make_shared<CommunicationRequest>();
    req->is_completed = false;

    cudaEvent_t* event = new cudaEvent_t;
    check_cuda_error(cudaEventCreate(event), "Failed to create CUDA event");
    req->handle = event;

    size_t count = tensor.size();
    ncclDataType_t dtype = get_nccl_datatype(tensor);

    check_nccl_error(ncclBroadcast(tensor.data(), tensor.data(), count, dtype,
                                   root, comm_, stream_),
                    "Async Broadcast failed");

    check_cuda_error(cudaEventRecord(*event, stream_), "Failed to record event");

    return req;
}

void NCCLBackend::wait(std::shared_ptr<CommunicationRequest> req) {
    if (req->is_completed) return;

    cudaEvent_t* event = static_cast<cudaEvent_t*>(req->handle);
    check_cuda_error(cudaEventSynchronize(*event), "Event synchronization failed");

    cudaEventDestroy(*event);
    delete event;
    req->handle = nullptr;
    req->is_completed = true;
}

bool NCCLBackend::test(std::shared_ptr<CommunicationRequest> req) {
    if (req->is_completed) return true;

    cudaEvent_t* event = static_cast<cudaEvent_t*>(req->handle);
    cudaError_t result = cudaEventQuery(*event);

    if (result == cudaSuccess) {
        cudaEventDestroy(*event);
        delete event;
        req->handle = nullptr;
        req->is_completed = true;
        return true;
    } else if (result == cudaErrorNotReady) {
        return false;
    } else {
        check_cuda_error(result, "Event query failed");
        return false;
    }
}

}} // namespace hala::distributed
