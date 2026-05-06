#include "backend.hpp"
#include <sstream>
#include <fstream>
#include <algorithm>

namespace hala {
namespace codegen {

// LLVMBackend Implementation
std::string LLVMBackend::generateLLVMIR() {
    llvmIR_.clear();
    valueNames_.clear();
    nextTempId_ = 0;

    generateModule();
    return llvmIR_;
}

void LLVMBackend::generateModule() {
    std::ostringstream ss;

    // Module header
    ss << "; ModuleID = '" << module_->getName() << "'\n";
    ss << "target triple = \"" << options_.targetTriple << "\"\n\n";

    // Generate functions
    for (auto& func : module_->getFunctions()) {
        generateFunction(func.get());
    }

    llvmIR_ = ss.str();
}

void LLVMBackend::generateFunction(Function* func) {
    std::ostringstream ss;

    // Function signature
    ss << "define " << getLLVMType(func->getReturnType()) << " @" << func->getName() << "(";

    auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); i++) {
        if (i > 0) ss << ", ";
        ss << getLLVMType(paramTypes[i]) << " %arg" << i;
    }

    ss << ") {\n";

    // Generate basic blocks
    for (auto& bb : func->getBasicBlocks()) {
        generateBasicBlock(bb.get());
    }

    ss << "}\n\n";

    llvmIR_ += ss.str();
}

void LLVMBackend::generateBasicBlock(BasicBlock* bb) {
    std::ostringstream ss;

    ss << bb->getName() << ":\n";

    for (auto& inst : bb->getInstructions()) {
        generateInstruction(inst.get());
    }

    llvmIR_ += ss.str();
}

void LLVMBackend::generateInstruction(Instruction* inst) {
    std::ostringstream ss;
    ss << "  ";

    std::string result = getValueName(inst);
    Opcode op = inst->getOpcode();
    auto& operands = inst->getOperands();

    switch (op) {
        case Opcode::Add:
        case Opcode::Sub:
        case Opcode::Mul:
        case Opcode::Div:
            if (operands.size() == 2) {
                ss << result << " = " << getOpcodeName(op) << " "
                   << getLLVMType(inst->getType()) << " "
                   << getValueName(operands[0]) << ", "
                   << getValueName(operands[1]);
            }
            break;

        case Opcode::Load:
            if (!operands.empty()) {
                ss << result << " = load " << getLLVMType(inst->getType())
                   << ", " << getLLVMType(operands[0]->getType())
                   << " " << getValueName(operands[0]);
            }
            break;

        case Opcode::Store:
            if (operands.size() == 2) {
                ss << "store " << getLLVMType(operands[0]->getType())
                   << " " << getValueName(operands[0]) << ", "
                   << getLLVMType(operands[1]->getType())
                   << " " << getValueName(operands[1]);
            }
            break;

        case Opcode::Ret:
            if (operands.empty()) {
                ss << "ret void";
            } else {
                ss << "ret " << getLLVMType(operands[0]->getType())
                   << " " << getValueName(operands[0]);
            }
            break;

        case Opcode::Br:
            if (!operands.empty()) {
                ss << "br label %" << getValueName(operands[0]);
            }
            break;

        case Opcode::CondBr:
            if (operands.size() == 3) {
                ss << "br i1 " << getValueName(operands[0])
                   << ", label %" << getValueName(operands[1])
                   << ", label %" << getValueName(operands[2]);
            }
            break;

        case Opcode::Call:
            if (!operands.empty()) {
                ss << result << " = call " << getLLVMType(inst->getType())
                   << " " << getValueName(operands[0]) << "(";
                for (size_t i = 1; i < operands.size(); i++) {
                    if (i > 1) ss << ", ";
                    ss << getLLVMType(operands[i]->getType())
                       << " " << getValueName(operands[i]);
                }
                ss << ")";
            }
            break;

        default:
            ss << "; Unknown instruction";
            break;
    }

    ss << "\n";
    llvmIR_ += ss.str();
}

