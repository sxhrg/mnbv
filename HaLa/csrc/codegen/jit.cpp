#include "jit.hpp"
#include <chrono>
#include <algorithm>
#include <cstring>

namespace hala {
namespace codegen {

// JITCompiler
void* JITCompiler::compile(Function* func) {
    std::string funcName = func->getName();

    if (isCached(funcName)) {
        return getCompiledFunction(funcName);
    }

    std::string code = generateCode(func);
    codeCache_[funcName] = code;

    void* nativeCode = compileToNative(code);
    compiledFunctions_[funcName] = nativeCode;

    return nativeCode;
}

void* JITCompiler::getCompiledFunction(const std::string& name) {
    auto it = compiledFunctions_.find(name);
    return it != compiledFunctions_.end() ? it->second : nullptr;
}

bool JITCompiler::isCached(const std::string& name) const {
    return compiledFunctions_.find(name) != compiledFunctions_.end();
}

void JITCompiler::clearCache() {
    compiledFunctions_.clear();
    codeCache_.clear();
}

std::string JITCompiler::generateCode(Function* func) {
    Module tempModule("temp");
    CppCodeGenerator generator(&tempModule);
    return generator.getOutput();
}

void* JITCompiler::compileToNative(const std::string& code) {
    return nullptr;
}

// CodeCache
void CodeCache::insert(const std::string& key, const std::string& code,
                       void* nativeCode, size_t size) {
    while (currentSize_ + size > maxCacheSize_) {
        evict();
    }

    CacheEntry entry;
    entry.code = code;
    entry.nativeCode = nativeCode;
    entry.hitCount = 0;
    entry.size = size;
    entry.compileTime = 0.0;

    cache_[key] = entry;
    currentSize_ += size;
}

void* CodeCache::lookup(const std::string& key) {
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        it->second.hitCount++;
        return it->second.nativeCode;
    }
    return nullptr;
}

bool CodeCache::contains(const std::string& key) const {
    return cache_.find(key) != cache_.end();
}

void CodeCache::evict() {
    if (cache_.empty()) return;

    auto minIt = std::min_element(cache_.begin(), cache_.end(),
        [](const auto& a, const auto& b) {
            return a.second.hitCount < b.second.hitCount;
        });

    currentSize_ -= minIt->second.size;
    cache_.erase(minIt);
}

void CodeCache::clear() {
    cache_.clear();
    currentSize_ = 0;
}

double CodeCache::getHitRate() const {
    if (cache_.empty()) return 0.0;

    size_t totalHits = 0;
    size_t totalAccesses = 0;

    for (const auto& entry : cache_) {
        totalHits += entry.second.hitCount;
        totalAccesses += entry.second.hitCount + 1;
    }

    return totalAccesses > 0 ? static_cast<double>(totalHits) / totalAccesses : 0.0;
}

// HotSpotOptimizer
void HotSpotOptimizer::recordCall(const std::string& funcName, double executionTime) {
    auto& profile = profiles_[funcName];
    profile.name = funcName;
    profile.callCount++;
    profile.totalTime += executionTime;
    profile.avgTime = profile.totalTime / profile.callCount;

    if (profile.callCount >= hotThreshold_ && !profile.isHot) {
        profile.isHot = true;
        recompileWithHigherOptimization(funcName);
    }
}

void HotSpotOptimizer::optimize() {
    for (auto& entry : profiles_) {
        if (entry.second.isHot) {
            recompileWithHigherOptimization(entry.first);
        }
    }
}

bool HotSpotOptimizer::isHotSpot(const std::string& funcName) const {
    auto it = profiles_.find(funcName);
    return it != profiles_.end() && it->second.isHot;
}

std::vector<std::string> HotSpotOptimizer::getHotSpots() const {
    std::vector<std::string> hotSpots;
    for (const auto& entry : profiles_) {
        if (entry.second.isHot) {
            hotSpots.push_back(entry.first);
        }
    }
    return hotSpots;
}

void HotSpotOptimizer::recompileWithHigherOptimization(const std::string& funcName) {
    if (compiler_) {
        compiler_->setOptimizationLevel(3);
    }
}

// InlineOptimizer
bool InlineOptimizer::shouldInline(Function* func) {
    size_t size = estimateFunctionSize(func);
    return size <= inlineThreshold_;
}

void InlineOptimizer::inlineFunction(Function* caller, Instruction* callSite, Function* callee) {
}

void InlineOptimizer::updateFunctionSize(const std::string& name, size_t size) {
    functionSizes_[name] = size;
}

size_t InlineOptimizer::estimateFunctionSize(Function* func) {
    size_t size = 0;
    for (const auto& bb : func->getBasicBlocks()) {
        size += bb->getInstructions().size();
    }
    return size;
}

// RuntimeProfiler
void RuntimeProfiler::startProfiling(const std::string& name) {
    if (!enabled_) return;

    auto& profile = profiles_[name];
    profile.executionCount++;
}

void RuntimeProfiler::stopProfiling(const std::string& name, double time) {
    if (!enabled_) return;

    auto& profile = profiles_[name];
    profile.totalTime += time;
    profile.samples.push_back(time);

    if (profile.samples.size() == 1) {
        profile.minTime = time;
        profile.maxTime = time;
    } else {
        profile.minTime = std::min(profile.minTime, time);
        profile.maxTime = std::max(profile.maxTime, time);
    }
}

RuntimeProfiler::ProfileData RuntimeProfiler::getProfile(const std::string& name) const {
    auto it = profiles_.find(name);
    if (it != profiles_.end()) {
        return it->second;
    }
    return ProfileData{};
}

void RuntimeProfiler::reset() {
    profiles_.clear();
}

} // namespace codegen
} // namespace hala
