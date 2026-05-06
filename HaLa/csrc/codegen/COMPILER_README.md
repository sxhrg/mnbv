# HaLa Compiler and Code Generation Module

完整的编译器基础设施和代码生成框架，支持多种目标平台和优化级别。

## 目录结构

```
codegen/
├── ir.hpp/cpp                    # 中间表示（IR）定义
├── analysis.hpp/cpp              # 控制流和数据流分析
├── optimization.hpp/cpp          # 优化passes
├── codegen.hpp/cpp              # 基础代码生成器
├── backend.hpp/cpp              # 多后端支持（LLVM/C++/CUDA/ASM）
├── jit.hpp/cpp                  # JIT编译器
├── symbolic.hpp/cpp             # 符号计算
├── symbolic_compiler.hpp/cpp    # 符号到数值编译
├── passes.hpp/cpp               # 优化pass框架
├── examples.cpp                 # 使用示例
└── CMakeLists.txt              # 构建配置
```

## 核心功能

### 1. 中间表示（IR）

**类型系统**
- 基础类型：void, bool, int8-64, uint8-64, float16/32/64
- 复合类型：指针、数组、结构体、向量、张量
- 类型推导和类型检查

**指令集**
- 算术运算：add, sub, mul, div, rem（整数和浮点）
- 位运算：and, or, xor, shl, shr
- 比较运算：icmp, fcmp（各种比较操作）
- 内存操作：alloca, load, store, gep
- 控制流：br, condbr, switch, ret
- 函数调用：call, invoke
- 类型转换：trunc, zext, sext, fptrunc, fpext, bitcast
- 向量操作：extract, insert, shuffle
- SIMD操作：vector add/mul/fma

**IR构建器**
```cpp
Module module("my_module");
IRBuilder builder(&module);

// 创建函数
Function* func = module.createFunction("add", float64Type, {float64Type, float64Type});
BasicBlock* entry = func->createBasicBlock("entry");
builder.setInsertPoint(entry);

// 生成指令
Value* result = builder.createFAdd(arg0, arg1);
builder.createRet(result);
```

### 2. 控制流分析

**CFG分析**
- 支配树计算
- 后支配分析
- 支配边界计算
- 反向后序遍历
- 回边识别

**循环分析**
- 自然循环识别
- 循环嵌套深度
- 循环出口分析
- 循环不变量检测

```cpp
CFGAnalysis cfg(function);
cfg.analyze();

bool dominates = cfg.dominates(blockA, blockB);
BasicBlock* idom = cfg.getImmediateDominator(block);
```

### 3. 数据流分析

**活跃变量分析**
```cpp
LiveVariableAnalysis lva(function);
lva.analyze();

bool isLive = lva.isLiveAt(value, instruction);
auto& liveVars = lva.getLiveOut(basicBlock);
```

**到达定义分析**
```cpp
ReachingDefinitionsAnalysis rda(function);
rda.analyze();

bool reaches = rda.reaches(definition, use);
```

**可用表达式分析**
```cpp
AvailableExpressionsAnalysis aea(function);
aea.analyze();

bool available = aea.isAvailable(expr, block);
```

**Use-Def链**
```cpp
UseDefChain udc(function);
udc.build();

Instruction* def = udc.getDefinition(value);
auto& uses = udc.getUses(value);
```

**内存依赖分析**
```cpp
MemoryDependencyAnalysis mda(function);
mda.analyze();

bool canReorder = mda.canReorder(instA, instB);
```

**别名分析**
```cpp
AliasAnalysis aa(function);
bool mustAlias = aa.mustAlias(ptr1, ptr2);
bool mayAlias = aa.mayAlias(ptr1, ptr2);
```

### 4. 优化Passes

**死代码消除（DCE）**
- 消除未使用的指令
- 基于活跃变量分析

**公共子表达式消除（CSE）**
- 识别重复计算
- 复用已计算的值

**常量折叠**
- 编译时计算常量表达式
- 支持算术和比较运算

**常量传播**
- 传播常量值
- 迭代分析直到不动点

**循环不变代码外提（LICM）**
- 识别循环不变量
- 提升到循环前置块

**强度削减**
- 乘法转换为移位
- 除法优化

**循环展开**
- 可配置展开因子
- 代码大小估算

**向量化**
- 自动SIMD向量化
- 依赖分析
- 向量宽度配置

**函数内联**
- 基于大小阈值
- 内联成本估算

**尾调用优化**
- 识别尾调用
- 转换为跳转

**Mem2Reg**
- 提升alloca到寄存器
- 插入Phi节点
- SSA构造

**全局值编号（GVN）**
- 值编号
- 冗余消除

**稀疏条件常量传播（SCCP）**
- 格子理论
- 条件分支分析

**激进死代码消除（ADCE）**
- 标记活跃指令
- 消除所有死代码

**循环融合**
- 合并相邻循环
- 减少循环开销

**循环分布**
- 分割循环
- 改善向量化

