#ifndef HALA_CODEGEN_IR_HPP
#define HALA_CODEGEN_IR_HPP

#include <memory>
#include <vector>
#include <string>
#include <unordered_map>
#include <variant>
#include <optional>

namespace hala {
namespace codegen {

// Forward declarations
class Type;
class Value;
class BasicBlock;
class Function;
class Module;

// Type system
enum class TypeKind {
    Void,
    Bool,
    Int8, Int16, Int32, Int64,
    UInt8, UInt16, UInt32, UInt64,
    Float16, Float32, Float64,
    Pointer,
    Array,
    Struct,
    Function,
    Vector,
    Tensor
};

class Type {
public:
    virtual ~Type() = default;
    virtual TypeKind getKind() const = 0;
    virtual size_t getSize() const = 0;
    virtual size_t getAlignment() const = 0;
    virtual std::string toString() const = 0;
    virtual bool equals(const Type* other) const = 0;
};

class PrimitiveType : public Type {
    TypeKind kind_;
    size_t size_;
    size_t alignment_;
public:
    PrimitiveType(TypeKind kind, size_t size, size_t alignment)
        : kind_(kind), size_(size), alignment_(alignment) {}

    TypeKind getKind() const override { return kind_; }
    size_t getSize() const override { return size_; }
    size_t getAlignment() const override { return alignment_; }
    std::string toString() const override;
    bool equals(const Type* other) const override;
};

class PointerType : public Type {
    Type* pointeeType_;
public:
    explicit PointerType(Type* pointeeType) : pointeeType_(pointeeType) {}

    TypeKind getKind() const override { return TypeKind::Pointer; }
    size_t getSize() const override { return 8; }
    size_t getAlignment() const override { return 8; }
    std::string toString() const override;
    bool equals(const Type* other) const override;
    Type* getPointeeType() const { return pointeeType_; }
};

class ArrayType : public Type {
    Type* elementType_;
    size_t numElements_;
public:
    ArrayType(Type* elementType, size_t numElements)
        : elementType_(elementType), numElements_(numElements) {}

    TypeKind getKind() const override { return TypeKind::Array; }
    size_t getSize() const override { return elementType_->getSize() * numElements_; }
    size_t getAlignment() const override { return elementType_->getAlignment(); }
    std::string toString() const override;
    bool equals(const Type* other) const override;
    Type* getElementType() const { return elementType_; }
    size_t getNumElements() const { return numElements_; }
};

class StructType : public Type {
    std::string name_;
    std::vector<Type*> fields_;
    size_t size_;
    size_t alignment_;
public:
    StructType(const std::string& name, const std::vector<Type*>& fields);

    TypeKind getKind() const override { return TypeKind::Struct; }
    size_t getSize() const override { return size_; }
    size_t getAlignment() const override { return alignment_; }
    std::string toString() const override;
    bool equals(const Type* other) const override;
    const std::vector<Type*>& getFields() const { return fields_; }
};

class VectorType : public Type {
    Type* elementType_;
    size_t numElements_;
public:
    VectorType(Type* elementType, size_t numElements)
        : elementType_(elementType), numElements_(numElements) {}

    TypeKind getKind() const override { return TypeKind::Vector; }
    size_t getSize() const override { return elementType_->getSize() * numElements_; }
    size_t getAlignment() const override { return getSize(); }
    std::string toString() const override;
    bool equals(const Type* other) const override;
    Type* getElementType() const { return elementType_; }
    size_t getNumElements() const { return numElements_; }
};

// IR Value system
enum class ValueKind {
    Constant,
    Argument,
    Instruction,
    GlobalVariable
};

class Value {
protected:
    Type* type_;
    std::string name_;
    ValueKind kind_;
public:
    Value(Type* type, const std::string& name, ValueKind kind)
        : type_(type), name_(name), kind_(kind) {}
    virtual ~Value() = default;

    Type* getType() const { return type_; }
    const std::string& getName() const { return name_; }
    void setName(const std::string& name) { name_ = name; }
    ValueKind getKind() const { return kind_; }
    virtual std::string toString() const = 0;
};

class Constant : public Value {
    std::variant<int64_t, uint64_t, double, bool> value_;
public:
    template<typename T>
    Constant(Type* type, const std::string& name, T value)
        : Value(type, name, ValueKind::Constant), value_(value) {}

    std::string toString() const override;

    template<typename T>
    T getValue() const { return std::get<T>(value_); }
};

// IR Instructions
enum class Opcode {
    // Arithmetic
    Add, Sub, Mul, Div, Rem,
    FAdd, FSub, FMul, FDiv, FRem,
    // Bitwise
    And, Or, Xor, Shl, Shr,
    // Comparison
    ICmpEQ, ICmpNE, ICmpSLT, ICmpSLE, ICmpSGT, ICmpSGE,
    FCmpEQ, FCmpNE, FCmpLT, FCmpLE, FCmpGT, FCmpGE,
    // Memory
    Alloca, Load, Store, GEP,
    // Control flow
    Br, CondBr, Switch, Ret,
    // Function calls
    Call, Invoke,
    // Type conversion
    Trunc, ZExt, SExt, FPTrunc, FPExt, FPToSI, FPToUI, SIToFP, UIToFP,
    BitCast, PtrToInt, IntToPtr,
    // Vector operations
    ExtractElement, InsertElement, ShuffleVector,
    // Phi node
    Phi,
    // Intrinsics
    MemCpy, MemSet, MemMove,
    // SIMD/Vector
    VectorAdd, VectorMul, VectorFMA
};

class Instruction : public Value {
protected:
    Opcode opcode_;
    std::vector<Value*> operands_;
    BasicBlock* parent_;
public:
    Instruction(Type* type, const std::string& name, Opcode opcode)
        : Value(type, name, ValueKind::Instruction), opcode_(opcode), parent_(nullptr) {}

