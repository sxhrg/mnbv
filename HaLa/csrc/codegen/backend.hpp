#ifndef HALA_CODEGEN_LLVM_BACKEND_HPP
#define HALA_CODEGEN_LLVM_BACKEND_HPP

#include "ir.hpp"
#include <string>
#include <map>
#include <memory>

namespace hala {
namespace codegen {

// LLVM Backend for code generation
class LLVMBackend {
public:
    struct CompileOptions {
        std::string targetTriple;
        std::string cpuType;
        std::string features;
        int optimizationLevel;
        bool emitDebugInfo;
        bool emitLLVMIR;
        bool emitAssembly;
        bool emitObject;

        CompileOptions()
            : targetTriple("x86_64-unknown-linux-gnu"),
              cpuType("generic"),
              features(""),
              optimizationLevel(2),
              emitDebugInfo(false),
              emitLLVMIR(true),
              emitAssembly(false),
              emitObject(true) {}
    };

private:
    Module* module_;
    CompileOptions options_;
    std::string llvmIR_;
    std::map<Value*, std::string> valueNames_;
    int nextTempId_;

public:
    LLVMBackend(Module* module, const CompileOptions& options = CompileOptions())
        : module_(module), options_(options), nextTempId_(0) {}

    std::string generateLLVMIR();
    bool compileToObject(const std::string& outputPath);
    bool compileToAssembly(const std::string& outputPath);
    bool compileToSharedLibrary(const std::string& outputPath);

    const std::string& getLLVMIR() const { return llvmIR_; }
    void setOptions(const CompileOptions& options) { options_ = options; }

private:
    void generateModule();
    void generateFunction(Function* func);
    void generateBasicBlock(BasicBlock* bb);
    void generateInstruction(Instruction* inst);

    std::string getLLVMType(Type* type);
    std::string getValueName(Value* value);
    std::string getTempName();
    std::string getOpcodeName(Opcode op);

    void emitLine(const std::string& line);
    void emitInstruction(const std::string& result, const std::string& inst);
};

// CUDA Backend
class CUDABackend {
public:
    struct KernelConfig {
        int blockSize;
        int gridSize;
        int sharedMemSize;
        bool useTexture;
        bool useConstantMem;

        KernelConfig()
            : blockSize(256), gridSize(1), sharedMemSize(0),
              useTexture(false), useConstantMem(false) {}
    };

private:
    Module* module_;
    KernelConfig config_;
    std::string cudaCode_;
    std::map<Function*, bool> kernelFunctions_;

public:
    CUDABackend(Module* module, const KernelConfig& config = KernelConfig())
        : module_(module), config_(config) {}

    std::string generateCUDA();
    std::string generateKernel(Function* func);
    std::string generateDeviceFunction(Function* func);
    std::string generateHostCode();

    void markAsKernel(Function* func) { kernelFunctions_[func] = true; }
    bool isKernel(Function* func) const;

private:
    void generateKernelSignature(Function* func);
    void generateKernelBody(Function* func);
    void generateThreadIndexing();
    void generateSharedMemory();
    void generateSynchronization();

    std::string getCUDAType(Type* type);
    std::string getKernelLaunchCode(Function* func);
};

// C++ Backend
class CppBackend {
public:
    struct CodeGenOptions {
        std::string namespace_;
        bool useSTL;
        bool useTemplates;
        bool generateHeader;
        int indentSize;

        CodeGenOptions()
            : namespace_("hala"),
              useSTL(true),
              useTemplates(false),
              generateHeader(true),
              indentSize(4) {}
    };

private:
    Module* module_;
    CodeGenOptions options_;
    std::string headerCode_;
    std::string sourceCode_;
    int indentLevel_;

public:
    CppBackend(Module* module, const CodeGenOptions& options = CodeGenOptions())
        : module_(module), options_(options), indentLevel_(0) {}

    std::string generateHeader();
    std::string generateSource();
    void generateBoth(std::string& header, std::string& source);

    const std::string& getHeader() const { return headerCode_; }
    const std::string& getSource() const { return sourceCode_; }

private:
    void generateIncludes();
    void generateNamespaceBegin();
    void generateNamespaceEnd();
    void generateFunctionDeclaration(Function* func);
    void generateFunctionDefinition(Function* func);
    void generateBasicBlock(BasicBlock* bb);
    void generateInstruction(Instruction* inst);

    std::string getCppType(Type* type);
    std::string getCppOperator(Opcode op);
    void indent();
    void unindent();
    std::string getIndent();
};

// Assembly Backend
class AssemblyBackend {
public:
    enum class Architecture {
        X86_64,
        ARM64,
        RISCV64
    };

    struct AsmOptions {
        Architecture arch;
        bool useAVX;
        bool useAVX2;
        bool useAVX512;
        bool useNEON;
        bool emitComments;

