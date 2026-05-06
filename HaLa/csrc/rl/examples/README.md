# HaLa RL Examples

This directory contains example programs demonstrating the use of HaLa RL algorithms.

## Examples

### Tabular RL
- `example_qlearning_gridworld.c` - Q-Learning on GridWorld
- `example_sarsa_cliffwalking.c` - SARSA on CliffWalking
- `example_monte_carlo_blackjack.c` - Monte Carlo on Blackjack
- `example_policy_iteration.c` - Policy Iteration
- `example_value_iteration.c` - Value Iteration

### Deep RL
- `example_dqn_cartpole.c` - DQN on CartPole
- `example_double_dqn_atari.c` - Double DQN on Atari
- `example_dueling_dqn_mountaincar.c` - Dueling DQN on MountainCar
- `example_rainbow_dqn.c` - Rainbow DQN

### Policy Gradients
- `example_reinforce_cartpole.c` - REINFORCE on CartPole
- `example_a2c_atari.c` - A2C on Atari
- `example_ppo_continuous.c` - PPO on continuous control
- `example_sac_pendulum.c` - SAC on Pendulum
- `example_td3_reacher.c` - TD3 on Reacher
- `example_ddpg_pendulum.c` - DDPG on Pendulum

### Model-Based RL
- `example_dyna_q_maze.c` - Dyna-Q on maze
- `example_mbpo_halfcheetah.c` - MBPO on HalfCheetah
- `example_pets_cartpole.c` - PETS on CartPole
- `example_world_model.c` - World Model learning

### Multi-Agent RL
- `example_maddpg_cooperative.c` - MADDPG on cooperative task
- `example_qmix_starcraft.c` - QMIX on StarCraft
- `example_independent_learning.c` - Independent Learning

## Building Examples

```bash
cd build
cmake .. -DHALA_RL_BUILD_EXAMPLES=ON
make
```

Examples will be in `build/examples/`.

## Running Examples

```bash
# Q-Learning on GridWorld
./example_qlearning_gridworld

# DQN on CartPole
./example_dqn_cartpole --episodes 1000 --render

# PPO on Pendulum
./example_ppo_continuous --env pendulum --episodes 500

# MADDPG
./example_maddpg_cooperative --num-agents 3
```

## Example Structure

Each example follows this structure:

```c
#include "hala_rl.h"

int main(int argc, char** argv) {
    // 1. Parse arguments
    // 2. Create environment
    // 3. Create agent
    // 4. Training loop
    // 5. Evaluation
    // 6. Save results
    // 7. Cleanup
    return 0;
}
```

## Common Arguments

- `--episodes N`: Number of training episodes
- `--max-steps N`: Maximum steps per episode
- `--eval-freq N`: Evaluate every N episodes
- `--save-dir PATH`: Directory to save models
- `--log-file PATH`: Log file path
- `--render`: Render environment
- `--seed N`: Random seed
- `--cuda`: Use CUDA acceleration

## Creating Custom Examples

To create a new example:

1. Copy an existing example as template
2. Modify environment and agent creation
3. Adjust hyperparameters
4. Add to CMakeLists.txt
5. Build and test

Example CMakeLists.txt entry:

```cmake
add_executable(example_my_algorithm example_my_algorithm.c)
target_link_libraries(example_my_algorithm hala_rl)
```
