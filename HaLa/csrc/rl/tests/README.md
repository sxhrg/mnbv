# HaLa RL Tests

This directory contains unit tests and integration tests for the HaLa RL module.

## Test Structure

```
tests/
├── test_core.c                    # Core infrastructure tests
├── test_tabular.c                 # Tabular RL algorithm tests
├── test_dqn.c                     # DQN family tests
├── test_policy_gradient.c         # Policy gradient tests
├── test_model_based.c             # Model-based RL tests
├── test_multi_agent.c             # Multi-agent RL tests
├── test_envs.c                    # Environment tests
├── test_utils.c                   # Utility function tests
└── CMakeLists.txt                 # Test build configuration
```

## Running Tests

### Run All Tests
```bash
cd build
ctest --verbose
```

### Run Specific Test Suite
```bash
ctest -R test_core
ctest -R test_dqn
ctest -R test_policy_gradient
```

### Run with Detailed Output
```bash
ctest --output-on-failure
```

## Test Categories

### Unit Tests
Test individual components in isolation:
- Replay buffer operations
- Exploration strategies
- Network architectures
- Utility functions

### Integration Tests
Test complete workflows:
- Agent training on simple environments
- Multi-agent coordination
- Model learning and planning
- End-to-end training loops

### Performance Tests
Benchmark performance:
- Training speed
- Memory usage
- GPU utilization
- Scalability

### Convergence Tests
Verify algorithm correctness:
- Q-Learning converges on GridWorld
- DQN solves CartPole
- PPO learns continuous control
- Multi-agent coordination emerges

## Writing Tests

### Test Template

```c
#include "hala_rl.h"
#include <assert.h>
#include <stdio.h>

void test_feature_name() {
    // Setup
    // ...
    
    // Execute
    // ...
    
    // Verify
    assert(condition);
    
    // Cleanup
    // ...
    
    printf("test_feature_name: PASSED\n");
}

int main() {
    test_feature_name();
    // Add more tests...
    
    printf("All tests passed!\n");
    return 0;
}
```

### Test Guidelines

1. **Isolation**: Each test should be independent
2. **Cleanup**: Always free allocated memory
3. **Assertions**: Use assert() for verification
4. **Coverage**: Test both success and failure cases
5. **Documentation**: Comment complex test logic

## Test Coverage

Target coverage areas:

### Core Infrastructure (test_core.c)
- [ ] Space creation and validation
- [ ] Environment interface
- [ ] Replay buffer operations
- [ ] Prioritized replay sampling
- [ ] Exploration strategies
- [ ] Reward shaping
- [ ] GAE computation
- [ ] TD error calculation

### Tabular RL (test_tabular.c)
- [ ] Q-Learning updates
- [ ] SARSA updates
- [ ] Monte Carlo returns
- [ ] TD(λ) traces
- [ ] Policy iteration convergence
- [ ] Value iteration convergence
- [ ] N-step returns

### DQN Family (test_dqn.c)
- [ ] DQN network forward pass
- [ ] Target network updates
- [ ] Double DQN action selection
- [ ] Dueling network architecture
- [ ] Rainbow components
- [ ] Categorical DQN projection
- [ ] Training step

### Policy Gradients (test_policy_gradient.c)
- [ ] Policy network forward pass
- [ ] Value network forward pass
- [ ] REINFORCE updates
- [ ] Actor-Critic updates
- [ ] PPO clipping
- [ ] SAC entropy tuning
- [ ] TD3 twin critics

### Model-Based RL (test_model_based.c)
- [ ] Transition model training
- [ ] Ensemble predictions
- [ ] Dyna-Q planning
- [ ] World model encoding
- [ ] MPC planning
- [ ] MBPO rollouts

### Multi-Agent RL (test_multi_agent.c)
- [ ] Multi-agent environment
- [ ] Joint action selection
- [ ] MADDPG centralized critic
- [ ] QMIX mixing network
- [ ] VDN value decomposition
- [ ] Communication module

### Environments (test_envs.c)
- [ ] CartPole dynamics
- [ ] MountainCar physics
- [ ] GridWorld navigation
- [ ] Environment wrappers
- [ ] Vectorized environments

### Utilities (test_utils.c)
- [ ] Logger functionality
- [ ] Evaluation metrics
- [ ] Schedulers
- [ ] Checkpointing
- [ ] Statistics computation
- [ ] Sampling functions

## Continuous Integration

Tests are automatically run on:
- Every commit
- Pull requests
- Nightly builds

CI checks:
- All tests pass
- No memory leaks (valgrind)
- Code coverage > 80%
- Performance benchmarks

## Debugging Failed Tests

1. Run test with verbose output:
   ```bash
   ctest -R test_name --verbose
   ```

2. Run test directly:
   ```bash
   ./test_name
   ```

3. Use debugger:
   ```bash
   gdb ./test_name
   ```

4. Check memory leaks:
   ```bash
   valgrind --leak-check=full ./test_name
   ```

## Adding New Tests

1. Create test file: `test_new_feature.c`
2. Add to CMakeLists.txt:
   ```cmake
   add_executable(test_new_feature test_new_feature.c)
   target_link_libraries(test_new_feature hala_rl)
   add_test(NAME test_new_feature COMMAND test_new_feature)
   ```
3. Write test cases
4. Run and verify
5. Add to CI pipeline

## Test Data

Test data and fixtures are in `tests/data/`:
- Sample environments
- Pre-trained models
- Reference trajectories
- Expected outputs

## Performance Benchmarks

Benchmark results are logged to `tests/benchmarks/`:
- Training time per episode
- Memory usage
- GPU utilization
- Throughput (steps/second)

Compare against baseline:
```bash
./run_benchmarks.sh
python compare_benchmarks.py
```

## Known Issues

Document any known test failures or limitations:
- Test X fails on Windows due to Y
- Test Y requires GPU
- Test Z is flaky due to randomness

## Contributing

When contributing:
1. Write tests for new features
2. Ensure all tests pass
3. Update test documentation
4. Add integration tests for complex features
