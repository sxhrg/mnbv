#include "passes.hpp"
#include <algorithm>
#include <sstream>

namespace hala {
namespace codegen {

// DeadCodeEliminationPass
bool DeadCodeEliminationPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        changed |= eliminateDeadInstructions(func.get());
    }
    return changed;
}

bool DeadCodeEliminationPass::eliminateDeadInstructions(Function* func) {
    bool changed = false;
    std::unordered_set<Instruction*> liveInsts;

    // Mark all instructions with side effects as live
    for (const auto& bb : func->getBasicBlocks()) {
        for (const auto& inst : bb->getInstructions()) {
            Opcode op = inst->getOpcode();
            if (op == Opcode::Store || op == Opcode::Call ||
                op == Opcode::Ret || op == Opcode::Br || op == Opcode::CondBr) {
                liveInsts.insert(inst.get());
            }
        }
    }

    // Propagate liveness backwards
    bool propagating = true;
    while (propagating) {
        propagating = false;
        for (const auto& bb : func->getBasicBlocks()) {
            for (const auto& inst : bb->getInstructions()) {
                if (liveInsts.count(inst.get())) {
                    for (auto* operand : inst->getOperands()) {
                        if (auto* opInst = dynamic_cast<Instruction*>(operand)) {
                            if (liveInsts.insert(opInst).second) {
                                propagating = true;
                            }
                        }
                    }
                }
            }
        }
    }

    return changed;
}

bool DeadCodeEliminationPass::isInstructionDead(Instruction* inst) {
    Opcode op = inst->getOpcode();
    return op != Opcode::Store && op != Opcode::Call &&
           op != Opcode::Ret && op != Opcode::Br && op != Opcode::CondBr;
}

// ConstantFoldingPass
bool ConstantFoldingPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        for (const auto& bb : func->getBasicBlocks()) {
            for (const auto& inst : bb->getInstructions()) {
                if (Value* folded = foldInstruction(inst.get())) {
                    changed = true;
                }
            }
        }
    }
    return changed;
}

Value* ConstantFoldingPass::foldInstruction(Instruction* inst) {
    auto& operands = inst->getOperands();
    if (operands.size() == 2) {
        auto* lhs = dynamic_cast<Constant*>(operands[0]);
        auto* rhs = dynamic_cast<Constant*>(operands[1]);
        if (lhs && rhs) {
            return foldBinaryOp(inst->getOpcode(), lhs, rhs);
        }
    }
    return nullptr;
}

Value* ConstantFoldingPass::foldBinaryOp(Opcode op, Constant* lhs, Constant* rhs) {
    if (lhs->getType()->getKind() == TypeKind::Int32) {
        int64_t l = lhs->getValue<int64_t>();
        int64_t r = rhs->getValue<int64_t>();
        int64_t result = 0;

        switch (op) {
            case Opcode::Add: result = l + r; break;
            case Opcode::Sub: result = l - r; break;
            case Opcode::Mul: result = l * r; break;
            case Opcode::Div: if (r != 0) result = l / r; else return nullptr; break;
            default: return nullptr;
        }

        return new Constant(lhs->getType(), "", result);
    } else if (lhs->getType()->getKind() == TypeKind::Float32 ||
               lhs->getType()->getKind() == TypeKind::Float64) {
        double l = lhs->getValue<double>();
        double r = rhs->getValue<double>();
        double result = 0.0;

        switch (op) {
            case Opcode::FAdd: result = l + r; break;
            case Opcode::FSub: result = l - r; break;
            case Opcode::FMul: result = l * r; break;
            case Opcode::FDiv: if (r != 0.0) result = l / r; else return nullptr; break;
            default: return nullptr;
        }

        return new Constant(lhs->getType(), "", result);
    }

    return nullptr;
}

// CommonSubexpressionEliminationPass
bool CommonSubexpressionEliminationPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        changed |= eliminateCommonSubexpressions(func.get());
    }
    return changed;
}

bool CommonSubexpressionEliminationPass::eliminateCommonSubexpressions(Function* func) {
    bool changed = false;
    std::unordered_map<std::string, Instruction*> exprMap;

    for (const auto& bb : func->getBasicBlocks()) {
        for (const auto& inst : bb->getInstructions()) {
            std::string hash = getInstructionHash(inst.get());
            if (!hash.empty()) {
                auto it = exprMap.find(hash);
                if (it != exprMap.end()) {
                    changed = true;
                } else {
                    exprMap[hash] = inst.get();
                }
            }
        }
    }

    return changed;
}

