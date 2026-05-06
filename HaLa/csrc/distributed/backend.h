#ifndef HALA_DISTRIBUTED_BACKEND_H
#define HALA_DISTRIBUTED_BACKEND_H

#include <memory>
#include <string>
#include <vector>
#include <functional>
#include "../core/tensor.h"

namespace hala {
namespace distributed {

enum class BackendType {
    MPI,
    NCCL,
    GLOO,
    CUSTOM
};

enum class ReduceOp {
    SUM,
    PRODUCT,
    MIN,
    MAX,
    AVERAGE
};

struct CommunicationRequest {
    bool is_completed;
    void* handle;
    std::function<void()> callback;
};

class Backend {
public:
    virtual ~Backend() = default;

    virtual void initialize(int* argc, char*** argv) = 0;
    virtual void finalize() = 0;

    virtual int get_rank() const = 0;
    virtual int get_world_size() const = 0;

    virtual void barrier() = 0;

    virtual void all_reduce(Tensor& tensor, ReduceOp op) = 0;
    virtual void all_gather(const Tensor& send_tensor, std::vector<Tensor>& recv_tensors) = 0;
    virtual void reduce_scatter(const std::vector<Tensor>& send_tensors, Tensor& recv_tensor, ReduceOp op) = 0;
    virtual void broadcast(Tensor& tensor, int root) = 0;
    virtual void send(const Tensor& tensor, int dest, int tag) = 0;
    virtual void recv(Tensor& tensor, int source, int tag) = 0;

    virtual std::shared_ptr<CommunicationRequest> all_reduce_async(Tensor& tensor, ReduceOp op) = 0;
    virtual std::shared_ptr<CommunicationRequest> broadcast_async(Tensor& tensor, int root) = 0;

    virtual void wait(std::shared_ptr<CommunicationRequest> req) = 0;
    virtual bool test(std::shared_ptr<CommunicationRequest> req) = 0;

    virtual BackendType get_type() const = 0;
    virtual std::string get_name() const = 0;
};

class BackendFactory {
public:
    static std::shared_ptr<Backend> create_backend(BackendType type);
    static void register_backend(BackendType type,
                                std::function<std::shared_ptr<Backend>()> creator);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_BACKEND_H
