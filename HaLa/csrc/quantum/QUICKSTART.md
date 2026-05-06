# HaLa量子计算模块 - 快速入门指南

## 5分钟快速开始

### 1. 编译模块

```bash
cd f:/xunlie/xunlie/backstage-master/HaLa/csrc/quantum
make
```

### 2. 运行示例

```bash
make run
```

## 基本概念

### 量子态

量子态是量子系统的状态描述。在HaLa中，支持多种表示方式：

- **态向量** (ket): |ψ⟩ = α|0⟩ + β|1⟩
- **密度矩阵**: ρ = |ψ⟩⟨ψ|
- **稳定子**: 用于大规模Clifford电路模拟

### 量子门

量子门是作用在量子态上的幺正变换：

- **单量子比特门**: X, Y, Z, H, S, T, RX, RY, RZ
- **双量子比特门**: CNOT, CZ, SWAP
- **多量子比特门**: Toffoli, Fredkin

### 量子电路

量子电路是量子门的有序序列，描述量子算法的执行流程。

## 代码示例

### 示例1: Hello Quantum - 创建叠加态

```c
#include "hala_quantum.h"

int main() {
    // 创建1个量子比特
    hala_qstate_t* state = hala_qstate_create(1, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    
    // 初始化为|0⟩
    hala_qstate_init_zero(state);
    
    // 应用Hadamard门创建叠加态 |+⟩ = (|0⟩ + |1⟩)/√2
    uint32_t qubit = 0;
    hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &qubit, 1);
    hala_qgate_apply(h_gate, state);
    
    // 测量
    hala_qmeasurement_t result;
    hala_qstate_measure_all(state, &result);
    printf("测量结果: %llu (概率: %.4f)\n", result.outcome, result.probability);
    
    // 清理
    hala_qgate_destroy(h_gate);
    hala_qstate_destroy(state);
    return 0;
}
```

### 示例2: 量子纠缠 - Bell态

```c
#include "hala_quantum.h"

int main() {
    // 创建2量子比特电路
    hala_qcircuit_t* circuit = hala_qcircuit_create(2, 0);
    
    // H门作用在第0个量子比特
    uint32_t q0 = 0;
    hala_qgate_t* h = hala_qgate_create(HALA_QGATE_H, &q0, 1);
    hala_qcircuit_add_gate(circuit, h);
    
    // CNOT门（控制比特0，目标比特1）
    uint32_t cnot_qubits[2] = {0, 1};
    hala_qgate_t* cnot = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits, 2);
    hala_qcircuit_add_gate(circuit, cnot);
    
    // 创建初始态|00⟩并模拟
    hala_qstate_t* state = hala_qstate_create(2, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_init_zero(state);
    hala_qcircuit_simulate(circuit, state);
    
    // 多次测量
    uint64_t outcomes[100];
    hala_qstate_sample(state, 100, outcomes, NULL);
    
    // 统计结果
    int count_00 = 0, count_11 = 0;
    for (int i = 0; i < 100; i++) {
        if (outcomes[i] == 0) count_00++;      // |00⟩
        else if (outcomes[i] == 3) count_11++; // |11⟩
    }
    printf("Bell态测量: |00⟩=%d次, |11⟩=%d次\n", count_00, count_11);
    
    // 清理
    hala_qstate_destroy(state);
    hala_qcircuit_destroy(circuit);
    return 0;
}
```

### 示例3: 量子算法 - 3量子比特QFT

```c
#include "hala_quantum.h"

int main() {
    // 创建3量子比特电路
    hala_qcircuit_t* circuit = hala_qcircuit_create(3, 0);
    
    // 构建QFT电路
    uint32_t qubits[3] = {0, 1, 2};
    hala_qft(circuit, qubits, 3, false);
    
    printf("QFT电路深度: %d\n", hala_qcircuit_depth(circuit));
    printf("QFT门数量: %d\n", circuit->num_gates);
    
    // 创建初始态并应用QFT
    hala_qstate_t* state = hala_qstate_create(3, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_init_zero(state);
    hala_qcircuit_simulate(circuit, state);
    
    // 清理
    hala_qstate_destroy(state);
    hala_qcircuit_destroy(circuit);
    return 0;
}
```

### 示例4: 噪声模拟

