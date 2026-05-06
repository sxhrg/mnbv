#ifndef HALA_CODEGEN_CODEGEN_HPP
#define HALA_CODEGEN_CODEGEN_HPP

#include "ir.hpp"
#include <sstream>
#include <fstream>

namespace hala {
namespace codegen {

// Code Generator Base
class CodeGenerator {
protected:
    Module* module_;
    std::ostringstream output_;
public:
    explicit CodeGenerator(Module* module) : module_(module) {}
    virtual ~CodeGenerator() = default;

    virtual void generate() = 0;
    virtual std::string getOutput() const { return output_.str(); }
    virtual void writeToFile(const std::string& filename);
};

// C/C++ Code Generator
class CppCodeGenerator : public CodeGenerator {
    int indentLevel_;
public:
    explicit CppCodeGenerator(Module* module) : CodeGenerator(module), indentLevel_(0) {}

    void generate() override;

private:
    void generateIncludes();
    void generateFunction(Function* func);
    void generateBasicBlock(BasicBlock* bb);
    void generateInstruction(Instruction* inst);
    std::string getTypeString(Type* type);
    std::string getValueString(Value* value);
    void indent();
};

// LLVM IR Generator
class LLVMIRGenerator : public CodeGenerator {
public:
    explicit LLVMIRGenerator(Module* module) : CodeGenerator(module) {}

    void generate() override;

private:
    void generateModule();
    void generateFunction(Function* func);
    void generateBasicBlock(BasicBlock* bb);
    void generateInstruction(Instruction* inst);
};

// CUDA Code Generator
class CUDACodeGenerator : public CodeGenerator {
    int blockSize_;
    int gridSize_;
public:
    CUDACodeGenerator(Module* module, int blockSize = 256, int gridSize = 1)
        : CodeGenerator(module), blockSize_(blockSize), gridSize_(gridSize) {}

    void generate() override;

private:
    void generateKernel(Function* func);
    void generateDeviceFunction(Function* func);
    void generateLaunchCode();
    bool isKernelFunction(Function* func);
};

// Assembly Code Generator
class AssemblyCodeGenerator : public CodeGenerator {
    std::string targetArch_;
public:
    AssemblyCodeGenerator(Module* module, const std::string& arch = "x86_64")
        : CodeGenerator(module), targetArch_(arch) {}

    void generate() override;

private:
    void generateFunction(Function* func);
    void generateInstruction(Instruction* inst);
    std::string getRegister(Value* value);
    void allocateRegisters(Function* func);
};

// Vectorized Code Generator
class VectorCodeGenerator : public CodeGenerator {
    size_t vectorWidth_;
    std::string simdISA_;
public:
    VectorCodeGenerator(Module* module, size_t width = 4, const std::string& isa = "AVX2")
        : CodeGenerator(module), vectorWidth_(width), simdISA_(isa) {}

    void generate() override;

private:
    void generateVectorizedLoop(BasicBlock* bb);
    void generateSIMDInstruction(Instruction* inst);
    std::string getSIMDIntrinsic(Opcode op);
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_CODEGEN_HPP
