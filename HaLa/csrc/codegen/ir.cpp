#include "ir.hpp"
#include <sstream>
#include <algorithm>

namespace hala {
namespace codegen {

// PrimitiveType implementation
std::string PrimitiveType::toString() const {
    switch (kind_) {
        case TypeKind::Void: return "void";
        case TypeKind::Bool: return "bool";
        case TypeKind::Int8: return "i8";
        case TypeKind::Int16: return "i16";
        case TypeKind::Int32: return "i32";
        case TypeKind::Int64: return "i64";
        case TypeKind::UInt8: return "u8";
        case TypeKind::UInt16: return "u16";
        case TypeKind::UInt32: return "u32";
        case TypeKind::UInt64: return "u64";
        case TypeKind::Float16: return "f16";
        case TypeKind::Float32: return "f32";
        case TypeKind::Float64: return "f64";
        default: return "unknown";
    }
}

bool PrimitiveType::equals(const Type* other) const {
    if (auto* pt = dynamic_cast<const PrimitiveType*>(other)) {
        return kind_ == pt->kind_;
    }
    return false;
}

// PointerType implementation
std::string PointerType::toString() const {
    return pointeeType_->toString() + "*";
}

bool PointerType::equals(const Type* other) const {
    if (auto* pt = dynamic_cast<const PointerType*>(other)) {
        return pointeeType_->equals(pt->pointeeType_);
    }
    return false;
}

// ArrayType implementation
std::string ArrayType::toString() const {
    std::ostringstream oss;
    oss << "[" << numElements_ << " x " << elementType_->toString() << "]";
    return oss.str();
}

bool ArrayType::equals(const Type* other) const {
    if (auto* at = dynamic_cast<const ArrayType*>(other)) {
        return numElements_ == at->numElements_ &&
               elementType_->equals(at->elementType_);
    }
    return false;
}

// StructType implementation
StructType::StructType(const std::string& name, const std::vector<Type*>& fields)
    : name_(name), fields_(fields), size_(0), alignment_(1) {
    for (auto* field : fields_) {
        size_t fieldAlign = field->getAlignment();
        alignment_ = std::max(alignment_, fieldAlign);
        size_ = (size_ + fieldAlign - 1) & ~(fieldAlign - 1);
        size_ += field->getSize();
    }
    size_ = (size_ + alignment_ - 1) & ~(alignment_ - 1);
}

std::string StructType::toString() const {
    std::ostringstream oss;
    oss << "struct " << name_ << " { ";
    for (size_t i = 0; i < fields_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << fields_[i]->toString();
    }
    oss << " }";
    return oss.str();
}

bool StructType::equals(const Type* other) const {
    if (auto* st = dynamic_cast<const StructType*>(other)) {
        if (fields_.size() != st->fields_.size()) return false;
        for (size_t i = 0; i < fields_.size(); ++i) {
            if (!fields_[i]->equals(st->fields_[i])) return false;
        }
        return true;
    }
    return false;
}

// VectorType implementation
std::string VectorType::toString() const {
    std::ostringstream oss;
    oss << "<" << numElements_ << " x " << elementType_->toString() << ">";
    return oss.str();
}

bool VectorType::equals(const Type* other) const {
    if (auto* vt = dynamic_cast<const VectorType*>(other)) {
        return numElements_ == vt->numElements_ &&
               elementType_->equals(vt->elementType_);
    }
    return false;
}

// Constant implementation
std::string Constant::toString() const {
    std::ostringstream oss;
    oss << type_->toString() << " ";
    if (std::holds_alternative<int64_t>(value_)) {
        oss << std::get<int64_t>(value_);
    } else if (std::holds_alternative<uint64_t>(value_)) {
        oss << std::get<uint64_t>(value_);
    } else if (std::holds_alternative<double>(value_)) {
        oss << std::get<double>(value_);
    } else if (std::holds_alternative<bool>(value_)) {
        oss << (std::get<bool>(value_) ? "true" : "false");
    }
    return oss.str();
}

// Instruction implementation
std::string Instruction::toString() const {
    std::ostringstream oss;
    if (!name_.empty()) {
        oss << "%" << name_ << " = ";
    }

    switch (opcode_) {
        case Opcode::Add: oss << "add"; break;
        case Opcode::Sub: oss << "sub"; break;
        case Opcode::Mul: oss << "mul"; break;
        case Opcode::Div: oss << "div"; break;
        case Opcode::FAdd: oss << "fadd"; break;
        case Opcode::FSub: oss << "fsub"; break;
        case Opcode::FMul: oss << "fmul"; break;
        case Opcode::FDiv: oss << "fdiv"; break;
        case Opcode::Load: oss << "load"; break;
        case Opcode::Store: oss << "store"; break;
        case Opcode::Alloca: oss << "alloca"; break;
        case Opcode::Call: oss << "call"; break;
        case Opcode::Ret: oss << "ret"; break;
        case Opcode::Br: oss << "br"; break;
        case Opcode::CondBr: oss << "br"; break;
        default: oss << "unknown"; break;
    }

    oss << " " << type_->toString();
    for (auto* operand : operands_) {
        oss << " " << operand->toString();
    }

    return oss.str();
}

// BasicBlock implementation
void BasicBlock::addInstruction(std::unique_ptr<Instruction> inst) {
    inst->setParent(this);
    instructions_.push_back(std::move(inst));
}

std::string BasicBlock::toString() const {
    std::ostringstream oss;
    oss << name_ << ":\n";
    for (const auto& inst : instructions_) {
        oss << "  " << inst->toString() << "\n";
    }
    return oss.str();
}

// Function implementation
BasicBlock* Function::createBasicBlock(const std::string& name) {
    auto block = std::make_unique<BasicBlock>(name, this);
    BasicBlock* ptr = block.get();
    basicBlocks_.push_back(std::move(block));
    return ptr;
}

std::string Function::toString() const {
    std::ostringstream oss;
    oss << "define " << returnType_->toString() << " @" << name_ << "(";
    for (size_t i = 0; i < paramTypes_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << paramTypes_[i]->toString() << " %arg" << i;
    }
    oss << ")";

    if (isExternal_) {
        oss << " external\n";
    } else {
        oss << " {\n";
        for (const auto& bb : basicBlocks_) {
            oss << bb->toString();
        }
        oss << "}\n";
    }

    return oss.str();
}

// Module implementation
Function* Module::createFunction(const std::string& name, Type* returnType,
                                const std::vector<Type*>& paramTypes) {
    auto func = std::make_unique<Function>(name, returnType, paramTypes, this);
    Function* ptr = func.get();
    functionMap_[name] = ptr;
    functions_.push_back(std::move(func));
    return ptr;
}

Function* Module::getFunction(const std::string& name) const {
    auto it = functionMap_.find(name);
    return it != functionMap_.end() ? it->second : nullptr;
}

Type* Module::createType(std::unique_ptr<Type> type) {
    Type* ptr = type.get();
    types_.push_back(std::move(type));
    return ptr;
}

std::string Module::toString() const {
    std::ostringstream oss;
    oss << "; Module: " << name_ << "\n\n";
    for (const auto& func : functions_) {
        oss << func->toString() << "\n";
    }
    return oss.str();
}

// IRBuilder implementation
Instruction* IRBuilder::createAdd(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::Add);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createSub(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::Sub);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createMul(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::Mul);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createDiv(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::Div);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createFAdd(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::FAdd);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createFSub(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::FSub);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createFMul(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::FMul);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createFDiv(Value* lhs, Value* rhs, const std::string& name) {
    auto inst = std::make_unique<Instruction>(lhs->getType(), name, Opcode::FDiv);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createAlloca(Type* type, const std::string& name) {
    auto ptrType = new PointerType(type);
    auto inst = std::make_unique<Instruction>(ptrType, name, Opcode::Alloca);
    Instruction* ptr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return ptr;
}

Instruction* IRBuilder::createLoad(Value* ptr, const std::string& name) {
    auto* ptrType = dynamic_cast<PointerType*>(ptr->getType());
    auto inst = std::make_unique<Instruction>(ptrType->getPointeeType(), name, Opcode::Load);
    inst->addOperand(ptr);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createStore(Value* value, Value* ptr) {
    auto inst = std::make_unique<Instruction>(value->getType(), "", Opcode::Store);
    inst->addOperand(value);
    inst->addOperand(ptr);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createGEP(Value* ptr, const std::vector<Value*>& indices, const std::string& name) {
    auto inst = std::make_unique<Instruction>(ptr->getType(), name, Opcode::GEP);
    inst->addOperand(ptr);
    for (auto* idx : indices) {
        inst->addOperand(idx);
    }
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createBr(BasicBlock* dest) {
    auto inst = std::make_unique<Instruction>(nullptr, "", Opcode::Br);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    currentBlock_->addSuccessor(dest);
    dest->addPredecessor(currentBlock_);
    return instPtr;
}

Instruction* IRBuilder::createCondBr(Value* cond, BasicBlock* trueDest, BasicBlock* falseDest) {
    auto inst = std::make_unique<Instruction>(nullptr, "", Opcode::CondBr);
    inst->addOperand(cond);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    currentBlock_->addSuccessor(trueDest);
    currentBlock_->addSuccessor(falseDest);
    trueDest->addPredecessor(currentBlock_);
    falseDest->addPredecessor(currentBlock_);
    return instPtr;
}

Instruction* IRBuilder::createRet(Value* value) {
    auto inst = std::make_unique<Instruction>(value ? value->getType() : nullptr, "", Opcode::Ret);
    if (value) {
        inst->addOperand(value);
    }
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createCall(Function* func, const std::vector<Value*>& args, const std::string& name) {
    auto inst = std::make_unique<Instruction>(func->getReturnType(), name, Opcode::Call);
    for (auto* arg : args) {
        inst->addOperand(arg);
    }
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createICmpEQ(Value* lhs, Value* rhs, const std::string& name) {
    auto boolType = new PrimitiveType(TypeKind::Bool, 1, 1);
    auto inst = std::make_unique<Instruction>(boolType, name, Opcode::ICmpEQ);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createICmpNE(Value* lhs, Value* rhs, const std::string& name) {
    auto boolType = new PrimitiveType(TypeKind::Bool, 1, 1);
    auto inst = std::make_unique<Instruction>(boolType, name, Opcode::ICmpNE);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createFCmpLT(Value* lhs, Value* rhs, const std::string& name) {
    auto boolType = new PrimitiveType(TypeKind::Bool, 1, 1);
    auto inst = std::make_unique<Instruction>(boolType, name, Opcode::FCmpLT);
    inst->addOperand(lhs);
    inst->addOperand(rhs);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createBitCast(Value* value, Type* destType, const std::string& name) {
    auto inst = std::make_unique<Instruction>(destType, name, Opcode::BitCast);
    inst->addOperand(value);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

Instruction* IRBuilder::createSExt(Value* value, Type* destType, const std::string& name) {
    auto inst = std::make_unique<Instruction>(destType, name, Opcode::SExt);
    inst->addOperand(value);
    Instruction* instPtr = inst.get();
    currentBlock_->addInstruction(std::move(inst));
    return instPtr;
}

} // namespace codegen
} // namespace hala
