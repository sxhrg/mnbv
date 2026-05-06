// tests/test_audio_buffer2.cpp - AudioBuffer 单元测试
#include "test_framework.h"
#include "hola/core/audio_buffer.h"
#include <cmath>

using namespace hola;
using namespace hola::audio;

// ---------------------------------------------------------------------------
// AudioBuffer::create
// ---------------------------------------------------------------------------

TEST(AudioBuffer_Create_Valid) {
    auto result = AudioBuffer::create(48000, 2, 1024);
    ASSERT_TRUE(result.ok());
    auto& buf = result.value();
    ASSERT_EQ(buf.sample_rate, 48000);
    ASSERT_EQ(buf.channels, 2);
    ASSERT_EQ(buf.frame_count, 1024);
    ASSERT_TRUE(buf.is_valid());
    ASSERT_EQ(buf.format, SampleFormat::F32);
    return true;
}

TEST(AudioBuffer_Create_InvalidSampleRate) {
    auto result = AudioBuffer::create(0, 2, 1024);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(AudioBuffer_Create_InvalidChannels) {
    auto result = AudioBuffer::create(44100, 0, 512);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(AudioBuffer_Create_InvalidFrames) {
    auto result = AudioBuffer::create(44100, 1, -1);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ---------------------------------------------------------------------------
// sample 访问
// ---------------------------------------------------------------------------

TEST(AudioBuffer_Sample_ReadWrite) {
    AudioBuffer buf(44100, 2, 4);
    buf.sample(0, 0) = 1.0f;
    buf.sample(0, 1) = 2.0f;
    buf.sample(1, 0) = 3.0f;
    buf.sample(1, 1) = 4.0f;
    ASSERT_NEAR(buf.sample(0, 0), 1.0f, 1e-6f);
    ASSERT_NEAR(buf.sample(0, 1), 2.0f, 1e-6f);
    ASSERT_NEAR(buf.sample(1, 0), 3.0f, 1e-6f);
    ASSERT_NEAR(buf.sample(1, 1), 4.0f, 1e-6f);
    return true;
}

TEST(AudioBuffer_Sample_Interleaved) {
    // 验证交错存储：data[frame*channels + channel]
    AudioBuffer buf(48000, 2, 3);
    buf.sample(0, 0) = 10.0f;
    buf.sample(0, 1) = 11.0f;
    buf.sample(1, 0) = 20.0f;
    buf.sample(1, 1) = 21.0f;
    buf.sample(2, 0) = 30.0f;
    buf.sample(2, 1) = 31.0f;
    // 直接检查 data 数组
    ASSERT_NEAR(buf.data[0], 10.0f, 1e-6f);
    ASSERT_NEAR(buf.data[1], 11.0f, 1e-6f);
    ASSERT_NEAR(buf.data[2], 20.0f, 1e-6f);
    ASSERT_NEAR(buf.data[3], 21.0f, 1e-6f);
    ASSERT_NEAR(buf.data[4], 30.0f, 1e-6f);
    ASSERT_NEAR(buf.data[5], 31.0f, 1e-6f);
    return true;
}

// ---------------------------------------------------------------------------
// fill / fill_silence
// ---------------------------------------------------------------------------

TEST(AudioBuffer_Fill) {
    AudioBuffer buf(48000, 1, 100);
    buf.fill(0.5f);
    for (i32 i = 0; i < buf.frame_count; ++i) {
        ASSERT_NEAR(buf.sample(i, 0), 0.5f, 1e-6f);
    }
    return true;
}

TEST(AudioBuffer_FillSilence) {
    AudioBuffer buf(48000, 2, 64);
    buf.fill(1.0f);
    buf.fill_silence();
    for (auto& s : buf.data) {
        ASSERT_NEAR(s, 0.0f, 1e-6f);
    }
    return true;
}

// ---------------------------------------------------------------------------
// mix_from
// ---------------------------------------------------------------------------

TEST(AudioBuffer_MixFrom_Basic) {
    AudioBuffer a(48000, 1, 4);
    AudioBuffer b(48000, 1, 4);
    a.fill(1.0f);
    b.fill(0.5f);
    auto st = a.mix_from(b, 1.0f);
    ASSERT_TRUE(st.ok());
    for (i32 i = 0; i < 4; ++i) {
        ASSERT_NEAR(a.sample(i, 0), 1.5f, 1e-6f);
    }
    return true;
}

TEST(AudioBuffer_MixFrom_WithGain) {
    AudioBuffer a(48000, 1, 4);
    AudioBuffer b(48000, 1, 4);
    a.fill(0.0f);
    b.fill(1.0f);
    auto st = a.mix_from(b, 0.25f);
    ASSERT_TRUE(st.ok());
    for (i32 i = 0; i < 4; ++i) {
        ASSERT_NEAR(a.sample(i, 0), 0.25f, 1e-6f);
    }
    return true;
}

TEST(AudioBuffer_MixFrom_Mismatch) {
    AudioBuffer a(48000, 2, 4);
    AudioBuffer b(44100, 2, 4);
    auto st = a.mix_from(b);
    ASSERT_TRUE(!st.ok());
    return true;
}

// ---------------------------------------------------------------------------
// copy_from
// ---------------------------------------------------------------------------

TEST(AudioBuffer_CopyFrom) {
    AudioBuffer a(48000, 2, 8);
    AudioBuffer b(48000, 2, 8);
    b.fill(0.75f);
    auto st = a.copy_from(b);
    ASSERT_TRUE(st.ok());
    for (auto& s : a.data) {
        ASSERT_NEAR(s, 0.75f, 1e-6f);
    }
    return true;
}

TEST(AudioBuffer_CopyFrom_Mismatch) {
    AudioBuffer a(48000, 1, 8);
    AudioBuffer b(48000, 2, 8);
    auto st = a.copy_from(b);
    ASSERT_TRUE(!st.ok());
    return true;
}

// ---------------------------------------------------------------------------
// duration / total_samples / is_valid
// ---------------------------------------------------------------------------

TEST(AudioBuffer_Duration) {
    AudioBuffer buf(48000, 2, 48000);
    ASSERT_NEAR(buf.duration_seconds(), 1.0, 1e-9);
    return true;
}

TEST(AudioBuffer_TotalSamples) {
    AudioBuffer buf(44100, 2, 100);
    ASSERT_EQ(buf.total_samples(), 200);
    return true;
}

TEST(AudioBuffer_IsValid) {
    AudioBuffer buf(48000, 2, 512);
    ASSERT_TRUE(buf.is_valid());
    AudioBuffer empty;
    ASSERT_TRUE(!empty.is_valid());
    return true;
}

// ---------------------------------------------------------------------------
// generate_sine
// ---------------------------------------------------------------------------

TEST(GenerateSine_440Hz) {
    AudioBuffer buf(48000, 1, 48000);
    generate_sine(buf, 440.0f, 1.0f, 0.0f);
    // 第一个采样应接近 sin(0) = 0
    ASSERT_NEAR(buf.sample(0, 0), 0.0f, 1e-4f);
    // 在 1/4 周期处应接近 1.0（T = 48000/440 ≈ 109.09 采样）
    i32 quarter = static_cast<i32>(48000.0 / 440.0 / 4.0);
    ASSERT_TRUE(buf.sample(quarter, 0) > 0.9f);
    // 验证幅度不超过 1.0
    for (i32 i = 0; i < buf.frame_count; ++i) {
        ASSERT_TRUE(std::abs(buf.sample(i, 0)) <= 1.001f);
    }
    return true;
}

TEST(GenerateSine_Stereo) {
    AudioBuffer buf(48000, 2, 1024);
    generate_sine(buf, 1000.0f, 0.5f);
    // 两个声道应相同
    for (i32 i = 0; i < buf.frame_count; ++i) {
        ASSERT_NEAR(buf.sample(i, 0), buf.sample(i, 1), 1e-6f);
    }
    return true;
}

// ---------------------------------------------------------------------------
// generate_white_noise
// ---------------------------------------------------------------------------

TEST(GenerateWhiteNoise_NonZero) {
    AudioBuffer buf(48000, 1, 4096);
    generate_white_noise(buf, 1.0f, 42);
    // 噪声不应全为零
    bool has_nonzero = false;
    for (i32 i = 0; i < buf.frame_count; ++i) {
        if (std::abs(buf.sample(i, 0)) > 1e-6f) {
            has_nonzero = true;
            break;
        }
    }
    ASSERT_TRUE(has_nonzero);
    return true;
}

TEST(GenerateWhiteNoise_Amplitude) {
    AudioBuffer buf(48000, 1, 8192);
    generate_white_noise(buf, 0.5f, 123);
    // 所有采样应在 [-0.5, 0.5] 范围内（大致）
    for (i32 i = 0; i < buf.frame_count; ++i) {
        ASSERT_TRUE(std::abs(buf.sample(i, 0)) <= 0.501f);
    }
    return true;
}

TEST(GenerateWhiteNoise_DifferentSeeds) {
    AudioBuffer a(48000, 1, 256);
    AudioBuffer b(48000, 1, 256);
    generate_white_noise(a, 1.0f, 111);
    generate_white_noise(b, 1.0f, 222);
    // 不同种子应产生不同序列
    bool differ = false;
    for (i32 i = 0; i < 256; ++i) {
        if (std::abs(a.sample(i, 0) - b.sample(i, 0)) > 1e-6f) {
            differ = true;
            break;
        }
    }
    ASSERT_TRUE(differ);
    return true;
}