std::string LLVMBackend::getLLVMType(Type* type) {
    if (!type) return "void";

    switch (type->getKind()) {
        case TypeKind::Void: return "void";
        case TypeKind::Bool: return "i1";
        case TypeKind::Int8: return "i8";
        case TypeKind::Int16: return "i16";
        case TypeKind::Int32: return "i32";
        case TypeKind::Int64: return "i64";
        case TypeKind::Float32: return "float";
        case TypeKind::Float64: return "double";
        case TypeKind::Pointer:
            return getLLVMType(static_cast<PointerType*>(type)->getPointeeType()) + "*";
        case TypeKind::Array: {
            auto* arrType = static_cast<ArrayType*>(type);
            return "[" + std::to_string(arrType->getNumElements()) + " x " +
                   getLLVMType(arrType->getElementType()) + "]";
        }
        case TypeKind::Vector: {
            auto* vecType = static_cast<VectorType*>(type);
            return "<" + std::to_string(vecType->getNumElements()) + " x " +
                   getLLVMType(vecType->getElementType()) + ">";
        }
        default:
            return "i32";
    }
}

std::string LLVMBackend::getValueName(Value* value) {
    if (!value) return "null";

    auto it = valueNames_.find(value);
    if (it != valueNames_.end()) {
        return it->second;
    }

    std::string name;
    if (value->getName().empty()) {
        name = getTempName();
    } else {
        name = "%" + value->getName();
    }

    valueNames_[value] = name;
    return name;
}

std::string LLVMBackend::getTempName() {
    return "%tmp" + std::to_string(nextTempId_++);
}

std::string LLVMBackend::getOpcodeName(Opcode op) {
    switch (op) {
        case Opcode::Add: return "add";
        case Opcode::Sub: return "sub";
        case Opcode::Mul: return "mul";
        case Opcode::Div: return "sdiv";
        case Opcode::FAdd: return "fadd";
        case Opcode::FSub: return "fsub";
        case Opcode::FMul: return "fmul";
        case Opcode::FDiv: return "fdiv";
        case Opcode::And: return "and";
        case Opcode::Or: return "or";
        case Opcode::Xor: return "xor";
        case Opcode::Shl: return "shl";
        case Opcode::Shr: return "lshr";
        default: return "unknown";
    }
}

bool LLVMBackend::compileToObject(const std::string& outputPath) {
    // Would use LLVM API to compile to object file
    return false;
}

bool LLVMBackend::compileToAssembly(const std::string& outputPath) {
    // Would use LLVM API to compile to assembly
    return false;
}

bool LLVMBackend::compileToSharedLibrary(const std::string& outputPath) {
    // Would use LLVM API to compile to shared library
    return false;
}

// CUDABackend Implementation
std::string CUDABackend::generateCUDA() {
    cudaCode_.clear();
    std::ostringstream ss;

    // CUDA headers
    ss << "#include <cuda_runtime.h>\n";
    ss << "#include <device_launch_parameters.h>\n\n";

    // Generate device functions and kernels
    for (auto& func : module_->getFunctions()) {
        if (isKernel(func.get())) {
            ss << generateKernel(func.get()) << "\n\n";
        } else {
            ss << generateDeviceFunction(func.get()) << "\n\n";
        }
    }

    // Generate host code
    ss << generateHostCode();

    cudaCode_ = ss.str();
    return cudaCode_;
}

std::string CUDABackend::generateKernel(Function* func) {
    std::ostringstream ss;

    ss << "__global__ void " << func->getName() << "(";

    auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); i++) {
        if (i > 0) ss << ", ";
        ss << getCUDAType(paramTypes[i]) << " arg" << i;
    }

    ss << ") {\n";
    ss << "    int idx = blockIdx.x * blockDim.x + threadIdx.x;\n";
    ss << "    // Kernel body\n";
    ss << "}\n";

    return ss.str();
}

