# HaLa 量子计算模拟模块

## 概述

HaLa量子计算模拟模块提供完整的量子计算模拟功能，支持量子态表示、量子门操作、量子电路构建、量子算法实现和噪声模拟。

## 核心功能

### 1. 量子态表示
- **态向量表示** (ket/bra)
- **密度矩阵表示**
- **稳定子表示**
- **稀疏态向量**

支持的操作：
- 量子态初始化（|0⟩, |1⟩, |+⟩, 自定义）
- 量子态归一化
- 张量积和纠缠态构建
- 部分迹操作
- 保真度和纯度计算
- 量子态测量和坍缩
- 多次采样

### 2. 量子门

#### 单量子比特门
- Pauli门 (X, Y, Z)
- Hadamard门 (H)
- 相位门 (S, T)
- 旋转门 (RX, RY, RZ)
- 通用单量子比特门 (U)

#### 双量子比特门
- CNOT (受控非门)
- CZ (受控Z门)
- SWAP (交换门)
- 受控旋转门 (CRX, CRY, CRZ)

#### 多量子比特门
- Toffoli门 (CCNOT)
- Fredkin门 (CSWAP)
- 自定义门矩阵

### 3. 量子电路
- 电路构建（添加、插入、删除门）
- 电路模拟（态向量演化）
- 多次测量模拟
- 电路深度计算
- 电路优化（门消除）
- 电路分解（多量子比特门分解）

### 4. 量子算法

#### 量子傅里叶变换 (QFT)
- 正向QFT
- 逆向QFT
- 支持任意量子比特数

#### Grover搜索算法
- 自定义Oracle函数
- 可配置迭代次数
- 扩散算子实现

#### 变分量子本征求解器 (VQE)
- 自定义哈密顿量
- 参数化变分线路
- 经典优化器集成
- 能量期望值计算

#### 量子近似优化算法 (QAOA)
- 成本哈密顿量
- 混合哈密顿量
- 多层QAOA
- 参数优化

### 5. 噪声模型

#### 噪声类型
- **去极化噪声** - 量子态向最大混合态演化
- **振幅阻尼** - 能量耗散（T1过程）
- **相位阻尼** - 相位退相干（T2过程）
- **比特翻转** - 随机X门错误
- **相位翻转** - 随机Z门错误
- **热噪声** - 温度相关的激发和弛豫
- **自定义噪声** - Kraus算符表示

#### 量子误差校正
- Steane码 (7量子比特)
- Surface码 (9量子比特)
- 编码/解码电路
- 症状测量

### 6. GPU加速
- CUDA支持
- OpenCL支持
- Vulkan支持
- GPU内存池管理
- 自动主机-设备数据传输

## 技术规格

- **最大量子比特数**: 30 (理论), 20+ (实际推荐)
- **数据类型**: Complex64, Complex128
- **并行化**: OpenMP多线程
- **内存优化**: 对象池、延迟分配
- **精度**: 可配置浮点精度

## 构建

### 基本构建
```bash
mkdir build && cd build
cmake ..
make
```

### 启用CUDA加速
```bash
cmake -DHALA_QUANTUM_USE_CUDA=ON ..
make
```

### 启用OpenCL加速
```bash
cmake -DHALA_QUANTUM_USE_OPENCL=ON ..
make
```

### 构建测试和示例
```bash
cmake -DHALA_QUANTUM_BUILD_TESTS=ON -DHALA_QUANTUM_BUILD_EXAMPLES=ON ..
make
make test
```

## 使用示例

### 创建量子态
```c
#include "hala_quantum.h"

// 创建3量子比特态向量
hala_qstate_t* state = hala_qstate_create(3, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);

// 初始化为|000⟩
hala_qstate_init_zero(state);

// 清理
hala_qstate_destroy(state);
```

