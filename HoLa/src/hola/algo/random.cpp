#include "hola/algo/random.h"

#include <cmath>
#include <limits>

namespace hola::algo {

namespace {

constexpr u64 kGoldenGamma = 0x9E3779B97F4A7C15ull;
constexpr f64 kTwoPi = 6.28318530717958647692;

u64 splitmix64(u64& state) {
    state += kGoldenGamma;
    u64 z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

} // namespace

RandomEngine::RandomEngine(u64 seed) {
    seed_engine(seed);
}

void RandomEngine::seed_engine(u64 seed) {
    seed_ = seed;
    state_ = seed;
    has_spare_normal_ = false;
    spare_normal_ = 0.0;
}

u64 RandomEngine::next_u64() {
    return splitmix64(state_);
}

f64 RandomEngine::uniform01() {
    constexpr f64 kInv53 = 1.0 / 9007199254740992.0;
    return static_cast<f64>(next_u64() >> 11) * kInv53;
}

f64 RandomEngine::uniform_f64(f64 min, f64 max) {
    if (max < min) {
        f64 tmp = min;
        min = max;
        max = tmp;
    }
    if (std::abs(max - min) < std::numeric_limits<f64>::epsilon()) {
        return min;
    }
    return min + (max - min) * uniform01();
}

i32 RandomEngine::uniform_i32(i32 min, i32 max_exclusive) {
    if (max_exclusive <= min) {
        return min;
    }
    u64 range = static_cast<u64>(max_exclusive - min);
    return min + static_cast<i32>(next_u64() % range);
}

bool RandomEngine::bernoulli(f64 probability) {
    if (probability <= 0.0) {
        return false;
    }
    if (probability >= 1.0) {
        return true;
    }
    return uniform01() < probability;
}

f64 RandomEngine::normal_f64(f64 mean, f64 stddev) {
    if (stddev <= 0.0) {
        return mean;
    }

    if (has_spare_normal_) {
        has_spare_normal_ = false;
        return mean + spare_normal_ * stddev;
    }

    f64 u1 = uniform01();
    while (u1 <= std::numeric_limits<f64>::min()) {
        u1 = uniform01();
    }
    f64 u2 = uniform01();

    f64 mag = std::sqrt(-2.0 * std::log(u1));
    f64 z0 = mag * std::cos(kTwoPi * u2);
    spare_normal_ = mag * std::sin(kTwoPi * u2);
    has_spare_normal_ = true;
    return mean + z0 * stddev;
}

} // namespace hola::algo