**指令组合**
- 模式匹配
- 指令简化

**重关联**
- 表达式重排
- 优化计算顺序

**跳转线程**
- 简化控制流
- 消除冗余分支

**Pass管理器**
```cpp
PassManager pm(&module, optimizationLevel);
pm.buildDefaultPipeline();
pm.run();

// 或手动添加passes
pm.addPass(std::make_unique<DeadCodeElimination>(&module, lva));
pm.addPass(std::make_unique<ConstantFolding>(&module));
```

### 5. 代码生成后端

**LLVM IR生成**
```cpp
LLVMBackend llvm(&module);
std::string ir = llvm.generateLLVMIR();
llvm.compileToObject("output.o");
llvm.compileToSharedLibrary("output.so");
```

**C++代码生成**
```cpp
CppBackend cpp(&module);
std::string header = cpp.generateHeader();
std::string source = cpp.generateSource();
```

**CUDA代码生成**
```cpp
CUDABackend cuda(&module);
cuda.markAsKernel(kernelFunc);
std::string cudaCode = cuda.generateCUDA();
```

**汇编代码生成**
```cpp
AssemblyBackend::AsmOptions opts;
opts.arch = AssemblyBackend::Architecture::X86_64;
opts.useAVX2 = true;

AssemblyBackend asm(&module, opts);
std::string asmCode = asm.generateAssembly();
```

**向量化代码生成**
```cpp
VectorizationBackend::VectorOptions opts;
opts.simdType = VectorizationBackend::SIMDType::AVX2;
opts.vectorWidth = 4;

VectorizationBackend vec(&module, opts);
std::string vectorCode = vec.generateVectorCode();
```

**多目标代码生成**
```cpp
MultiTargetCodeGen codegen(&module);

std::string llvmIR = codegen.generate(MultiTargetCodeGen::Target::LLVM_IR);
std::string cpp = codegen.generate(MultiTargetCodeGen::Target::CPP);
std::string cuda = codegen.generate(MultiTargetCodeGen::Target::CUDA);
std::string asm = codegen.generate(MultiTargetCodeGen::Target::X86_ASM);

codegen.writeAll("output/");
```

### 6. JIT编译

**JIT执行引擎**
```cpp
JITCompiler::JITOptions opts;
opts.optimizationLevel = 3;
opts.enableInlining = true;
opts.enableVectorization = true;

JITCompiler jit(&module, opts);

void* funcPtr = jit.compileFunction(function);

// 执行编译后的函数
double result = jit.executeFunction<double>("myFunc", 3.14, 2.71);
```

**代码缓存**
```cpp
CodeCache cache(100 * 1024 * 1024); // 100MB
cache.insert(key, code, nativeCode, size);
void* cached = cache.lookup(key);
```

**热点优化**
```cpp
HotSpotOptimizer hotspot(&jit, 1000);
hotspot.recordCall("myFunc", executionTime);
hotspot.optimize();

auto hotspots = hotspot.getHotSpots();
```

**内联优化**
```cpp
InlineOptimizer inliner(100); // 100指令阈值
bool shouldInline = inliner.shouldInline(function);
inliner.inlineFunction(caller, callSite, callee);
```

### 7. 符号计算和编译

**符号表达式**
```cpp
// 构建表达式: f(x, y) = x^2 + 2*x*y + y^2
auto x = SymbolicBuilder::variable("x");
auto y = SymbolicBuilder::variable("y");
auto expr = SymbolicBuilder::add(
    SymbolicBuilder::pow(x, SymbolicBuilder::constant(2.0)),
    SymbolicBuilder::add(
        SymbolicBuilder::mul(SymbolicBuilder::constant(2.0), 
                            SymbolicBuilder::mul(x, y)),
        SymbolicBuilder::pow(y, SymbolicBuilder::constant(2.0))
    )
);

// 简化
auto simplified = expr->simplify();

// 求值
std::map<std::string, double> values = {{"x", 3.0}, {"y", 4.0}};
double result = simplified->evaluate(values);
```

**符号到数值编译**
```cpp
SymbolicCompiler compiler(&module);
Function* func = compiler.compile(expr, {"x", "y"}, "polynomial");
```

**自动微分**
```cpp
// 前向模式
AutoDiff ad(AutoDiff::Mode::Forward);
Function* gradient = ad.differentiate(func, "x");

// 反向模式（反向传播）
AutoDiff ad(AutoDiff::Mode::Reverse);
Function* grad = ad.gradient(func);
Function* jacobian = ad.jacobian(func);
Function* hessian = ad.hessian(func);
```

**符号微分**
```cpp
// f(x) = sin(x) * exp(x)
auto x = SymbolicBuilder::variable("x");
auto expr = SymbolicBuilder::mul(
    SymbolicBuilder::sin(x),
    SymbolicBuilder::exp(x)
);

// df/dx = cos(x)*exp(x) + sin(x)*exp(x)
auto derivative = expr->differentiate("x");
auto simplified = derivative->simplify();
```

