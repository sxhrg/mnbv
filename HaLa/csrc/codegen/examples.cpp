#include "ir.hpp"
#include "codegen.hpp"
#include "jit.hpp"
#include "analysis.hpp"
#include "optimization.hpp"
#include "backend.hpp"
#include "symbolic_compiler.hpp"
#include <iostream>
#include <memory>

using namespace hala::codegen;

// Example 1: Basic IR construction and code generation
void example_basic_ir() {
    std::cout << "=== Example 1: Basic IR Construction ===" << std::endl;

    // Create module
    Module module("example_module");

    // Create types
    auto int32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    auto float64Type = std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8);

    Type* i32 = module.createType(std::move(int32Type));
    Type* f64 = module.createType(std::move(float64Type));

    // Create function: double add(double a, double b)
    std::vector<Type*> paramTypes = {f64, f64};
    Function* addFunc = module.createFunction("add", f64, paramTypes);

    // Create basic block
    BasicBlock* entry = addFunc->createBasicBlock("entry");

    // Create IR builder
    IRBuilder builder(&module);
    builder.setInsertPoint(entry);

    // Create add instruction (simplified - would need actual argument values)
    // result = a + b
    // ret result

    std::cout << "Function created: " << addFunc->getName() << std::endl;
    std::cout << "Module IR:\n" << module.toString() << std::endl;
}

// Example 2: Control flow analysis
void example_cfg_analysis() {
    std::cout << "\n=== Example 2: Control Flow Analysis ===" << std::endl;

    Module module("cfg_example");
    auto i32 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4));

    // Create function with multiple basic blocks
    Function* func = module.createFunction("loop_func", i32, {i32});

    BasicBlock* entry = func->createBasicBlock("entry");
    BasicBlock* loop = func->createBasicBlock("loop");
    BasicBlock* exit = func->createBasicBlock("exit");

    // Build CFG
    entry->addSuccessor(loop);
    loop->addPredecessor(entry);
    loop->addSuccessor(loop);  // Back edge
    loop->addPredecessor(loop);
    loop->addSuccessor(exit);
    exit->addPredecessor(loop);

    // Perform CFG analysis
    CFGAnalysis cfgAnalysis(func);
    cfgAnalysis.analyze();

    std::cout << "CFG Analysis completed" << std::endl;
    std::cout << "Loop header dominates exit: "
              << cfgAnalysis.dominates(loop, exit) << std::endl;
}

// Example 3: Optimization passes
void example_optimization() {
    std::cout << "\n=== Example 3: Optimization Passes ===" << std::endl;

    Module module("opt_example");
    auto f64 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8));

    Function* func = module.createFunction("compute", f64, {f64, f64});
    BasicBlock* bb = func->createBasicBlock("entry");

    // Create pass manager
    PassManager passManager(&module, 2);
    passManager.buildDefaultPipeline();

    std::cout << "Running optimization passes..." << std::endl;
    passManager.run();
    std::cout << "Optimization completed" << std::endl;
}

// Example 4: LLVM IR generation
void example_llvm_codegen() {
    std::cout << "\n=== Example 4: LLVM IR Generation ===" << std::endl;

    Module module("llvm_example");
    auto f64 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8));

    Function* func = module.createFunction("multiply", f64, {f64, f64});
    BasicBlock* entry = func->createBasicBlock("entry");

    // Generate LLVM IR
    LLVMBackend llvmBackend(&module);
    std::string llvmIR = llvmBackend.generateLLVMIR();

    std::cout << "Generated LLVM IR:" << std::endl;
    std::cout << llvmIR << std::endl;
}

// Example 5: C++ code generation
void example_cpp_codegen() {
    std::cout << "\n=== Example 5: C++ Code Generation ===" << std::endl;

    Module module("cpp_example");
    auto i32 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4));

    Function* func = module.createFunction("factorial", i32, {i32});

    // Generate C++ code
    CppBackend cppBackend(&module);
    std::string header = cppBackend.generateHeader();
    std::string source = cppBackend.generateSource();

    std::cout << "Generated C++ Header:" << std::endl;
    std::cout << header << std::endl;
    std::cout << "\nGenerated C++ Source:" << std::endl;
    std::cout << source << std::endl;
}