std::string CUDABackend::generateDeviceFunction(Function* func) {
    std::ostringstream ss;

    ss << "__device__ " << getCUDAType(func->getReturnType())
       << " " << func->getName() << "(";

    auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); i++) {
        if (i > 0) ss << ", ";
        ss << getCUDAType(paramTypes[i]) << " arg" << i;
    }

    ss << ") {\n";
    ss << "    // Function body\n";
    ss << "}\n";

    return ss.str();
}

std::string CUDABackend::generateHostCode() {
    std::ostringstream ss;

    ss << "// Host code for kernel launches\n";
    for (auto& func : module_->getFunctions()) {
        if (isKernel(func.get())) {
            ss << getKernelLaunchCode(func.get()) << "\n";
        }
    }

    return ss.str();
}

bool CUDABackend::isKernel(Function* func) const {
    auto it = kernelFunctions_.find(func);
    return it != kernelFunctions_.end() && it->second;
}

std::string CUDABackend::getCUDAType(Type* type) {
    if (!type) return "void";

    switch (type->getKind()) {
        case TypeKind::Void: return "void";
        case TypeKind::Bool: return "bool";
        case TypeKind::Int32: return "int";
        case TypeKind::Int64: return "long long";
        case TypeKind::Float32: return "float";
        case TypeKind::Float64: return "double";
        case TypeKind::Pointer:
            return getCUDAType(static_cast<PointerType*>(type)->getPointeeType()) + "*";
        default:
            return "int";
    }
}

std::string CUDABackend::getKernelLaunchCode(Function* func) {
    std::ostringstream ss;

    ss << "void launch_" << func->getName() << "(...) {\n";
    ss << "    dim3 blockSize(" << config_.blockSize << ");\n";
    ss << "    dim3 gridSize(" << config_.gridSize << ");\n";
    ss << "    " << func->getName() << "<<<gridSize, blockSize>>>(...);\n";
    ss << "    cudaDeviceSynchronize();\n";
    ss << "}\n";

    return ss.str();
}

// CppBackend Implementation
std::string CppBackend::generateHeader() {
    headerCode_.clear();
    std::ostringstream ss;

    ss << "#ifndef HALA_GENERATED_HPP\n";
    ss << "#define HALA_GENERATED_HPP\n\n";

    if (options_.useSTL) {
        ss << "#include <cstdint>\n";
        ss << "#include <cstddef>\n\n";
    }

    generateNamespaceBegin();

    for (auto& func : module_->getFunctions()) {
        generateFunctionDeclaration(func.get());
    }

    generateNamespaceEnd();

    ss << "\n#endif // HALA_GENERATED_HPP\n";

    headerCode_ = ss.str();
    return headerCode_;
}

std::string CppBackend::generateSource() {
    sourceCode_.clear();
    std::ostringstream ss;

    if (options_.generateHeader) {
        ss << "#include \"generated.hpp\"\n\n";
    }

    generateNamespaceBegin();

    for (auto& func : module_->getFunctions()) {
        generateFunctionDefinition(func.get());
    }

    generateNamespaceEnd();

    sourceCode_ = ss.str();
    return sourceCode_;
}

void CppBackend::generateBoth(std::string& header, std::string& source) {
    header = generateHeader();
    source = generateSource();
}

void CppBackend::generateNamespaceBegin() {
    if (!options_.namespace_.empty()) {
        headerCode_ += "namespace " + options_.namespace_ + " {\n\n";
        sourceCode_ += "namespace " + options_.namespace_ + " {\n\n";
    }
}

void CppBackend::generateNamespaceEnd() {
    if (!options_.namespace_.empty()) {
        headerCode_ += "} // namespace " + options_.namespace_ + "\n";
        sourceCode_ += "} // namespace " + options_.namespace_ + "\n";
    }
}