```c
#include "hala_quantum.h"

int main() {
    // 创建量子态
    hala_qstate_t* state = hala_qstate_create(1, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
    hala_qstate_init_plus(state);
    
    // 创建去极化噪声（错误率10%）
    double error_rate = 0.10;
    hala_noise_model_t* noise = hala_noise_create(HALA_NOISE_DEPOLARIZING, &error_rate, 1);
    
    // 应用噪声
    uint32_t qubit = 0;
    hala_noise_apply(noise, state, &qubit, 1);
    
    printf("噪声应用成功\n");
    
    // 清理
    hala_noise_destroy(noise);
    hala_qstate_destroy(state);
    return 0;
}
```

## API速查表

### 量子态操作

| 函数 | 功能 |
|------|------|
| `hala_qstate_create()` | 创建量子态 |
| `hala_qstate_destroy()` | 销毁量子态 |
| `hala_qstate_init_zero()` | 初始化为\|0⟩ |
| `hala_qstate_init_one()` | 初始化为\|1⟩ |
| `hala_qstate_init_plus()` | 初始化为\|+⟩ |
| `hala_qstate_normalize()` | 归一化 |
| `hala_qstate_measure_all()` | 测量所有量子比特 |
| `hala_qstate_sample()` | 多次采样 |
| `hala_qstate_fidelity()` | 计算保真度 |

### 量子门操作

| 函数 | 功能 |
|------|------|
| `hala_qgate_create()` | 创建量子门 |
| `hala_qgate_create_parametric()` | 创建参数化门 |
| `hala_qgate_destroy()` | 销毁量子门 |
| `hala_qgate_apply()` | 应用门到量子态 |

### 量子电路操作

| 函数 | 功能 |
|------|------|
| `hala_qcircuit_create()` | 创建电路 |
| `hala_qcircuit_destroy()` | 销毁电路 |
| `hala_qcircuit_add_gate()` | 添加门 |
| `hala_qcircuit_simulate()` | 模拟电路 |
| `hala_qcircuit_depth()` | 计算电路深度 |
| `hala_qcircuit_optimize()` | 优化电路 |

### 量子算法

| 函数 | 功能 |
|------|------|
| `hala_qft()` | 量子傅里叶变换 |
| `hala_grover_search()` | Grover搜索 |
| `hala_vqe_create()` | 创建VQE |
| `hala_qaoa_create()` | 创建QAOA |

### 噪声模型

| 函数 | 功能 |
|------|------|
| `hala_noise_create()` | 创建噪声模型 |
| `hala_noise_destroy()` | 销毁噪声模型 |
| `hala_noise_apply()` | 应用噪声 |
| `hala_qec_create()` | 创建误差校正码 |

## 常见问题

### Q: 最多支持多少个量子比特？
A: 理论上支持30个量子比特，但实际推荐20个以内，取决于可用内存。

### Q: 如何启用GPU加速？
A: 编译时使用 `cmake -DHALA_QUANTUM_USE_CUDA=ON`，然后使用GPU相关API。

### Q: 如何提高模拟速度？
A: 
1. 使用OpenMP并行: `make openmp`
2. 启用编译器优化: `-O3 -march=native`
3. 使用GPU加速
4. 对于Clifford电路，使用稳定子表示

### Q: 支持哪些噪声模型？
A: 去极化、振幅阻尼、相位阻尼、比特翻转、相位翻转、热噪声和自定义Kraus算符。

### Q: 如何验证结果正确性？
A: 
1. 运行示例程序: `make run`
2. 与已知结果对比（如Bell态应该50%测到|00⟩，50%测到|11⟩）
3. 检查量子态归一化
4. 使用保真度函数验证

## 下一步

- 阅读完整文档: `README.md`
- 查看项目结构: `STRUCTURE.md`
- 运行更多示例: `examples/`
- 参考开发计划: `../../Kimi_Agent_HaLa核心计划/27_HaLa_Quantum_Computing_and_Frontier_Simulation_Plan.md`

## 获取帮助

- 查看API文档: `hala_quantum.h`
- 运行示例程序了解用法
- 检查返回值（0表示成功，负数表示错误）

---

**快速入门版本**: 1.0  
**最后更新**: 2026-04-17
