#include "optimization.hpp"
#include <algorithm>
#include <queue>

namespace hala {
namespace codegen {

// DeadCodeElimination Implementation
bool DeadCodeElimination::run() {
    modified_ = false;
    for (auto& func : module_->getFunctions()) {
        modified_ |= eliminateDeadInstructions(func.get());
    }
    return modified_;
}

bool DeadCodeElimination::eliminateDeadInstructions(Function* func) {
    bool changed = false;
    bool localChanged = true;

    while (localChanged) {
        localChanged = false;
        for (auto& bb : func->getBasicBlocks()) {
            auto& instructions = bb->getInstructions();
            for (auto it = instructions.begin(); it != instructions.end();) {
                if (isDeadInstruction(it->get())) {
                    it = instructions.erase(it);
                    localChanged = true;
                    changed = true;
                } else {
                    ++it;
                }
            }
        }
    }

    return changed;
}

bool DeadCodeElimination::isDeadInstruction(Instruction* inst) {
    // Don't eliminate instructions with side effects
    Opcode op = inst->getOpcode();
    if (op == Opcode::Store || op == Opcode::Call || op == Opcode::Ret ||
        op == Opcode::Br || op == Opcode::CondBr) {
        return false;
    }

    // Check if instruction result is used
    if (lva_) {
        return !lva_->isLiveAt(inst, inst);
    }

    return false;
}

// CommonSubexpressionElimination Implementation
bool CommonSubexpressionElimination::run() {
    modified_ = false;
    for (auto& func : module_->getFunctions()) {
        for (auto& bb : func->getBasicBlocks()) {
            modified_ |= eliminateInBlock(bb.get());
        }
    }
    return modified_;
}

bool CommonSubexpressionElimination::eliminateInBlock(BasicBlock* bb) {
    bool changed = false;
    std::map<std::string, Instruction*> expressions;

    for (auto& inst : bb->getInstructions()) {
        std::string sig = inst->toString();

        auto it = expressions.find(sig);
        if (it != expressions.end()) {
            // Found common subexpression
            // Replace uses of inst with it->second
            changed = true;
        } else {
            expressions[sig] = inst.get();
        }
    }

    return changed;
}

bool CommonSubexpressionElimination::areEquivalent(Instruction* inst1, Instruction* inst2) {
    if (inst1->getOpcode() != inst2->getOpcode()) return false;
    if (inst1->getOperands().size() != inst2->getOperands().size()) return false;

    for (size_t i = 0; i < inst1->getOperands().size(); i++) {
        if (inst1->getOperands()[i] != inst2->getOperands()[i]) return false;
    }

    return true;
}

// ConstantFolding Implementation
bool ConstantFolding::run() {
    modified_ = false;

    for (auto& func : module_->getFunctions()) {
        for (auto& bb : func->getBasicBlocks()) {
            for (auto& inst : bb->getInstructions()) {
                Value* folded = foldInstruction(inst.get());
                if (folded && folded != inst.get()) {
                    // Replace instruction with constant
                    modified_ = true;
                }
            }
        }
    }

    return modified_;
}

Value* ConstantFolding::foldInstruction(Instruction* inst) {
    auto& operands = inst->getOperands();
    if (operands.size() != 2) return nullptr;

    auto* lhs = dynamic_cast<Constant*>(operands[0]);
    auto* rhs = dynamic_cast<Constant*>(operands[1]);

    if (!lhs || !rhs) return nullptr;

    Opcode op = inst->getOpcode();

    // Arithmetic operations
    if (op >= Opcode::Add && op <= Opcode::FRem) {
        return foldBinaryOp(op, lhs, rhs);
    }

    // Comparisons
    if (op >= Opcode::ICmpEQ && op <= Opcode::FCmpGE) {
        return foldCompare(op, lhs, rhs);
    }

    return nullptr;
}

Value* ConstantFolding::foldBinaryOp(Opcode op, Constant* lhs, Constant* rhs) {
    // Simplified constant folding for integer operations
    try {
        int64_t l = lhs->getValue<int64_t>();
        int64_t r = rhs->getValue<int64_t>();
        int64_t result = 0;

        switch (op) {
            case Opcode::Add: result = l + r; break;
            case Opcode::Sub: result = l - r; break;
            case Opcode::Mul: result = l * r; break;
            case Opcode::Div: if (r != 0) result = l / r; else return nullptr; break;
            case Opcode::Rem: if (r != 0) result = l % r; else return nullptr; break;
            default: return nullptr;
        }

        // Would create new constant here
        return nullptr;
    } catch (...) {
        return nullptr;
    }
}

Value* ConstantFolding::foldCompare(Opcode op, Constant* lhs, Constant* rhs) {
    try {
        int64_t l = lhs->getValue<int64_t>();
        int64_t r = rhs->getValue<int64_t>();
        bool result = false;

        switch (op) {
            case Opcode::ICmpEQ: result = (l == r); break;
            case Opcode::ICmpNE: result = (l != r); break;
            case Opcode::ICmpSLT: result = (l < r); break;
            case Opcode::ICmpSLE: result = (l <= r); break;
            case Opcode::ICmpSGT: result = (l > r); break;
            case Opcode::ICmpSGE: result = (l >= r); break;
            default: return nullptr;
        }

        // Would create new boolean constant here
        return nullptr;
    } catch (...) {
        return nullptr;
    }
}

// ConstantPropagation Implementation
bool ConstantPropagation::run() {
    modified_ = false;

    for (auto& func : module_->getFunctions()) {
        modified_ |= propagateInFunction(func.get());
    }

    return modified_;
}

bool ConstantPropagation::propagateInFunction(Function* func) {
    bool changed = false;
    constantValues_.clear();

    // Iterative propagation
    bool localChanged = true;
    while (localChanged) {
        localChanged = false;

        for (auto& bb : func->getBasicBlocks()) {
            for (auto& inst : bb->getInstructions()) {
                // Check if all operands are constants
                bool allConstant = true;
                for (auto* operand : inst->getOperands()) {
                    if (!getConstantValue(operand)) {
                        allConstant = false;
                        break;
                    }
                }

                if (allConstant) {
                    // Could fold to constant
                    localChanged = true;
                    changed = true;
                }
            }
        }
    }

    return changed;
}

Constant* ConstantPropagation::getConstantValue(Value* value) {
    if (auto* constant = dynamic_cast<Constant*>(value)) {
        return constant;
    }

    auto it = constantValues_.find(value);
    if (it != constantValues_.end()) {
        return it->second;
    }

    return nullptr;
}

// LoopInvariantCodeMotion Implementation
bool LoopInvariantCodeMotion::run() {
    modified_ = false;

    for (auto& loop : loopInfo_->getLoops()) {
        modified_ |= hoistFromLoop(loop.get());
    }

    return modified_;
}

bool LoopInvariantCodeMotion::hoistFromLoop(LoopInfo::Loop* loop) {
    bool changed = false;

    std::vector<Instruction*> toHoist;

    for (auto* bb : loop->blocks) {
        for (auto& inst : bb->getInstructions()) {
            if (isLoopInvariant(inst.get(), loop) && canHoist(inst.get(), loop)) {
                toHoist.push_back(inst.get());
            }
        }
    }

    // Hoist instructions to loop preheader
    for (auto* inst : toHoist) {
        // Would move instruction here
        changed = true;
    }

    return changed;
}

bool LoopInvariantCodeMotion::isLoopInvariant(Instruction* inst, LoopInfo::Loop* loop) {
    for (auto* operand : inst->getOperands()) {
        if (auto* opInst = dynamic_cast<Instruction*>(operand)) {
            BasicBlock* opBB = opInst->getParent();
            if (loop->blocks.find(opBB) != loop->blocks.end()) {
                return false;
            }
        }
    }
    return true;
}

bool LoopInvariantCodeMotion::canHoist(Instruction* inst, LoopInfo::Loop* loop) {
    // Don't hoist instructions with side effects
    Opcode op = inst->getOpcode();
    if (op == Opcode::Store || op == Opcode::Call) {
        return false;
    }

    // Check if instruction dominates all loop exits
    for (auto* exitBlock : loop->exitBlocks) {
        if (!cfgAnalysis_->dominates(inst->getParent(), exitBlock)) {
            return false;
        }
    }

    return true;
}

// StrengthReduction Implementation
bool StrengthReduction::run() {
    modified_ = false;

    for (auto& loop : loopInfo_->getLoops()) {
        modified_ |= reduceInLoop(loop.get());
    }

    return modified_;
}

bool StrengthReduction::reduceInLoop(LoopInfo::Loop* loop) {
    bool changed = false;

    for (auto* bb : loop->blocks) {
        for (auto& inst : bb->getInstructions()) {
            Opcode op = inst->getOpcode();

            if (op == Opcode::Mul) {
                changed |= reduceMultiplication(inst.get());
            } else if (op == Opcode::Div) {
                changed |= reduceDivision(inst.get());
            }
        }
    }

    return changed;
}

bool StrengthReduction::reduceMultiplication(Instruction* inst) {
    auto& operands = inst->getOperands();
    if (operands.size() != 2) return false;

    // Check if multiplying by power of 2
    if (auto* constant = dynamic_cast<Constant*>(operands[1])) {
        try {
            int64_t value = constant->getValue<int64_t>();
            if (value > 0 && (value & (value - 1)) == 0) {
                // Power of 2, can replace with shift
                return true;
            }
        } catch (...) {}
    }

    return false;
}

bool StrengthReduction::reduceDivision(Instruction* inst) {
    auto& operands = inst->getOperands();
    if (operands.size() != 2) return false;

    // Check if dividing by power of 2
    if (auto* constant = dynamic_cast<Constant*>(operands[1])) {
        try {
            int64_t value = constant->getValue<int64_t>();
            if (value > 0 && (value & (value - 1)) == 0) {
                // Power of 2, can replace with shift
                return true;
            }
        } catch (...) {}
    }

    return false;
}

// LoopUnrolling Implementation
bool LoopUnrolling::run() {
    modified_ = false;

    for (auto& loop : loopInfo_->getLoops()) {
        if (canUnroll(loop.get())) {
            modified_ |= unrollLoop(loop.get());
        }
    }

    return modified_;
}

bool LoopUnrolling::canUnroll(LoopInfo::Loop* loop) {
    if (!loop->isSimple) return false;

    size_t unrolledSize = estimateUnrolledSize(loop);
    return unrolledSize < 1000; // Arbitrary threshold
}

size_t LoopUnrolling::estimateUnrolledSize(LoopInfo::Loop* loop) {
    size_t size = 0;
    for (auto* bb : loop->blocks) {
        size += bb->getInstructions().size();
    }
    return size * unrollFactor_;
}

bool LoopUnrolling::unrollLoop(LoopInfo::Loop* loop) {
    // Simplified unrolling - would duplicate loop body here
    return false;
}

// Vectorization Implementation
bool Vectorization::run() {
    modified_ = false;

    for (auto& loop : loopInfo_->getLoops()) {
        if (canVectorize(loop.get())) {
            modified_ |= vectorizeLoop(loop.get());
        }
    }

    return modified_;
}

bool Vectorization::canVectorize(LoopInfo::Loop* loop) {
    if (!loop->isSimple) return false;
    return hasVectorizableDependencies(loop);
}

bool Vectorization::hasVectorizableDependencies(LoopInfo::Loop* loop) {
    // Check for loop-carried dependencies
    for (auto* bb : loop->blocks) {
        for (auto& inst : bb->getInstructions()) {
            // Simplified dependency check
            if (inst->getOpcode() == Opcode::Store) {
                return false; // Conservative
            }
        }
    }
    return true;
}

bool Vectorization::vectorizeLoop(LoopInfo::Loop* loop) {
    // Would create vector instructions here
    return false;
}

void Vectorization::createVectorInstructions(BasicBlock* bb) {
    // Create SIMD instructions
}

// FunctionInlining Implementation
bool FunctionInlining::run() {
    modified_ = false;

    // Compute function sizes
    for (auto& func : module_->getFunctions()) {
        functionSizes_[func.get()] = estimateFunctionSize(func.get());
    }

    for (auto& func : module_->getFunctions()) {
        modified_ |= inlineCallsInFunction(func.get());
    }

    return modified_;
}

bool FunctionInlining::inlineCallsInFunction(Function* func) {
    bool changed = false;

    for (auto& bb : func->getBasicBlocks()) {
        for (auto& inst : bb->getInstructions()) {
            if (inst->getOpcode() == Opcode::Call) {
                // Get called function
                auto& operands = inst->getOperands();
                if (!operands.empty()) {
                    // Would inline here
                }
            }
        }
    }

    return changed;
}

bool FunctionInlining::shouldInline(Function* callee) {
    if (callee->isExternal()) return false;

    auto it = functionSizes_.find(callee);
    if (it == functionSizes_.end()) return false;

    return it->second <= inlineThreshold_;
}

void FunctionInlining::inlineCall(Instruction* callInst, Function* callee) {
    // Clone callee body into caller
}

size_t FunctionInlining::estimateFunctionSize(Function* func) {
    size_t size = 0;
    for (auto& bb : func->getBasicBlocks()) {
        size += bb->getInstructions().size();
    }
    return size;
}

// PassManager Implementation
void PassManager::addPass(std::unique_ptr<OptimizationPass> pass) {
    passes_.push_back(std::move(pass));
}

void PassManager::run() {
    for (auto& pass : passes_) {
        runPass(pass.get());
    }
}

void PassManager::runPass(OptimizationPass* pass) {
    bool changed = pass->run();
    if (changed) {
        // Pass modified the IR
    }
}

void PassManager::buildDefaultPipeline() {
    buildPipeline(optimizationLevel_);
}

void PassManager::buildPipeline(int level) {
    passes_.clear();

    switch (level) {
        case 0: addO0Passes(); break;
        case 1: addO1Passes(); break;
        case 2: addO2Passes(); break;
        case 3: addO3Passes(); break;
        default: addO2Passes(); break;
    }
}

void PassManager::addO0Passes() {
    // No optimizations
}

void PassManager::addO1Passes() {
    // Basic optimizations
    // Would add passes here
}

void PassManager::addO2Passes() {
    // Standard optimizations
    // Would add passes here
}

void PassManager::addO3Passes() {
    // Aggressive optimizations
    // Would add passes here
}

} // namespace codegen
} // namespace hala
