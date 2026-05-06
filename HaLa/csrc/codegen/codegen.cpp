#include "codegen.hpp"
#include <iostream>

namespace hala {
namespace codegen {

// CodeGenerator base
void CodeGenerator::writeToFile(const std::string& filename) {
    std::ofstream file(filename);
    if (file.is_open()) {
        file << output_.str();
        file.close();
    }
}

// CppCodeGenerator
void CppCodeGenerator::generate() {
    generateIncludes();
    output_ << "\n";

    for (const auto& func : module_->getFunctions()) {
        generateFunction(func.get());
        output_ << "\n";
    }
}

void CppCodeGenerator::generateIncludes() {
    output_ << "#include <cstdint>\n";
    output_ << "#include <cmath>\n";
    output_ << "#include <cstring>\n";
}

void CppCodeGenerator::generateFunction(Function* func) {
    output_ << getTypeString(func->getReturnType()) << " " << func->getName() << "(";

    const auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); ++i) {
        if (i > 0) output_ << ", ";
        output_ << getTypeString(paramTypes[i]) << " arg" << i;
    }

    output_ << ")";

    if (func->isExternal()) {
        output_ << ";\n";
        return;
    }

    output_ << " {\n";
    indentLevel_++;

    for (const auto& bb : func->getBasicBlocks()) {
        generateBasicBlock(bb.get());
    }

    indentLevel_--;
    output_ << "}\n";
}

void CppCodeGenerator::generateBasicBlock(BasicBlock* bb) {
    indent();
    output_ << bb->getName() << ":\n";

    for (const auto& inst : bb->getInstructions()) {
        generateInstruction(inst.get());
    }
}

void CppCodeGenerator::generateInstruction(Instruction* inst) {
    indent();

    switch (inst->getOpcode()) {
        case Opcode::Add:
        case Opcode::FAdd:
            output_ << getTypeString(inst->getType()) << " " << inst->getName() << " = "
                   << getValueString(inst->getOperands()[0]) << " + "
                   << getValueString(inst->getOperands()[1]) << ";\n";
            break;

        case Opcode::Sub:
        case Opcode::FSub:
            output_ << getTypeString(inst->getType()) << " " << inst->getName() << " = "
                   << getValueString(inst->getOperands()[0]) << " - "
                   << getValueString(inst->getOperands()[1]) << ";\n";
            break;

        case Opcode::Mul:
        case Opcode::FMul:
            output_ << getTypeString(inst->getType()) << " " << inst->getName() << " = "
                   << getValueString(inst->getOperands()[0]) << " * "
                   << getValueString(inst->getOperands()[1]) << ";\n";
            break;

        case Opcode::Div:
        case Opcode::FDiv:
            output_ << getTypeString(inst->getType()) << " " << inst->getName() << " = "
                   << getValueString(inst->getOperands()[0]) << " / "
                   << getValueString(inst->getOperands()[1]) << ";\n";
            break;

        case Opcode::Alloca:
            output_ << getTypeString(inst->getType()) << " " << inst->getName() << ";\n";
            break;

        case Opcode::Load:
            output_ << getTypeString(inst->getType()) << " " << inst->getName() << " = *"
                   << getValueString(inst->getOperands()[0]) << ";\n";
            break;

        case Opcode::Store:
            output_ << "*" << getValueString(inst->getOperands()[1]) << " = "
                   << getValueString(inst->getOperands()[0]) << ";\n";
            break;

        case Opcode::Ret:
            output_ << "return";
            if (!inst->getOperands().empty()) {
                output_ << " " << getValueString(inst->getOperands()[0]);
            }
            output_ << ";\n";
            break;

        case Opcode::Call:
            if (!inst->getName().empty()) {
                output_ << getTypeString(inst->getType()) << " " << inst->getName() << " = ";
            }
            output_ << "func(";
            for (size_t i = 0; i < inst->getOperands().size(); ++i) {
                if (i > 0) output_ << ", ";
                output_ << getValueString(inst->getOperands()[i]);
            }
            output_ << ");\n";
            break;

        default:
            output_ << "// Unsupported instruction\n";
            break;
    }
}

std::string CppCodeGenerator::getTypeString(Type* type) {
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
            return getTypeString(static_cast<PointerType*>(type)->getPointeeType()) + "*";
        default: return "unknown";
    }
}

std::string CppCodeGenerator::getValueString(Value* value) {
    if (auto* constant = dynamic_cast<Constant*>(value)) {
        return constant->toString();
    }
    return value->getName();
}

void CppCodeGenerator::indent() {
    for (int i = 0; i < indentLevel_; ++i) {
        output_ << "    ";
    }
}

// LLVMIRGenerator
void LLVMIRGenerator::generate() {
    generateModule();
}

void LLVMIRGenerator::generateModule() {
    output_ << "; ModuleID = '" << module_->getName() << "'\n\n";

    for (const auto& func : module_->getFunctions()) {
        generateFunction(func.get());
        output_ << "\n";
    }
}

void LLVMIRGenerator::generateFunction(Function* func) {
    output_ << "define " << func->getReturnType()->toString() << " @" << func->getName() << "(";

    const auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); ++i) {
        if (i > 0) output_ << ", ";
        output_ << paramTypes[i]->toString() << " %arg" << i;
    }

    output_ << ")";

    if (func->isExternal()) {
        output_ << "\n";
        return;
    }

    output_ << " {\n";

    for (const auto& bb : func->getBasicBlocks()) {
        generateBasicBlock(bb.get());
    }

    output_ << "}\n";
}

