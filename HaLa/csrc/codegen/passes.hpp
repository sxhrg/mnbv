#ifndef HALA_CODEGEN_PASSES_HPP
#define HALA_CODEGEN_PASSES_HPP

#include "ir.hpp"
#include <unordered_set>
#include <unordered_map>

namespace hala {
namespace codegen {

// Pass interface
class Pass {
public:
    virtual ~Pass() = default;
    virtual bool run(Module* module) = 0;
    virtual std::string getName() const = 0;
};

// Dead Code Elimination
class DeadCodeEliminationPass : public Pass {
public:
    bool run(Module* module) override;
    std::string getName() const override { return "DeadCodeElimination"; }

private:
    bool eliminateDeadInstructions(Function* func);
    bool isInstructionDead(Instruction* inst);
};

// Constant Folding
class ConstantFoldingPass : public Pass {
public:
    bool run(Module* module) override;
    std::string getName() const override { return "ConstantFolding"; }

private:
    Value* foldInstruction(Instruction* inst);
    Value* foldBinaryOp(Opcode op, Constant* lhs, Constant* rhs);
};

// Common Subexpression Elimination
class CommonSubexpressionEliminationPass : public Pass {
public:
    bool run(Module* module) override;
    std::string getName() const override { return "CommonSubexpressionElimination"; }

private:
    bool eliminateCommonSubexpressions(Function* func);
    std::string getInstructionHash(Instruction* inst);
};

// Loop Invariant Code Motion
class LoopInvariantCodeMotionPass : public Pass {
public:
    bool run(Module* module) override;
    std::string getName() const override { return "LoopInvariantCodeMotion"; }

private:
    struct Loop {
        BasicBlock* header;
        std::unordered_set<BasicBlock*> blocks;
        BasicBlock* preheader;
    };

    std::vector<Loop> findLoops(Function* func);
    bool hoistInvariants(Loop& loop);
};

// Inlining Pass
class InliningPass : public Pass {
    size_t inlineThreshold_;
public:
    explicit InliningPass(size_t threshold = 100) : inlineThreshold_(threshold) {}
    bool run(Module* module) override;
    std::string getName() const override { return "Inlining"; }

private:
    bool shouldInline(Function* func);
    bool inlineFunction(Instruction* callInst, Function* func);
};

// Vectorization Pass
class VectorizationPass : public Pass {
    size_t vectorWidth_;
public:
    explicit VectorizationPass(size_t width = 4) : vectorWidth_(width) {}
    bool run(Module* module) override;
    std::string getName() const override { return "Vectorization"; }

private:
    bool vectorizeLoop(BasicBlock* loopHeader);
    bool canVectorize(BasicBlock* block);
};

// Memory to Register Promotion
class Mem2RegPass : public Pass {
public:
    bool run(Module* module) override;
    std::string getName() const override { return "Mem2Reg"; }

private:
    bool promoteAllocas(Function* func);
    bool isPromotable(Instruction* alloca);
};

// Strength Reduction
class StrengthReductionPass : public Pass {
public:
    bool run(Module* module) override;
    std::string getName() const override { return "StrengthReduction"; }

private:
    bool reduceStrength(Function* func);
    Instruction* reduceMultiplication(Instruction* inst);
    Instruction* reduceDivision(Instruction* inst);
};

// Pass Manager
class PassManager {
    std::vector<std::unique_ptr<Pass>> passes_;
    bool changed_;
public:
    PassManager() : changed_(false) {}

    void addPass(std::unique_ptr<Pass> pass) {
        passes_.push_back(std::move(pass));
    }

    bool run(Module* module);
    bool hasChanged() const { return changed_; }
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_PASSES_HPP
