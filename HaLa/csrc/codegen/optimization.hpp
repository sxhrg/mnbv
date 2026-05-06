#ifndef HALA_CODEGEN_OPTIMIZATION_HPP
#define HALA_CODEGEN_OPTIMIZATION_HPP

#include "ir.hpp"
#include "analysis.hpp"
#include <set>
#include <map>

namespace hala {
namespace codegen {

// Optimization Pass Base
class OptimizationPass {
protected:
    Module* module_;
    bool modified_;

public:
    explicit OptimizationPass(Module* module) : module_(module), modified_(false) {}
    virtual ~OptimizationPass() = default;

    virtual bool run() = 0;
    virtual std::string getName() const = 0;
    bool isModified() const { return modified_; }
};

// Dead Code Elimination
class DeadCodeElimination : public OptimizationPass {
    LiveVariableAnalysis* lva_;

public:
    DeadCodeElimination(Module* module, LiveVariableAnalysis* lva)
        : OptimizationPass(module), lva_(lva) {}

    bool run() override;
    std::string getName() const override { return "DeadCodeElimination"; }

private:
    bool eliminateDeadInstructions(Function* func);
    bool isDeadInstruction(Instruction* inst);
};

// Common Subexpression Elimination
class CommonSubexpressionElimination : public OptimizationPass {
    AvailableExpressionsAnalysis* aea_;

public:
    CommonSubexpressionElimination(Module* module, AvailableExpressionsAnalysis* aea)
        : OptimizationPass(module), aea_(aea) {}

    bool run() override;
    std::string getName() const override { return "CommonSubexpressionElimination"; }

private:
    bool eliminateInBlock(BasicBlock* bb);
    bool areEquivalent(Instruction* inst1, Instruction* inst2);
};

// Constant Folding
class ConstantFolding : public OptimizationPass {
public:
    explicit ConstantFolding(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "ConstantFolding"; }

private:
    Value* foldInstruction(Instruction* inst);
    Value* foldBinaryOp(Opcode op, Constant* lhs, Constant* rhs);
    Value* foldCompare(Opcode op, Constant* lhs, Constant* rhs);
};

// Constant Propagation
class ConstantPropagation : public OptimizationPass {
    std::map<Value*, Constant*> constantValues_;

public:
    explicit ConstantPropagation(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "ConstantPropagation"; }

private:
    bool propagateInFunction(Function* func);
    Constant* getConstantValue(Value* value);
};

// Loop Invariant Code Motion
class LoopInvariantCodeMotion : public OptimizationPass {
    LoopInfo* loopInfo_;
    CFGAnalysis* cfgAnalysis_;

public:
    LoopInvariantCodeMotion(Module* module, LoopInfo* li, CFGAnalysis* cfg)
        : OptimizationPass(module), loopInfo_(li), cfgAnalysis_(cfg) {}

    bool run() override;
    std::string getName() const override { return "LoopInvariantCodeMotion"; }

private:
    bool hoistFromLoop(LoopInfo::Loop* loop);
    bool isLoopInvariant(Instruction* inst, LoopInfo::Loop* loop);
    bool canHoist(Instruction* inst, LoopInfo::Loop* loop);
};

// Strength Reduction
class StrengthReduction : public OptimizationPass {
    LoopInfo* loopInfo_;

public:
    StrengthReduction(Module* module, LoopInfo* li)
        : OptimizationPass(module), loopInfo_(li) {}

    bool run() override;
    std::string getName() const override { return "StrengthReduction"; }

private:
    bool reduceInLoop(LoopInfo::Loop* loop);
    bool reduceMultiplication(Instruction* inst);
    bool reduceDivision(Instruction* inst);
};

// Loop Unrolling
class LoopUnrolling : public OptimizationPass {
    LoopInfo* loopInfo_;
    size_t unrollFactor_;

public:
    LoopUnrolling(Module* module, LoopInfo* li, size_t factor = 4)
        : OptimizationPass(module), loopInfo_(li), unrollFactor_(factor) {}

    bool run() override;
    std::string getName() const override { return "LoopUnrolling"; }

private:
    bool unrollLoop(LoopInfo::Loop* loop);
    bool canUnroll(LoopInfo::Loop* loop);
    size_t estimateUnrolledSize(LoopInfo::Loop* loop);
};

// Vectorization
class Vectorization : public OptimizationPass {
    LoopInfo* loopInfo_;
    MemoryDependencyAnalysis* mda_;
    size_t vectorWidth_;

public:
    Vectorization(Module* module, LoopInfo* li, MemoryDependencyAnalysis* mda, size_t width = 4)
        : OptimizationPass(module), loopInfo_(li), mda_(mda), vectorWidth_(width) {}

    bool run() override;
    std::string getName() const override { return "Vectorization"; }

private:
    bool vectorizeLoop(LoopInfo::Loop* loop);
    bool canVectorize(LoopInfo::Loop* loop);
    bool hasVectorizableDependencies(LoopInfo::Loop* loop);
    void createVectorInstructions(BasicBlock* bb);
};

// Function Inlining
class FunctionInlining : public OptimizationPass {
    size_t inlineThreshold_;
    std::map<Function*, size_t> functionSizes_;

public:
    FunctionInlining(Module* module, size_t threshold = 100)
        : OptimizationPass(module), inlineThreshold_(threshold) {}

