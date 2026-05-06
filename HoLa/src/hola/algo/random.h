#pragma once

#include "hola/algo/types.h"

namespace hola::algo {

class RandomEngine {
public:
    explicit RandomEngine(u64 seed = 42u);

    void seed_engine(u64 seed);
    u64 seed_value() const { return seed_; }

    u64 next_u64();
    f64 uniform01();
    f64 uniform_f64(f64 min = 0.0, f64 max = 1.0);
    i32 uniform_i32(i32 min, i32 max_exclusive);
    bool bernoulli(f64 probability);
    f64 normal_f64(f64 mean = 0.0, f64 stddev = 1.0);

private:
    u64 state_ = 0;
    u64 seed_ = 42u;
    bool has_spare_normal_ = false;
    f64 spare_normal_ = 0.0;
};

} // namespace hola::algo
