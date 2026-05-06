# HaLa RL Environments Library

完整的强化学习环境库，提供OpenAI Gym兼容接口的C语言实现。

## 特性

- **经典控制环境**: CartPole, MountainCar, Pendulum, Acrobot, LunarLander
- **机器人环境**: Reacher, Pusher, Humanoid
- **Atari游戏环境**: Pong, Breakout, Space Invaders, Seaquest
- **多智能体环境**: 协作导航, 捕食者-猎物, 交通仿真
- **环境包装器**: 帧堆叠, 归一化, 向量化
- **OpenAI Gym兼容接口**
- **纯C实现，高性能**

## 目录结构

```
rl_envs/
├── core/                   # 核心基类和包装器
│   ├── env_base.h/c       # 环境基类
│   └── env_wrappers.h/c   # 环境包装器
├── classic/               # 经典控制环境
│   ├── cartpole.h/c
│   ├── mountaincar.h/c
│   ├── pendulum.h/c
│   ├── acrobot.h/c
│   └── lunarlander.h/c
├── robotics/              # 机器人环境
│   ├── reacher.h/c
│   ├── pusher.h/c
│   └── humanoid.h/c
├── atari/                 # Atari游戏环境
│   ├── atari_base.h
│   ├── pong.c
│   └── breakout.c
├── multi_agent/           # 多智能体环境
│   ├── multi_agent_particle.h
│   └── cooperative_navigation.c
├── examples/              # 示例程序
├── hala_rl_envs.h        # 主头文件
├── env_registry.c        # 环境注册表
└── CMakeLists.txt        # 构建配置
```

## 编译

```bash
mkdir build
cd build
cmake ..
make
```

## 使用示例

### 基本使用

```c
#include "hala_rl_envs.h"

int main(void) {
    // 创建环境
    hala_env_t* env = hala_env_make_by_name("CartPole-v1");
    
    // 打印环境信息
    hala_env_print_info(env);
    
    // 重置环境
    hala_array_t* obs = env->reset(env, 42);
    
    // 运行一个episode
    bool done = false;
    double total_reward = 0.0;
    
    while (!done) {
        // 采样随机动作
        hala_array_t* action = env->sample_action(env);
        
        // 执行动作
        hala_step_result_t* result = env->step(env, action);
        
        total_reward += result->reward;
        done = result->done;
        
        // 清理
        hala_array_destroy(action);
        hala_array_destroy(obs);
        obs = result->observation;
        free(result);
    }
    
    printf("Total reward: %.2f\n", total_reward);
    
    // 销毁环境
    hala_array_destroy(obs);
    hala_env_destroy_by_type(env, HALA_ENV_CARTPOLE);
    
    return 0;
}
```

### 使用环境包装器

```c
// 创建基础环境
hala_env_t* base_env = hala_env_make_by_name("CartPole-v1");

// 添加帧堆叠包装器
hala_env_t* env = hala_frame_stack_wrapper_create(base_env, 4);

// 添加奖励归一化
env = hala_reward_norm_wrapper_create(env, 1e-8);

// 使用包装后的环境
hala_array_t* obs = env->reset(env, 42);
// ...
```

### 向量化环境

```c
// 创建多个环境实例
int num_envs = 4;
hala_env_t** envs = malloc(num_envs * sizeof(hala_env_t*));
for (int i = 0; i < num_envs; i++) {
    envs[i] = hala_env_make_by_name("CartPole-v1");
}

// 创建向量化环境
hala_vec_env_t* vec_env = hala_vec_env_create(envs, num_envs);

// 重置所有环境
hala_array_t** observations = hala_vec_env_reset(vec_env);

// 并行执行动作
hala_array_t** actions = malloc(num_envs * sizeof(hala_array_t*));
hala_array_t** next_states = malloc(num_envs * sizeof(hala_array_t*));
double* rewards = malloc(num_envs * sizeof(double));
bool* dones = malloc(num_envs * sizeof(bool));

for (int i = 0; i < num_envs; i++) {
    actions[i] = envs[i]->sample_action(envs[i]);
}

hala_vec_env_step(vec_env, actions, next_states, rewards, dones);

// 清理
// ...
```

## 环境列表

### 经典控制环境

| 环境名称 | 观察空间 | 动作空间 | 描述 |
|---------|---------|---------|------|
| CartPole-v1 | Box(4) | Discrete(2) | 平衡倒立摆 |
| MountainCar-v0 | Box(2) | Discrete(3) | 爬山车 |
| Pendulum-v1 | Box(3) | Box(1) | 摆动钟摆 |
| Acrobot-v1 | Box(6) | Discrete(3) | 双关节机械臂 |
| LunarLander-v2 | Box(8) | Discrete(4) | 月球着陆器 |

### 机器人环境

