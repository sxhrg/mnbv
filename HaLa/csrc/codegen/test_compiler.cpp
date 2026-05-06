#include "ir.hpp"
#include "codegen.hpp"
#include "jit.hpp"
#include "analysis.hpp"
#include "optimization.hpp"
#include "backend.hpp"
#include "symbolic_compiler.hpp"
#include <cassert>
#include <iostream>
#include <cmath>

using namespace hala::codegen;

// Test utilities
#define TEST(name) void test_##name()
#define RUN_TEST(name) do { \
    std::cout << "Running test: " #name "..."; \
    test_##name(); \
    std::cout << " PASSED" << std::endl; \
} while(0)

// Test 1: IR Type System
TEST(type_system) {
    PrimitiveType int32(TypeKind::Int32, 4, 4);
    assert(int32.getKind() == TypeKind::Int32);
    assert(int32.getSize() == 4);
    assert(int32.getAlignment() == 4);

    PrimitiveType float64(TypeKind::Float64, 8, 8);
    PointerType ptrType(&float64);
    assert(ptrType.getKind() == TypeKind::Pointer);
    assert(ptrType.getPointeeType() == &float64);

    ArrayType arrType(&int32, 10);
    assert(arrType.getNumElements() == 10);
    assert(arrType.getSize() == 40);

    VectorType vecType(&float64, 4);
    assert(vecType.getNumElements() == 4);
    assert(vecType.getSize() == 32);
}

// Test 2: IR Module and Function
TEST(module_function) {
    Module module("test_module");
    assert(module.getName() == "test_module");

    auto int32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(int32Type));

    std::vector<Type*> paramTypes = {i32, i32};
    Function* func = module.createFunction("add", i32, paramTypes);

    assert(func != nullptr);
    assert(func->getName() == "add");
    assert(func->getReturnType() == i32);
    assert(func->getParamTypes().size() == 2);

    BasicBlock* bb = func->createBasicBlock("entry");
    assert(bb != nullptr);
    assert(bb->getName() == "entry");
    assert(bb->getParent() == func);
}

// Test 3: IR Builder
TEST(ir_builder) {
    Module module("builder_test");
    auto f64Type = std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8);
    Type* f64 = module.createType(std::move(f64Type));

    Function* func = module.createFunction("test", f64, {f64, f64});
    BasicBlock* entry = func->createBasicBlock("entry");

    IRBuilder builder(&module);
    builder.setInsertPoint(entry);

    assert(builder.getInsertBlock() == entry);

    // Test instruction creation (would need actual values)
    // Instruction* add = builder.createFAdd(val1, val2);
}

// Test 4: CFG Analysis
TEST(cfg_analysis) {
    Module module("cfg_test");
    auto i32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(i32Type));

    Function* func = module.createFunction("cfg_func", i32, {i32});

    BasicBlock* entry = func->createBasicBlock("entry");
    BasicBlock* loop = func->createBasicBlock("loop");
    BasicBlock* exit = func->createBasicBlock("exit");

    // Build CFG
    entry->addSuccessor(loop);
    loop->addPredecessor(entry);
    loop->addSuccessor(loop);
    loop->addPredecessor(loop);
    loop->addSuccessor(exit);
    exit->addPredecessor(loop);

    CFGAnalysis cfg(func);
    cfg.analyze();

    // Test dominance
    assert(cfg.dominates(entry, loop));
    assert(cfg.dominates(entry, exit));
    assert(cfg.dominates(loop, exit));
    assert(!cfg.dominates(exit, loop));

    // Test back edges
    assert(cfg.isBackEdge(loop, loop));
}

// Test 5: Loop Analysis
TEST(loop_analysis) {
    Module module("loop_test");
    auto i32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(i32Type));

    Function* func = module.createFunction("loop_func", i32, {i32});

    BasicBlock* entry = func->createBasicBlock("entry");
    BasicBlock* loop = func->createBasicBlock("loop");
    BasicBlock* exit = func->createBasicBlock("exit");

    entry->addSuccessor(loop);
    loop->addPredecessor(entry);
    loop->addSuccessor(loop);
    loop->addPredecessor(loop);
    loop->addSuccessor(exit);
    exit->addPredecessor(loop);

    CFGAnalysis cfg(func);
    cfg.analyze();

    LoopInfo loopInfo(func, &cfg);
    loopInfo.analyze();

    assert(loopInfo.getLoops().size() > 0);
    assert(loopInfo.isLoopHeader(loop));
}

// Test 6: Symbolic Expressions
TEST(symbolic_expressions) {
    // Test constant
    auto c = SymbolicBuilder::constant(5.0);
    std::map<std::string, double> empty;
    assert(c->evaluate(empty) == 5.0);

    // Test variable
    auto x = SymbolicBuilder::variable("x");
    std::map<std::string, double> values = {{"x", 3.0}};
    assert(x->evaluate(values) == 3.0);

    // Test addition
    auto sum = SymbolicBuilder::add(c, x);
    assert(sum->evaluate(values) == 8.0);

    // Test multiplication
    auto prod = SymbolicBuilder::mul(c, x);
    assert(prod->evaluate(values) == 15.0);
}

