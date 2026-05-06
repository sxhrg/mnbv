#include "symbolic_compiler.hpp"
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace hala {
namespace codegen {

// SymbolicConstant Implementation
std::string SymbolicConstant::toString() const {
    return std::to_string(value_);
}

std::shared_ptr<SymbolicExpression> SymbolicConstant::simplify() {
    return std::make_shared<SymbolicConstant>(value_);
}

std::shared_ptr<SymbolicExpression> SymbolicConstant::differentiate(const std::string& var) {
    return std::make_shared<SymbolicConstant>(0.0);
}

double SymbolicConstant::evaluate(const std::map<std::string, double>& values) const {
    return value_;
}

// SymbolicVariable Implementation
std::string SymbolicVariable::toString() const {
    return name_;
}

std::shared_ptr<SymbolicExpression> SymbolicVariable::simplify() {
    return std::make_shared<SymbolicVariable>(name_);
}

std::shared_ptr<SymbolicExpression> SymbolicVariable::differentiate(const std::string& var) {
    if (name_ == var) {
        return std::make_shared<SymbolicConstant>(1.0);
    } else {
        return std::make_shared<SymbolicConstant>(0.0);
    }
}

double SymbolicVariable::evaluate(const std::map<std::string, double>& values) const {
    auto it = values.find(name_);
    if (it != values.end()) {
        return it->second;
    }
    throw std::runtime_error("Variable " + name_ + " not found in evaluation context");
}

// SymbolicBinaryOp Implementation
std::string SymbolicBinaryOp::toString() const {
    std::string op;
    switch (kind_) {
        case SymExprKind::Add: op = "+"; break;
        case SymExprKind::Sub: op = "-"; break;
        case SymExprKind::Mul: op = "*"; break;
        case SymExprKind::Div: op = "/"; break;
        case SymExprKind::Pow: op = "^"; break;
        default: op = "?"; break;
    }
    return "(" + getLeft()->toString() + " " + op + " " + getRight()->toString() + ")";
}

std::shared_ptr<SymbolicExpression> SymbolicBinaryOp::simplify() {
    auto left = getLeft()->simplify();
    auto right = getRight()->simplify();

    auto leftConst = std::dynamic_pointer_cast<SymbolicConstant>(left);
    auto rightConst = std::dynamic_pointer_cast<SymbolicConstant>(right);

    if (leftConst && rightConst) {
        double l = leftConst->getValue();
        double r = rightConst->getValue();
        double result = 0.0;

        switch (kind_) {
            case SymExprKind::Add: result = l + r; break;
            case SymExprKind::Sub: result = l - r; break;
            case SymExprKind::Mul: result = l * r; break;
            case SymExprKind::Div: result = l / r; break;
            case SymExprKind::Pow: result = std::pow(l, r); break;
            default: break;
        }

        return std::make_shared<SymbolicConstant>(result);
    }

    // Simplification rules
    if (kind_ == SymExprKind::Add) {
        if (leftConst && leftConst->getValue() == 0.0) return right;
        if (rightConst && rightConst->getValue() == 0.0) return left;
    } else if (kind_ == SymExprKind::Mul) {
        if (leftConst && leftConst->getValue() == 0.0) return std::make_shared<SymbolicConstant>(0.0);
        if (rightConst && rightConst->getValue() == 0.0) return std::make_shared<SymbolicConstant>(0.0);
        if (leftConst && leftConst->getValue() == 1.0) return right;
        if (rightConst && rightConst->getValue() == 1.0) return left;
    } else if (kind_ == SymExprKind::Div) {
        if (rightConst && rightConst->getValue() == 1.0) return left;
    } else if (kind_ == SymExprKind::Pow) {
        if (rightConst && rightConst->getValue() == 0.0) return std::make_shared<SymbolicConstant>(1.0);
        if (rightConst && rightConst->getValue() == 1.0) return left;
    }

    return std::make_shared<SymbolicBinaryOp>(kind_, left, right);
}

std::shared_ptr<SymbolicExpression> SymbolicBinaryOp::differentiate(const std::string& var) {
    auto left = getLeft();
    auto right = getRight();

    switch (kind_) {
        case SymExprKind::Add:
            return SymbolicBuilder::add(left->differentiate(var), right->differentiate(var));

        case SymExprKind::Sub:
            return SymbolicBuilder::sub(left->differentiate(var), right->differentiate(var));

        case SymExprKind::Mul:
            // Product rule: (f*g)' = f'*g + f*g'
            return SymbolicBuilder::add(
                SymbolicBuilder::mul(left->differentiate(var), right),
                SymbolicBuilder::mul(left, right->differentiate(var))
            );

        case SymExprKind::Div:
            // Quotient rule: (f/g)' = (f'*g - f*g') / g^2
            return SymbolicBuilder::div(
                SymbolicBuilder::sub(
                    SymbolicBuilder::mul(left->differentiate(var), right),
                    SymbolicBuilder::mul(left, right->differentiate(var))
                ),
                SymbolicBuilder::pow(right, SymbolicBuilder::constant(2.0))
            );

        case SymExprKind::Pow:
            // Power rule: (f^g)' = f^g * (g'*ln(f) + g*f'/f)
            return SymbolicBuilder::mul(
                std::make_shared<SymbolicBinaryOp>(kind_, left, right),
                SymbolicBuilder::add(
                    SymbolicBuilder::mul(right->differentiate(var), SymbolicBuilder::log(left)),
                    SymbolicBuilder::mul(
                        right,
                        SymbolicBuilder::div(left->differentiate(var), left)
                    )
                )
            );

        default:
            return std::make_shared<SymbolicConstant>(0.0);
    }
}

double SymbolicBinaryOp::evaluate(const std::map<std::string, double>& values) const {
    double l = getLeft()->evaluate(values);
    double r = getRight()->evaluate(values);

    switch (kind_) {
        case SymExprKind::Add: return l + r;
        case SymExprKind::Sub: return l - r;
        case SymExprKind::Mul: return l * r;
        case SymExprKind::Div: return l / r;
        case SymExprKind::Pow: return std::pow(l, r);
        default: return 0.0;
    }
}

// SymbolicUnaryOp Implementation
std::string SymbolicUnaryOp::toString() const {
    std::string op;
    switch (kind_) {
        case SymExprKind::Sin: op = "sin"; break;
        case SymExprKind::Cos: op = "cos"; break;
        case SymExprKind::Exp: op = "exp"; break;
        case SymExprKind::Log: op = "log"; break;
        case SymExprKind::Sqrt: op = "sqrt"; break;
        default: op = "?"; break;
    }
    return op + "(" + getOperand()->toString() + ")";
}

std::shared_ptr<SymbolicExpression> SymbolicUnaryOp::simplify() {
    auto operand = getOperand()->simplify();

    if (auto constant = std::dynamic_pointer_cast<SymbolicConstant>(operand)) {
        double value = constant->getValue();
        double result = 0.0;

        switch (kind_) {
            case SymExprKind::Sin: result = std::sin(value); break;
            case SymExprKind::Cos: result = std::cos(value); break;
            case SymExprKind::Exp: result = std::exp(value); break;
            case SymExprKind::Log: result = std::log(value); break;
            case SymExprKind::Sqrt: result = std::sqrt(value); break;
            default: break;
        }

        return std::make_shared<SymbolicConstant>(result);
    }

    return std::make_shared<SymbolicUnaryOp>(kind_, operand);
}

std::shared_ptr<SymbolicExpression> SymbolicUnaryOp::differentiate(const std::string& var) {
    auto operand = getOperand();
    auto operandDeriv = operand->differentiate(var);

    switch (kind_) {
        case SymExprKind::Sin:
            // d/dx sin(f) = cos(f) * f'
            return SymbolicBuilder::mul(SymbolicBuilder::cos(operand), operandDeriv);

        case SymExprKind::Cos:
            // d/dx cos(f) = -sin(f) * f'
            return SymbolicBuilder::mul(
                SymbolicBuilder::mul(SymbolicBuilder::constant(-1.0), SymbolicBuilder::sin(operand)),
                operandDeriv
            );

        case SymExprKind::Exp:
            // d/dx exp(f) = exp(f) * f'
            return SymbolicBuilder::mul(SymbolicBuilder::exp(operand), operandDeriv);

        case SymExprKind::Log:
            // d/dx log(f) = f' / f
            return SymbolicBuilder::div(operandDeriv, operand);

        case SymExprKind::Sqrt:
            // d/dx sqrt(f) = f' / (2*sqrt(f))
            return SymbolicBuilder::div(
                operandDeriv,
                SymbolicBuilder::mul(SymbolicBuilder::constant(2.0), SymbolicBuilder::sqrt(operand))
            );

        default:
            return std::make_shared<SymbolicConstant>(0.0);
    }
}

double SymbolicUnaryOp::evaluate(const std::map<std::string, double>& values) const {
    double operand = getOperand()->evaluate(values);

    switch (kind_) {
        case SymExprKind::Sin: return std::sin(operand);
        case SymExprKind::Cos: return std::cos(operand);
        case SymExprKind::Exp: return std::exp(operand);
        case SymExprKind::Log: return std::log(operand);
        case SymExprKind::Sqrt: return std::sqrt(operand);
        default: return 0.0;
    }
}

// SymbolicCompiler Implementation
Function* SymbolicCompiler::compile(std::shared_ptr<SymbolicExpression> expr,
                                    const std::vector<std::string>& variables,
                                    const std::string& funcName) {
    // Simplify expression if enabled
    if (options_.enableSimplification) {
        optimizeExpression(expr);
    }

    // Create function signature
    std::vector<Type*> paramTypes;
    for (size_t i = 0; i < variables.size(); i++) {
        // Assuming double precision
        paramTypes.push_back(nullptr); // Would create Float64 type
    }

    // Create return type (double)
    Type* returnType = nullptr; // Would create Float64 type

    Function* func = module_->createFunction(funcName, returnType, paramTypes);

    // Create entry basic block
    BasicBlock* entry = func->createBasicBlock("entry");

    // Create IR builder
    IRBuilder builder(module_);
    builder.setInsertPoint(entry);
    builder_ = &builder;

    // Map variables to function arguments
    symbolTable_.clear();
    // Would map variables to arguments here

    // Compile expression
    Value* result = compileExpression(expr);

    // Create return instruction
    builder.createRet(result);

    builder_ = nullptr;
    return func;
}

Value* SymbolicCompiler::compileExpression(std::shared_ptr<SymbolicExpression> expr) {
    if (auto constant = std::dynamic_pointer_cast<SymbolicConstant>(expr)) {
        return compileConstant(constant.get());
    } else if (auto variable = std::dynamic_pointer_cast<SymbolicVariable>(expr)) {
        return compileVariable(variable.get());
    } else if (auto binop = std::dynamic_pointer_cast<SymbolicBinaryOp>(expr)) {
        return compileBinaryOp(binop.get());
    } else if (auto unop = std::dynamic_pointer_cast<SymbolicUnaryOp>(expr)) {
        return compileUnaryOp(unop.get());
    }

    return nullptr;
}

Value* SymbolicCompiler::compileConstant(SymbolicConstant* constant) {
    // Would create constant value here
    return nullptr;
}

Value* SymbolicCompiler::compileVariable(SymbolicVariable* variable) {
    auto it = symbolTable_.find(variable->getName());
    if (it != symbolTable_.end()) {
        return it->second;
    }
    return nullptr;
}

Value* SymbolicCompiler::compileBinaryOp(SymbolicBinaryOp* binop) {
    Value* left = compileExpression(binop->getLeft());
    Value* right = compileExpression(binop->getRight());

    if (!left || !right || !builder_) return nullptr;

    switch (binop->getKind()) {
        case SymExprKind::Add:
            return builder_->createFAdd(left, right);
        case SymExprKind::Sub:
            return builder_->createFSub(left, right);
        case SymExprKind::Mul:
            return builder_->createFMul(left, right);
        case SymExprKind::Div:
            return builder_->createFDiv(left, right);
        default:
            return nullptr;
    }
}

Value* SymbolicCompiler::compileUnaryOp(SymbolicUnaryOp* unop) {
    Value* operand = compileExpression(unop->getOperand());
    if (!operand) return nullptr;

    // Would generate intrinsic calls for math functions
    return nullptr;
}

void SymbolicCompiler::optimizeExpression(std::shared_ptr<SymbolicExpression>& expr) {
    expr = expr->simplify();
}

// AutoDiff Implementation
Function* AutoDiff::differentiate(Function* func, const std::string& wrt) {
    if (mode_ == Mode::Forward) {
        forwardMode(func, wrt);
    } else {
        reverseMode(func);
    }

    // Would create differentiated function here
    return nullptr;
}

void AutoDiff::forwardMode(Function* func, const std::string& wrt) {
    // Forward mode automatic differentiation
    gradients_.clear();

    for (auto& bb : func->getBasicBlocks()) {
        for (auto& inst : bb->getInstructions()) {
            Value* grad = differentiateInstruction(inst.get(), wrt);
            if (grad) {
                gradients_[inst.get()] = grad;
            }
        }
    }
}

void AutoDiff::reverseMode(Function* func) {
    // Reverse mode automatic differentiation (backpropagation)
    gradients_.clear();
    adjointAccumulator_.clear();

    // Build computation graph and compute adjoints
}

Value* AutoDiff::differentiateInstruction(Instruction* inst, const std::string& wrt) {
    Opcode op = inst->getOpcode();
    auto& operands = inst->getOperands();

    switch (op) {
        case Opcode::FAdd:
            if (operands.size() == 2) {
                // d/dx (f + g) = df/dx + dg/dx
                Value* df = gradients_[operands[0]];
                Value* dg = gradients_[operands[1]];
                // Would create add instruction
            }
            break;

        case Opcode::FMul:
            if (operands.size() == 2) {
                // d/dx (f * g) = df/dx * g + f * dg/dx
                Value* df = gradients_[operands[0]];
                Value* dg = gradients_[operands[1]];
                // Would create mul and add instructions
            }
            break;

        default:
            break;
    }

    return nullptr;
}

void AutoDiff::accumulateGradient(Value* value, Value* gradient) {
    adjointAccumulator_[value].push_back(gradient);
}

// ExpressionSimplifier Implementation
std::shared_ptr<SymbolicExpression> ExpressionSimplifier::simplify(
    std::shared_ptr<SymbolicExpression> expr) {

    if (auto binop = std::dynamic_pointer_cast<SymbolicBinaryOp>(expr)) {
        switch (binop->getKind()) {
            case SymExprKind::Add: return simplifyAdd(binop.get());
            case SymExprKind::Mul: return simplifyMul(binop.get());
            case SymExprKind::Div: return simplifyDiv(binop.get());
            case SymExprKind::Pow: return simplifyPow(binop.get());
            default: break;
        }
    }

    return expr->simplify();
}

std::shared_ptr<SymbolicExpression> ExpressionSimplifier::simplifyAdd(SymbolicBinaryOp* add) {
    auto left = simplify(add->getLeft());
    auto right = simplify(add->getRight());

    if (isZero(left)) return right;
    if (isZero(right)) return left;

    return SymbolicBuilder::add(left, right);
}

std::shared_ptr<SymbolicExpression> ExpressionSimplifier::simplifyMul(SymbolicBinaryOp* mul) {
    auto left = simplify(mul->getLeft());
    auto right = simplify(mul->getRight());

    if (isZero(left) || isZero(right)) return SymbolicBuilder::constant(0.0);
    if (isOne(left)) return right;
    if (isOne(right)) return left;

    return SymbolicBuilder::mul(left, right);
}

std::shared_ptr<SymbolicExpression> ExpressionSimplifier::simplifyDiv(SymbolicBinaryOp* div) {
    auto left = simplify(div->getLeft());
    auto right = simplify(div->getRight());

    if (isZero(left)) return SymbolicBuilder::constant(0.0);
    if (isOne(right)) return left;

    return SymbolicBuilder::div(left, right);
}

std::shared_ptr<SymbolicExpression> ExpressionSimplifier::simplifyPow(SymbolicBinaryOp* pow) {
    auto left = simplify(pow->getLeft());
    auto right = simplify(pow->getRight());

    if (isZero(right)) return SymbolicBuilder::constant(1.0);
    if (isOne(right)) return left;

    return SymbolicBuilder::pow(left, right);
}

bool ExpressionSimplifier::isZero(std::shared_ptr<SymbolicExpression> expr) {
    if (auto constant = std::dynamic_pointer_cast<SymbolicConstant>(expr)) {
        return constant->getValue() == 0.0;
    }
    return false;
}

bool ExpressionSimplifier::isOne(std::shared_ptr<SymbolicExpression> expr) {
    if (auto constant = std::dynamic_pointer_cast<SymbolicConstant>(expr)) {
        return constant->getValue() == 1.0;
    }
    return false;
}

bool ExpressionSimplifier::isConstant(std::shared_ptr<SymbolicExpression> expr) {
    return std::dynamic_pointer_cast<SymbolicConstant>(expr) != nullptr;
}

// SymbolicBuilder Implementation
std::shared_ptr<SymbolicExpression> SymbolicBuilder::constant(double value) {
    return std::make_shared<SymbolicConstant>(value);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::variable(const std::string& name) {
    return std::make_shared<SymbolicVariable>(name);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::add(
    std::shared_ptr<SymbolicExpression> left,
    std::shared_ptr<SymbolicExpression> right) {
    return std::make_shared<SymbolicBinaryOp>(SymExprKind::Add, left, right);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::mul(
    std::shared_ptr<SymbolicExpression> left,
    std::shared_ptr<SymbolicExpression> right) {
    return std::make_shared<SymbolicBinaryOp>(SymExprKind::Mul, left, right);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::div(
    std::shared_ptr<SymbolicExpression> left,
    std::shared_ptr<SymbolicExpression> right) {
    return std::make_shared<SymbolicBinaryOp>(SymExprKind::Div, left, right);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::sub(
    std::shared_ptr<SymbolicExpression> left,
    std::shared_ptr<SymbolicExpression> right) {
    return std::make_shared<SymbolicBinaryOp>(SymExprKind::Sub, left, right);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::pow(
    std::shared_ptr<SymbolicExpression> base,
    std::shared_ptr<SymbolicExpression> exp) {
    return std::make_shared<SymbolicBinaryOp>(SymExprKind::Pow, base, exp);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::sin(std::shared_ptr<SymbolicExpression> arg) {
    return std::make_shared<SymbolicUnaryOp>(SymExprKind::Sin, arg);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::cos(std::shared_ptr<SymbolicExpression> arg) {
    return std::make_shared<SymbolicUnaryOp>(SymExprKind::Cos, arg);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::exp(std::shared_ptr<SymbolicExpression> arg) {
    return std::make_shared<SymbolicUnaryOp>(SymExprKind::Exp, arg);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::log(std::shared_ptr<SymbolicExpression> arg) {
    return std::make_shared<SymbolicUnaryOp>(SymExprKind::Log, arg);
}

std::shared_ptr<SymbolicExpression> SymbolicBuilder::sqrt(std::shared_ptr<SymbolicExpression> arg) {
    return std::make_shared<SymbolicUnaryOp>(SymExprKind::Sqrt, arg);
}

// ExpressionCache Implementation
void ExpressionCache::insert(const std::string& key, Value* value) {
    cache_[key] = value;
}

Value* ExpressionCache::lookup(const std::string& key) {
    auto it = cache_.find(key);
    return (it != cache_.end()) ? it->second : nullptr;
}

bool ExpressionCache::contains(const std::string& key) const {
    return cache_.find(key) != cache_.end();
}

void ExpressionCache::clear() {
    cache_.clear();
}

} // namespace codegen
} // namespace hala
