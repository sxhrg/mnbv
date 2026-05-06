# HaLa Reinforcement Learning Module

Complete reinforcement learning library for the HaLa project, implementing state-of-the-art RL algorithms in C/C++ with CUDA acceleration.

## Features

### Tabular RL Algorithms
- **Q-Learning**: Off-policy TD control
- **SARSA**: On-policy TD control
- **Expected SARSA**: Combines Q-Learning and SARSA
- **Monte Carlo Methods**: First-visit and every-visit MC
- **Temporal Difference Learning**: TD(0) and TD(λ) with eligibility traces
- **Policy Iteration**: Dynamic programming for optimal policy
- **Value Iteration**: Dynamic programming for optimal value function
- **N-Step Methods**: Multi-step bootstrapping

### Deep Q-Network (DQN) Family
- **DQN**: Deep Q-Network with experience replay
- **Double DQN**: Reduces overestimation bias
- **Dueling DQN**: Separate value and advantage streams
- **Rainbow DQN**: Combines multiple DQN improvements
- **Noisy DQN**: Exploration through parameter noise
- **Categorical DQN (C51)**: Distributional RL
- **Prioritized Experience Replay**: Sample important transitions

### Policy Gradient Methods
- **REINFORCE**: Monte Carlo policy gradient
- **Actor-Critic**: Combines policy and value learning
- **A2C**: Advantage Actor-Critic
- **A3C**: Asynchronous Advantage Actor-Critic
- **PPO**: Proximal Policy Optimization (clipped objective)
- **TRPO**: Trust Region Policy Optimization
- **DDPG**: Deep Deterministic Policy Gradient
- **TD3**: Twin Delayed DDPG with target policy smoothing
- **SAC**: Soft Actor-Critic with entropy regularization

### Model-Based RL
- **Dyna-Q**: Model-based planning with Q-learning
- **Dyna-Q+**: Exploration bonus for unvisited states
- **World Models**: Learn environment dynamics with VAE
- **Model Predictive Control (MPC)**: Planning with learned models
- **Imagination-Augmented Agents**: Policy learning with imagined rollouts
- **MBPO**: Model-Based Policy Optimization
- **PETS**: Probabilistic Ensembles with Trajectory Sampling
- **Dreamer**: World model with latent imagination

### Multi-Agent RL
- **Independent Learning**: Each agent learns independently
- **MADDPG**: Multi-Agent DDPG with centralized training
- **QMIX**: Q-value mixing for cooperative tasks
- **VDN**: Value Decomposition Networks
- **COMA**: Counterfactual Multi-Agent Policy Gradients
- **CommNet**: Communication networks for coordination

### Standard Environments
- **Classic Control**: CartPole, MountainCar, Pendulum, Acrobot
- **Grid Worlds**: GridWorld, FrozenLake, Taxi, CliffWalking
- **Continuous Control**: LunarLander
- **Bandits**: K-Armed Bandit, Contextual Bandit
- **Environment Wrappers**: Frame stacking, normalization, monitoring

### Training Utilities
- **Experience Replay**: Uniform and prioritized sampling
- **Exploration Strategies**: ε-greedy, Boltzmann, Gaussian, Ornstein-Uhlenbeck
- **Reward Shaping**: Potential-based and custom shaping
- **Training Loops**: Episodic, continuous, and parallel training
- **Logging and Visualization**: TensorBoard-style logging, learning curves
- **Checkpointing**: Save and load models
- **Hyperparameter Scheduling**: Linear, exponential, cosine schedules
- **Evaluation Metrics**: Mean reward, success rate, episode length

## Architecture

```
rl/
├── hala_rl.h                      # Main header (include this)
├── hala_rl_core.h                 # Core infrastructure
├── hala_rl_tabular.h              # Tabular RL algorithms
├── hala_rl_dqn.h                  # DQN family
├── hala_rl_policy_gradient.h     # Policy gradient methods
├── hala_rl_model_based.h          # Model-based RL
├── hala_rl_multi_agent.h          # Multi-agent RL
├── hala_rl_envs.h                 # Standard environments
├── hala_rl_utils.h                # Training utilities
└── CMakeLists.txt                 # Build configuration
```

## Quick Start

### Example 1: Q-Learning on GridWorld