// Test 7: Symbolic Simplification
TEST(symbolic_simplification) {
    auto x = SymbolicBuilder::variable("x");
    auto zero = SymbolicBuilder::constant(0.0);
    auto one = SymbolicBuilder::constant(1.0);

    // x + 0 = x
    auto expr1 = SymbolicBuilder::add(x, zero);
    auto simplified1 = expr1->simplify();
    // Would need to check if simplified to x

    // x * 1 = x
    auto expr2 = SymbolicBuilder::mul(x, one);
    auto simplified2 = expr2->simplify();

    // x * 0 = 0
    auto expr3 = SymbolicBuilder::mul(x, zero);
    auto simplified3 = expr3->simplify();

    // Constant folding: 2 + 3 = 5
    auto two = SymbolicBuilder::constant(2.0);
    auto three = SymbolicBuilder::constant(3.0);
    auto expr4 = SymbolicBuilder::add(two, three);
    auto simplified4 = expr4->simplify();

    std::map<std::string, double> empty;
    assert(std::abs(simplified4->evaluate(empty) - 5.0) < 1e-10);
}

// Test 8: Automatic Differentiation
TEST(automatic_differentiation) {
    // f(x) = x^2
    auto x = SymbolicBuilder::variable("x");
    auto two = SymbolicBuilder::constant(2.0);
    auto expr = SymbolicBuilder::pow(x, two);

    // df/dx = 2*x
    auto derivative = expr->differentiate("x");

    std::map<std::string, double> values = {{"x", 3.0}};
    double result = derivative->evaluate(values);
    // Should be approximately 6.0
    assert(std::abs(result - 6.0) < 1e-6);
}

// Test 9: Trigonometric Differentiation
TEST(trig_differentiation) {
    // f(x) = sin(x)
    auto x = SymbolicBuilder::variable("x");
    auto expr = SymbolicBuilder::sin(x);

    // df/dx = cos(x)
    auto derivative = expr->differentiate("x");

    std::map<std::string, double> values = {{"x", 0.0}};
    double result = derivative->evaluate(values);
    // cos(0) = 1
    assert(std::abs(result - 1.0) < 1e-10);
}

// Test 10: Expression Evaluation
TEST(expression_evaluation) {
    // f(x, y) = x^2 + 2*x*y + y^2
    auto x = SymbolicBuilder::variable("x");
    auto y = SymbolicBuilder::variable("y");
    auto two = SymbolicBuilder::constant(2.0);

    auto x_sq = SymbolicBuilder::pow(x, two);
    auto y_sq = SymbolicBuilder::pow(y, two);
    auto two_xy = SymbolicBuilder::mul(two, SymbolicBuilder::mul(x, y));

    auto expr = SymbolicBuilder::add(
        SymbolicBuilder::add(x_sq, two_xy),
        y_sq
    );

    std::map<std::string, double> values = {{"x", 3.0}, {"y", 4.0}};
    double result = expr->evaluate(values);
    // (3+4)^2 = 49
    assert(std::abs(result - 49.0) < 1e-10);
}

// Test 11: LLVM Backend
TEST(llvm_backend) {
    Module module("llvm_test");
    auto f64Type = std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8);
    Type* f64 = module.createType(std::move(f64Type));

    Function* func = module.createFunction("test", f64, {f64});
    BasicBlock* entry = func->createBasicBlock("entry");

    LLVMBackend backend(&module);
    std::string ir = backend.generateLLVMIR();

    assert(!ir.empty());
    assert(ir.find("test") != std::string::npos);
}

// Test 12: C++ Backend
TEST(cpp_backend) {
    Module module("cpp_test");
    auto i32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(i32Type));

    Function* func = module.createFunction("add", i32, {i32, i32});

    CppBackend backend(&module);
    std::string header = backend.generateHeader();
    std::string source = backend.generateSource();

    assert(!header.empty());
    assert(!source.empty());
    assert(header.find("add") != std::string::npos);
}

// Test 13: CUDA Backend
TEST(cuda_backend) {
    Module module("cuda_test");
    auto f32Type = std::make_unique<PrimitiveType>(TypeKind::Float32, 4, 4);
    Type* f32 = module.createType(std::move(f32Type));
    auto f32PtrType = std::make_unique<PointerType>(f32);
    Type* f32Ptr = module.createType(std::move(f32PtrType));

    std::vector<Type*> params = {f32Ptr, f32Ptr};
    Function* kernel = module.createFunction("vector_add", nullptr, params);

    CUDABackend backend(&module);
    backend.markAsKernel(kernel);
    std::string cuda = backend.generateCUDA();

    assert(!cuda.empty());
    assert(cuda.find("__global__") != std::string::npos);
    assert(cuda.find("vector_add") != std::string::npos);
}

// Test 14: Assembly Backend
TEST(assembly_backend) {
    Module module("asm_test");
    auto i32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(i32Type));

    Function* func = module.createFunction("test", i32, {i32});

    AssemblyBackend::AsmOptions opts;
    opts.arch = AssemblyBackend::Architecture::X86_64;
    AssemblyBackend backend(&module, opts);

    std::string asm_code = backend.generateAssembly();
    assert(!asm_code.empty());
}

