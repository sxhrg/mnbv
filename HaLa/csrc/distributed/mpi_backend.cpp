#include "mpi_backend.h"
#include <stdexcept>
#include <cstring>

namespace hala {
namespace distributed {

MPIBackend::MPIBackend() : rank_(0), world_size_(1), initialized_(false) {}

MPIBackend::~MPIBackend() {
    if (initialized_) {
        finalize();
    }
}

void MPIBackend::initialize(int* argc, char*** argv) {
    if (initialized_) return;

    int provided;
    MPI_Init_thread(argc, argv, MPI_THREAD_MULTIPLE, &provided);

    if (provided < MPI_THREAD_MULTIPLE) {
        throw std::runtime_error("MPI implementation does not support MPI_THREAD_MULTIPLE");
    }

    MPI_Comm_rank(MPI_COMM_WORLD, &rank_);
    MPI_Comm_size(MPI_COMM_WORLD, &world_size_);
    initialized_ = true;
}

void MPIBackend::finalize() {
    if (!initialized_) return;
    MPI_Finalize();
    initialized_ = false;
}

void MPIBackend::barrier() {
    MPI_Barrier(MPI_COMM_WORLD);
}

MPI_Op MPIBackend::get_mpi_op(ReduceOp op) const {
    switch (op) {
        case ReduceOp::SUM: return MPI_SUM;
        case ReduceOp::PRODUCT: return MPI_PROD;
        case ReduceOp::MIN: return MPI_MIN;
        case ReduceOp::MAX: return MPI_MAX;
        case ReduceOp::AVERAGE: return MPI_SUM;
        default: throw std::runtime_error("Unknown reduce operation");
    }
}

MPI_Datatype MPIBackend::get_mpi_datatype(const Tensor& tensor) const {
    // Simplified - assume float for now
    return MPI_FLOAT;
}

void MPIBackend::all_reduce(Tensor& tensor, ReduceOp op) {
    MPI_Op mpi_op = get_mpi_op(op);
    MPI_Datatype dtype = get_mpi_datatype(tensor);

    size_t count = tensor.size();
    std::vector<float> buffer(count);

    MPI_Allreduce(tensor.data(), buffer.data(), count, dtype, mpi_op, MPI_COMM_WORLD);

    std::memcpy(tensor.data(), buffer.data(), count * sizeof(float));

    if (op == ReduceOp::AVERAGE) {
        float scale = 1.0f / world_size_;
        float* data = static_cast<float*>(tensor.data());
        for (size_t i = 0; i < count; ++i) {
            data[i] *= scale;
        }
    }
}

void MPIBackend::all_gather(const Tensor& send_tensor, std::vector<Tensor>& recv_tensors) {
    size_t count = send_tensor.size();
    MPI_Datatype dtype = get_mpi_datatype(send_tensor);

    std::vector<float> recv_buffer(count * world_size_);

    MPI_Allgather(send_tensor.data(), count, dtype,
                  recv_buffer.data(), count, dtype, MPI_COMM_WORLD);

    recv_tensors.resize(world_size_);
    for (int i = 0; i < world_size_; ++i) {
        recv_tensors[i] = Tensor(send_tensor.shape());
        std::memcpy(recv_tensors[i].data(),
                   recv_buffer.data() + i * count,
                   count * sizeof(float));
    }
}

void MPIBackend::reduce_scatter(const std::vector<Tensor>& send_tensors,
                                Tensor& recv_tensor, ReduceOp op) {
    if (send_tensors.size() != static_cast<size_t>(world_size_)) {
        throw std::runtime_error("Number of send tensors must equal world size");
    }

    size_t count = recv_tensor.size();
    MPI_Op mpi_op = get_mpi_op(op);
    MPI_Datatype dtype = get_mpi_datatype(recv_tensor);

    std::vector<float> send_buffer(count * world_size_);
    for (int i = 0; i < world_size_; ++i) {
        std::memcpy(send_buffer.data() + i * count,
                   send_tensors[i].data(),
                   count * sizeof(float));
    }

    MPI_Reduce_scatter_block(send_buffer.data(), recv_tensor.data(),
                            count, dtype, mpi_op, MPI_COMM_WORLD);
}

void MPIBackend::broadcast(Tensor& tensor, int root) {
    size_t count = tensor.size();
    MPI_Datatype dtype = get_mpi_datatype(tensor);
    MPI_Bcast(tensor.data(), count, dtype, root, MPI_COMM_WORLD);
}

void MPIBackend::send(const Tensor& tensor, int dest, int tag) {
    size_t count = tensor.size();
    MPI_Datatype dtype = get_mpi_datatype(tensor);
    MPI_Send(tensor.data(), count, dtype, dest, tag, MPI_COMM_WORLD);
}

void MPIBackend::recv(Tensor& tensor, int source, int tag) {
    size_t count = tensor.size();
    MPI_Datatype dtype = get_mpi_datatype(tensor);
    MPI_Recv(tensor.data(), count, dtype, source, tag, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
}

std::shared_ptr<CommunicationRequest> MPIBackend::all_reduce_async(Tensor& tensor, ReduceOp op) {
    auto req = std::make_shared<CommunicationRequest>();
    req->is_completed = false;
    req->handle = new MPI_Request;

    MPI_Op mpi_op = get_mpi_op(op);
    MPI_Datatype dtype = get_mpi_datatype(tensor);
    size_t count = tensor.size();

    MPI_Iallreduce(MPI_IN_PLACE, tensor.data(), count, dtype, mpi_op,
                   MPI_COMM_WORLD, static_cast<MPI_Request*>(req->handle));

    return req;
}

std::shared_ptr<CommunicationRequest> MPIBackend::broadcast_async(Tensor& tensor, int root) {
    auto req = std::make_shared<CommunicationRequest>();
    req->is_completed = false;
    req->handle = new MPI_Request;

    size_t count = tensor.size();
    MPI_Datatype dtype = get_mpi_datatype(tensor);

    MPI_Ibcast(tensor.data(), count, dtype, root, MPI_COMM_WORLD,
               static_cast<MPI_Request*>(req->handle));

    return req;
}

void MPIBackend::wait(std::shared_ptr<CommunicationRequest> req) {
    if (req->is_completed) return;

    MPI_Wait(static_cast<MPI_Request*>(req->handle), MPI_STATUS_IGNORE);
    req->is_completed = true;

    delete static_cast<MPI_Request*>(req->handle);
    req->handle = nullptr;
}

bool MPIBackend::test(std::shared_ptr<CommunicationRequest> req) {
    if (req->is_completed) return true;

    int flag;
    MPI_Test(static_cast<MPI_Request*>(req->handle), &flag, MPI_STATUS_IGNORE);

    if (flag) {
        req->is_completed = true;
        delete static_cast<MPI_Request*>(req->handle);
        req->handle = nullptr;
    }

    return req->is_completed;
}

}} // namespace hala::distributed