// Example 6: CUDA code generation
void example_cuda_codegen() {
    std::cout << "\n=== Example 6: CUDA Code Generation ===" << std::endl;

    Module module("cuda_example");
    auto f32 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Float32, 4, 4));
    auto f32Ptr = module.createType(std::make_unique<PointerType>(f32));

    // Create kernel function
    std::vector<Type*> params = {f32Ptr, f32Ptr, f32Ptr};
    Function* kernel = module.createFunction("vector_add", nullptr, params);

    // Generate CUDA code
    CUDABackend cudaBackend(&module);
    cudaBackend.markAsKernel(kernel);
    std::string cudaCode = cudaBackend.generateCUDA();

    std::cout << "Generated CUDA Code:" << std::endl;
    std::cout << cudaCode << std::endl;
}

// Example 7: Symbolic expression compilation
void example_symbolic_compilation() {
    std::cout << "\n=== Example 7: Symbolic Expression Compilation ===" << std::endl;

    // Build symbolic expression: f(x, y) = x^2 + 2*x*y + y^2
    auto x = SymbolicBuilder::variable("x");
    auto y = SymbolicBuilder::variable("y");
    auto two = SymbolicBuilder::constant(2.0);

    auto x_squared = SymbolicBuilder::pow(x, SymbolicBuilder::constant(2.0));
    auto y_squared = SymbolicBuilder::pow(y, SymbolicBuilder::constant(2.0));
    auto two_xy = SymbolicBuilder::mul(two, SymbolicBuilder::mul(x, y));

    auto expr = SymbolicBuilder::add(
        SymbolicBuilder::add(x_squared, two_xy),
        y_squared
    );

    std::cout << "Symbolic expression: " << expr->toString() << std::endl;

    // Simplify
    auto simplified = expr->simplify();
    std::cout << "Simplified: " << simplified->toString() << std::endl;

    // Evaluate
    std::map<std::string, double> values = {{"x", 3.0}, {"y", 4.0}};
    double result = simplified->evaluate(values);
    std::cout << "Evaluated at x=3, y=4: " << result << std::endl;

    // Compile to IR
    Module module("symbolic_module");
    SymbolicCompiler compiler(&module);
    Function* func = compiler.compile(simplified, {"x", "y"}, "polynomial");

    std::cout << "Compiled to function: " << func->getName() << std::endl;
}

// Example 8: Automatic differentiation
void example_autodiff() {
    std::cout << "\n=== Example 8: Automatic Differentiation ===" << std::endl;

    // Build expression: f(x) = sin(x) * exp(x)
    auto x = SymbolicBuilder::variable("x");
    auto expr = SymbolicBuilder::mul(
        SymbolicBuilder::sin(x),
        SymbolicBuilder::exp(x)
    );

    std::cout << "Original expression: " << expr->toString() << std::endl;

    // Differentiate with respect to x
    auto derivative = expr->differentiate("x");
    std::cout << "Derivative: " << derivative->toString() << std::endl;

    // Simplify derivative
    auto simplified = derivative->simplify();
    std::cout << "Simplified derivative: " << simplified->toString() << std::endl;

    // Evaluate at x = 0
    std::map<std::string, double> values = {{"x", 0.0}};
    double result = simplified->evaluate(values);
    std::cout << "Derivative at x=0: " << result << std::endl;
}

// Example 9: JIT compilation
void example_jit_compilation() {
    std::cout << "\n=== Example 9: JIT Compilation ===" << std::endl;

    Module module("jit_example");
    auto f64 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8));

    Function* func = module.createFunction("square", f64, {f64});
    BasicBlock* entry = func->createBasicBlock("entry");

    // Create JIT compiler
    JITCompiler::JITOptions options;
    options.optimizationLevel = 3;
    options.enableInlining = true;

    JITCompiler jit(&module, options);

    std::cout << "JIT compiling function..." << std::endl;
    void* funcPtr = jit.compileFunction(func);

    if (funcPtr) {
        std::cout << "Function compiled successfully" << std::endl;
        // Could execute the function here
    }
}

