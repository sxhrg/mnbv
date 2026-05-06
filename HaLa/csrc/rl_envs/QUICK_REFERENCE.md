# HaLa RL环境库快速参考

## 快速开始

```c
#include "hala_rl_envs.h"

// 创建环境
hala_env_t* env = hala_env_make_by_name("CartPole-v1");

// 重置
hala_array_t* obs = env->reset(env, 42);

// 运行
hala_array_t* action = env->sample_action(env);
hala_step_result_t* result = env->step(env, action);

// 清理
hala_array_destroy(action);
hala_array_destroy(obs);
free(result);
hala_env_destroy_by_type(env, HALA_ENV_CARTPOLE);
```

## 环境列表

### 经典控制
```c
hala_env_make_by_name("CartPole-v1");      // 倒立摆
hala_env_make_by_name("MountainCar-v0");   // 爬山车
hala_env_make_by_name("Pendulum-v1");      // 钟摆
hala_env_make_by_name("Acrobot-v1");       // 双关节臂
hala_env_make_by_name("LunarLander-v2");   // 月球着陆
```

### 机器人
```c
hala_env_make_by_name("Reacher-v2");       // 到达目标
hala_env_make_by_name("Pusher-v2");        // 推物体
hala_env_make_by_name("Humanoid-v2");      // 人形机器人
```

### Atari
```c
hala_env_make_by_name("Pong-v0");          // 乒乓球
hala_env_make_by_name("Breakout-v0");      // 打砖块
```

### 多智能体
```c
hala_env_make_by_name("CooperativeNavigation-v0");  // 协作导航
```

## 环境包装器

```c
// 帧堆叠
hala_env_t* env = hala_frame_stack_wrapper_create(base_env, 4);

// 奖励归一化
env = hala_reward_norm_wrapper_create(base_env, 1e-8);

// 时间限制
env = hala_time_limit_wrapper_create(base_env, 1000);

// 监控
env = hala_monitor_wrapper_create(base_env, "log.csv", 1000);
```

## 向量化环境

```c
// 创建多个环境
hala_env_t** envs = malloc(4 * sizeof(hala_env_t*));
for (int i = 0; i < 4; i++) {
    envs[i] = hala_env_make_by_name("CartPole-v1");
}

// 向量化
hala_vec_env_t* vec_env = hala_vec_env_create(envs, 4);

// 重置所有
hala_array_t** obs = hala_vec_env_reset(vec_env);

// 并行step
hala_vec_env_step(vec_env, actions, next_states, rewards, dones);
```

## 空间操作

```c
// 创建离散空间
hala_space_t* space = hala_space_discrete_create(4);

// 创建连续空间
double low[] = {-1.0, -1.0};
double high[] = {1.0, 1.0};
int32_t shape[] = {2};
hala_space_t* space = hala_space_box_create(low, high, shape, 1);

// 采样
hala_array_t* sample = hala_space_sample(space, &seed);

// 检查包含
bool contains = hala_space_contains(space, sample);
```

## 数组操作

```c
// 创建
int32_t shape[] = {4};
hala_array_t* arr = hala_array_create(shape, 1);

// 零数组
hala_array_t* zeros = hala_array_zeros(shape, 1);

// 复制
hala_array_t* copy = hala_array_copy(arr);

// 访问数据
double value = arr->data[0];

// 销毁
hala_array_destroy(arr);
```

## 环境信息

```c
// 打印信息
hala_env_print_info(env);

// 测试随机策略
hala_env_test_random_policy(env, 10);

// 访问空间
hala_space_t* obs_space = env->observation_space;
hala_space_t* act_space = env->action_space;
```

## 完整训练循环

```c
hala_env_t* env = hala_env_make_by_name("CartPole-v1");

for (int episode = 0; episode < 1000; episode++) {
    hala_array_t* state = env->reset(env, episode);
    double total_reward = 0.0;
    bool done = false;
    
    while (!done) {
        // 选择动作（这里用随机策略）
        hala_array_t* action = env->sample_action(env);
        
        // 执行
        hala_step_result_t* result = env->step(env, action);
        
        // 处理结果
        total_reward += result->reward;
        done = result->done;
        
        // 清理
        hala_array_destroy(action);
        hala_array_destroy(state);
        state = result->observation;
        free(result);
    }
    
    printf("Episode %d: %.2f\n", episode, total_reward);
    hala_array_destroy(state);
}

hala_env_destroy_by_type(env, HALA_ENV_CARTPOLE);
```