```c
#include "hala_rl.h"

int main() {
    // Create environment
    hala_env_t* env = hala_gridworld_create(10, 10, 9, 9, NULL, 0);
    
    // Create exploration strategy
    hala_exploration_t* exploration = hala_exploration_epsilon_greedy(0.1, 0.01, 0.995);
    
    // Create Q-Learning agent
    hala_qlearning_t* agent = hala_qlearning_create(100, 4, 0.1, 0.99, exploration);
    
    // Training loop
    for (int episode = 0; episode < 1000; episode++) {
        hala_array_t* state = hala_env_reset(env, 0);
        bool done = false;
        double total_reward = 0;
        
        while (!done) {
            int action = hala_qlearning_select_action(agent, (int)state->data[0]);
            hala_step_result_t* result = hala_env_step(env, action);
            
            hala_qlearning_update(agent, (int)state->data[0], action,
                                 result->reward, (int)result->state->data[0],
                                 result->done);
            
            total_reward += result->reward;
            done = result->done;
            state = result->state;
        }
        
        hala_exploration_decay(exploration);
        printf("Episode %d: Reward = %.2f\n", episode, total_reward);
    }
    
    // Cleanup
    hala_qlearning_destroy(agent);
    hala_exploration_destroy(exploration);
    hala_env_destroy(env);
    
    return 0;
}
```

### Example 2: DQN on CartPole

```c
#include "hala_rl.h"

int main() {
    // Create environment
    hala_env_t* env = hala_cartpole_create();
    
    // Create exploration strategy
    hala_exploration_t* exploration = hala_exploration_epsilon_greedy(1.0, 0.01, 0.995);
    
    // Create DQN agent
    hala_dqn_t* agent = hala_dqn_create(
        4,          // state_dim
        2,          // action_dim
        128,        // hidden_dim
        0.001,      // learning_rate
        0.99,       // gamma
        32,         // batch_size
        10000,      // buffer_capacity
        100,        // target_update_freq
        exploration
    );
    
    // Training loop
    for (int episode = 0; episode < 1000; episode++) {
        hala_array_t* state = hala_env_reset(env, 0);
        bool done = false;
        double total_reward = 0;
        
        while (!done) {
            int action = hala_dqn_select_action(agent, state, true);
            hala_step_result_t* result = hala_env_step(env, action);
            
            hala_dqn_store_transition(agent, state, action, result->reward,
                                     result->state, result->done);
            
            if (hala_replay_buffer_size(agent->replay_buffer) > 32) {
                double loss = hala_dqn_train_step(agent);
            }
            
            total_reward += result->reward;
            done = result->done;
            state = result->state;
        }
        
        hala_exploration_decay(exploration);
        printf("Episode %d: Reward = %.2f\n", episode, total_reward);
    }
    
    // Save model
    hala_dqn_save(agent, "cartpole_dqn.model");
    
    // Cleanup
    hala_dqn_destroy(agent);
    hala_exploration_destroy(exploration);
    hala_env_destroy(env);
    
    return 0;
}
```

### Example 3: PPO on Continuous Control

```c
#include "hala_rl.h"

int main() {
    // Create environment
    hala_env_t* env = hala_pendulum_create();
    
    // Create PPO agent
    hala_ppo_t* agent = hala_ppo_create(
        3,          // state_dim
        1,          // action_dim
        64,         // hidden_dim
        0.0003,     // actor_lr
        0.001,      // critic_lr
        0.99,       // gamma
        0.95,       // lambda (GAE)
        0.2,        // clip_epsilon
        0.01,       // entropy_coef
        0.5,        // value_loss_coef
        64,         // batch_size
        10,         // n_epochs
        2048        // buffer_size
    );
    
    // Training loop
    for (int episode = 0; episode < 1000; episode++) {
        hala_array_t* state = hala_env_reset(env, 0);
        bool done = false;
        double total_reward = 0;
        
        while (!done) {
            double log_prob, value;
            int action = hala_ppo_select_action(agent, state, &log_prob, &value);
            hala_step_result_t* result = hala_env_step(env, action);
            
            hala_ppo_store_step(agent, state, action, result->reward,
                               value, log_prob, result->done);
            
            if (agent->buffer_pos >= agent->buffer_size) {
                double loss = hala_ppo_train_step(agent);
            }
            
            total_reward += result->reward;
            done = result->done;
            state = result->state;
        }
        
        printf("Episode %d: Reward = %.2f\n", episode, total_reward);
    }
    
    // Cleanup
    hala_ppo_destroy(agent);
    hala_env_destroy(env);
    
    return 0;
}
```

### Example 4: Multi-Agent MADDPG

