#pragma once

#include "hola/simd/cpu_info.h"
#include "hola/core/types.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace hola::simd {

// Instruction set levels (ordered by capability)
enum class IsaLevel : u8 {
    Scalar = 0,
    SSE2   = 1,
    SSE41  = 2,
    AVX2   = 3,
    AVX512 = 4,
};

const char* isa_name(IsaLevel level);

// Get the best ISA level supported by current CPU
IsaLevel best_available();

// Dispatch table: maps ISA levels to function implementations
template <typename Func>
class DispatchTable {
public:
    void register_impl(IsaLevel level, Func func) {
        impls_.push_back({level, std::move(func)});
    }

    // Get the best available implementation
    Func resolve() const {
        IsaLevel best = best_available();
        Func result = nullptr;
        IsaLevel best_match = IsaLevel::Scalar;
        for (auto& [level, func] : impls_) {
            if (level <= best && level >= best_match) {
                best_match = level;
                result = func;
            }
        }
        return result;
    }

private:
    std::vector<std::pair<IsaLevel, Func>> impls_;
};

// Convenience: dispatch a void(f32*, i32) function
using ProcessFunc = void(*)(f32* data, i32 count);

// Pre-built dispatch for common operations
ProcessFunc get_fill_zero(IsaLevel level = best_available());
ProcessFunc get_abs_f32(IsaLevel level = best_available());
ProcessFunc get_clamp_01(IsaLevel level = best_available());

} // namespace hola::simd