## 与RL算法集成

```c
#include "hala_rl.h"
#include "hala_rl_envs.h"

// 创建环境和智能体
hala_env_t* env = hala_env_make_by_name("CartPole-v1");
hala_dqn_agent_t* agent = hala_dqn_create(&config);

// 训练
for (int episode = 0; episode < 1000; episode++) {
    hala_array_t* state = env->reset(env, episode);
    
    while (!done) {
        int action = hala_dqn_select_action(agent, state->data);
        
        int32_t shape[1] = {1};
        hala_array_t* act = hala_array_create(shape, 1);
        act->data[0] = action;
        
        hala_step_result_t* result = env->step(env, act);
        
        hala_dqn_store_transition(agent, state->data, action,
                                  result->reward, result->observation->data,
                                  result->done);
        hala_dqn_train(agent);
        
        // 清理和更新
        hala_array_destroy(act);
        hala_array_destroy(state);
        state = result->observation;
        done = result->done;
        free(result);
    }
    
    hala_array_destroy(state);
}
```

## 自定义环境模板

```c
typedef struct {
    // 状态变量
    double x, y;
    int32_t steps;
    uint64_t seed;
} my_env_state_t;

static hala_array_t* my_reset(hala_env_t* env, uint64_t seed) {
    my_env_state_t* state = (my_env_state_t*)env->state;
    state->seed = seed;
    state->x = 0.0;
    state->y = 0.0;
    state->steps = 0;
    
    int32_t shape[1] = {2};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->x;
    obs->data[1] = state->y;
    return obs;
}

static hala_step_result_t* my_step(hala_env_t* env, hala_array_t* action) {
    my_env_state_t* state = (my_env_state_t*)env->state;
    
    // 更新状态
    state->x += action->data[0];
    state->y += action->data[1];
    state->steps++;
    
    // 创建观察
    int32_t shape[1] = {2};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->x;
    obs->data[1] = state->y;
    
    // 计算奖励
    double reward = -sqrt(state->x * state->x + state->y * state->y);
    bool done = (state->steps >= 100);
    
    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = done;
    result->truncated = done;
    
    return result;
}

hala_env_t* my_env_create(void) {
    hala_env_t* env = malloc(sizeof(hala_env_t));
    my_env_state_t* state = malloc(sizeof(my_env_state_t));
    
    // 设置空间
    int32_t obs_shape[1] = {2};
    double obs_low[2] = {-10, -10};
    double obs_high[2] = {10, 10};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);
    
    int32_t act_shape[1] = {2};
    double act_low[2] = {-1, -1};
    double act_high[2] = {1, 1};
    env->action_space = hala_space_box_create(act_low, act_high, act_shape, 1);
    
    // 设置函数
    env->state = state;
    env->reset = my_reset;
    env->step = my_step;
    env->render = NULL;
    env->close = NULL;
    env->sample_action = NULL;
    env->seed = NULL;
    
    return env;
}
```

## 编译

```bash
# 编译库
mkdir build && cd build
cmake ..
make

# 编译自己的程序
gcc -o my_program my_program.c -L. -lhala_rl_envs -lm
```

## 常见问题

**Q: 如何选择环境？**  
A: 根据任务选择：离散动作用CartPole/Atari，连续控制用Pendulum/机器人。

**Q: 如何加速训练？**  
A: 使用向量化环境并行采样，使用包装器归一化。

**Q: 如何调试环境？**  
A: 使用`hala_env_print_info()`和`hala_env_test_random_policy()`。

**Q: 内存泄漏？**  
A: 确保所有`hala_array_t*`都调用`hala_array_destroy()`。

## 性能提示

1. 使用向量化环境提高吞吐量
2. 复用数组而不是频繁创建/销毁
3. 使用帧堆叠减少网络调用
4. 批量处理经验回放

## 更多信息

- 完整文档: `README.md`
- 实现细节: `IMPLEMENTATION_SUMMARY.md`
- 示例代码: `examples/`
- 源代码: `core/`, `classic/`, `robotics/`, `atari/`, `multi_agent/`