| 环境名称 | 观察空间 | 动作空间 | 描述 |
|---------|---------|---------|------|
| Reacher-v2 | Box(10) | Box(2) | 双关节到达目标 |
| Pusher-v2 | Box(20) | Box(7) | 7自由度推物体 |
| Humanoid-v2 | Box(44) | Box(17) | 人形机器人行走 |

### Atari游戏环境

| 环境名称 | 观察空间 | 动作空间 | 描述 |
|---------|---------|---------|------|
| Pong-v0 | Box(210,160,3) | Discrete(3) | 乒乓球游戏 |
| Breakout-v0 | Box(210,160,3) | Discrete(4) | 打砖块游戏 |

### 多智能体环境

| 环境名称 | 描述 |
|---------|------|
| CooperativeNavigation-v0 | 多智能体协作导航 |
| PredatorPrey-v0 | 捕食者-猎物追逐 |
| Traffic-v0 | 交通流仿真 |

## API参考

### 核心接口

```c
// 环境创建
hala_env_t* hala_env_make(hala_env_type_t type);
hala_env_t* hala_env_make_by_name(const char* name);

// 环境操作
hala_array_t* env->reset(hala_env_t* env, uint64_t seed);
hala_step_result_t* env->step(hala_env_t* env, hala_array_t* action);
hala_array_t* env->sample_action(hala_env_t* env);

// 环境销毁
void hala_env_destroy_by_type(hala_env_t* env, hala_env_type_t type);
```

### 空间类型

```c
// 创建空间
hala_space_t* hala_space_discrete_create(int32_t n);
hala_space_t* hala_space_box_create(double* low, double* high, 
                                     int32_t* shape, int32_t ndim);

// 空间采样
hala_array_t* hala_space_sample(hala_space_t* space, uint64_t* seed);
bool hala_space_contains(hala_space_t* space, hala_array_t* x);
```

### 数组操作

```c
// 创建数组
hala_array_t* hala_array_create(int32_t* shape, int32_t ndim);
hala_array_t* hala_array_zeros(int32_t* shape, int32_t ndim);
hala_array_t* hala_array_copy(const hala_array_t* src);

// 销毁数组
void hala_array_destroy(hala_array_t* array);
```

## 与RL模块集成

本环境库与HaLa的RL模块完全集成：

```c
#include "hala_rl.h"
#include "hala_rl_envs.h"

// 创建环境
hala_env_t* env = hala_env_make_by_name("CartPole-v1");

// 创建DQN智能体
hala_dqn_config_t config = {
    .state_dim = 4,
    .action_dim = 2,
    .hidden_dim = 64,
    .learning_rate = 0.001,
    .gamma = 0.99,
    .epsilon_start = 1.0,
    .epsilon_end = 0.01,
    .epsilon_decay = 0.995
};

hala_dqn_agent_t* agent = hala_dqn_create(&config);

// 训练
for (int episode = 0; episode < 1000; episode++) {
    hala_array_t* state = env->reset(env, episode);
    double total_reward = 0.0;
    bool done = false;
    
    while (!done) {
        // 选择动作
        int action = hala_dqn_select_action(agent, state->data);
        
        // 执行动作
        int32_t act_shape[1] = {1};
        hala_array_t* action_array = hala_array_create(act_shape, 1);
        action_array->data[0] = action;
        
        hala_step_result_t* result = env->step(env, action_array);
        
        // 存储经验
        hala_dqn_store_transition(agent, state->data, action, 
                                  result->reward, result->observation->data,
                                  result->done);
        
        // 训练
        hala_dqn_train(agent);
        
        total_reward += result->reward;
        done = result->done;
        
        // 清理
        hala_array_destroy(action_array);
        hala_array_destroy(state);
        state = result->observation;
        free(result);
    }
    
    printf("Episode %d: reward=%.2f\n", episode, total_reward);
    hala_array_destroy(state);
}
```

## 性能优化

- 使用向量化环境并行采样
- 使用帧堆叠减少网络输入
- 使用观察归一化稳定训练
- 使用奖励归一化加速收敛

## 扩展自定义环境

```c
// 1. 定义状态结构
typedef struct {
    // 环境状态变量
    double x, y;
    int32_t steps;
    uint64_t seed;
} my_env_state_t;

// 2. 实现环境接口
static hala_array_t* my_env_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* my_env_step(hala_env_t* env, hala_array_t* action);

// 3. 创建环境
hala_env_t* my_env_create(void) {
    hala_env_t* env = malloc(sizeof(hala_env_t));
    my_env_state_t* state = malloc(sizeof(my_env_state_t));
    
    // 设置观察和动作空间
    env->observation_space = hala_space_box_create(...);
    env->action_space = hala_space_discrete_create(...);
    
    // 设置函数指针
    env->state = state;
    env->reset = my_env_reset;
    env->step = my_env_step;
    
    return env;
}
```

## 许可证

Copyright (c) HaLa Project

## 贡献

欢迎提交问题和拉取请求！