    bool run() override;
    std::string getName() const override { return "FunctionInlining"; }

private:
    bool inlineCallsInFunction(Function* func);
    bool shouldInline(Function* callee);
    void inlineCall(Instruction* callInst, Function* callee);
    size_t estimateFunctionSize(Function* func);
};

// Tail Call Optimization
class TailCallOptimization : public OptimizationPass {
public:
    explicit TailCallOptimization(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "TailCallOptimization"; }

private:
    bool optimizeFunction(Function* func);
    bool isTailCall(Instruction* callInst);
    void convertToTailCall(Instruction* callInst);
};

// Memory to Register Promotion
class Mem2Reg : public OptimizationPass {
    CFGAnalysis* cfgAnalysis_;

public:
    Mem2Reg(Module* module, CFGAnalysis* cfg)
        : OptimizationPass(module), cfgAnalysis_(cfg) {}

    bool run() override;
    std::string getName() const override { return "Mem2Reg"; }

private:
    bool promoteAllocas(Function* func);
    bool isPromotable(Instruction* alloca);
    void insertPhiNodes(Instruction* alloca);
    void renameVariables(Instruction* alloca);
};

// Global Value Numbering
class GlobalValueNumbering : public OptimizationPass {
    std::map<std::string, Value*> valueTable_;
    size_t nextValueNumber_;

public:
    explicit GlobalValueNumbering(Module* module)
        : OptimizationPass(module), nextValueNumber_(0) {}

    bool run() override;
    std::string getName() const override { return "GlobalValueNumbering"; }

private:
    bool numberFunction(Function* func);
    std::string getValueSignature(Instruction* inst);
    Value* lookupValue(const std::string& signature);
    void insertValue(const std::string& signature, Value* value);
};

// Sparse Conditional Constant Propagation
class SCCP : public OptimizationPass {
    enum class LatticeValue {
        Undefined,
        Constant,
        Overdefined
    };

    struct LatticeCell {
        LatticeValue state;
        Constant* constant;

        LatticeCell() : state(LatticeValue::Undefined), constant(nullptr) {}
    };

    std::map<Value*, LatticeCell> lattice_;
    std::set<BasicBlock*> executableBlocks_;
    std::set<std::pair<BasicBlock*, BasicBlock*>> executableEdges_;

public:
    explicit SCCP(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "SCCP"; }

private:
    void initialize(Function* func);
    void solve(Function* func);
    void visitInstruction(Instruction* inst);
    void visitPhi(Instruction* phi);
    LatticeCell meet(const std::vector<LatticeCell>& cells);
    void markEdgeExecutable(BasicBlock* from, BasicBlock* to);
};

// Aggressive Dead Code Elimination
class AggressiveDCE : public OptimizationPass {
    std::set<Instruction*> liveInstructions_;

public:
    explicit AggressiveDCE(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "AggressiveDCE"; }

private:
    void markLive(Function* func);
    void markLiveRecursive(Instruction* inst);
    bool isLive(Instruction* inst);
    bool isCritical(Instruction* inst);
};

// Loop Fusion
class LoopFusion : public OptimizationPass {
    LoopInfo* loopInfo_;

public:
    LoopFusion(Module* module, LoopInfo* li)
        : OptimizationPass(module), loopInfo_(li) {}

    bool run() override;
    std::string getName() const override { return "LoopFusion"; }

private:
    bool fuseAdjacentLoops(LoopInfo::Loop* loop1, LoopInfo::Loop* loop2);
    bool canFuse(LoopInfo::Loop* loop1, LoopInfo::Loop* loop2);
};

// Loop Distribution
class LoopDistribution : public OptimizationPass {
    LoopInfo* loopInfo_;
    MemoryDependencyAnalysis* mda_;

public:
    LoopDistribution(Module* module, LoopInfo* li, MemoryDependencyAnalysis* mda)
        : OptimizationPass(module), loopInfo_(li), mda_(mda) {}

    bool run() override;
    std::string getName() const override { return "LoopDistribution"; }

private:
    bool distributeLoop(LoopInfo::Loop* loop);
    std::vector<std::set<Instruction*>> partitionInstructions(LoopInfo::Loop* loop);
};

// Instruction Combining
class InstructionCombining : public OptimizationPass {
public:
    explicit InstructionCombining(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "InstructionCombining"; }

private:
    bool combineInstructions(Function* func);
    Instruction* combineAdd(Instruction* inst);
    Instruction* combineMul(Instruction* inst);
    Instruction* combineAnd(Instruction* inst);
    Instruction* combineOr(Instruction* inst);
    Instruction* combineShift(Instruction* inst);
};

// Reassociation
class Reassociation : public OptimizationPass {
public:
    explicit Reassociation(Module* module) : OptimizationPass(module) {}

    bool run() override;
    std::string getName() const override { return "Reassociation"; }

private:
    bool reassociateFunction(Function* func);
    bool reassociateExpression(Instruction* inst);
    int getRank(Value* value);
};

// Jump Threading
class JumpThreading : public OptimizationPass {
    CFGAnalysis* cfgAnalysis_;

public:
    JumpThreading(Module* module, CFGAnalysis* cfg)
        : OptimizationPass(module), cfgAnalysis_(cfg) {}

    bool run() override;
    std::string getName() const override { return "JumpThreading"; }

private:
    bool threadJumps(Function* func);
    bool threadThroughBlock(BasicBlock* bb);
};

// Pass Manager
class PassManager {
    std::vector<std::unique_ptr<OptimizationPass>> passes_;
    Module* module_;
    int optimizationLevel_;

public:
    PassManager(Module* module, int optLevel = 2)
        : module_(module), optimizationLevel_(optLevel) {}

    void addPass(std::unique_ptr<OptimizationPass> pass);
    void run();
    void runPass(OptimizationPass* pass);
    void buildDefaultPipeline();
    void buildPipeline(int level);

    void setOptimizationLevel(int level) { optimizationLevel_ = level; }
    int getOptimizationLevel() const { return optimizationLevel_; }

private:
    void addO0Passes();
    void addO1Passes();
    void addO2Passes();
    void addO3Passes();
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_OPTIMIZATION_HPP
