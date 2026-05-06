// Example: Pipeline Parallel Training
#include "distributed/parallel.h"
#include "distributed/backend.h"
#include "distributed/mpi_backend.h"
#include <iostream>

using namespace hala::distributed;

int main(int argc, char** argv) {
    // Initialize backend
    auto backend = std::make_shared<MPIBackend>();
    backend->initialize(&argc, &argv);

    int rank = backend->get_rank();
    int world_size = backend->get_world_size();

    if (rank == 0) {
        std::cout << "Pipeline Parallel Training with " << world_size << " stages" << std::endl;
    }

    // Create pipeline parallel
    int num_stages = world_size;
    PipelineParallel pipeline(backend, num_stages);
    pipeline.set_num_microbatches(4);

    // Define stage functions
    int stage_id = rank;

    auto forward_fn = [stage_id](const Tensor& input) -> Tensor {
        std::cout << "Stage " << stage_id << " forward pass" << std::endl;
        // Simulate computation
        Tensor output = input;
        return output;
    };

    auto backward_fn = [stage_id](const Tensor& grad_output) -> Tensor {
        std::cout << "Stage " << stage_id << " backward pass" << std::endl;
        // Simulate gradient computation
        Tensor grad_input = grad_output;
        return grad_input;
    };

    pipeline.add_stage(stage_id, forward_fn, backward_fn);

    // Training loop
    for (int step = 0; step < 100; ++step) {
        Tensor input({32, 1024});
        Tensor output;

        // Forward pass through pipeline
        pipeline.forward(input, output);

        // Backward pass through pipeline
        Tensor grad_output({32, 1024});
        Tensor grad_input;
        pipeline.backward(grad_output, grad_input);

        if (step % 10 == 0 && rank == 0) {
            std::cout << "Pipeline step " << step << " completed" << std::endl;
        }
    }

    backend->finalize();
    return 0;
}