    Opcode getOpcode() const { return opcode_; }
    const std::vector<Value*>& getOperands() const { return operands_; }
    void addOperand(Value* operand) { operands_.push_back(operand); }
    BasicBlock* getParent() const { return parent_; }
    void setParent(BasicBlock* parent) { parent_ = parent; }
    std::string toString() const override;
};

// Basic Block
class BasicBlock {
    std::string name_;
    std::vector<std::unique_ptr<Instruction>> instructions_;
    Function* parent_;
    std::vector<BasicBlock*> predecessors_;
    std::vector<BasicBlock*> successors_;
public:
    explicit BasicBlock(const std::string& name, Function* parent = nullptr)
        : name_(name), parent_(parent) {}

    const std::string& getName() const { return name_; }
    void addInstruction(std::unique_ptr<Instruction> inst);
    const std::vector<std::unique_ptr<Instruction>>& getInstructions() const { return instructions_; }
    Function* getParent() const { return parent_; }
    void setParent(Function* parent) { parent_ = parent; }

    const std::vector<BasicBlock*>& getPredecessors() const { return predecessors_; }
    const std::vector<BasicBlock*>& getSuccessors() const { return successors_; }
    void addPredecessor(BasicBlock* pred) { predecessors_.push_back(pred); }
    void addSuccessor(BasicBlock* succ) { successors_.push_back(succ); }

    std::string toString() const;
};

// Function
class Function {
    std::string name_;
    Type* returnType_;
    std::vector<Type*> paramTypes_;
    std::vector<std::unique_ptr<BasicBlock>> basicBlocks_;
    Module* parent_;
    bool isExternal_;
public:
    Function(const std::string& name, Type* returnType,
             const std::vector<Type*>& paramTypes, Module* parent = nullptr)
        : name_(name), returnType_(returnType), paramTypes_(paramTypes),
          parent_(parent), isExternal_(false) {}

    const std::string& getName() const { return name_; }
    Type* getReturnType() const { return returnType_; }
    const std::vector<Type*>& getParamTypes() const { return paramTypes_; }

    BasicBlock* createBasicBlock(const std::string& name);
    const std::vector<std::unique_ptr<BasicBlock>>& getBasicBlocks() const { return basicBlocks_; }

    Module* getParent() const { return parent_; }
    void setParent(Module* parent) { parent_ = parent; }

    bool isExternal() const { return isExternal_; }
    void setExternal(bool external) { isExternal_ = external; }

    std::string toString() const;
};

// Module
class Module {
    std::string name_;
    std::vector<std::unique_ptr<Function>> functions_;
    std::vector<std::unique_ptr<Type>> types_;
    std::unordered_map<std::string, Function*> functionMap_;
public:
    explicit Module(const std::string& name) : name_(name) {}

    const std::string& getName() const { return name_; }

    Function* createFunction(const std::string& name, Type* returnType,
                            const std::vector<Type*>& paramTypes);
    Function* getFunction(const std::string& name) const;
    const std::vector<std::unique_ptr<Function>>& getFunctions() const { return functions_; }

    Type* createType(std::unique_ptr<Type> type);

    std::string toString() const;
};

// IR Builder
class IRBuilder {
    BasicBlock* currentBlock_;
    Module* module_;
public:
    IRBuilder(Module* module) : module_(module), currentBlock_(nullptr) {}

    void setInsertPoint(BasicBlock* block) { currentBlock_ = block; }
    BasicBlock* getInsertBlock() const { return currentBlock_; }

    // Arithmetic operations
    Instruction* createAdd(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createSub(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createMul(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createDiv(Value* lhs, Value* rhs, const std::string& name = "");

    Instruction* createFAdd(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createFSub(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createFMul(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createFDiv(Value* lhs, Value* rhs, const std::string& name = "");

    // Memory operations
    Instruction* createAlloca(Type* type, const std::string& name = "");
    Instruction* createLoad(Value* ptr, const std::string& name = "");
    Instruction* createStore(Value* value, Value* ptr);
    Instruction* createGEP(Value* ptr, const std::vector<Value*>& indices, const std::string& name = "");

    // Control flow
    Instruction* createBr(BasicBlock* dest);
    Instruction* createCondBr(Value* cond, BasicBlock* trueDest, BasicBlock* falseDest);
    Instruction* createRet(Value* value = nullptr);

    // Function calls
    Instruction* createCall(Function* func, const std::vector<Value*>& args, const std::string& name = "");

    // Comparisons
    Instruction* createICmpEQ(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createICmpNE(Value* lhs, Value* rhs, const std::string& name = "");
    Instruction* createFCmpLT(Value* lhs, Value* rhs, const std::string& name = "");

    // Type conversions
    Instruction* createBitCast(Value* value, Type* destType, const std::string& name = "");
    Instruction* createSExt(Value* value, Type* destType, const std::string& name = "");
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_IR_HPP
