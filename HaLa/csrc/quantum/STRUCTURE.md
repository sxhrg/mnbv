# HaLa量子计算模块 - 项目结构

## 目录结构

```
quantum/
├── hala_quantum.h              # 主头文件，包含所有公共API
├── CMakeLists.txt              # CMake构建配置
├── Makefile                    # 简化的Make构建文件
├── README.md                   # 项目文档
├── STRUCTURE.md                # 本文件
│
├── core/                       # 核心功能
│   ├── qstate.c               # 量子态表示实现
│   └── qgpu.c                 # GPU加速支持
│
├── gates/                      # 量子门
│   └── qgates.c               # 量子门实现
│
├── circuits/                   # 量子电路
│   └── qcircuit.c             # 量子电路构建和模拟
│
├── algorithms/                 # 量子算法
│   └── qalgorithms.c          # QFT、Grover、VQE、QAOA
│
├── noise/                      # 噪声模型
│   └── qnoise.c               # 噪声模型和量子误差校正
│
└── examples/                   # 示例程序
    └── basic_examples.c       # 基本使用示例
```

## 模块说明

### 1. 核心模块 (core/)

**qstate.c** - 量子态表示
- 量子态创建和销毁
- 态向量、密度矩阵、稳定子表示
- 量子态初始化（|0⟩, |1⟩, |+⟩, 自定义）
- 量子态归一化
- 张量积操作
- 保真度和纯度计算
- 量子态测量和采样

**qgpu.c** - GPU加速
- GPU设备初始化和管理
- 主机-设备数据传输
- GPU内存池管理
- CUDA/OpenCL/Vulkan支持框架

### 2. 量子门模块 (gates/)

**qgates.c** - 量子门实现
- 单量子比特门（Pauli、Hadamard、旋转门）
- 双量子比特门（CNOT、CZ、SWAP）
- 多量子比特门（Toffoli、Fredkin）
- 参数化门
- 自定义门矩阵
- 门应用到量子态

### 3. 量子电路模块 (circuits/)

**qcircuit.c** - 量子电路
- 电路创建和销毁
- 门的添加、插入、删除
- 电路模拟（态向量演化）
- 多次测量模拟
- 电路深度计算
- 电路优化（门消除）
- 电路分解（多量子比特门分解为基本门）

### 4. 量子算法模块 (algorithms/)

**qalgorithms.c** - 量子算法
- **量子傅里叶变换 (QFT)**
  - 正向和逆向QFT
  - 任意量子比特数支持
  
- **Grover搜索算法**
  - 自定义Oracle函数
  - 扩散算子
  - 可配置迭代次数
  
- **变分量子本征求解器 (VQE)**
  - 哈密顿量期望值计算
  - 参数化变分线路
  - 经典优化器集成
  
- **量子近似优化算法 (QAOA)**
  - 成本和混合哈密顿量
  - 多层QAOA
  - 参数优化

### 5. 噪声模块 (noise/)

**qnoise.c** - 噪声和误差校正
- **噪声模型**
  - 去极化噪声
  - 振幅阻尼（T1过程）
  - 相位阻尼（T2过程）
  - 比特翻转
  - 相位翻转
  - 热噪声
  - 自定义Kraus算符
  
- **量子误差校正**
  - Steane码
  - Surface码
  - 编码/解码电路
  - 症状测量

### 6. 示例程序 (examples/)

**basic_examples.c** - 基本使用示例
- Bell态创建
- 量子傅里叶变换
- 噪声模拟
- 量子态保真度
- 电路优化
- 张量积

## 数据结构

### 量子态 (hala_qstate_t)
```c
typedef struct {
    hala_qstate_type_t type;    // 态类型（向量/密度矩阵/稳定子）
    uint32_t num_qubits;        // 量子比特数
    uint64_t dim;               // 希尔伯特空间维度
    void* data;                 // 态数据
    hala_dtype_t dtype;         // 数据类型
    bool is_normalized;         // 是否归一化
    void* metadata;             // 元数据
} hala_qstate_t;
```