### 构建量子电路
```c
// 创建3量子比特电路
hala_qcircuit_t* circuit = hala_qcircuit_create(3, 0);

// 添加Hadamard门到第0个量子比特
uint32_t q0 = 0;
hala_qgate_t* h_gate = hala_qgate_create(HALA_QGATE_H, &q0, 1);
hala_qcircuit_add_gate(circuit, h_gate);

// 添加CNOT门（控制比特0，目标比特1）
uint32_t cnot_qubits[2] = {0, 1};
hala_qgate_t* cnot = hala_qgate_create(HALA_QGATE_CNOT, cnot_qubits, 2);
hala_qcircuit_add_gate(circuit, cnot);

// 模拟电路
hala_qstate_t* state = hala_qstate_create(3, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
hala_qstate_init_zero(state);
hala_qcircuit_simulate(circuit, state);

// 测量
hala_qmeasurement_t result;
hala_qstate_measure_all(state, &result);

// 清理
hala_qstate_destroy(state);
hala_qcircuit_destroy(circuit);
```

### 量子傅里叶变换
```c
hala_qcircuit_t* circuit = hala_qcircuit_create(4, 0);

uint32_t qubits[4] = {0, 1, 2, 3};
hala_qft(circuit, qubits, 4, false);  // 正向QFT

hala_qstate_t* state = hala_qstate_create(4, HALA_QSTATE_VECTOR, HALA_DTYPE_COMPLEX128);
hala_qstate_init_zero(state);
hala_qcircuit_simulate(circuit, state);

hala_qstate_destroy(state);
hala_qcircuit_destroy(circuit);
```

### 添加噪声
```c
// 创建去极化噪声模型（错误率10%）
double p = 0.1;
hala_noise_model_t* noise = hala_noise_create(HALA_NOISE_DEPOLARIZING, &p, 1);

// 应用噪声到第0个量子比特
uint32_t qubit = 0;
hala_noise_apply(noise, state, &qubit, 1);

hala_noise_destroy(noise);
```

## 性能优化

### 多线程
模块自动使用OpenMP进行多线程并行化。可通过环境变量控制：
```bash
export OMP_NUM_THREADS=8
```

### GPU加速
```c
// 初始化GPU设备
hala_quantum_device_t device;
hala_quantum_device_init(&device, 0);  // 使用GPU 0

// 将量子态传输到GPU
hala_qstate_to_device(state, &device);

// GPU上模拟电路
hala_qcircuit_simulate_gpu(circuit, state, &device);

// 传输回主机
hala_qstate_to_host(state);

// 清理
hala_quantum_device_finalize(&device);
```

## 集成

### 与线性代数模块集成
量子态和门矩阵使用HaLa线性代数模块的高性能实现。

### 与张量模块集成
多量子比特操作使用张量收缩优化。

### 与优化模块集成
VQE和QAOA使用HaLa优化模块的梯度下降、BFGS等优化器。

## 验证和测试

模块包含完整的单元测试和集成测试：
- 量子态操作正确性
- 量子门矩阵验证
- 量子算法结果验证
- 噪声模型正确性
- 性能基准测试

## 对标项目

- **Qiskit** - IBM量子计算框架
- **Cirq** - Google量子计算框架
- **QuTiP** - 量子工具箱
- **PennyLane** - 可微分量子编程

## 开发路线图

### 第一阶段（已完成）
- ✅ 量子态表示
- ✅ 基本量子门
- ✅ 量子电路构建
- ✅ 基本量子算法
- ✅ 噪声模型

### 第二阶段（进行中）
- 🔄 GPU加速优化
- 🔄 张量网络集成
- 🔄 更多量子算法
- 🔄 量子化学接口

### 第三阶段（计划中）
- 📋 量子机器学习
- 📋 量子优化算法
- 📋 实际量子硬件后端
- 📋 可视化工具

## 许可证

本模块是HaLa项目的一部分，遵循HaLa项目许可证。

## 贡献

欢迎贡献代码、报告问题和提出改进建议。

## 联系方式

HaLa项目团队
