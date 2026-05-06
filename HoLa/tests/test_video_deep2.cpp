// tests/test_video_deep2.cpp - FrameCache, EffectChain, TimelineRenderer tests
#include "test_framework.h"
#include "hola/video/frame_cache.h"
#include "hola/video/effect_chain.h"
#include "hola/video/timeline_renderer.h"
#include "hola/video/frame.h"
#include "hola/img/image.h"
#include "hola/core/rational.h"
#include "hola/effects/effect_impl.h"
#include "hola/timeline/sequence.h"
#include <memory>
#include <string>

using namespace hola;
using namespace hola::video;

// ---- Helpers ----

static std::shared_ptr<img::Image> make_solid_img(i32 w, i32 h, u8 r, u8 g, u8 b, u8 a = 255) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    img->fill(static_cast<f32>(r) / 255.0f,
              static_cast<f32>(g) / 255.0f,
              static_cast<f32>(b) / 255.0f,
              static_cast<f32>(a) / 255.0f);
    return img;
}

static std::shared_ptr<Frame> make_test_frame(i64 num, i32 w = 64, i32 h = 64) {
    auto img = make_solid_img(w, h, 128, 128, 128);
    if (!img) return nullptr;
    auto frame = Frame::create(img, num, Rational(1, 24));
    if (frame) {
        frame->set_pts(Rational::from_frame(num, Rational(1, 24)));
        frame->set_duration(Rational(1, 24));
    }
    return frame;
}

// ======== FrameCache Tests ========

TEST(VideoDeep2_FrameCache_PutGet) {
    FrameCache cache(10);
    auto f0 = make_test_frame(0);
    ASSERT_TRUE(f0 != nullptr);

    Rational t0(0, 1);
    cache.put(t0, f0);

    auto got = cache.get(t0);
    ASSERT_TRUE(got != nullptr);
    ASSERT_EQ(got->frame_number(), 0);
    return true;
}

TEST(VideoDeep2_FrameCache_Has) {
    FrameCache cache(10);
    Rational t0(0, 1);
    Rational t1(1, 24);

    ASSERT_TRUE(!cache.has(t0));

    cache.put(t0, make_test_frame(0));
    ASSERT_TRUE(cache.has(t0));
    ASSERT_TRUE(!cache.has(t1));
    return true;
}

TEST(VideoDeep2_FrameCache_GetMissReturnsNull) {
    FrameCache cache(10);
    Rational t0(0, 1);
    auto got = cache.get(t0);
    ASSERT_TRUE(got == nullptr);
    return true;
}

TEST(VideoDeep2_FrameCache_Invalidate) {
    FrameCache cache(10);
    Rational t0(0, 1);
    Rational t1(1, 24);

    cache.put(t0, make_test_frame(0));
    cache.put(t1, make_test_frame(1));
    ASSERT_EQ(cache.cached_count(), 2);

    cache.invalidate(t0);
    ASSERT_TRUE(!cache.has(t0));
    ASSERT_TRUE(cache.has(t1));
    ASSERT_EQ(cache.cached_count(), 1);
    return true;
}

TEST(VideoDeep2_FrameCache_InvalidateRange) {
    FrameCache cache(100);

    // Insert frames at times 0/24, 1/24, 2/24, 3/24, 4/24
    for (i64 i = 0; i < 5; ++i) {
        Rational t(i, 24);
        cache.put(t, make_test_frame(i));
    }
    ASSERT_EQ(cache.cached_count(), 5);

    // Invalidate range [1/24, 3/24]
    cache.invalidate_range(Rational(1, 24), Rational(3, 24));

    ASSERT_TRUE(cache.has(Rational(0, 24)));
    ASSERT_TRUE(!cache.has(Rational(1, 24)));
    ASSERT_TRUE(!cache.has(Rational(2, 24)));
    ASSERT_TRUE(!cache.has(Rational(3, 24)));
    ASSERT_TRUE(cache.has(Rational(4, 24)));
    ASSERT_EQ(cache.cached_count(), 2);
    return true;
}

TEST(VideoDeep2_FrameCache_Clear) {
    FrameCache cache(100);
    for (i64 i = 0; i < 10; ++i) {
        cache.put(Rational(i, 24), make_test_frame(i));
    }
    ASSERT_EQ(cache.cached_count(), 10);

    cache.clear();
    ASSERT_EQ(cache.cached_count(), 0);
    return true;
}

TEST(VideoDeep2_FrameCache_EvictionMaxFrames) {
    FrameCache cache(5, 1024 * 1024 * 1024); // max 5 frames, large memory limit

    for (i64 i = 0; i < 10; ++i) {
        cache.put(Rational(i, 24), make_test_frame(i));
    }

    // Should have at most 5 frames
    ASSERT_TRUE(cache.cached_count() <= 5);
    return true;
}

