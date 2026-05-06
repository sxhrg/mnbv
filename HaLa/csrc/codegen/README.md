# HaLa Codegen - Compiler and Code Generation Module

高性能编译器和代码生成模块，支持多种目标平台和优化策略。

## 功能特性

### 1. 中间表示（IR）
- **自定义IR设计**: 类型安全的中间表示系统
- **类型系统**: 支持基本类型、指针、数组、结构体、向量
- **控制流**: 基本块、分支、循环
- **数据流**: SSA形式、Phi节点
- **IR构建器**: 便捷的IR构造接口

### 2. 优化Passes
- **死代码消除**: 移除未使用的指令
- **常量折叠**: 编译时计算常量表达式
- **公共子表达式消除**: 避免重复计算
- **循环不变量外提**: 优化循环性能
- **内联优化**: 函数内联以减少调用开销
- **向量化**: 自动SIMD向量化
- **内存到寄存器提升**: 减少内存访问
- **强度削减**: 用更快的操作替换昂贵操作

### 3. 代码生成
- **C/C++代码生成**: 生成可读的C++代码
- **LLVM IR生成**: 生成LLVM中间表示
- **CUDA代码生成**: 生成GPU kernel代码
- **向量化代码生成**: 生成SIMD指令（AVX2/AVX512）
- **汇编代码生成**: 生成x86_64汇编代码

### 4. JIT编译
- **运行时编译**: 动态编译函数
- **代码缓存**: 智能缓存管理
- **热点优化**: 识别并优化热点代码
- **内联优化**: 运行时函数内联
- **性能分析**: 运行时性能监控

### 5. 符号到数值转换
- **符号表达式编译**: 将符号表达式编译为机器码
- **自动微分**: 自动生成导数代码
- **循环优化**: 循环展开、融合、分块
- **内存访问优化**: 访问合并、预取、对齐

## 文件结构

```
codegen/
├── ir.hpp              # IR定义和类型系统
├── ir.cpp              # IR实现
├── passes.hpp          # 优化passes定义
├── passes.cpp          # 优化passes实现
├── codegen.hpp         # 代码生成器定义
├── codegen.cpp         # 代码生成器实现
├── jit.hpp             # JIT编译器定义
├── jit.cpp             # JIT编译器实现
├── symbolic.hpp        # 符号计算定义
├── symbolic.cpp        # 符号计算实现
├── CMakeLists.txt      # 构建配置
├── example.cpp         # 使用示例
└── README.md           # 本文档
```

## 使用示例

### 基本IR构建

```cpp
#include "ir.hpp"

using namespace hala::codegen;

Module module("example");
auto* i32Type = new PrimitiveType(TypeKind::Int32, 4, 4);

// 创建函数: int add(int a, int b)
std::vector<Type*> paramTypes = {i32Type, i32Type};
Function* func = module.createFunction("add", i32Type, paramTypes);

// 创建基本块
BasicBlock* entry = func->createBasicBlock("entry");

// 构建IR
IRBuilder builder(&module);
builder.setInsertPoint(entry);

auto* a = new Constant(i32Type, "a", 0);
auto* b = new Constant(i32Type, "b", 0);
Instruction* result = builder.createAdd(a, b, "result");
builder.createRet(result);
```

### 优化Passes

```cpp
#include "passes.hpp"

PassManager pm;
pm.addPass(std::make_unique<ConstantFoldingPass>());
pm.addPass(std::make_unique<DeadCodeEliminationPass>());
pm.addPass(std::make_unique<InliningPass>(100));
pm.addPass(std::make_unique<VectorizationPass>(4));

pm.run(&module);
```

### 代码生成

```cpp
#include "codegen.hpp"

// C++代码生成
CppCodeGenerator cppGen(&module);
cppGen.generate();
cppGen.writeToFile("output.cpp");

// LLVM IR生成
LLVMIRGenerator llvmGen(&module);
llvmGen.generate();
llvmGen.writeToFile("output.ll");

// CUDA代码生成
CUDACodeGenerator cudaGen(&module, 256, 128);
cudaGen.generate();
cudaGen.writeToFile("kernel.cu");

// 向量化代码生成
VectorCodeGenerator vecGen(&module, 4, "AVX2");
vecGen.generate();
vecGen.writeToFile("vectorized.cpp");
```

### JIT编译

```cpp
#include "jit.hpp"

JITCompiler::CompileOptions options;
options.optimizationLevel = 2;
options.enableInlining = true;
options.enableVectorization = true;

JITCompiler jit(options);
void* compiledFunc = jit.compile(func);

// 使用热点优化器
HotSpotOptimizer hotspot(&jit, 1000);
hotspot.recordCall("myFunc", 0.001);
hotspot.optimize();
```

### 符号计算

```cpp
#include "symbolic.hpp"

// 构建符号表达式: x^2 + y
auto x = std::make_unique<VariableExpr>("x");
auto y = std::make_unique<VariableExpr>("y");

auto x_squared = std::make_unique<BinaryOpExpr>(
    BinaryOpExpr::Op::Mul,
    std::move(x),
    std::make_unique<VariableExpr>("x")
);

auto expr = std::make_unique<BinaryOpExpr>(
    BinaryOpExpr::Op::Add,
    std::move(x_squared),
    std::move(y)
);

// 计算导数
auto derivative = expr->derivative("x");

// 编译为函数
Module module("symbolic");
IRBuilder builder(&module);
SymbolicCompiler compiler(&module, &builder);
Function* func = compiler.compile(expr.get(), {"x", "y"});
```

## 编译选项

### 优化级别
- **O0**: 无优化
- **O1**: 基本优化
- **O2**: 标准优化（推荐）
- **O3**: 激进优化

### 目标架构
- **x86_64**: Intel/AMD 64位
- **aarch64**: ARM 64位
- **native**: 本地架构

### 特性开关
- `HALA_USE_LLVM`: 启用LLVM后端
- `HALA_USE_CUDA`: 启用CUDA支持
- `HALA_ENABLE_PROFILING`: 启用性能分析

## 性能特性

- **零拷贝IR构建**: 高效的内存管理
- **增量编译**: 只重新编译修改的部分
- **并行优化**: 多线程优化passes
- **智能缓存**: LRU缓存策略
- **热点检测**: 自动识别性能瓶颈

## 依赖项

### 必需
- C++17或更高版本
- CMake 3.15+

### 可选
- LLVM 10.0+（用于LLVM后端）
- CUDA Toolkit 11.0+（用于CUDA支持）

## 构建

```bash
cd csrc/codegen
mkdir build && cd build
cmake ..
make -j
```

## 测试

```bash
# 运行示例
./example

# 运行测试
ctest
```

## 性能基准

在Intel Core i7-9700K上的性能测试：

- IR构建速度: ~1M指令/秒
- 优化速度: ~500K指令/秒
- JIT编译延迟: <10ms（小函数）
- 代码生成速度: ~2M指令/秒

## 未来计划

- [ ] 支持更多目标架构（RISC-V、WebAssembly）
- [ ] 多级IR优化
- [ ] 自适应优化策略
- [ ] 分布式编译
- [ ] 机器学习驱动的优化

## 许可证

与HaLa项目保持一致

## 贡献

欢迎提交问题和拉取请求！
