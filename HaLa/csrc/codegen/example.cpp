#include "ir.hpp"
#include "passes.hpp"
#include "codegen.hpp"
#include "jit.hpp"
#include "symbolic.hpp"
#include <iostream>

using namespace hala::codegen;

void example_basic_ir() {
    std::cout << "=== Basic IR Example ===" << std::endl;

    Module module("example");

    auto* i32Type = new PrimitiveType(TypeKind::Int32, 4, 4);
    std::vector<Type*> paramTypes = {i32Type, i32Type};

    Function* addFunc = module.createFunction("add", i32Type, paramTypes);
    BasicBlock* entry = addFunc->createBasicBlock("entry");

    IRBuilder builder(&module);
    builder.setInsertPoint(entry);

    auto* arg0 = new Constant(i32Type, "arg0", static_cast<int64_t>(0));
    auto* arg1 = new Constant(i32Type, "arg1", static_cast<int64_t>(0));

    Instruction* result = builder.createAdd(arg0, arg1, "result");
    builder.createRet(result);

    std::cout << module.toString() << std::endl;
}

void example_optimization_passes() {
    std::cout << "\n=== Optimization Passes Example ===" << std::endl;

    Module module("optimized");

    auto* f64Type = new PrimitiveType(TypeKind::Float64, 8, 8);
    std::vector<Type*> paramTypes = {f64Type};

    Function* func = module.createFunction("compute", f64Type, paramTypes);
    BasicBlock* entry = func->createBasicBlock("entry");

    IRBuilder builder(&module);
    builder.setInsertPoint(entry);

    auto* c1 = new Constant(f64Type, "", 2.0);
    auto* c2 = new Constant(f64Type, "", 3.0);

    Instruction* mul = builder.createFMul(c1, c2, "mul");
    builder.createRet(mul);

    PassManager pm;
    pm.addPass(std::make_unique<ConstantFoldingPass>());
    pm.addPass(std::make_unique<DeadCodeEliminationPass>());

    std::cout << "Before optimization:\n" << module.toString() << std::endl;

    pm.run(&module);

    std::cout << "After optimization:\n" << module.toString() << std::endl;
}

void example_code_generation() {
    std::cout << "\n=== Code Generation Example ===" << std::endl;

    Module module("codegen_example");

    auto* f32Type = new PrimitiveType(TypeKind::Float32, 4, 4);
    std::vector<Type*> paramTypes = {f32Type, f32Type};

    Function* func = module.createFunction("multiply", f32Type, paramTypes);
    BasicBlock* entry = func->createBasicBlock("entry");

    IRBuilder builder(&module);
    builder.setInsertPoint(entry);

    auto* arg0 = new Constant(f32Type, "a", 0.0);
    auto* arg1 = new Constant(f32Type, "b", 0.0);

    Instruction* result = builder.createFMul(arg0, arg1, "result");
    builder.createRet(result);

    CppCodeGenerator cppGen(&module);
    cppGen.generate();
    std::cout << "C++ Code:\n" << cppGen.getOutput() << std::endl;

    LLVMIRGenerator llvmGen(&module);
    llvmGen.generate();
    std::cout << "LLVM IR:\n" << llvmGen.getOutput() << std::endl;
}

void example_symbolic_compilation() {
    std::cout << "\n=== Symbolic Compilation Example ===" << std::endl;

    auto x = std::make_unique<VariableExpr>("x");
    auto y = std::make_unique<VariableExpr>("y");
    auto c2 = std::make_unique<ConstantExpr>(2.0);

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

    std::cout << "Expression: " << expr->toString() << std::endl;

    auto derivative = expr->derivative("x");
    std::cout << "Derivative d/dx: " << derivative->toString() << std::endl;

    auto simplified = expr->simplify();
    std::cout << "Simplified: " << simplified->toString() << std::endl;
}

void example_jit_compilation() {
    std::cout << "\n=== JIT Compilation Example ===" << std::endl;

    JITCompiler::CompileOptions options;
    options.optimizationLevel = 2;
    options.enableInlining = true;
    options.enableVectorization = true;

    JITCompiler jit(options);

    Module module("jit_example");
    auto* i32Type = new PrimitiveType(TypeKind::Int32, 4, 4);
    std::vector<Type*> paramTypes = {i32Type};

    Function* func = module.createFunction("square", i32Type, paramTypes);
    BasicBlock* entry = func->createBasicBlock("entry");

    IRBuilder builder(&module);
    builder.setInsertPoint(entry);

    auto* arg = new Constant(i32Type, "x", static_cast<int64_t>(0));
    Instruction* result = builder.createMul(arg, arg, "result");
    builder.createRet(result);

    void* compiledFunc = jit.compile(func);

    std::cout << "Function compiled successfully" << std::endl;
    std::cout << "Cached: " << (jit.isCached("square") ? "Yes" : "No") << std::endl;
}

void example_vectorization() {
    std::cout << "\n=== Vectorization Example ===" << std::endl;

    Module module("vector_example");

    auto* f32Type = new PrimitiveType(TypeKind::Float32, 4, 4);
    auto* vecType = new VectorType(f32Type, 4);
    std::vector<Type*> paramTypes = {vecType, vecType};

    Function* func = module.createFunction("vector_add", vecType, paramTypes);

    VectorCodeGenerator vecGen(&module, 4, "AVX2");
    vecGen.generate();

    std::cout << "Vectorized Code:\n" << vecGen.getOutput() << std::endl;
}

void example_cuda_generation() {
    std::cout << "\n=== CUDA Code Generation Example ===" << std::endl;

    Module module("cuda_example");

    auto* f32Type = new PrimitiveType(TypeKind::Float32, 4, 4);
    auto* ptrType = new PointerType(f32Type);
    std::vector<Type*> paramTypes = {ptrType, ptrType, ptrType};

    Function* kernel = module.createFunction("vector_add_kernel",
                                            new PrimitiveType(TypeKind::Void, 0, 1),
                                            paramTypes);

    CUDACodeGenerator cudaGen(&module, 256, 128);
    cudaGen.generate();

    std::cout << "CUDA Code:\n" << cudaGen.getOutput() << std::endl;
}

int main() {
    std::cout << "HaLa Codegen Examples\n" << std::endl;

    example_basic_ir();
    example_optimization_passes();
    example_code_generation();
    example_symbolic_compilation();
    example_jit_compilation();
    example_vectorization();
    example_cuda_generation();

    std::cout << "\nAll examples completed successfully!" << std::endl;

    return 0;
}