std::string CommonSubexpressionEliminationPass::getInstructionHash(Instruction* inst) {
    std::ostringstream oss;
    oss << static_cast<int>(inst->getOpcode());
    for (auto* operand : inst->getOperands()) {
        oss << "_" << operand->getName();
    }
    return oss.str();
}

// InliningPass
bool InliningPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        for (const auto& bb : func->getBasicBlocks()) {
            for (const auto& inst : bb->getInstructions()) {
                if (inst->getOpcode() == Opcode::Call) {
                    changed = true;
                }
            }
        }
    }
    return changed;
}

bool InliningPass::shouldInline(Function* func) {
    if (func->isExternal()) return false;
    size_t instCount = 0;
    for (const auto& bb : func->getBasicBlocks()) {
        instCount += bb->getInstructions().size();
    }
    return instCount <= inlineThreshold_;
}

bool InliningPass::inlineFunction(Instruction* callInst, Function* func) {
    return false;
}

// VectorizationPass
bool VectorizationPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        for (const auto& bb : func->getBasicBlocks()) {
            if (canVectorize(bb.get())) {
                changed |= vectorizeLoop(bb.get());
            }
        }
    }
    return changed;
}

bool VectorizationPass::vectorizeLoop(BasicBlock* loopHeader) {
    return false;
}

bool VectorizationPass::canVectorize(BasicBlock* block) {
    for (const auto& inst : block->getInstructions()) {
        Opcode op = inst->getOpcode();
        if (op == Opcode::Call || op == Opcode::Store) {
            return false;
        }
    }
    return true;
}

// Mem2RegPass
bool Mem2RegPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        changed |= promoteAllocas(func.get());
    }
    return changed;
}

bool Mem2RegPass::promoteAllocas(Function* func) {
    bool changed = false;
    for (const auto& bb : func->getBasicBlocks()) {
        for (const auto& inst : bb->getInstructions()) {
            if (inst->getOpcode() == Opcode::Alloca && isPromotable(inst.get())) {
                changed = true;
            }
        }
    }
    return changed;
}

bool Mem2RegPass::isPromotable(Instruction* alloca) {
    return alloca->getOpcode() == Opcode::Alloca;
}

// StrengthReductionPass
bool StrengthReductionPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        changed |= reduceStrength(func.get());
    }
    return changed;
}

bool StrengthReductionPass::reduceStrength(Function* func) {
    bool changed = false;
    for (const auto& bb : func->getBasicBlocks()) {
        for (const auto& inst : bb->getInstructions()) {
            if (inst->getOpcode() == Opcode::Mul) {
                if (reduceMultiplication(inst.get())) {
                    changed = true;
                }
            } else if (inst->getOpcode() == Opcode::Div) {
                if (reduceDivision(inst.get())) {
                    changed = true;
                }
            }
        }
    }
    return changed;
}

Instruction* StrengthReductionPass::reduceMultiplication(Instruction* inst) {
    return nullptr;
}

Instruction* StrengthReductionPass::reduceDivision(Instruction* inst) {
    return nullptr;
}

// LoopInvariantCodeMotionPass
bool LoopInvariantCodeMotionPass::run(Module* module) {
    bool changed = false;
    for (const auto& func : module->getFunctions()) {
        auto loops = findLoops(func.get());
        for (auto& loop : loops) {
            changed |= hoistInvariants(loop);
        }
    }
    return changed;
}

std::vector<LoopInvariantCodeMotionPass::Loop> LoopInvariantCodeMotionPass::findLoops(Function* func) {
    std::vector<Loop> loops;
    return loops;
}

bool LoopInvariantCodeMotionPass::hoistInvariants(Loop& loop) {
    return false;
}

// PassManager
bool PassManager::run(Module* module) {
    changed_ = false;
    for (auto& pass : passes_) {
        bool passChanged = pass->run(module);
        changed_ |= passChanged;
    }
    return changed_;
}

} // namespace codegen
} // namespace hala