**张量表达式编译**
```cpp
TensorExpressionCompiler tec(&module);

TensorExpressionCompiler::TensorExpr A, B;
A.shape = {{1024, 1024}};
B.shape = {{1024, 1024}};

Function* matmul = tec.compileMatMul(A, B);
Function* conv = tec.compileConvolution(input, kernel);
Function* einsum = tec.compileEinsum("ij,jk->ik", {A, B});
```

**循环优化**
```cpp
SymbolicLoopOptimizer::LoopOptOptions opts;
opts.enableUnrolling = true;
opts.enableVectorization = true;
opts.unrollFactor = 4;
opts.vectorWidth = 4;

SymbolicLoopOptimizer optimizer(&module, opts);
optimizer.optimize(function);
```

**内存访问优化**
```cpp
MemoryAccessOptimizer::MemOptOptions opts;
opts.enablePrefetching = true;
opts.enableCoalescing = true;
opts.cacheLineSize = 64;

MemoryAccessOptimizer optimizer(&module, opts);
optimizer.optimize(function);
```

## 优化级别

### O0 - 无优化
- 快速编译
- 保留所有调试信息
- 适合开发调试

### O1 - 基础优化
- 死代码消除
- 常量折叠
- 常量传播
- 简单内联

### O2 - 标准优化（默认）
- O1的所有优化
- 公共子表达式消除
- 循环不变代码外提
- 强度削减
- 函数内联
- Mem2Reg
- 全局值编号

### O3 - 激进优化
- O2的所有优化
- 循环展开
- 向量化
- 循环融合
- 激进内联
- 跳转线程
- 激进死代码消除

## 使用示例

### 完整编译流程

```cpp
// 1. 创建模块和IR
Module module("my_program");
IRBuilder builder(&module);

// 2. 构建函数
auto f64 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8));
Function* func = module.createFunction("compute", f64, {f64, f64});
BasicBlock* entry = func->createBasicBlock("entry");
builder.setInsertPoint(entry);

// 3. 生成指令
Value* result = builder.createFMul(arg0, arg1);
builder.createRet(result);

// 4. 分析
CFGAnalysis cfg(func);
cfg.analyze();

LiveVariableAnalysis lva(func);
lva.analyze();

// 5. 优化
PassManager pm(&module, 2);
pm.buildDefaultPipeline();
pm.run();

// 6. 代码生成
LLVMBackend llvm(&module);
std::string ir = llvm.generateLLVMIR();
llvm.compileToObject("output.o");

// 7. JIT执行
JITCompiler jit(&module);
void* funcPtr = jit.compileFunction(func);
double result = jit.executeFunction<double>("compute", 3.14, 2.71);
```

### 符号计算到JIT执行

```cpp
// 1. 构建符号表达式
auto x = SymbolicBuilder::variable("x");
auto expr = SymbolicBuilder::sin(SymbolicBuilder::mul(x, x));

// 2. 自动微分
auto derivative = expr->differentiate("x");
auto simplified = derivative->simplify();

// 3. 编译到IR
Module module("symbolic");
SymbolicCompiler compiler(&module);
Function* func = compiler.compile(simplified, {"x"}, "derivative");

// 4. 优化
PassManager pm(&module, 3);
pm.buildDefaultPipeline();
pm.run();

// 5. JIT执行
JITCompiler jit(&module);
double result = jit.executeFunction<double>("derivative", 1.5);
```

## 构建

```bash
mkdir build && cd build
cmake ..
make hala_codegen
```

### 依赖项

**必需**
- C++17编译器
- CMake 3.15+

**可选**
- LLVM 10+ (用于LLVM后端)
- CUDA Toolkit (用于CUDA代码生成)

## 性能特性

- **高效IR**: 紧凑的内存表示，快速遍历
- **增量编译**: 只重新编译修改的部分
- **并行优化**: 多个pass可并行执行
- **智能缓存**: JIT代码缓存，避免重复编译
- **热点优化**: 运行时profiling和自适应优化
- **向量化**: 自动SIMD向量化，支持AVX/AVX2/AVX512/NEON
- **内存优化**: 寄存器分配，内存访问合并

## 扩展性

### 添加新的优化Pass

```cpp
class MyOptimizationPass : public OptimizationPass {
public:
    explicit MyOptimizationPass(Module* module) : OptimizationPass(module) {}
    
    bool run() override {
        // 实现优化逻辑
        return modified_;
    }
    
    std::string getName() const override { return "MyOptimization"; }
};

// 使用
pm.addPass(std::make_unique<MyOptimizationPass>(&module));
```

### 添加新的代码生成后端

```cpp
class MyBackend : public CodeGenerator {
public:
    explicit MyBackend(Module* module) : CodeGenerator(module) {}
    
    void generate() override {
        // 实现代码生成
    }
};
```

## 许可证

与HaLa项目相同的许可证。

## 贡献

欢迎提交问题和拉取请求！