void CppBackend::generateFunctionDeclaration(Function* func) {
    std::ostringstream ss;

    ss << getCppType(func->getReturnType()) << " " << func->getName() << "(";

    auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); i++) {
        if (i > 0) ss << ", ";
        ss << getCppType(paramTypes[i]) << " arg" << i;
    }

    ss << ");\n";

    headerCode_ += ss.str();
}

void CppBackend::generateFunctionDefinition(Function* func) {
    std::ostringstream ss;

    ss << getCppType(func->getReturnType()) << " " << func->getName() << "(";

    auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); i++) {
        if (i > 0) ss << ", ";
        ss << getCppType(paramTypes[i]) << " arg" << i;
    }

    ss << ") {\n";

    indentLevel_++;
    for (auto& bb : func->getBasicBlocks()) {
        generateBasicBlock(bb.get());
    }
    indentLevel_--;

    ss << "}\n\n";

    sourceCode_ += ss.str();
}

std::string CppBackend::getCppType(Type* type) {
    if (!type) return "void";

    switch (type->getKind()) {
        case TypeKind::Void: return "void";
        case TypeKind::Bool: return "bool";
        case TypeKind::Int8: return "int8_t";
        case TypeKind::Int16: return "int16_t";
        case TypeKind::Int32: return "int32_t";
        case TypeKind::Int64: return "int64_t";
        case TypeKind::UInt8: return "uint8_t";
        case TypeKind::UInt16: return "uint16_t";
        case TypeKind::UInt32: return "uint32_t";
        case TypeKind::UInt64: return "uint64_t";
        case TypeKind::Float32: return "float";
        case TypeKind::Float64: return "double";
        case TypeKind::Pointer:
            return getCppType(static_cast<PointerType*>(type)->getPointeeType()) + "*";
        default:
            return "int";
    }
}

std::string CppBackend::getCppOperator(Opcode op) {
    switch (op) {
        case Opcode::Add: case Opcode::FAdd: return "+";
        case Opcode::Sub: case Opcode::FSub: return "-";
        case Opcode::Mul: case Opcode::FMul: return "*";
        case Opcode::Div: case Opcode::FDiv: return "/";
        case Opcode::Rem: case Opcode::FRem: return "%";
        case Opcode::And: return "&";
        case Opcode::Or: return "|";
        case Opcode::Xor: return "^";
        case Opcode::Shl: return "<<";
        case Opcode::Shr: return ">>";
        default: return "?";
    }
}

void CppBackend::generateBasicBlock(BasicBlock* bb) {
    sourceCode_ += getIndent() + bb->getName() + ":\n";
    for (auto& inst : bb->getInstructions()) {
        generateInstruction(inst.get());
    }
}

void CppBackend::generateInstruction(Instruction* inst) {
    // Simplified instruction generation
    sourceCode_ += getIndent() + "// Instruction\n";
}

std::string CppBackend::getIndent() {
    return std::string(indentLevel_ * options_.indentSize, ' ');
}

