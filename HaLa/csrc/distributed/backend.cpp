#include "backend.h"
#include "mpi_backend.h"
#include "nccl_backend.h"
#include "gloo_backend.h"
#include <unordered_map>
#include <stdexcept>

namespace hala {
namespace distributed {

// Backend Factory Implementation
static std::unordered_map<BackendType, std::function<std::shared_ptr<Backend>()>> backend_registry;

std::shared_ptr<Backend> BackendFactory::create_backend(BackendType type) {
    switch (type) {
        case BackendType::MPI:
            return std::make_shared<MPIBackend>();
        case BackendType::NCCL:
            return std::make_shared<NCCLBackend>();
        case BackendType::GLOO:
            return std::make_shared<GlooBackend>();
        default:
            break;
    }

    // Check custom backends
    auto it = backend_registry.find(type);
    if (it != backend_registry.end()) {
        return it->second();
    }

    throw std::runtime_error("Unknown backend type");
}

void BackendFactory::register_backend(BackendType type,
                                      std::function<std::shared_ptr<Backend>()> creator) {
    backend_registry[type] = creator;
}

}} // namespace hala::distributed