// Test 15: Multi-Target Code Generation
TEST(multi_target_codegen) {
    Module module("multi_test");
    auto i32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(i32Type));

    Function* func = module.createFunction("compute", i32, {i32});

    MultiTargetCodeGen codegen(&module);

    std::string llvm = codegen.generate(MultiTargetCodeGen::Target::LLVM_IR);
    std::string cpp = codegen.generate(MultiTargetCodeGen::Target::CPP);
    std::string cuda = codegen.generate(MultiTargetCodeGen::Target::CUDA);

    assert(!llvm.empty());
    assert(!cpp.empty());
    assert(!cuda.empty());
}

// Test 16: Pass Manager
TEST(pass_manager) {
    Module module("pass_test");
    auto f64Type = std::make_unique<PrimitiveType>(TypeKind::Float64, 8, 8);
    Type* f64 = module.createType(std::move(f64Type));

    Function* func = module.createFunction("test", f64, {f64});

    PassManager pm(&module, 2);
    pm.buildDefaultPipeline();
    pm.run();

    // Test passes were created
    assert(pm.getOptimizationLevel() == 2);
}

// Test 17: Constant Folding
TEST(constant_folding) {
    Module module("fold_test");
    auto i32Type = std::make_unique<PrimitiveType>(TypeKind::Int32, 4, 4);
    Type* i32 = module.createType(std::move(i32Type));

    Function* func = module.createFunction("test", i32, {});
    BasicBlock* entry = func->createBasicBlock("entry");

    ConstantFolding pass(&module);
    bool modified = pass.run();

    // Would need actual constants to fold
}

// Test 18: Expression Cache
TEST(expression_cache) {
    ExpressionCache cache;

    assert(cache.size() == 0);
    assert(!cache.contains("test"));

    // Would need actual Value* to test
    // cache.insert("test", value);
    // assert(cache.contains("test"));
    // assert(cache.lookup("test") == value);

    cache.clear();
    assert(cache.size() == 0);
}

// Test 19: Symbolic Builder
TEST(symbolic_builder) {
    auto c = SymbolicBuilder::constant(42.0);
    auto v = SymbolicBuilder::variable("x");
    auto add = SymbolicBuilder::add(c, v);
    auto mul = SymbolicBuilder::mul(c, v);
    auto div = SymbolicBuilder::div(c, v);
    auto sub = SymbolicBuilder::sub(c, v);
    auto pow = SymbolicBuilder::pow(v, c);
    auto sin = SymbolicBuilder::sin(v);
    auto cos = SymbolicBuilder::cos(v);
    auto exp = SymbolicBuilder::exp(v);
    auto log = SymbolicBuilder::log(v);
    auto sqrt = SymbolicBuilder::sqrt(v);

    assert(c != nullptr);
    assert(v != nullptr);
    assert(add != nullptr);
    assert(mul != nullptr);
    assert(sin != nullptr);
}

// Test 20: Complex Expression
TEST(complex_expression) {
    // f(x) = (sin(x) + cos(x)) * exp(x)
    auto x = SymbolicBuilder::variable("x");
    auto sin_x = SymbolicBuilder::sin(x);
    auto cos_x = SymbolicBuilder::cos(x);
    auto sum = SymbolicBuilder::add(sin_x, cos_x);
    auto exp_x = SymbolicBuilder::exp(x);
    auto expr = SymbolicBuilder::mul(sum, exp_x);

    std::map<std::string, double> values = {{"x", 0.0}};
    double result = expr->evaluate(values);
    // (sin(0) + cos(0)) * exp(0) = (0 + 1) * 1 = 1
    assert(std::abs(result - 1.0) < 1e-10);
}

int main() {
    std::cout << "Running HaLa Compiler Tests\n" << std::endl;
    std::cout << "============================\n" << std::endl;

    try {
        RUN_TEST(type_system);
        RUN_TEST(module_function);
        RUN_TEST(ir_builder);
        RUN_TEST(cfg_analysis);
        RUN_TEST(loop_analysis);
        RUN_TEST(symbolic_expressions);
        RUN_TEST(symbolic_simplification);
        RUN_TEST(automatic_differentiation);
        RUN_TEST(trig_differentiation);
        RUN_TEST(expression_evaluation);
        RUN_TEST(llvm_backend);
        RUN_TEST(cpp_backend);
        RUN_TEST(cuda_backend);
        RUN_TEST(assembly_backend);
        RUN_TEST(multi_target_codegen);
        RUN_TEST(pass_manager);
        RUN_TEST(constant_folding);
        RUN_TEST(expression_cache);
        RUN_TEST(symbolic_builder);
        RUN_TEST(complex_expression);

        std::cout << "\n============================\n" << std::endl;
        std::cout << "All tests passed!" << std::endl;
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "\nTest failed with exception: " << e.what() << std::endl;
        return 1;
    }
}
