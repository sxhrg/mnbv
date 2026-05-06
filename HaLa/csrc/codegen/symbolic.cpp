#include "symbolic.hpp"
#include <sstream>
#include <cmath>

namespace hala {
namespace codegen {

// ConstantExpr
std::string ConstantExpr::toString() const {
    return std::to_string(value_);
}

SymbolicExpr* ConstantExpr::derivative(const std::string& var) {
    return new ConstantExpr(0.0);
}

SymbolicExpr* ConstantExpr::simplify() {
    return this;
}

// VariableExpr
std::string VariableExpr::toString() const {
    return name_;
}

SymbolicExpr* VariableExpr::derivative(const std::string& var) {
    if (name_ == var) {
        return new ConstantExpr(1.0);
    }
    return new ConstantExpr(0.0);
}

SymbolicExpr* VariableExpr::simplify() {
    return this;
}

// BinaryOpExpr
std::string BinaryOpExpr::toString() const {
    std::ostringstream oss;
    oss << "(" << left_->toString();

    switch (op_) {
        case Op::Add: oss << " + "; break;
        case Op::Sub: oss << " - "; break;
        case Op::Mul: oss << " * "; break;
        case Op::Div: oss << " / "; break;
        case Op::Pow: oss << " ^ "; break;
    }

    oss << right_->toString() << ")";
    return oss.str();
}

SymbolicExpr* BinaryOpExpr::derivative(const std::string& var) {
    SymbolicExpr* dLeft = left_->derivative(var);
    SymbolicExpr* dRight = right_->derivative(var);

    switch (op_) {
        case Op::Add:
            return new BinaryOpExpr(Op::Add,
                std::unique_ptr<SymbolicExpr>(dLeft),
                std::unique_ptr<SymbolicExpr>(dRight));

        case Op::Sub:
            return new BinaryOpExpr(Op::Sub,
                std::unique_ptr<SymbolicExpr>(dLeft),
                std::unique_ptr<SymbolicExpr>(dRight));

        case Op::Mul:
            return new BinaryOpExpr(Op::Add,
                std::unique_ptr<SymbolicExpr>(new BinaryOpExpr(Op::Mul,
                    std::unique_ptr<SymbolicExpr>(dLeft),
                    std::unique_ptr<SymbolicExpr>(right_->simplify()))),
                std::unique_ptr<SymbolicExpr>(new BinaryOpExpr(Op::Mul,
                    std::unique_ptr<SymbolicExpr>(left_->simplify()),
                    std::unique_ptr<SymbolicExpr>(dRight))));

        case Op::Div: {
            auto numerator = new BinaryOpExpr(Op::Sub,
                std::unique_ptr<SymbolicExpr>(new BinaryOpExpr(Op::Mul,
                    std::unique_ptr<SymbolicExpr>(dLeft),
                    std::unique_ptr<SymbolicExpr>(right_->simplify()))),
                std::unique_ptr<SymbolicExpr>(new BinaryOpExpr(Op::Mul,
                    std::unique_ptr<SymbolicExpr>(left_->simplify()),
                    std::unique_ptr<SymbolicExpr>(dRight))));

            auto denominator = new BinaryOpExpr(Op::Mul,
                std::unique_ptr<SymbolicExpr>(right_->simplify()),
                std::unique_ptr<SymbolicExpr>(right_->simplify()));

            return new BinaryOpExpr(Op::Div,
                std::unique_ptr<SymbolicExpr>(numerator),
                std::unique_ptr<SymbolicExpr>(denominator));
        }

        default:
            return new ConstantExpr(0.0);
    }
}

SymbolicExpr* BinaryOpExpr::simplify() {
    auto* leftSimp = left_->simplify();
    auto* rightSimp = right_->simplify();

    auto* leftConst = dynamic_cast<ConstantExpr*>(leftSimp);
    auto* rightConst = dynamic_cast<ConstantExpr*>(rightSimp);

    if (leftConst && rightConst) {
        double l = leftConst->getValue();
        double r = rightConst->getValue();

        switch (op_) {
            case Op::Add: return new ConstantExpr(l + r);
            case Op::Sub: return new ConstantExpr(l - r);
            case Op::Mul: return new ConstantExpr(l * r);
            case Op::Div: return new ConstantExpr(l / r);
            case Op::Pow: return new ConstantExpr(std::pow(l, r));
        }
    }

    if (op_ == Op::Add && rightConst && rightConst->getValue() == 0.0) {
        return leftSimp;
    }

    if (op_ == Op::Mul && rightConst && rightConst->getValue() == 1.0) {
        return leftSimp;
    }

    return this;
}

// SymbolicCompiler
Function* SymbolicCompiler::compile(SymbolicExpr* expr,
                                   const std::vector<std::string>& params) {
    std::vector<Type*> paramTypes;
    for (size_t i = 0; i < params.size(); ++i) {
        paramTypes.push_back(new PrimitiveType(TypeKind::Float64, 8, 8));
    }

    auto* returnType = new PrimitiveType(TypeKind::Float64, 8, 8);
    Function* func = module_->createFunction("compiled_expr", returnType, paramTypes);

    BasicBlock* entry = func->createBasicBlock("entry");
    builder_->setInsertPoint(entry);

    for (size_t i = 0; i < params.size(); ++i) {
        symbolTable_[params[i]] = nullptr;
    }

    Value* result = compileExpression(expr);
    builder_->createRet(result);

    return func;
}

Value* SymbolicCompiler::compileExpression(SymbolicExpr* expr) {
    switch (expr->getType()) {
        case SymbolicExpr::ExprType::Constant:
            return compileConstant(static_cast<ConstantExpr*>(expr));

        case SymbolicExpr::ExprType::Variable:
            return compileVariable(static_cast<VariableExpr*>(expr));

        case SymbolicExpr::ExprType::BinaryOp:
            return compileBinaryOp(static_cast<BinaryOpExpr*>(expr));

        default:
            return nullptr;
    }
}

Value* SymbolicCompiler::compileBinaryOp(BinaryOpExpr* expr) {
    Value* left = compileExpression(expr->getLeft());
    Value* right = compileExpression(expr->getRight());

    switch (expr->getOp()) {
        case BinaryOpExpr::Op::Add:
            return builder_->createFAdd(left, right, "add");
        case BinaryOpExpr::Op::Sub:
            return builder_->createFSub(left, right, "sub");
        case BinaryOpExpr::Op::Mul:
            return builder_->createFMul(left, right, "mul");
        case BinaryOpExpr::Op::Div:
            return builder_->createFDiv(left, right, "div");
        default:
            return nullptr;
    }
}

Value* SymbolicCompiler::compileConstant(ConstantExpr* expr) {
    auto* type = new PrimitiveType(TypeKind::Float64, 8, 8);
    return new Constant(type, "", expr->getValue());
}

Value* SymbolicCompiler::compileVariable(VariableExpr* expr) {
    auto it = symbolTable_.find(expr->getName());
    if (it != symbolTable_.end()) {
        return it->second;
    }
    return nullptr;
}

// AutoDiffCodeGen
Function* AutoDiffCodeGen::generateGradient(SymbolicExpr* expr, const std::string& var) {
    SymbolicExpr* derivative = computeDerivative(expr, var);
    return nullptr;
}

Function* AutoDiffCodeGen::generateJacobian(const std::vector<SymbolicExpr*>& exprs,
                                           const std::vector<std::string>& vars) {
    return nullptr;
}

Function* AutoDiffCodeGen::generateHessian(SymbolicExpr* expr,
                                          const std::vector<std::string>& vars) {
    return nullptr;
}

SymbolicExpr* AutoDiffCodeGen::computeDerivative(SymbolicExpr* expr, const std::string& var) {
    return expr->derivative(var);
}

// LoopOptimizer
bool LoopOptimizer::optimize(Function* func) {
    auto loops = findLoops(func);
    bool changed = false;

    for (auto& loop : loops) {
        if (canUnroll(loop)) {
            changed |= unrollLoop(loop, 4);
        }
    }

    return changed;
}

bool LoopOptimizer::unrollLoop(LoopInfo& loop, size_t factor) {
    return false;
}

bool LoopOptimizer::fuseLoops(LoopInfo& loop1, LoopInfo& loop2) {
    return canFuse(loop1, loop2);
}

bool LoopOptimizer::tileLoop(LoopInfo& loop, size_t tileSize) {
    return false;
}

std::vector<LoopOptimizer::LoopInfo> LoopOptimizer::findLoops(Function* func) {
    std::vector<LoopInfo> loops;
    return loops;
}

bool LoopOptimizer::canUnroll(const LoopInfo& loop) {
    return loop.inductionVar != nullptr;
}

bool LoopOptimizer::canFuse(const LoopInfo& loop1, const LoopInfo& loop2) {
    return false;
}

// MemoryAccessOptimizer
bool MemoryAccessOptimizer::optimize(Function* func) {
    auto patterns = analyzeAccessPatterns(func);
    bool changed = false;

    changed |= alignAccesses(func);

    return changed;
}

bool MemoryAccessOptimizer::coalesceAccesses(const std::vector<Instruction*>& loads) {
    return false;
}

bool MemoryAccessOptimizer::prefetchData(Instruction* load) {
    return false;
}

bool MemoryAccessOptimizer::alignAccesses(Function* func) {
    return false;
}

std::vector<MemoryAccessOptimizer::AccessPattern> MemoryAccessOptimizer::analyzeAccessPatterns(Function* func) {
    std::vector<AccessPattern> patterns;
    return patterns;
}

bool MemoryAccessOptimizer::canCoalesce(const AccessPattern& p1, const AccessPattern& p2) {
    return p1.basePtr == p2.basePtr && p1.isSequential && p2.isSequential;
}

// ExpressionSimplifier
SymbolicExpr* ExpressionSimplifier::simplify(SymbolicExpr* expr) {
    if (auto* binOp = dynamic_cast<BinaryOpExpr*>(expr)) {
        return simplifyBinaryOp(binOp);
    }
    return expr->simplify();
}

SymbolicExpr* ExpressionSimplifier::simplifyBinaryOp(BinaryOpExpr* expr) {
    auto* simplified = constantFolding(expr);
    if (simplified != expr) {
        return simplified;
    }
    return algebraicSimplification(expr);
}

SymbolicExpr* ExpressionSimplifier::constantFolding(BinaryOpExpr* expr) {
    return expr->simplify();
}

SymbolicExpr* ExpressionSimplifier::algebraicSimplification(BinaryOpExpr* expr) {
    return expr;
}

// SymbolicCodeGenerator
Function* SymbolicCodeGenerator::generateFunction(SymbolicExpr* expr,
                                                 const std::string& name,
                                                 const std::vector<std::string>& params) {
    std::vector<Type*> paramTypes;
    for (size_t i = 0; i < params.size(); ++i) {
        paramTypes.push_back(new PrimitiveType(TypeKind::Float64, 8, 8));
    }

    auto* returnType = new PrimitiveType(TypeKind::Float64, 8, 8);
    Function* func = module_->createFunction(name, returnType, paramTypes);

    generatedFunctions_[name] = func;
    return func;
}

Function* SymbolicCodeGenerator::generateVectorizedFunction(SymbolicExpr* expr,
                                                           const std::string& name,
                                                           const std::vector<std::string>& params,
                                                           size_t vectorWidth) {
    return generateFunction(expr, name + "_vec", params);
}

std::string SymbolicCodeGenerator::generateCCode(SymbolicExpr* expr,
                                                const std::vector<std::string>& params) {
    std::ostringstream oss;
    oss << "double compute(";
    for (size_t i = 0; i < params.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "double " << params[i];
    }
    oss << ") {\n";
    oss << "    return " << expr->toString() << ";\n";
    oss << "}\n";
    return oss.str();
}

std::string SymbolicCodeGenerator::generateCUDACode(SymbolicExpr* expr,
                                                   const std::vector<std::string>& params) {
    std::ostringstream oss;
    oss << "__device__ double compute(";
    for (size_t i = 0; i < params.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "double " << params[i];
    }
    oss << ") {\n";
    oss << "    return " << expr->toString() << ";\n";
    oss << "}\n";
    return oss.str();
}

void SymbolicCodeGenerator::generateExpressionCode(SymbolicExpr* expr, IRBuilder* builder) {
}

} // namespace codegen
} // namespace hala