### 量子门 (hala_qgate_t)
```c
typedef struct {
    hala_qgate_type_t type;     // 门类型
    uint32_t* qubits;           // 作用的量子比特
    uint32_t num_qubits;        // 量子比特数
    double* params;             // 参数
    uint32_t num_params;        // 参数数量
    void* matrix;               // 自定义门矩阵
    char* name;                 // 门名称
} hala_qgate_t;
```

### 量子电路 (hala_qcircuit_t)
```c
typedef struct {
    uint32_t num_qubits;        // 量子比特数
    uint32_t num_classical;     // 经典比特数
    hala_qgate_t** gates;       // 门数组
    uint32_t num_gates;         // 门数量
    uint32_t capacity;          // 容量
    char* name;                 // 电路名称
    void* metadata;             // 元数据
} hala_qcircuit_t;
```

### 噪声模型 (hala_noise_model_t)
```c
typedef struct {
    hala_noise_type_t type;     // 噪声类型
    double* params;             // 噪声参数
    uint32_t num_params;        // 参数数量
    void* kraus_ops;            // Kraus算符
    uint32_t num_kraus;         // Kraus算符数量
} hala_noise_model_t;
```

## API设计原则

1. **C语言接口** - 所有公共API使用C语言，确保最大兼容性
2. **资源管理** - 明确的创建/销毁函数对
3. **错误处理** - 返回整数错误码（0表示成功，负数表示错误）
4. **内存安全** - 所有指针参数进行NULL检查
5. **性能优化** - 支持原地操作，减少内存分配
6. **可扩展性** - 预留元数据字段用于未来扩展

## 依赖关系

```
quantum/
├── 依赖 HaLa核心库
│   ├── hala_memory.h      # 内存管理
│   ├── hala_runtime.h     # 运行时
│   └── hala_container.h   # 容器
│
├── 依赖 HaLa线性代数库
│   ├── hala_dense_linalg.h  # 密集线性代数
│   └── hala_complex.h       # 复数运算
│
└── 可选依赖
    ├── CUDA Toolkit       # CUDA加速
    ├── OpenCL             # OpenCL加速
    └── Vulkan SDK         # Vulkan加速
```

## 编译选项

### CMake选项
- `HALA_QUANTUM_USE_CUDA` - 启用CUDA加速
- `HALA_QUANTUM_USE_OPENCL` - 启用OpenCL加速
- `HALA_QUANTUM_USE_VULKAN` - 启用Vulkan加速
- `HALA_QUANTUM_BUILD_TESTS` - 构建测试
- `HALA_QUANTUM_BUILD_EXAMPLES` - 构建示例

### 编译器标志
- `-O3` - 最高优化级别
- `-march=native` - 针对本地CPU优化
- `-fopenmp` - 启用OpenMP并行
- `-Wall -Wextra` - 启用所有警告

## 性能特性

### 内存优化
- 对象池管理
- 延迟分配
- 原地操作
- GPU内存池

### 并行化
- OpenMP多线程
- SIMD向量化
- GPU并行计算
- 异步操作

### 算法优化
- 门融合
- 电路优化
- 稀疏态表示
- 张量网络收缩

## 测试覆盖

- 单元测试：每个函数的正确性
- 集成测试：模块间协作
- 性能测试：基准测试
- 数值精度测试：浮点误差控制

## 未来扩展

### 短期计划
- 更多量子算法（Shor、HHL）
- 张量网络集成
- 量子化学接口
- 可视化工具

### 长期计划
- 量子机器学习
- 实际量子硬件后端
- 分布式量子模拟
- 量子编译器优化

## 贡献指南

1. 遵循现有代码风格
2. 添加完整的函数注释
3. 编写单元测试
4. 更新文档
5. 性能关键代码需要基准测试

## 版本历史

- **v0.1.0** (2026-04-17) - 初始版本
  - 量子态表示
  - 基本量子门
  - 量子电路
  - 基本量子算法
  - 噪声模型
  - GPU加速框架

---

**文档版本**: 1.0  
**最后更新**: 2026-04-17  
**维护者**: HaLa项目团队
