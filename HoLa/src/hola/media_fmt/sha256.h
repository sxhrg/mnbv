#pragma once

#include "hola/core/types.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>

namespace hola::media_fmt {

// ALGO_REQUEST: Provide incremental SHA-256 and file digest utilities for media ingest verification.
class Sha256 {
public:
    Sha256() { reset(); }

    void reset() {
        state_ = {
            0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
            0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
        };
        buffer_.fill(0);
        digest_.fill(0);
        buffer_size_ = 0;
        bit_count_ = 0;
        finalized_ = false;
    }

    void update(const void* data, size_t size) {
        if (data == nullptr || size == 0) {
            return;
        }
        if (finalized_) {
            reset();
        }

        const auto* bytes = static_cast<const u8*>(data);
        bit_count_ += static_cast<u64>(size) * 8ull;

        size_t offset = 0;
        while (offset < size) {
            const size_t remaining = size - offset;
            const size_t to_copy = (remaining < (64 - buffer_size_)) ? remaining : (64 - buffer_size_);
            std::memcpy(buffer_.data() + buffer_size_, bytes + offset, to_copy);
            buffer_size_ += to_copy;
            offset += to_copy;

            if (buffer_size_ == 64) {
                transform(buffer_.data());
                buffer_size_ = 0;
            }
        }
    }

    void update(std::string_view text) {
        update(text.data(), text.size());
    }

    std::array<u8, 32> final_bytes() {
        finalize();
        return digest_;
    }

    std::string final_hex() {
        finalize();
        static constexpr char k_hex[] = "0123456789abcdef";

        std::string out;
        out.resize(64);
        for (size_t i = 0; i < digest_.size(); ++i) {
            out[i * 2] = k_hex[(digest_[i] >> 4) & 0x0F];
            out[i * 2 + 1] = k_hex[digest_[i] & 0x0F];
        }
        return out;
    }

    static std::string hash_hex(const void* data, size_t size) {
        Sha256 sha;
        sha.update(data, size);
        return sha.final_hex();
    }

private:
    static constexpr std::array<u32, 64> k_rounds_ = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
        0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
        0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
        0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
    };

    static inline u32 rotr(u32 value, u32 count) {
        return (value >> count) | (value << (32u - count));
    }

    static inline u32 ch(u32 x, u32 y, u32 z) {
        return (x & y) ^ (~x & z);
    }

    static inline u32 maj(u32 x, u32 y, u32 z) {
        return (x & y) ^ (x & z) ^ (y & z);
    }

    static inline u32 big_sigma0(u32 x) {
        return rotr(x, 2u) ^ rotr(x, 13u) ^ rotr(x, 22u);
    }

    static inline u32 big_sigma1(u32 x) {
        return rotr(x, 6u) ^ rotr(x, 11u) ^ rotr(x, 25u);
    }

    static inline u32 small_sigma0(u32 x) {
        return rotr(x, 7u) ^ rotr(x, 18u) ^ (x >> 3u);
    }

    static inline u32 small_sigma1(u32 x) {
        return rotr(x, 17u) ^ rotr(x, 19u) ^ (x >> 10u);
    }

    void finalize() {
        if (finalized_) {
            return;
        }

        buffer_[buffer_size_++] = 0x80u;
        if (buffer_size_ > 56) {
            while (buffer_size_ < 64) {
                buffer_[buffer_size_++] = 0;
            }
            transform(buffer_.data());
            buffer_size_ = 0;
        }

        while (buffer_size_ < 56) {
            buffer_[buffer_size_++] = 0;
        }

        for (int i = 7; i >= 0; --i) {
            buffer_[buffer_size_++] = static_cast<u8>((bit_count_ >> (i * 8)) & 0xFFu);
        }
        transform(buffer_.data());

        for (size_t i = 0; i < state_.size(); ++i) {
            digest_[i * 4] = static_cast<u8>((state_[i] >> 24) & 0xFFu);
            digest_[i * 4 + 1] = static_cast<u8>((state_[i] >> 16) & 0xFFu);
            digest_[i * 4 + 2] = static_cast<u8>((state_[i] >> 8) & 0xFFu);
            digest_[i * 4 + 3] = static_cast<u8>(state_[i] & 0xFFu);
        }

        finalized_ = true;
    }

    void transform(const u8* block) {
        std::array<u32, 64> schedule{};

        for (size_t i = 0; i < 16; ++i) {
            const size_t offset = i * 4;
            schedule[i] =
                (static_cast<u32>(block[offset]) << 24) |
                (static_cast<u32>(block[offset + 1]) << 16) |
                (static_cast<u32>(block[offset + 2]) << 8) |
                static_cast<u32>(block[offset + 3]);
        }

        for (size_t i = 16; i < 64; ++i) {
            schedule[i] = small_sigma1(schedule[i - 2]) +
                          schedule[i - 7] +
                          small_sigma0(schedule[i - 15]) +
                          schedule[i - 16];
        }

        u32 a = state_[0];
        u32 b = state_[1];
        u32 c = state_[2];
        u32 d = state_[3];
        u32 e = state_[4];
        u32 f = state_[5];
        u32 g = state_[6];
        u32 h = state_[7];

        for (size_t i = 0; i < 64; ++i) {
            const u32 t1 = h + big_sigma1(e) + ch(e, f, g) + k_rounds_[i] + schedule[i];
            const u32 t2 = big_sigma0(a) + maj(a, b, c);

            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }

        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    std::array<u32, 8> state_{};
    std::array<u8, 64> buffer_{};
    std::array<u8, 32> digest_{};
    size_t buffer_size_ = 0;
    u64 bit_count_ = 0;
    bool finalized_ = false;
};

} // namespace hola::media_fmt