TEST(VideoDeep2_FrameCache_HitRate) {
    FrameCache cache(10);
    Rational t0(0, 1);
    Rational t1(1, 24);

    cache.put(t0, make_test_frame(0));

    // 1 hit
    cache.get(t0);
    // 1 miss
    cache.get(t1);

    ASSERT_NEAR(cache.hit_rate(), 0.5f, 0.01f);
    ASSERT_EQ(cache.hits(), 1);
    ASSERT_EQ(cache.misses(), 1);
    return true;
}

TEST(VideoDeep2_FrameCache_MemoryTracking) {
    FrameCache cache(100);
    ASSERT_EQ(cache.memory_used(), 0);

    auto f = make_test_frame(0, 64, 64);
    ASSERT_TRUE(f != nullptr);
    cache.put(Rational(0, 1), f);

    // Memory should be > 0 after inserting a frame
    ASSERT_TRUE(cache.memory_used() > 0);

    cache.clear();
    ASSERT_EQ(cache.memory_used(), 0);
    return true;
}

// ======== EffectChain Tests ========

TEST(VideoDeep2_EffectChain_AddEffects) {
    EffectChain chain;
    ASSERT_EQ(chain.effect_count(), 0);

    auto blur = std::make_shared<GaussianBlurEffect>();
    chain.add_effect(blur);
    ASSERT_EQ(chain.effect_count(), 1);

    auto invert = std::make_shared<InvertEffect>();
    chain.add_effect(invert);
    ASSERT_EQ(chain.effect_count(), 2);
    return true;
}

TEST(VideoDeep2_EffectChain_ProcessOutputSameSize) {
    EffectChain chain;
    auto invert = std::make_shared<InvertEffect>();
    chain.add_effect(invert);

    auto img = make_solid_img(32, 32, 100, 100, 100);
    ASSERT_TRUE(img != nullptr);

    auto result = chain.process_image(*img);
    ASSERT_TRUE(result.ok());
    auto out = result.value();
    ASSERT_EQ(out->width(), 32);
    ASSERT_EQ(out->height(), 32);
    return true;
}

TEST(VideoDeep2_EffectChain_ProcessFrame) {
    EffectChain chain;
    auto invert = std::make_shared<InvertEffect>();
    chain.add_effect(invert);

    auto frame = make_test_frame(0, 32, 32);
    ASSERT_TRUE(frame != nullptr);

    auto result = chain.process(*frame);
    ASSERT_TRUE(result.ok());
    auto out = result.value();
    ASSERT_TRUE(out != nullptr);
    ASSERT_TRUE(out->image() != nullptr);
    ASSERT_EQ(out->image()->width(), 32);
    ASSERT_EQ(out->image()->height(), 32);
    ASSERT_EQ(out->frame_number(), frame->frame_number());
    return true;
}

TEST(VideoDeep2_EffectChain_OrderMatters) {
    // Apply invert twice: should return to original
    auto img = make_solid_img(16, 16, 100, 50, 200);
    ASSERT_TRUE(img != nullptr);

    EffectChain chain_single;
    chain_single.add_effect(std::make_shared<InvertEffect>());
    auto r1 = chain_single.process_image(*img);
    ASSERT_TRUE(r1.ok());

    EffectChain chain_double;
    chain_double.add_effect(std::make_shared<InvertEffect>());
    chain_double.add_effect(std::make_shared<InvertEffect>());
    auto r2 = chain_double.process_image(*img);
    ASSERT_TRUE(r2.ok());

    // Double invert should be close to original
    const u8* orig = img->row(0);
    const u8* doubled = r2.value()->row(0);
    ASSERT_NEAR(static_cast<f32>(orig[0]), static_cast<f32>(doubled[0]), 3.0f);
    ASSERT_NEAR(static_cast<f32>(orig[1]), static_cast<f32>(doubled[1]), 3.0f);
    ASSERT_NEAR(static_cast<f32>(orig[2]), static_cast<f32>(doubled[2]), 3.0f);

    // Single invert should differ from original
    const u8* single = r1.value()->row(0);
    ASSERT_TRUE(std::abs(static_cast<i32>(orig[0]) - static_cast<i32>(single[0])) > 10);
    return true;
}

