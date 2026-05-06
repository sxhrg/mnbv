#ifndef HALA_DISTRIBUTED_GLOO_BACKEND_H
#define HALA_DISTRIBUTED_GLOO_BACKEND_H

#include "backend.h"
#include <memory>
#include <string>

namespace hala {
namespace distributed {

// Forward declarations for Gloo types
namespace gloo_impl {
    class Context;
    class Transport;
}

class GlooBackend : public Backend {
public:
    GlooBackend();
    ~GlooBackend() override;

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

    BackendType get_type() const override { return BackendType::GLOO; }
    std::string get_name() const override { return "GLOO"; }

    void set_device(const std::string& device) { device_ = device; }

private:
    int rank_;
    int world_size_;
    bool initialized_;
    std::string device_;

    std::shared_ptr<gloo_impl::Context> context_;
    std::shared_ptr<gloo_impl::Transport> transport_;

    void setup_context(const std::string& master_addr, int master_port);

    template<typename T>
    void all_reduce_impl(T* data, size_t count, ReduceOp op);

    template<typename T>
    void broadcast_impl(T* data, size_t count, int root);
};

}} // namespace hala::distributed

#endif // HALA_DISTRIBUTED_GLOO_BACKEND_H