void LLVMIRGenerator::generateBasicBlock(BasicBlock* bb) {
    output_ << bb->getName() << ":\n";

    for (const auto& inst : bb->getInstructions()) {
        generateInstruction(inst.get());
    }
}

void LLVMIRGenerator::generateInstruction(Instruction* inst) {
    output_ << "  " << inst->toString() << "\n";
}

// CUDACodeGenerator
void CUDACodeGenerator::generate() {
    output_ << "#include <cuda_runtime.h>\n\n";

    for (const auto& func : module_->getFunctions()) {
        if (isKernelFunction(func.get())) {
            generateKernel(func.get());
        } else {
            generateDeviceFunction(func.get());
        }
        output_ << "\n";
    }

    generateLaunchCode();
}

void CUDACodeGenerator::generateKernel(Function* func) {
    output_ << "__global__ void " << func->getName() << "(";

    const auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); ++i) {
        if (i > 0) output_ << ", ";
        output_ << paramTypes[i]->toString() << " arg" << i;
    }

    output_ << ") {\n";
    output_ << "    int idx = blockIdx.x * blockDim.x + threadIdx.x;\n";
    output_ << "    // Kernel body\n";
    output_ << "}\n";
}

void CUDACodeGenerator::generateDeviceFunction(Function* func) {
    output_ << "__device__ " << func->getReturnType()->toString() << " " << func->getName() << "(";

    const auto& paramTypes = func->getParamTypes();
    for (size_t i = 0; i < paramTypes.size(); ++i) {
        if (i > 0) output_ << ", ";
        output_ << paramTypes[i]->toString() << " arg" << i;
    }

    output_ << ") {\n";
    output_ << "    // Device function body\n";
    output_ << "}\n";
}

void CUDACodeGenerator::generateLaunchCode() {
    output_ << "// Launch configuration\n";
    output_ << "// dim3 blockSize(" << blockSize_ << ");\n";
    output_ << "// dim3 gridSize(" << gridSize_ << ");\n";
}

bool CUDACodeGenerator::isKernelFunction(Function* func) {
    return func->getName().find("kernel") != std::string::npos;
}

// AssemblyCodeGenerator
void AssemblyCodeGenerator::generate() {
    output_ << "; Target: " << targetArch_ << "\n\n";

    for (const auto& func : module_->getFunctions()) {
        generateFunction(func.get());
        output_ << "\n";
    }
}

void AssemblyCodeGenerator::generateFunction(Function* func) {
    output_ << func->getName() << ":\n";
    output_ << "    push rbp\n";
    output_ << "    mov rbp, rsp\n";

    for (const auto& bb : func->getBasicBlocks()) {
        for (const auto& inst : bb->getInstructions()) {
            generateInstruction(inst.get());
        }
    }

    output_ << "    pop rbp\n";
    output_ << "    ret\n";
}

void AssemblyCodeGenerator::generateInstruction(Instruction* inst) {
    switch (inst->getOpcode()) {
        case Opcode::Add:
            output_ << "    add " << getRegister(inst->getOperands()[0])
                   << ", " << getRegister(inst->getOperands()[1]) << "\n";
            break;
        case Opcode::Sub:
            output_ << "    sub " << getRegister(inst->getOperands()[0])
                   << ", " << getRegister(inst->getOperands()[1]) << "\n";
            break;
        case Opcode::Mul:
            output_ << "    imul " << getRegister(inst->getOperands()[0])
                   << ", " << getRegister(inst->getOperands()[1]) << "\n";
            break;
        case Opcode::Ret:
            output_ << "    mov rax, " << getRegister(inst->getOperands()[0]) << "\n";
            break;
        default:
            output_ << "    ; Unsupported instruction\n";
            break;
    }
}

std::string AssemblyCodeGenerator::getRegister(Value* value) {
    return "rax";
}

void AssemblyCodeGenerator::allocateRegisters(Function* func) {
}

// VectorCodeGenerator
void VectorCodeGenerator::generate() {
    output_ << "#include <immintrin.h>\n\n";

    for (const auto& func : module_->getFunctions()) {
        output_ << func->getReturnType()->toString() << " " << func->getName() << "_vectorized(";

        const auto& paramTypes = func->getParamTypes();
        for (size_t i = 0; i < paramTypes.size(); ++i) {
            if (i > 0) output_ << ", ";
            output_ << paramTypes[i]->toString() << " arg" << i;
        }

        output_ << ") {\n";

        for (const auto& bb : func->getBasicBlocks()) {
            generateVectorizedLoop(bb.get());
        }

        output_ << "}\n\n";
    }
}

void VectorCodeGenerator::generateVectorizedLoop(BasicBlock* bb) {
    output_ << "    // Vectorized loop with width " << vectorWidth_ << "\n";
    output_ << "    for (size_t i = 0; i < n; i += " << vectorWidth_ << ") {\n";

    for (const auto& inst : bb->getInstructions()) {
        generateSIMDInstruction(inst.get());
    }

    output_ << "    }\n";
}

void VectorCodeGenerator::generateSIMDInstruction(Instruction* inst) {
    std::string intrinsic = getSIMDIntrinsic(inst->getOpcode());
    if (!intrinsic.empty()) {
        output_ << "        " << intrinsic << ";\n";
    }
}

std::string VectorCodeGenerator::getSIMDIntrinsic(Opcode op) {
    if (simdISA_ == "AVX2") {
        switch (op) {
            case Opcode::FAdd: return "_mm256_add_ps";
            case Opcode::FSub: return "_mm256_sub_ps";
            case Opcode::FMul: return "_mm256_mul_ps";
            case Opcode::FDiv: return "_mm256_div_ps";
            default: return "";
        }
    }
    return "";
}

} // namespace codegen
} // namespace hala