// AssemblyBackend Implementation
void AssemblyBackend::initializeRegisters() {
    if (options_.arch == Architecture::X86_64) {
        availableRegisters_ = {"rax", "rbx", "rcx", "rdx", "rsi", "rdi",
                               "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};
    } else if (options_.arch == Architecture::ARM64) {
        availableRegisters_ = {"x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7",
                               "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15"};
    }
}

std::string AssemblyBackend::generateAssembly() {
    asmCode_.clear();
    std::ostringstream ss;

    ss << ".text\n";
    ss << ".intel_syntax noprefix\n\n";

    for (auto& func : module_->getFunctions()) {
        ss << generateFunction(func.get()) << "\n";
    }

    asmCode_ = ss.str();
    return asmCode_;
}

std::string AssemblyBackend::generateFunction(Function* func) {
    std::ostringstream ss;

    ss << ".globl " << func->getName() << "\n";
    ss << func->getName() << ":\n";

    generateFunctionPrologue(func);

    for (auto& bb : func->getBasicBlocks()) {
        generateBasicBlock(bb.get());
    }

    generateFunctionEpilogue(func);

    return ss.str();
}

void AssemblyBackend::generateFunctionPrologue(Function* func) {
    asmCode_ += "    push rbp\n";
    asmCode_ += "    mov rbp, rsp\n";
}

void AssemblyBackend::generateFunctionEpilogue(Function* func) {
    asmCode_ += "    mov rsp, rbp\n";
    asmCode_ += "    pop rbp\n";
    asmCode_ += "    ret\n";
}

void AssemblyBackend::generateBasicBlock(BasicBlock* bb) {
    asmCode_ += bb->getName() + ":\n";
    for (auto& inst : bb->getInstructions()) {
        generateInstruction(inst.get());
    }
}

void AssemblyBackend::generateInstruction(Instruction* inst) {
    if (options_.arch == Architecture::X86_64) {
        emitX86Instruction(inst);
    } else if (options_.arch == Architecture::ARM64) {
        emitARM64Instruction(inst);
    }
}

void AssemblyBackend::emitX86Instruction(Instruction* inst) {
    // Simplified x86 instruction emission
    asmCode_ += "    ; instruction\n";
}

void AssemblyBackend::emitARM64Instruction(Instruction* inst) {
    // Simplified ARM64 instruction emission
    asmCode_ += "    ; instruction\n";
}

void AssemblyBackend::emitRISCVInstruction(Instruction* inst) {
    // Simplified RISC-V instruction emission
    asmCode_ += "    ; instruction\n";
}

std::string AssemblyBackend::allocateRegister(Value* value) {
    if (!availableRegisters_.empty()) {
        std::string reg = availableRegisters_.back();
        availableRegisters_.pop_back();
        registerAllocation_[value] = reg;
        return reg;
    }
    return "";
}

void AssemblyBackend::freeRegister(const std::string& reg) {
    availableRegisters_.push_back(reg);
}

std::string AssemblyBackend::getRegisterForValue(Value* value) {
    auto it = registerAllocation_.find(value);
    if (it != registerAllocation_.end()) {
        return it->second;
    }
    return allocateRegister(value);
}

// MultiTargetCodeGen Implementation
std::string MultiTargetCodeGen::generate(Target target) {
    switch (target) {
        case Target::LLVM_IR:
            return getLLVMIR();
        case Target::CPP:
            return getCpp();
        case Target::CUDA:
            return getCUDA();
        case Target::X86_ASM:
            return getAssembly(AssemblyBackend::Architecture::X86_64);
        case Target::ARM_ASM:
            return getAssembly(AssemblyBackend::Architecture::ARM64);
        default:
            return "";
    }
}

std::string MultiTargetCodeGen::getLLVMIR() {
    LLVMBackend backend(module_);
    return backend.generateLLVMIR();
}

std::string MultiTargetCodeGen::getCpp() {
    CppBackend backend(module_);
    return backend.generateSource();
}

std::string MultiTargetCodeGen::getCUDA() {
    CUDABackend backend(module_);
    return backend.generateCUDA();
}

std::string MultiTargetCodeGen::getAssembly(AssemblyBackend::Architecture arch) {
    AssemblyBackend::AsmOptions options;
    options.arch = arch;
    AssemblyBackend backend(module_, options);
    return backend.generateAssembly();
}

bool MultiTargetCodeGen::writeToFile(Target target, const std::string& filename) {
    std::string code = generate(target);
    std::ofstream file(filename);
    if (!file.is_open()) return false;
    file << code;
    file.close();
    return true;
}

std::string MultiTargetCodeGen::getFileExtension(Target target) {
    switch (target) {
        case Target::LLVM_IR: return ".ll";
        case Target::CPP: return ".cpp";
        case Target::CUDA: return ".cu";
        case Target::X86_ASM: return ".s";
        case Target::ARM_ASM: return ".s";
        default: return ".txt";
    }
}

} // namespace codegen
} // namespace hala
