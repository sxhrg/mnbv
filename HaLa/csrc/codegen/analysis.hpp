#ifndef HALA_CODEGEN_ANALYSIS_HPP
#define HALA_CODEGEN_ANALYSIS_HPP

#include "ir.hpp"
#include <set>
#include <map>
#include <bitset>

namespace hala {
namespace codegen {

// Control Flow Graph Analysis
class CFGAnalysis {
public:
    struct DominatorInfo {
        BasicBlock* immediateDominator;
        std::set<BasicBlock*> dominators;
        std::set<BasicBlock*> dominanceFrontier;
        int dominatorTreeLevel;
    };

private:
    Function* function_;
    std::map<BasicBlock*, DominatorInfo> dominatorInfo_;
    std::map<BasicBlock*, std::set<BasicBlock*>> postDominators_;
    std::vector<BasicBlock*> reversePostOrder_;
    std::set<std::pair<BasicBlock*, BasicBlock*>> backEdges_;

public:
    explicit CFGAnalysis(Function* func) : function_(func) {}

    void analyze();
    void computeDominators();
    void computePostDominators();
    void computeDominanceFrontiers();
    void computeDominatorTree();
    void identifyLoops();
    void computeReversePostOrder();

    bool dominates(BasicBlock* a, BasicBlock* b) const;
    bool postDominates(BasicBlock* a, BasicBlock* b) const;
    BasicBlock* getImmediateDominator(BasicBlock* bb) const;
    const std::set<BasicBlock*>& getDominanceFrontier(BasicBlock* bb) const;
    const std::vector<BasicBlock*>& getReversePostOrder() const { return reversePostOrder_; }
    bool isBackEdge(BasicBlock* from, BasicBlock* to) const;
};

// Loop Analysis
class LoopInfo {
public:
    struct Loop {
        BasicBlock* header;
        std::set<BasicBlock*> blocks;
        std::set<BasicBlock*> exitBlocks;
        std::set<Loop*> subLoops;
        Loop* parentLoop;
        int depth;
        bool isSimple;
        bool isRotated;

        Loop() : header(nullptr), parentLoop(nullptr), depth(0),
                 isSimple(false), isRotated(false) {}
    };

private:
    Function* function_;
    std::vector<std::unique_ptr<Loop>> loops_;
    std::map<BasicBlock*, Loop*> blockToLoop_;
    CFGAnalysis* cfgAnalysis_;

public:
    LoopInfo(Function* func, CFGAnalysis* cfg)
        : function_(func), cfgAnalysis_(cfg) {}

    void analyze();
    Loop* getLoopFor(BasicBlock* bb) const;
    const std::vector<std::unique_ptr<Loop>>& getLoops() const { return loops_; }
    bool isLoopHeader(BasicBlock* bb) const;
    int getLoopDepth(BasicBlock* bb) const;

private:
    void identifyNaturalLoops();
    void computeLoopDepths();
    void analyzeLoopProperties(Loop* loop);
};

// Data Flow Analysis Framework
template<typename T>
class DataFlowAnalysis {
public:
    enum class Direction { Forward, Backward };
    enum class MeetOp { Union, Intersection };

protected:
    Function* function_;
    Direction direction_;
    MeetOp meetOp_;
    std::map<BasicBlock*, T> inSets_;
    std::map<BasicBlock*, T> outSets_;

public:
    DataFlowAnalysis(Function* func, Direction dir, MeetOp meet)
        : function_(func), direction_(dir), meetOp_(meet) {}

    virtual ~DataFlowAnalysis() = default;

    void analyze();
    const T& getInSet(BasicBlock* bb) const { return inSets_.at(bb); }
    const T& getOutSet(BasicBlock* bb) const { return outSets_.at(bb); }

protected:
    virtual T transferFunction(BasicBlock* bb, const T& input) = 0;
    virtual T meet(const std::vector<T>& sets) = 0;
    virtual T getInitialValue() = 0;
    virtual T getBoundaryValue() = 0;
};

// Live Variable Analysis
class LiveVariableAnalysis : public DataFlowAnalysis<std::set<Value*>> {
public:
    explicit LiveVariableAnalysis(Function* func)
        : DataFlowAnalysis(func, Direction::Backward, MeetOp::Union) {}

    bool isLiveAt(Value* value, Instruction* inst) const;
    const std::set<Value*>& getLiveIn(BasicBlock* bb) const { return getInSet(bb); }
    const std::set<Value*>& getLiveOut(BasicBlock* bb) const { return getOutSet(bb); }

protected:
    std::set<Value*> transferFunction(BasicBlock* bb, const std::set<Value*>& input) override;
    std::set<Value*> meet(const std::vector<std::set<Value*>>& sets) override;
    std::set<Value*> getInitialValue() override { return std::set<Value*>(); }
    std::set<Value*> getBoundaryValue() override { return std::set<Value*>(); }

private:
    std::set<Value*> getUses(BasicBlock* bb) const;
    std::set<Value*> getDefs(BasicBlock* bb) const;
};

// Reaching Definitions Analysis
class ReachingDefinitionsAnalysis : public DataFlowAnalysis<std::set<Instruction*>> {
public:
    explicit ReachingDefinitionsAnalysis(Function* func)
        : DataFlowAnalysis(func, Direction::Forward, MeetOp::Union) {}