```c
#include "hala_rl.h"

int main() {
    // Setup multi-agent environment
    int num_agents = 3;
    int obs_dims[] = {8, 8, 8};
    int action_dims[] = {2, 2, 2};
    
    hala_ma_env_t* env = hala_ma_env_create(num_agents, obs_spaces, action_spaces);
    
    // Create MADDPG system
    hala_maddpg_t* system = hala_maddpg_create(
        num_agents,
        obs_dims,
        action_dims,
        128,        // hidden_dim
        0.001,      // actor_lr
        0.001,      // critic_lr
        0.99,       // gamma
        0.01,       // tau
        64,         // batch_size
        10000,      // buffer_capacity
        1.0         // action_scale
    );
    
    // Training loop
    for (int episode = 0; episode < 1000; episode++) {
        hala_array_t** observations = hala_ma_env_reset(env, 0);
        bool done = false;
        double total_reward = 0;
        
        while (!done) {
            hala_array_t* actions[3];
            hala_maddpg_select_actions(system, observations, actions, true);
            
            hala_ma_step_result_t* result = hala_ma_env_step(env, actions);
            
            hala_maddpg_store_transition(system, observations, actions,
                                        result->rewards, result->observations,
                                        result->dones);
            
            if (hala_ma_replay_buffer_size(system->replay_buffer) > 64) {
                double loss = hala_maddpg_train_step(system);
            }
            
            for (int i = 0; i < num_agents; i++) {
                total_reward += result->rewards[i];
            }
            
            done = result->global_done;
            observations = result->observations;
        }
        
        printf("Episode %d: Total Reward = %.2f\n", episode, total_reward);
    }
    
    // Cleanup
    hala_maddpg_destroy(system);
    hala_ma_env_destroy(env);
    
    return 0;
}
```

## Building

### Prerequisites
- CMake 3.15+
- C11 compiler (GCC, Clang, MSVC)
- C++17 compiler
- CUDA Toolkit (optional, for GPU acceleration)
- HaLa core, autograd, and ML modules

### Build Instructions

```bash
cd csrc/rl
mkdir build && cd build
cmake .. -DHALA_RL_BUILD_CUDA=ON
make -j$(nproc)
sudo make install
```

### CMake Options
- `HALA_RL_BUILD_CUDA`: Enable CUDA support (default: ON)
- `HALA_RL_BUILD_TESTS`: Build tests (default: ON)
- `HALA_RL_BUILD_EXAMPLES`: Build examples (default: ON)

## Performance

The HaLa RL module is optimized for performance:

- **CUDA Acceleration**: GPU kernels for neural network operations
- **Vectorized Operations**: SIMD instructions for CPU computations
- **Parallel Training**: Multi-environment training support
- **Efficient Memory Management**: Custom allocators and memory pools
- **Optimized Replay Buffers**: Fast sampling and storage

## Integration with Deep Learning

The RL module seamlessly integrates with HaLa's deep learning components:

- Uses `hala_tensor_t` for all neural network operations
- Automatic differentiation via `hala_autograd`
- Optimizers from `hala_optimizers` (Adam, RMSprop, etc.)
- Neural network layers from `hala_nn_layers`

## Testing

Run the test suite:

```bash
cd build
ctest --verbose
```

## Documentation

Generate API documentation:

```bash
cd build
make doc_rl
```

Documentation will be generated in `build/docs/html/`.

## Contributing

Contributions are welcome! Please ensure:
- Code follows the existing style
- All tests pass
- New features include tests
- Documentation is updated

## License

Copyright (c) HaLa Project

## References

### Tabular RL
- Sutton & Barto, "Reinforcement Learning: An Introduction" (2018)

### Deep RL
- Mnih et al., "Playing Atari with Deep Reinforcement Learning" (2013)
- Van Hasselt et al., "Deep Reinforcement Learning with Double Q-learning" (2015)
- Wang et al., "Dueling Network Architectures for Deep Reinforcement Learning" (2016)
- Hessel et al., "Rainbow: Combining Improvements in Deep Reinforcement Learning" (2017)

### Policy Gradients
- Williams, "Simple Statistical Gradient-Following Algorithms" (1992)
- Mnih et al., "Asynchronous Methods for Deep Reinforcement Learning" (2016)
- Schulman et al., "Proximal Policy Optimization Algorithms" (2017)
- Schulman et al., "Trust Region Policy Optimization" (2015)
- Lillicrap et al., "Continuous Control with Deep Reinforcement Learning" (2015)
- Fujimoto et al., "Addressing Function Approximation Error in Actor-Critic Methods" (2018)
- Haarnoja et al., "Soft Actor-Critic: Off-Policy Maximum Entropy Deep RL" (2018)

### Model-Based RL
- Sutton, "Dyna, an Integrated Architecture for Learning, Planning, and Reacting" (1991)
- Ha & Schmidhuber, "World Models" (2018)
- Janner et al., "When to Trust Your Model: Model-Based Policy Optimization" (2019)
- Chua et al., "Deep Reinforcement Learning in a Handful of Trials" (2018)
- Hafner et al., "Dream to Control: Learning Behaviors by Latent Imagination" (2020)

### Multi-Agent RL
- Lowe et al., "Multi-Agent Actor-Critic for Mixed Cooperative-Competitive Environments" (2017)
- Rashid et al., "QMIX: Monotonic Value Function Factorisation for Deep MARL" (2018)
- Sunehag et al., "Value-Decomposition Networks For Cooperative Multi-Agent Learning" (2017)
- Foerster et al., "Counterfactual Multi-Agent Policy Gradients" (2018)