// Example 10: Multi-target code generation
void example_multi_target() {
    std::cout << "\n=== Example 10: Multi-Target Code Generation ===" << std::endl;

    Module module("multi_target");
    auto i32 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4));

    Function* func = module.createFunction("compute", i32, {i32, i32});

    MultiTargetCodeGen codegen(&module);

    std::cout << "Generating code for multiple targets..." << std::endl;

    // Generate LLVM IR
    std::string llvmIR = codegen.generate(MultiTargetCodeGen::Target::LLVM_IR);
    std::cout << "\nLLVM IR generated (" << llvmIR.length() << " bytes)" << std::endl;

    // Generate C++
    std::string cpp = codegen.generate(MultiTargetCodeGen::Target::CPP);
    std::cout << "C++ code generated (" << cpp.length() << " bytes)" << std::endl;

    // Generate CUDA
    std::string cuda = codegen.generate(MultiTargetCodeGen::Target::CUDA);
    std::cout << "CUDA code generated (" << cuda.length() << " bytes)" << std::endl;

    // Generate x86 assembly
    std::string asm_x86 = codegen.generate(MultiTargetCodeGen::Target::X86_ASM);
    std::cout << "x86 assembly generated (" << asm_x86.length() << " bytes)" << std::endl;
}

// Example 11: Loop optimization
void example_loop_optimization() {
    std::cout << "\n=== Example 11: Loop Optimization ===" << std::endl;

    Module module("loop_opt");
    auto i32 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4));

    Function* func = module.createFunction("loop_sum", i32, {i32});

    // Create loop structure
    BasicBlock* entry = func->createBasicBlock("entry");
    BasicBlock* loop = func->createBasicBlock("loop");
    BasicBlock* exit = func->createBasicBlock("exit");

    entry->addSuccessor(loop);
    loop->addSuccessor(loop);
    loop->addSuccessor(exit);

    // Analyze loops
    CFGAnalysis cfg(func);
    cfg.analyze();

    LoopInfo loopInfo(func, &cfg);
    loopInfo.analyze();

    std::cout << "Found " << loopInfo.getLoops().size() << " loops" << std::endl;

    // Apply loop optimizations
    LoopUnrolling unroller(&module, &loopInfo, 4);
    bool modified = unroller.run();

    std::cout << "Loop unrolling " << (modified ? "applied" : "not applied") << std::endl;
}

// Example 12: Memory dependency analysis
void example_memory_analysis() {
    std::cout << "\n=== Example 12: Memory Dependency Analysis ===" << std::endl;

    Module module("mem_analysis");
    auto f64 = module.createType(std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8));
    auto f64Ptr = module.createType(std::make_unique<PointerType>(f64));

    Function* func = module.createFunction("array_ops", nullptr, {f64Ptr, f64Ptr});
    BasicBlock* bb = func->createBasicBlock("entry");

    // Perform memory dependency analysis
    MemoryDependencyAnalysis mda(func);
    mda.analyze();

    std::cout << "Memory dependencies analyzed" << std::endl;
    std::cout << "Found " << mda.getDependencies().size() << " dependencies" << std::endl;
}

int main() {
    std::cout << "HaLa Compiler and Code Generation Examples\n" << std::endl;
    std::cout << "=========================================\n" << std::endl;

    try {
        example_basic_ir();
        example_cfg_analysis();
        example_optimization();
        example_llvm_codegen();
        example_cpp_codegen();
        example_cuda_codegen();
        example_symbolic_compilation();
        example_autodiff();
        example_jit_compilation();
        example_multi_target();
        example_loop_optimization();
        example_memory_analysis();

        std::cout << "\n=========================================\n" << std::endl;
        std::cout << "All examples completed successfully!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
