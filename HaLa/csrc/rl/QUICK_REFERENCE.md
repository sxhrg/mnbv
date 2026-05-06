# HaLa RL Quick Reference Guide

## Algorithm Selection Guide

### When to Use Each Algorithm

#### Tabular Methods (Discrete State/Action Spaces)
- **Q-Learning**: Off-policy, discrete, simple environments
- **SARSA**: On-policy, discrete, safer exploration
- **Monte Carlo**: Episodic tasks, no bootstrapping
- **Policy/Value Iteration**: Known dynamics, small state spaces

#### Deep RL (Large/Continuous State Spaces)
- **DQN**: Discrete actions, off-policy, stable
- **Double DQN**: Reduce overestimation in DQN
- **Dueling DQN**: Better value estimation
- **Rainbow**: Best DQN performance, complex
- **PPO**: General purpose, stable, on-policy
- **SAC**: Continuous actions, sample efficient, robust
- **TD3**: Continuous actions, deterministic policy
- **DDPG**: Continuous actions, simpler than TD3

#### Model-Based RL
- **Dyna-Q**: Sample efficient, discrete
- **MBPO**: Sample efficient, continuous
- **PETS**: Model uncertainty, planning
- **Dreamer**: Latent imagination, complex

#### Multi-Agent RL
- **Independent Learning**: Simple, decentralized
- **MADDPG**: Continuous actions, mixed scenarios
- **QMIX**: Cooperative, discrete actions
- **VDN**: Cooperative, simple aggregation

## API Quick Reference

### Environment Interface

```c
// Create environment
hala_env_t* env = hala_cartpole_create();

// Reset environment
hala_array_t* state = hala_env_reset(env, seed);

// Take step
hala_step_result_t* result = hala_env_step(env, action);
// result->state, result->reward, result->done

// Cleanup
hala_env_destroy(env);
```

### Exploration Strategies

```c
// Epsilon-greedy
hala_exploration_t* exp = hala_exploration_epsilon_greedy(
    0.1,    // epsilon
    0.01,   // epsilon_min
    0.995   // epsilon_decay
);

// Boltzmann
hala_exploration_t* exp = hala_exploration_boltzmann(1.0);

// Gaussian noise
hala_exploration_t* exp = hala_exploration_gaussian(0.1);

// Ornstein-Uhlenbeck
hala_exploration_t* exp = hala_exploration_ornstein_uhlenbeck(
    0.2,    // sigma
    0.15,   // theta
    0.01,   // dt
    action_dim
);

// Decay exploration
hala_exploration_decay(exp);
```

### Replay Buffers

```c
// Create buffer
hala_replay_buffer_t* buffer = hala_replay_buffer_create(10000);

// Add transition
hala_replay_buffer_add(buffer, state, action, reward, next_state, done);

// Sample batch
int actual_size;
hala_transition_t** batch = hala_replay_buffer_sample(
    buffer, batch_size, &actual_size
);

// Prioritized replay
hala_prioritized_replay_buffer_t* per = 
    hala_prioritized_replay_buffer_create(
        10000,  // capacity
        0.6,    // alpha
        0.4,    // beta
        0.001   // beta_increment
    );

// Update priorities
hala_prioritized_replay_buffer_update_priorities(
    per, indices, priorities, count
);
```

### Q-Learning

```c
// Create agent
hala_qlearning_t* agent = hala_qlearning_create(
    num_states, num_actions, alpha, gamma, exploration
);

// Select action
int action = hala_qlearning_select_action(agent, state);

// Update
hala_qlearning_update(agent, state, action, reward, next_state, done);

// Get value
double value = hala_qlearning_get_value(agent, state);

// Save/load
hala_qlearning_save(agent, "model.dat");
hala_qlearning_t* loaded = hala_qlearning_load("model.dat");
```

### DQN

```c
// Create agent
hala_dqn_t* agent = hala_dqn_create(
    state_dim, action_dim, hidden_dim,
    learning_rate, gamma, batch_size,
    buffer_capacity, target_update_freq, exploration
);

// Select action
int action = hala_dqn_select_action(agent, state, training);

// Store transition
hala_dqn_store_transition(agent, state, action, reward, next_state, done);

// Train
double loss = hala_dqn_train_step(agent);

// Save/load
hala_dqn_save(agent, "dqn.model");
hala_dqn_t* loaded = hala_dqn_load("dqn.model");
```

### PPO

```c
// Create agent
hala_ppo_t* agent = hala_ppo_create(
    state_dim, action_dim, hidden_dim,
    actor_lr, critic_lr, gamma, lambda,
    clip_epsilon, entropy_coef, value_loss_coef,
    batch_size, n_epochs, buffer_size
);

// Select action
double log_prob, value;
int action = hala_ppo_select_action(agent, state, &log_prob, &value);

// Store step
hala_ppo_store_step(agent, state, action, reward, value, log_prob, done);

// Train (when buffer full)
if (agent->buffer_pos >= agent->buffer_size) {
    double loss = hala_ppo_train_step(agent);
}
```

### SAC

```c
// Create agent
hala_sac_t* agent = hala_sac_create(
    state_dim, action_dim, hidden_dim,
    actor_lr, critic_lr, gamma, tau,
    alpha, auto_tune_alpha, batch_size,
    buffer_capacity, action_scale
);

// Select action
hala_array_t* action = hala_sac_select_action(agent, state, training);

// Store transition
hala_sac_store_transition(agent, state, action, reward, next_state, done);

// Train
double loss = hala_sac_train_step(agent);
```

### Multi-Agent (MADDPG)

