#ifndef HALA_DISTRIBUTED_MPI_BACKEND_H
#define HALA_DISTRIBUTED_MPI_BACKEND_H

#include "backend.h"
#include <mpi.h>
#include <unordered_map>

namespace hala {
namespace distributed {

class MPIBackend : public Backend {
public:
    MPIBackend();
    ~MPIBackend() override;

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

    BackendType get_type() const override { return BackendType::MPI; }
    std::string get_name() const override { return "MPI"; }

private:
    int rank_;
    int world_size_;
    bool initialized_;

    MPI_Op get_mpi_op(ReduceOp op) const;
    MPI_Datatype get_mpi_datatype(const Tensor& tensor) const;
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_MPI_BACKEND_H