        AsmOptions()
            : arch(Architecture::X86_64),
              useAVX(false),
              useAVX2(false),
              useAVX512(false),
              useNEON(false),
              emitComments(true) {}
    };

private:
    Module* module_;
    AsmOptions options_;
    std::string asmCode_;
    std::map<Value*, std::string> registerAllocation_;
    std::vector<std::string> availableRegisters_;
    int stackOffset_;

public:
    AssemblyBackend(Module* module, const AsmOptions& options = AsmOptions())
        : module_(module), options_(options), stackOffset_(0) {
        initializeRegisters();
    }

    std::string generateAssembly();
    std::string generateFunction(Function* func);

private:
    void initializeRegisters();
    void generateFunctionPrologue(Function* func);
    void generateFunctionEpilogue(Function* func);
    void generateBasicBlock(BasicBlock* bb);
    void generateInstruction(Instruction* inst);

    std::string allocateRegister(Value* value);
    void freeRegister(const std::string& reg);
    std::string getRegisterForValue(Value* value);

    void emitX86Instruction(Instruction* inst);
    void emitARM64Instruction(Instruction* inst);
    void emitRISCVInstruction(Instruction* inst);

    std::string getAsmType(Type* type);
    std::string getAsmDirective(const std::string& directive);
};

// Vectorization Backend
class VectorizationBackend {
public:
    enum class SIMDType {
        SSE,
        SSE2,
        SSE3,
        SSE4,
        AVX,
        AVX2,
        AVX512,
        NEON,
        SVE
    };

    struct VectorOptions {
        SIMDType simdType;
        size_t vectorWidth;
        bool autoVectorize;
        bool unrollLoops;
        int unrollFactor;

        VectorOptions()
            : simdType(SIMDType::AVX2),
              vectorWidth(4),
              autoVectorize(true),
              unrollLoops(true),
              unrollFactor(4) {}
    };

private:
    Module* module_;
    VectorOptions options_;
    std::string vectorCode_;

public:
    VectorizationBackend(Module* module, const VectorOptions& options = VectorOptions())
        : module_(module), options_(options) {}

    std::string generateVectorCode();
    std::string vectorizeFunction(Function* func);
    std::string vectorizeLoop(BasicBlock* loopHeader);

private:
    bool canVectorize(BasicBlock* bb);
    void generateVectorLoad(Instruction* load);
    void generateVectorStore(Instruction* store);
    void generateVectorArithmetic(Instruction* inst);

    std::string getIntrinsicName(Opcode op);
    std::string getVectorType(Type* scalarType);
    size_t getVectorWidth(Type* type);
};

// JIT Execution Engine
class JITExecutionEngine {
public:
    struct JITOptions {
        bool enableOptimization;
        int optimizationLevel;
        bool enableProfiling;
        bool enableDebugging;
        size_t cacheSize;

        JITOptions()
            : enableOptimization(true),
              optimizationLevel(2),
              enableProfiling(false),
              enableDebugging(false),
              cacheSize(100 * 1024 * 1024) {}
    };

private:
    Module* module_;
    JITOptions options_;
    std::map<std::string, void*> compiledFunctions_;
    LLVMBackend* llvmBackend_;

public:
    JITExecutionEngine(Module* module, const JITOptions& options = JITOptions())
        : module_(module), options_(options), llvmBackend_(nullptr)

    ~JITExecutionEngine();

    void* compileFunction(Function* func);
    void* getFunctionPointer(const std::string& name);
    bool hasFunction(const std::string& name) const;

    template<typename RetType, typename... Args>
    RetType executeFunction(const std::string& name, Args... args) {
        void* funcPtr = getFunctionPointer(name);
        if (!funcPtr) return RetType();

        using FuncType = RetType(*)(Args...);
        FuncType func = reinterpret_cast<FuncType>(funcPtr);
        return func(args...);
    }

    void clearCache();
    void setOptimizationLevel(int level);

private:
    void* compileToNative(const std::string& llvmIR);
    void optimizeModule();
};

// Multi-target Code Generator
class MultiTargetCodeGen {
public:
    enum class Target {
        LLVM_IR,
        CPP,
        CUDA,
        X86_ASM,
        ARM_ASM,
        WASM,
        SPIRV
    };

private:
    Module* module_;
    std::map<Target, std::string> generatedCode_;

public:
    explicit MultiTargetCodeGen(Module* module) : module_(module) {}

    std::string generate(Target target);
    void generateAll();

    std::string getLLVMIR();
    std::string getCpp();
    std::string getCUDA();
    std::string getAssembly(AssemblyBackend::Architecture arch);

    bool writeToFile(Target target, const std::string& filename);
    void writeAll(const std::string& basePath);

private:
    std::string getFileExtension(Target target);
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_LLVM_BACKEND_HPP
