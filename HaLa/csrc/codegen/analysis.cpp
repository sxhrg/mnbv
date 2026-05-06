#include "analysis.hpp"
#include <algorithm>
#include <queue>
#include <stack>

namespace hala {
namespace codegen {

// CFGAnalysis Implementation
void CFGAnalysis::analyze() {
    computeReversePostOrder();
    computeDominators();
    computeDominanceFrontiers();
    computeDominatorTree();
    identifyLoops();
}

void CFGAnalysis::computeReversePostOrder() {
    std::set<BasicBlock*> visited;
    reversePostOrder_.clear();

    std::function<void(BasicBlock*)> dfs = [&](BasicBlock* bb) {
        visited.insert(bb);
        for (auto* succ : bb->getSuccessors()) {
            if (visited.find(succ) == visited.end()) {
                dfs(succ);
            }
        }
        reversePostOrder_.push_back(bb);
    };

    auto& blocks = function_->getBasicBlocks();
    if (!blocks.empty()) {
        dfs(blocks[0].get());
    }

    std::reverse(reversePostOrder_.begin(), reversePostOrder_.end());
}

void CFGAnalysis::computeDominators() {
    auto& blocks = function_->getBasicBlocks();
    if (blocks.empty()) return;

    BasicBlock* entry = blocks[0].get();

    // Initialize
    for (auto& bb : blocks) {
        DominatorInfo info;
        info.immediateDominator = nullptr;
        info.dominatorTreeLevel = -1;

        if (bb.get() == entry) {
            info.dominators.insert(entry);
        } else {
            // Initially all blocks dominate
            for (auto& b : blocks) {
                info.dominators.insert(b.get());
            }
        }
        dominatorInfo_[bb.get()] = info;
    }

    // Iterative algorithm
    bool changed = true;
    while (changed) {
        changed = false;
        for (auto* bb : reversePostOrder_) {
            if (bb == entry) continue;

            std::set<BasicBlock*> newDom;
            bool first = true;

            for (auto* pred : bb->getPredecessors()) {
                if (first) {
                    newDom = dominatorInfo_[pred].dominators;
                    first = false;
                } else {
                    std::set<BasicBlock*> intersection;
                    std::set_intersection(
                        newDom.begin(), newDom.end(),
                        dominatorInfo_[pred].dominators.begin(),
                        dominatorInfo_[pred].dominators.end(),
                        std::inserter(intersection, intersection.begin())
                    );
                    newDom = intersection;
                }
            }

            newDom.insert(bb);

            if (newDom != dominatorInfo_[bb].dominators) {
                dominatorInfo_[bb].dominators = newDom;
                changed = true;
            }
        }
    }

    // Compute immediate dominators
    for (auto& bb : blocks) {
        if (bb.get() == entry) continue;

        auto& doms = dominatorInfo_[bb.get()].dominators;
        BasicBlock* idom = nullptr;
        int minDomSize = INT_MAX;

        for (auto* dom : doms) {
            if (dom == bb.get()) continue;
            int domSize = dominatorInfo_[dom].dominators.size();
            if (domSize < minDomSize) {
                minDomSize = domSize;
                idom = dom;
            }
        }

        dominatorInfo_[bb.get()].immediateDominator = idom;
    }
}

void CFGAnalysis::computeDominanceFrontiers() {
    for (auto& bb : function_->getBasicBlocks()) {
        BasicBlock* b = bb.get();
        if (b->getPredecessors().size() < 2) continue;

        for (auto* pred : b->getPredecessors()) {
            BasicBlock* runner = pred;
            while (runner != dominatorInfo_[b].immediateDominator) {
                dominatorInfo_[runner].dominanceFrontier.insert(b);
                runner = dominatorInfo_[runner].immediateDominator;
                if (!runner) break;
            }
        }
    }
}

void CFGAnalysis::computeDominatorTree() {
    auto& blocks = function_->getBasicBlocks();
    if (blocks.empty()) return;

    BasicBlock* entry = blocks[0].get();
    dominatorInfo_[entry].dominatorTreeLevel = 0;

    std::queue<BasicBlock*> queue;
    queue.push(entry);

    while (!queue.empty()) {
        BasicBlock* bb = queue.front();
        queue.pop();

        int level = dominatorInfo_[bb].dominatorTreeLevel;

        for (auto& b : blocks) {
            if (dominatorInfo_[b.get()].immediateDominator == bb) {
                dominatorInfo_[b.get()].dominatorTreeLevel = level + 1;
                queue.push(b.get());
            }
        }
    }
}

void CFGAnalysis::identifyLoops() {
    backEdges_.clear();

    for (auto& bb : function_->getBasicBlocks()) {
        for (auto* succ : bb->getSuccessors()) {
            if (dominates(succ, bb.get())) {
                backEdges_.insert({bb.get(), succ});
            }
        }
    }
}

bool CFGAnalysis::dominates(BasicBlock* a, BasicBlock* b) const {
    auto it = dominatorInfo_.find(b);
    if (it == dominatorInfo_.end()) return false;
    return it->second.dominators.find(a) != it->second.dominators.end();
}

bool CFGAnalysis::postDominates(BasicBlock* a, BasicBlock* b) const {
    auto it = postDominators_.find(b);
    if (it == postDominators_.end()) return false;
    return it->second.find(a) != it->second.end();
}

BasicBlock* CFGAnalysis::getImmediateDominator(BasicBlock* bb) const {
    auto it = dominatorInfo_.find(bb);
    if (it == dominatorInfo_.end()) return nullptr;
    return it->second.immediateDominator;
}

const std::set<BasicBlock*>& CFGAnalysis::getDominanceFrontier(BasicBlock* bb) const {
    static std::set<BasicBlock*> empty;
    auto it = dominatorInfo_.find(bb);
    if (it == dominatorInfo_.end()) return empty;
    return it->second.dominanceFrontier;
}

bool CFGAnalysis::isBackEdge(BasicBlock* from, BasicBlock* to) const {
    return backEdges_.find({from, to}) != backEdges_.end();
}

// LoopInfo Implementation
void LoopInfo::analyze() {
    identifyNaturalLoops();
    computeLoopDepths();
    for (auto& loop : loops_) {
        analyzeLoopProperties(loop.get());
    }
}

void LoopInfo::identifyNaturalLoops() {
    loops_.clear();
    blockToLoop_.clear();

    for (auto& bb : function_->getBasicBlocks()) {
        for (auto* succ : bb->getSuccessors()) {
            if (cfgAnalysis_->isBackEdge(bb.get(), succ)) {
                // Found a natural loop with header 'succ'
                auto loop = std::make_unique<Loop>();
                loop->header = succ;
                loop->blocks.insert(succ);
                loop->blocks.insert(bb.get());

                // Find all blocks in the loop
                std::stack<BasicBlock*> stack;
                stack.push(bb.get());

                while (!stack.empty()) {
                    BasicBlock* current = stack.top();
                    stack.pop();

                    for (auto* pred : current->getPredecessors()) {
                        if (loop->blocks.find(pred) == loop->blocks.end()) {
                            loop->blocks.insert(pred);
                            stack.push(pred);
                        }
                    }
                }

                // Map blocks to loop
                for (auto* block : loop->blocks) {
                    blockToLoop_[block] = loop.get();
                }

                loops_.push_back(std::move(loop));
            }
        }
    }
}

void LoopInfo::computeLoopDepths() {
    for (auto& loop : loops_) {
        loop->depth = 1;
        Loop* parent = loop->parentLoop;
        while (parent) {
            loop->depth++;
            parent = parent->parentLoop;
        }
    }
}

void LoopInfo::analyzeLoopProperties(Loop* loop) {
    // Check if loop is simple (single latch, single exit)
    int latchCount = 0;
    for (auto* block : loop->blocks) {
        for (auto* succ : block->getSuccessors()) {
            if (succ == loop->header) {
                latchCount++;
            }
            if (loop->blocks.find(succ) == loop->blocks.end()) {
                loop->exitBlocks.insert(succ);
            }
        }
    }

    loop->isSimple = (latchCount == 1 && loop->exitBlocks.size() == 1);
}

LoopInfo::Loop* LoopInfo::getLoopFor(BasicBlock* bb) const {
    auto it = blockToLoop_.find(bb);
    return (it != blockToLoop_.end()) ? it->second : nullptr;
}

bool LoopInfo::isLoopHeader(BasicBlock* bb) const {
    for (auto& loop : loops_) {
        if (loop->header == bb) return true;
    }
    return false;
}

int LoopInfo::getLoopDepth(BasicBlock* bb) const {
    Loop* loop = getLoopFor(bb);
    return loop ? loop->depth : 0;
}

// LiveVariableAnalysis Implementation
std::set<Value*> LiveVariableAnalysis::transferFunction(
    BasicBlock* bb, const std::set<Value*>& input) {

    std::set<Value*> result = input;

    // Remove definitions
    auto defs = getDefs(bb);
    for (auto* def : defs) {
        result.erase(def);
    }

    // Add uses
    auto uses = getUses(bb);
    result.insert(uses.begin(), uses.end());

    return result;
}

std::set<Value*> LiveVariableAnalysis::meet(
    const std::vector<std::set<Value*>>& sets) {

    std::set<Value*> result;
    for (const auto& s : sets) {
        result.insert(s.begin(), s.end());
    }
    return result;
}

std::set<Value*> LiveVariableAnalysis::getUses(BasicBlock* bb) const {
    std::set<Value*> uses;
    for (auto& inst : bb->getInstructions()) {
        for (auto* operand : inst->getOperands()) {
            uses.insert(operand);
        }
    }
    return uses;
}

std::set<Value*> LiveVariableAnalysis::getDefs(BasicBlock* bb) const {
    std::set<Value*> defs;
    for (auto& inst : bb->getInstructions()) {
        defs.insert(inst.get());
    }
    return defs;
}

bool LiveVariableAnalysis::isLiveAt(Value* value, Instruction* inst) const {
    BasicBlock* bb = inst->getParent();
    auto& liveOut = getOutSet(bb);
    return liveOut.find(value) != liveOut.end();
}

// ReachingDefinitionsAnalysis Implementation
std::set<Instruction*> ReachingDefinitionsAnalysis::transferFunction(
    BasicBlock* bb, const std::set<Instruction*>& input) {

    auto result = input;
    auto kill = getKill(bb);
    auto gen = getGen(bb);

    for (auto* k : kill) {
        result.erase(k);
    }

    result.insert(gen.begin(), gen.end());
    return result;
}

std::set<Instruction*> ReachingDefinitionsAnalysis::meet(
    const std::vector<std::set<Instruction*>>& sets) {

    std::set<Instruction*> result;
    for (const auto& s : sets) {
        result.insert(s.begin(), s.end());
    }
    return result;
}

std::set<Instruction*> ReachingDefinitionsAnalysis::getGen(BasicBlock* bb) const {
    std::set<Instruction*> gen;
    for (auto& inst : bb->getInstructions()) {
        gen.insert(inst.get());
    }
    return gen;
}

std::set<Instruction*> ReachingDefinitionsAnalysis::getKill(BasicBlock* bb) const {
    // Simplified: would need to track which definitions are killed
    return std::set<Instruction*>();
}

std::set<Instruction*> ReachingDefinitionsAnalysis::getReachingDefs(Instruction* inst) const {
    BasicBlock* bb = inst->getParent();
    return getInSet(bb);
}

bool ReachingDefinitionsAnalysis::reaches(Instruction* def, Instruction* use) const {
    auto defs = getReachingDefs(use);
    return defs.find(def) != defs.end();
}

// UseDefChain Implementation
void UseDefChain::build() {
    chains_.clear();

    for (auto& bb : function_->getBasicBlocks()) {
        for (auto& inst : bb->getInstructions()) {
            DefUseInfo info;
            info.definition = inst.get();
            chains_[inst.get()] = info;

            for (auto* operand : inst->getOperands()) {
                if (auto* defInst = dynamic_cast<Instruction*>(operand)) {
                    chains_[defInst].uses.insert(inst.get());
                }
            }
        }
    }
}

Instruction* UseDefChain::getDefinition(Value* value) const {
    auto it = chains_.find(value);
    return (it != chains_.end()) ? it->second.definition : nullptr;
}

const std::set<Instruction*>& UseDefChain::getUses(Value* value) const {
    static std::set<Instruction*> empty;
    auto it = chains_.find(value);
    return (it != chains_.end()) ? it->second.uses : empty;
}

bool UseDefChain::hasUses(Value* value) const {
    auto it = chains_.find(value);
    return (it != chains_.end()) && !it->second.uses.empty();
}

size_t UseDefChain::getUseCount(Value* value) const {
    auto it = chains_.find(value);
    return (it != chains_.end()) ? it->second.uses.size() : 0;
}

// MemoryDependencyAnalysis Implementation
void MemoryDependencyAnalysis::analyze() {
    dependencies_.clear();
    dependencyGraph_.clear();

    std::vector<Instruction*> memOps;

    for (auto& bb : function_->getBasicBlocks()) {
        for (auto& inst : bb->getInstructions()) {
            Opcode op = inst->getOpcode();
            if (op == Opcode::Load || op == Opcode::Store) {
                memOps.push_back(inst.get());
            }
        }
    }

    for (size_t i = 0; i < memOps.size(); i++) {
        for (size_t j = i + 1; j < memOps.size(); j++) {
            Instruction* inst1 = memOps[i];
            Instruction* inst2 = memOps[j];

            Value* ptr1 = inst1->getOperands()[0];
            Value* ptr2 = inst2->getOperands()[0];

            if (mayAlias(ptr1, ptr2)) {
                DependencyType type = DependencyType::None;

                if (inst1->getOpcode() == Opcode::Store &&
                    inst2->getOpcode() == Opcode::Load) {
                    type = DependencyType::RAW;
                } else if (inst1->getOpcode() == Opcode::Load &&
                           inst2->getOpcode() == Opcode::Store) {
                    type = DependencyType::WAR;
                } else if (inst1->getOpcode() == Opcode::Store &&
                           inst2->getOpcode() == Opcode::Store) {
                    type = DependencyType::WAW;
                }

                if (type != DependencyType::None) {
                    addDependency(inst1, inst2, type, true);
                }
            }
        }
    }
}

bool MemoryDependencyAnalysis::mayAlias(Value* ptr1, Value* ptr2) const {
    // Simplified alias analysis
    return ptr1 != ptr2;
}

void MemoryDependencyAnalysis::addDependency(
    Instruction* source, Instruction* target,
    DependencyType type, bool mayAlias) {

    Dependency dep;
    dep.source = source;
    dep.target = target;
    dep.type = type;
    dep.mayAlias = mayAlias;

    dependencies_.push_back(dep);
    dependencyGraph_[source].insert(target);
}

bool MemoryDependencyAnalysis::hasDependency(Instruction* from, Instruction* to) const {
    auto it = dependencyGraph_.find(from);
    if (it == dependencyGraph_.end()) return false;
    return it->second.find(to) != it->second.end();
}

MemoryDependencyAnalysis::DependencyType
MemoryDependencyAnalysis::getDependencyType(Instruction* from, Instruction* to) const {
    for (const auto& dep : dependencies_) {
        if (dep.source == from && dep.target == to) {
            return dep.type;
        }
    }
    return DependencyType::None;
}

bool MemoryDependencyAnalysis::canReorder(Instruction* a, Instruction* b) const {
    return !hasDependency(a, b) && !hasDependency(b, a);
}

// AliasAnalysis Implementation
AliasAnalysis::AliasResult AliasAnalysis::alias(Value* ptr1, Value* ptr2) {
    if (ptr1 == ptr2) return AliasResult::MustAlias;

    auto key = std::make_pair(ptr1, ptr2);
    auto it = aliasCache_.find(key);
    if (it != aliasCache_.end()) {
        return it->second;
    }

    AliasResult result = computeAlias(ptr1, ptr2);
    aliasCache_[key] = result;
    return result;
}

AliasAnalysis::AliasResult AliasAnalysis::computeAlias(Value* ptr1, Value* ptr2) {
    // Simplified alias analysis
    if (ptr1 == ptr2) return AliasResult::MustAlias;

    // Check if both are GEP instructions
    auto* inst1 = dynamic_cast<Instruction*>(ptr1);
    auto* inst2 = dynamic_cast<Instruction*>(ptr2);

    if (inst1 && inst2 &&
        inst1->getOpcode() == Opcode::GEP &&
        inst2->getOpcode() == Opcode::GEP) {
        return aliasGEP(inst1, inst2);
    }

    return AliasResult::MayAlias;
}

AliasAnalysis::AliasResult AliasAnalysis::aliasGEP(Instruction* gep1, Instruction* gep2) {
    // Simplified GEP alias analysis
    auto& ops1 = gep1->getOperands();
    auto& ops2 = gep2->getOperands();

    if (ops1.empty() || ops2.empty()) return AliasResult::MayAlias;

    if (ops1[0] != ops2[0]) {
        return AliasResult::NoAlias;
    }

    return AliasResult::MayAlias;
}

bool AliasAnalysis::mustAlias(Value* ptr1, Value* ptr2) {
    return alias(ptr1, ptr2) == AliasResult::MustAlias;
}

bool AliasAnalysis::mayAlias(Value* ptr1, Value* ptr2) {
    AliasResult result = alias(ptr1, ptr2);
    return result == AliasResult::MayAlias || result == AliasResult::MustAlias;
}

bool AliasAnalysis::noAlias(Value* ptr1, Value* ptr2) {
    return alias(ptr1, ptr2) == AliasResult::NoAlias;
}

} // namespace codegen
} // namespace hala