TEST(VideoDeep2_EffectChain_DisabledEffectSkipped) {
    auto img = make_solid_img(16, 16, 100, 100, 100);
    ASSERT_TRUE(img != nullptr);

    EffectChain chain;
    chain.add_effect(std::make_shared<InvertEffect>());
    chain.set_effect_enabled(0, false);

    auto result = chain.process_image(*img);
    ASSERT_TRUE(result.ok());

    // Disabled effect should be skipped, output ~= input
    const u8* orig = img->row(0);
    const u8* out = result.value()->row(0);
    ASSERT_NEAR(static_cast<f32>(orig[0]), static_cast<f32>(out[0]), 2.0f);
    ASSERT_NEAR(static_cast<f32>(orig[1]), static_cast<f32>(out[1]), 2.0f);
    return true;
}

TEST(VideoDeep2_EffectChain_MixZeroIsBypass) {
    auto img = make_solid_img(16, 16, 100, 100, 100);
    ASSERT_TRUE(img != nullptr);

    EffectChain chain;
    chain.add_effect(std::make_shared<InvertEffect>(), 0.0f);

    auto result = chain.process_image(*img);
    ASSERT_TRUE(result.ok());

    // mix=0 means full bypass, output ~= input
    const u8* orig = img->row(0);
    const u8* out = result.value()->row(0);
    ASSERT_NEAR(static_cast<f32>(orig[0]), static_cast<f32>(out[0]), 2.0f);
    ASSERT_NEAR(static_cast<f32>(orig[1]), static_cast<f32>(out[1]), 2.0f);
    return true;
}

TEST(VideoDeep2_EffectChain_RemoveEffect) {
    EffectChain chain;
    chain.add_effect(std::make_shared<InvertEffect>());
    chain.add_effect(std::make_shared<GaussianBlurEffect>());
    ASSERT_EQ(chain.effect_count(), 2);

    chain.remove_effect(0);
    ASSERT_EQ(chain.effect_count(), 1);
    // Remaining should be the blur
    ASSERT_TRUE(chain.effect_at(0) != nullptr);
    ASSERT_EQ(chain.effect_at(0)->processor->type_id(), "filter.blur.gaussian");
    return true;
}

TEST(VideoDeep2_EffectChain_MoveEffect) {
    EffectChain chain;
    chain.add_effect(std::make_shared<InvertEffect>());
    chain.add_effect(std::make_shared<GaussianBlurEffect>());

    // Move blur from index 1 to index 0
    chain.move_effect(1, 0);
    ASSERT_EQ(chain.effect_at(0)->processor->type_id(), "filter.blur.gaussian");
    ASSERT_EQ(chain.effect_at(1)->processor->type_id(), "color.invert");
    return true;
}

TEST(VideoDeep2_EffectChain_ClearEffects) {
    EffectChain chain;
    chain.add_effect(std::make_shared<InvertEffect>());
    chain.add_effect(std::make_shared<GaussianBlurEffect>());
    ASSERT_EQ(chain.effect_count(), 2);

    chain.clear();
    ASSERT_EQ(chain.effect_count(), 0);
    return true;
}

TEST(VideoDeep2_EffectChain_EmptyChainClonesInput) {
    EffectChain chain;
    auto img = make_solid_img(16, 16, 42, 42, 42);
    ASSERT_TRUE(img != nullptr);

    auto result = chain.process_image(*img);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->width(), 16);
    ASSERT_EQ(result.value()->height(), 16);

    // Output should match input pixel values
    const u8* orig = img->row(0);
    const u8* out = result.value()->row(0);
    ASSERT_NEAR(static_cast<f32>(orig[0]), static_cast<f32>(out[0]), 1.0f);
    return true;
}

// ======== TimelineRenderer Tests ========

// Mock source provider: returns a solid-color frame for any media_id
static Result<std::shared_ptr<Frame>> mock_source_provider(
    std::string_view /*media_id*/, const Rational& source_time)
{
    auto img = make_solid_img(64, 64, 200, 100, 50);
    if (!img) return Status::internal("Failed to create image", "test");
    auto frame = Frame::create(img, source_time.to_frame(Rational(1, 24)), Rational(1, 24));
    if (!frame) return Status::internal("Failed to create frame", "test");
    frame->set_pts(source_time);
    frame->set_duration(Rational(1, 24));
    return frame;
}

static Sequence make_test_sequence_with_clip() {
    SequenceSettings settings;
    settings.width = 64;
    settings.height = 64;
    settings.frame_rate = Rational(24, 1);
    Sequence seq(settings);

    auto track = seq.timeline()->add_video_track("V1");
    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(Rational(0, 1));
    clip->set_out_point(Rational(2, 1)); // 2 seconds
    clip->set_media_in(Rational(0, 1));
    clip->set_media_path("test_media.mov");
    track->add_clip(clip);

    return seq;
}

