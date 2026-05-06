#ifndef HALA_CODEGEN_JIT_HPP
#define HALA_CODEGEN_JIT_HPP

#include "ir.hpp"
#include "codegen.hpp"
#include <unordered_map>
#include <memory>
#include <functional>

namespace hala {
namespace codegen {

// JIT Compiler
class JITCompiler {
public:
    struct CompileOptions {
        int optimizationLevel = 2;
        bool enableInlining = true;
        bool enableVectorization = true;
        bool enableFastMath = false;
        std::string targetArch = "native";
    };

private:
    std::unordered_map<std::string, void*> compiledFunctions_;
    std::unordered_map<std::string, std::string> codeCache_;
    CompileOptions options_;

public:
    explicit JITCompiler(const CompileOptions& options = CompileOptions())
        : options_(options) {}

    void* compile(Function* func);
    void* getCompiledFunction(const std::string& name);
    bool isCached(const std::string& name) const;
    void clearCache();

    void setOptimizationLevel(int level) { options_.optimizationLevel = level; }
    int getOptimizationLevel() const { return options_.optimizationLevel; }

private:
    std::string generateCode(Function* func);
    void* compileToNative(const std::string& code);
};

// Code Cache Manager
class CodeCache {
    struct CacheEntry {
        std::string code;
        void* nativeCode;
        size_t hitCount;
        size_t size;
        double compileTime;
    };

    std::unordered_map<std::string, CacheEntry> cache_;
    size_t maxCacheSize_;
    size_t currentSize_;

public:
    explicit CodeCache(size_t maxSize = 100 * 1024 * 1024)
        : maxCacheSize_(maxSize), currentSize_(0) {}

    void insert(const std::string& key, const std::string& code, void* nativeCode, size_t size);
    void* lookup(const std::string& key);
    bool contains(const std::string& key) const;
    void evict();
    void clear();

    size_t getSize() const { return currentSize_; }
    size_t getMaxSize() const { return maxCacheSize_; }
    double getHitRate() const;
};

// Hot Spot Optimizer
class HotSpotOptimizer {
    struct FunctionProfile {
        std::string name;
        size_t callCount;
        double totalTime;
        double avgTime;
        bool isHot;
    };

    std::unordered_map<std::string, FunctionProfile> profiles_;
    size_t hotThreshold_;
    JITCompiler* compiler_;

public:
    HotSpotOptimizer(JITCompiler* compiler, size_t threshold = 1000)
        : compiler_(compiler), hotThreshold_(threshold) {}

    void recordCall(const std::string& funcName, double executionTime);
    void optimize();
    bool isHotSpot(const std::string& funcName) const;
    std::vector<std::string> getHotSpots() const;

private:
    void recompileWithHigherOptimization(const std::string& funcName);
};

// Inline Optimizer
class InlineOptimizer {
    size_t inlineThreshold_;
    std::unordered_map<std::string, size_t> functionSizes_;

public:
    explicit InlineOptimizer(size_t threshold = 100)
        : inlineThreshold_(threshold) {}

    bool shouldInline(Function* func);
    void inlineFunction(Function* caller, Instruction* callSite, Function* callee);
    void updateFunctionSize(const std::string& name, size_t size);

private:
    size_t estimateFunctionSize(Function* func);
};

// Runtime Profiler
class RuntimeProfiler {
public:
    struct ProfileData {
        size_t executionCount;
        double totalTime;
        double minTime;
        double maxTime;
        std::vector<double> samples;
    };

private:
    std::unordered_map<std::string, ProfileData> profiles_;
    bool enabled_;

public:
    RuntimeProfiler() : enabled_(true) {}

    void startProfiling(const std::string& name);
    void stopProfiling(const std::string& name, double time);
    ProfileData getProfile(const std::string& name) const;
    void reset();
    void enable() { enabled_ = true; }
    void disable() { enabled_ = false; }
    bool isEnabled() const { return enabled_; }
};

} // namespace codegen
} // namespace hala

#endif // HALA_CODEGEN_JIT_HPP