```c
// Create system
hala_maddpg_t* system = hala_maddpg_create(
    num_agents, obs_dims, action_dims, hidden_dim,
    actor_lr, critic_lr, gamma, tau,
    batch_size, buffer_capacity, action_scale
);

// Select actions
hala_array_t* actions[num_agents];
hala_maddpg_select_actions(system, observations, actions, training);

// Store transition
hala_maddpg_store_transition(
    system, observations, actions, rewards,
    next_observations, dones
);

// Train
double loss = hala_maddpg_train_step(system);
```

## Training Utilities

### Logger

```c
// Create logger
hala_logger_t* logger = hala_logger_create(
    "training.log",  // filename
    true,            // console_output
    1000,            // capacity
    100              // window_size
);

// Log episode
hala_logger_log_episode(logger, episode, reward, length, loss);

// Print summary
hala_logger_print_summary(logger);

// Save logs
hala_logger_save(logger);
```

### Evaluation

```c
// Evaluate agent
hala_eval_metrics_t* metrics = hala_evaluate_agent(
    agent, env, num_episodes, max_steps,
    render, select_action_fn
);

// Print metrics
hala_eval_metrics_print(metrics);
// Shows: mean_reward, std_reward, min_reward, max_reward,
//        mean_length, std_length, success_rate
```

### Hyperparameter Scheduling

```c
// Create scheduler
hala_scheduler_t* scheduler = hala_scheduler_create(
    HALA_SCHEDULE_LINEAR,  // or EXPONENTIAL, COSINE, STEP
    1.0,                   // initial_value
    0.01,                  // final_value
    1000                   // total_steps
);

// Get current value
double value = hala_scheduler_get_value(scheduler);

// Step scheduler
hala_scheduler_step(scheduler);
```

### Checkpointing

```c
// Create checkpoint manager
hala_checkpoint_manager_t* manager = hala_checkpoint_manager_create(
    "./checkpoints",  // save_dir
    100,              // save_frequency
    5,                // max_checkpoints
    true              // save_best_only
);

// Save checkpoint
hala_checkpoint_manager_save(
    manager, agent, episode, metric, save_fn
);

// Load best checkpoint
hala_checkpoint_manager_load_best(manager, agent, load_fn);
```

## Common Patterns

### Basic Training Loop

```c
for (int episode = 0; episode < max_episodes; episode++) {
    hala_array_t* state = hala_env_reset(env, 0);
    bool done = false;
    double total_reward = 0;
    
    while (!done) {
        // Select action
        int action = agent_select_action(agent, state, true);
        
        // Step environment
        hala_step_result_t* result = hala_env_step(env, action);
        
        // Update agent
        agent_update(agent, state, action, result->reward,
                    result->state, result->done);
        
        total_reward += result->reward;
        done = result->done;
        state = result->state;
    }
    
    printf("Episode %d: Reward = %.2f\n", episode, total_reward);
}
```

### Training with Replay Buffer

```c
for (int episode = 0; episode < max_episodes; episode++) {
    hala_array_t* state = hala_env_reset(env, 0);
    bool done = false;
    
    while (!done) {
        int action = agent_select_action(agent, state, true);
        hala_step_result_t* result = hala_env_step(env, action);
        
        // Store in replay buffer
        hala_replay_buffer_add(buffer, state, action, result->reward,
                              result->state, result->done);
        
        // Train if enough samples
        if (hala_replay_buffer_size(buffer) > batch_size) {
            int actual_size;
            hala_transition_t** batch = hala_replay_buffer_sample(
                buffer, batch_size, &actual_size
            );
            agent_train_batch(agent, batch, actual_size);
        }
        
        done = result->done;
        state = result->state;
    }
}
```

### Evaluation Loop

```c
double total_reward = 0;
for (int episode = 0; episode < eval_episodes; episode++) {
    hala_array_t* state = hala_env_reset(env, 0);
    bool done = false;
    double episode_reward = 0;
    
    while (!done) {
        // No exploration during evaluation
        int action = agent_select_action(agent, state, false);
        hala_step_result_t* result = hala_env_step(env, action);
        
        episode_reward += result->reward;
        done = result->done;
        state = result->state;
    }
    
    total_reward += episode_reward;
}

double mean_reward = total_reward / eval_episodes;
printf("Evaluation: Mean Reward = %.2f\n", mean_reward);
```

## Performance Tips

1. **Batch Size**: Larger batches (64-256) for stability
2. **Learning Rate**: Start with 1e-3 to 1e-4
3. **Replay Buffer**: 10K-1M transitions depending on task
4. **Target Update**: Every 100-1000 steps for DQN
5. **Exploration**: Start high (1.0), decay to 0.01-0.1
6. **Hidden Layers**: 2-3 layers with 64-256 units
7. **Discount Factor**: 0.95-0.99 for most tasks
8. **Gradient Clipping**: Clip to [-1, 1] or use norm clipping

## Debugging Checklist

- [ ] Environment returns correct shapes
- [ ] Rewards are properly scaled
- [ ] Exploration is working (not always greedy)
- [ ] Learning rate is appropriate
- [ ] Replay buffer has enough samples before training
- [ ] Target network is being updated
- [ ] Gradients are not exploding/vanishing
- [ ] Loss is decreasing over time
- [ ] Evaluation performance improves

## Common Issues

**Problem**: Agent not learning
- Check learning rate (too high/low)
- Verify reward scaling
- Ensure exploration is active
- Check if replay buffer has enough samples

**Problem**: Training unstable
- Reduce learning rate
- Use target networks
- Clip gradients
- Normalize observations/rewards

**Problem**: Poor sample efficiency
- Use prioritized replay
- Try model-based methods
- Increase replay buffer size
- Use n-step returns

**Problem**: Slow training
- Enable CUDA acceleration
- Increase batch size
- Use vectorized environments
- Optimize network architecture