TEST(VideoDeep2_TimelineRenderer_RenderFrame) {
    TimelineRenderer renderer(64, 64, Rational(1, 24));
    renderer.set_source_provider(mock_source_provider);

    auto seq = make_test_sequence_with_clip();
    Rational time(1, 24); // frame 1

    auto result = renderer.render_frame(seq, time);
    ASSERT_TRUE(result.ok());

    auto frame = result.value();
    ASSERT_TRUE(frame != nullptr);
    ASSERT_TRUE(frame->image() != nullptr);
    ASSERT_EQ(frame->image()->width(), 64);
    ASSERT_EQ(frame->image()->height(), 64);
    return true;
}

TEST(VideoDeep2_TimelineRenderer_RenderCachedHitsOnSecondCall) {
    TimelineRenderer renderer(64, 64, Rational(1, 24));
    renderer.set_source_provider(mock_source_provider);

    auto seq = make_test_sequence_with_clip();
    Rational time(1, 24);

    // First call: cache miss
    auto r1 = renderer.render_cached(seq, time);
    ASSERT_TRUE(r1.ok());
    i64 misses_after_first = renderer.cache().misses();

    // Second call: should hit cache
    auto r2 = renderer.render_cached(seq, time);
    ASSERT_TRUE(r2.ok());
    i64 hits_after_second = renderer.cache().hits();

    ASSERT_TRUE(hits_after_second > 0);
    // Misses should not have increased
    ASSERT_EQ(renderer.cache().misses(), misses_after_first);
    return true;
}

TEST(VideoDeep2_TimelineRenderer_TrackEffectsApplied) {
    TimelineRenderer renderer(64, 64, Rational(1, 24));
    renderer.set_source_provider(mock_source_provider);

    // Set an invert effect on track 0
    auto chain = std::make_shared<EffectChain>();
    chain->add_effect(std::make_shared<InvertEffect>());
    renderer.set_track_effects(0, chain);

    auto seq = make_test_sequence_with_clip();
    Rational time(1, 24);

    auto result = renderer.render_frame(seq, time);
    ASSERT_TRUE(result.ok());

    auto frame = result.value();
    ASSERT_TRUE(frame != nullptr);
    ASSERT_TRUE(frame->image() != nullptr);

    // The source is (200, 100, 50). After invert it should be roughly (55, 155, 205).
    // The compositor blends onto black background, so the result should reflect the inverted values.
    const u8* p = frame->image()->row(32) + 32 * 4; // sample center pixel
    // Inverted: ~55, ~155, ~205 (allow tolerance for compositing/rounding)
    ASSERT_TRUE(p[0] < 100); // was 200, inverted should be < 100
    ASSERT_TRUE(p[1] > 100); // was 100, inverted should be > 100
    return true;
}

TEST(VideoDeep2_TimelineRenderer_EmptySequenceProducesBackground) {
    TimelineRenderer renderer(64, 64, Rational(1, 24));
    renderer.set_source_provider(mock_source_provider);

    // Sequence with no clips
    SequenceSettings settings;
    settings.width = 64;
    settings.height = 64;
    settings.frame_rate = Rational(24, 1);
    Sequence seq(settings);
    seq.timeline()->add_video_track("V1"); // empty track

    Rational time(1, 24);
    auto result = renderer.render_frame(seq, time);
    ASSERT_TRUE(result.ok());

    auto frame = result.value();
    ASSERT_TRUE(frame != nullptr);
    ASSERT_TRUE(frame->image() != nullptr);

    // Should be black background (0, 0, 0)
    const u8* p = frame->image()->row(0);
    ASSERT_NEAR(static_cast<f32>(p[0]), 0.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[1]), 0.0f, 2.0f);
    ASSERT_NEAR(static_cast<f32>(p[2]), 0.0f, 2.0f);
    return true;
}

TEST(VideoDeep2_TimelineRenderer_NoProviderFails) {
    TimelineRenderer renderer(64, 64, Rational(1, 24));
    // No source provider set

    auto seq = make_test_sequence_with_clip();
    Rational time(1, 24);

    auto result = renderer.render_frame(seq, time);
    // Should still produce a frame (compositor background) since track render fails gracefully
    ASSERT_TRUE(result.ok());
    return true;
}

TEST(VideoDeep2_TimelineRenderer_Stats) {
    TimelineRenderer renderer(64, 64, Rational(1, 24));
    renderer.set_source_provider(mock_source_provider);

    auto seq = make_test_sequence_with_clip();

    ASSERT_NEAR(renderer.average_render_ms(), 0.0, 0.001);

    renderer.render_frame(seq, Rational(0, 1));
    renderer.render_frame(seq, Rational(1, 24));

    ASSERT_TRUE(renderer.last_render_ms() >= 0.0);
    ASSERT_TRUE(renderer.average_render_ms() >= 0.0);
    return true;
}