    std::set<Instruction*> getReachingDefs(Instruction* inst) const;
    bool reaches(Instruction* def, Instruction* use) const;

protected:
    std::set<Instruction*> transferFunction(BasicBlock* bb, const std::set<Instruction*>& input) override;
    std::set<Instruction*> meet(const std::vector<std::set<Instruction*>>& sets) override;
    std::set<Instruction*> getInitialValue() override { return std::set<Instruction*>(); }
    std::set<Instruction*> getBoundaryValue() override { return std::set<Instruction*>(); }

private:
    std::set<Instruction*> getGen(BasicBlock* bb) const;
    std::set<Instruction*> getKill(BasicBlock* bb) const;
};

// Available Expressions Analysis
class AvailableExpressionsAnalysis : public DataFlowAnalysis<std::set<Instruction*>> {
public:
    explicit AvailableExpressionsAnalysis(Function* func)
        : DataFlowAnalysis(func, Direction::Forward, MeetOp::Intersection) {}

    bool isAvailable(Instruction* expr, BasicBlock* bb) const;
    const std::set<Instruction*>& getAvailableExprs(BasicBlock* bb) const { return getInSet(bb); }

protected:
    std::set<Instruction*> transferFunction(BasicBlock* bb, const std::set<Instruction*>& input) override;
    std::set<Instruction*> meet(const std::vector<std::set<Instruction*>>& sets) override;
    std::set<Instruction*> getInitialValue() override;
    std::set<Instruction*> getBoundaryValue() override { return std::set<Instruction*>(); }

private:
    std::set<Instruction*> getAllExpressions() const;
};

// Use-Def Chain Analysis
class UseDefChain {
public:
    struct DefUseInfo {
        Instruction* definition;
        std::set<Instruction*> uses;
    };

private:
    Function* function_;
    std::map<Value*, DefUseInfo> chains_;

public:
    explicit UseDefChain(Function* func) : function_(func) {}

    void build();
    Instruction* getDefinition(Value* value) const;
    const std::set<Instruction*>& getUses(Value* value) const;
    bool hasUses(Value* value) const;
    size_t getUseCount(Value* value) const;
};

// Memory Dependency Analysis
class MemoryDependencyAnalysis {
public:
    enum class DependencyType {
        None,
        RAW,  // Read After Write
        WAR,  // Write After Read
        WAW   // Write After Write
    };

    struct Dependency {
        Instruction* source;
        Instruction* target;
        DependencyType type;
        bool mayAlias;
    };

private:
    Function* function_;
    std::vector<Dependency> dependencies_;
    std::map<Instruction*, std::set<Instruction*>> dependencyGraph_;

public:
    explicit MemoryDependencyAnalysis(Function* func) : function_(func) {}

    void analyze();
    const std::vector<Dependency>& getDependencies() const { return dependencies_; }
    bool hasDependency(Instruction* from, Instruction* to) const;
    DependencyType getDependencyType(Instruction* from, Instruction* to) const;
    bool canReorder(Instruction* a, Instruction* b) const;

private:
    bool mayAlias(Value* ptr1, Value* ptr2) const;
    void addDependency(Instruction* source, Instruction* target, DependencyType type, bool mayAlias);
};

// Alias Analysis
class AliasAnalysis {
public:
    enum class AliasResult {
        NoAlias,
        MayAlias,
        MustAlias
    };

private:
    Function* function_;
    std::map<std::pair<Value*, Value*>, AliasResult> aliasCache_;

public:
    explicit AliasAnalysis(Function* func) : function_(func) {}

    AliasResult alias(Value* ptr1, Value* ptr2);
    bool mustAlias(Value* ptr1, Value* ptr2);
    bool mayAlias(Value* ptr1, Value* ptr2);
    bool noAlias(Value* ptr1, Value* ptr2);

private:
    AliasResult computeAlias(Value* ptr1, Value* ptr2);
    AliasResult aliasGEP(Instruction* gep1, Instruction* gep2);
};

// Scalar Evolution Analysis
class ScalarEvolution {
public:
    struct SCEV {
        enum class Kind {
            Constant,
            AddRecurrence,
            AddExpr,
            MulExpr,
            Unknown
        };

        Kind kind;
        std::vector<SCEV*> operands;
        int64_t constant;
        Loop* loop;

        SCEV(Kind k) : kind(k), constant(0), loop(nullptr) {}
    };

private:
    Function* function_;
    LoopInfo* loopInfo_;
    std::map<Value*, SCEV*> scevCache_;

public:
    ScalarEvolution(Function* func, LoopInfo* li)
        : function_(func), loopInfo_(li) {}

    SCEV* getSCEV(Value* value);
    bool isLoopInvariant(Value* value, Loop* loop);
    std::optional<int64_t> getConstantTripCount(Loop* loop);
    bool hasComputableLoopEvolution(Value* value, Loop* loop);

private:
    SCEV* createSCEV(Value* value);
    SCEV* createAddRecurrence(Value* start, Value* step, Loop* loop);
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_ANALYSIS_HPP
