// test_compositing_deep.cpp - Deep tests for LayerStack and TrackerEngine
#include "test_framework.h"
#include "hola/compositing/layer_stack.h"
#include "hola/compositing/tracker_engine.h"
#include "hola/img/image.h"
#include "hola/img/blend.h"
#include "hola/cv/tracker.h"
#include "hola/algo/vec.h"
#include "hola/algo/matrix.h"
#include "hola/core/stable_id.h"

using namespace hola;

// ============================================================================
// Helper: create a solid-color RGBA32F image
// ============================================================================

static std::shared_ptr<img::Image> make_solid(i32 w, i32 h, f32 r, f32 g, f32 b, f32 a) {
    auto res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!res.ok()) return nullptr;
    auto img = res.value();
    img->fill(r, g, b, a);
    return img;
}

// Read a pixel from an RGBA32F image
static void read_pixel(const img::Image& img, i32 x, i32 y,
                        f32& r, f32& g, f32& b, f32& a) {
    const f32* row = reinterpret_cast<const f32*>(img.row(y));
    i32 idx = x * 4;
    r = row[idx + 0];
    g = row[idx + 1];
    b = row[idx + 2];
    a = row[idx + 3];
}

// ============================================================================
// LayerStack tests
// ============================================================================

TEST(LayerStack_SingleLayerPassthrough) {
    LayerStack stack(4, 4);
    auto red = make_solid(4, 4, 1.0f, 0.0f, 0.0f, 1.0f);
    ASSERT_TRUE(red != nullptr);

    CompLayerDesc layer;
    layer.id = StableId::generate();
    layer.name = "Red";
    layer.content = red;
    layer.opacity = 1.0f;
    layer.blend_mode = img::BlendMode::Normal;
    stack.add_layer(layer);

    ASSERT_EQ(stack.layer_count(), 1);

    auto result = stack.composite();
    ASSERT_TRUE(result.ok());
    auto out = result.value();
    ASSERT_TRUE(out != nullptr);
    ASSERT_EQ(out->width(), 4);
    ASSERT_EQ(out->height(), 4);

    return true;
}

TEST(LayerStack_TwoLayersWithOpacity) {
    LayerStack stack(4, 4);

    // Bottom: solid green
    CompLayerDesc green_layer;
    green_layer.id = StableId::generate();
    green_layer.name = "Green";
    green_layer.content = make_solid(4, 4, 0.0f, 1.0f, 0.0f, 1.0f);
    green_layer.opacity = 1.0f;
    stack.add_layer(green_layer);

    // Top: solid red at 50% opacity
    CompLayerDesc red_layer;
    red_layer.id = StableId::generate();
    red_layer.name = "Red";
    red_layer.content = make_solid(4, 4, 1.0f, 0.0f, 0.0f, 1.0f);
    red_layer.opacity = 0.5f;
    stack.add_layer(red_layer);

    ASSERT_EQ(stack.layer_count(), 2);

    auto result = stack.composite();
    ASSERT_TRUE(result.ok());
    auto out = result.value();
    ASSERT_TRUE(out != nullptr);

    return true;
}

TEST(LayerStack_BlendModes) {
    LayerStack stack(4, 4);

    CompLayerDesc base;
    base.id = StableId::generate();
    base.name = "Base";
    base.content = make_solid(4, 4, 0.5f, 0.5f, 0.5f, 1.0f);
    base.blend_mode = img::BlendMode::Normal;
    stack.add_layer(base);

    CompLayerDesc top;
    top.id = StableId::generate();
    top.name = "Top";
    top.content = make_solid(4, 4, 1.0f, 1.0f, 1.0f, 1.0f);
    top.blend_mode = img::BlendMode::Multiply;
    top.opacity = 1.0f;
    stack.add_layer(top);

    auto result = stack.composite();
    ASSERT_TRUE(result.ok());

    return true;
}

TEST(LayerStack_LayerOrdering) {
    LayerStack stack(4, 4);

    CompLayerDesc a;
    a.id = StableId::generate();
    a.name = "A";
    a.content = make_solid(4, 4, 1, 0, 0, 1);
    stack.add_layer(a);

    CompLayerDesc b;
    b.id = StableId::generate();
    b.name = "B";
    b.content = make_solid(4, 4, 0, 1, 0, 1);
    stack.add_layer(b);

    CompLayerDesc c;
    c.id = StableId::generate();
    c.name = "C";
    c.content = make_solid(4, 4, 0, 0, 1, 1);
    stack.add_layer(c);

    ASSERT_EQ(stack.layer_count(), 3);
    ASSERT_EQ(stack.layer(0).name, "A");
    ASSERT_EQ(stack.layer(1).name, "B");
    ASSERT_EQ(stack.layer(2).name, "C");

    // Move layer 0 to position 2
    stack.move_layer(0, 2);
    ASSERT_EQ(stack.layer(0).name, "B");
    ASSERT_EQ(stack.layer(1).name, "C");
    ASSERT_EQ(stack.layer(2).name, "A");

    // Remove middle layer
    stack.remove_layer(1);
    ASSERT_EQ(stack.layer_count(), 2);
    ASSERT_EQ(stack.layer(0).name, "B");
    ASSERT_EQ(stack.layer(1).name, "A");

    return true;
}

TEST(LayerStack_FindLayer) {
    LayerStack stack(4, 4);

    StableId id1 = StableId::generate();
    StableId id2 = StableId::generate();

    CompLayerDesc l1;
    l1.id = id1;
    l1.name = "Layer1";
    l1.content = make_solid(4, 4, 1, 0, 0, 1);
    stack.add_layer(l1);

    CompLayerDesc l2;
    l2.id = id2;
    l2.name = "Layer2";
    l2.content = make_solid(4, 4, 0, 1, 0, 1);
    stack.add_layer(l2);

    auto* found = stack.find_layer(id1);
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, "Layer1");

    auto* found2 = stack.find_layer(id2);
    ASSERT_TRUE(found2 != nullptr);
    ASSERT_EQ(found2->name, "Layer2");

    ASSERT_EQ(stack.find_layer_index(id1), 0);
    ASSERT_EQ(stack.find_layer_index(id2), 1);

    // Non-existent ID
    StableId bogus(999, 999);
    ASSERT_TRUE(stack.find_layer(bogus) == nullptr);
    ASSERT_EQ(stack.find_layer_index(bogus), -1);

    return true;
}

TEST(LayerStack_ImageMask) {
    LayerStack stack(4, 4);

    // Create a layer with an image mask
    CompLayerDesc layer;
    layer.id = StableId::generate();
    layer.name = "Masked";
    layer.content = make_solid(4, 4, 1.0f, 0.0f, 0.0f, 1.0f);

    // Mask: half-transparent
    auto mask_img = make_solid(4, 4, 0.0f, 0.0f, 0.0f, 0.5f);
    layer.mask.type = LayerMask::Type::Image;
    layer.mask.mask_image = mask_img;
    layer.mask.inverted = false;

    stack.add_layer(layer);

    auto result = stack.composite();
    ASSERT_TRUE(result.ok());

    return true;
}

TEST(LayerStack_Visibility) {
    LayerStack stack(4, 4);

    CompLayerDesc visible_layer;
    visible_layer.id = StableId::generate();
    visible_layer.name = "Visible";
    visible_layer.content = make_solid(4, 4, 1, 0, 0, 1);
    visible_layer.visible = true;
    stack.add_layer(visible_layer);

    CompLayerDesc hidden_layer;
    hidden_layer.id = StableId::generate();
    hidden_layer.name = "Hidden";
    hidden_layer.content = make_solid(4, 4, 0, 1, 0, 1);
    hidden_layer.visible = false;
    stack.add_layer(hidden_layer);

    ASSERT_EQ(stack.layer_count(), 2);

    // Composite should succeed; hidden layer should not contribute
    auto result = stack.composite();
    ASSERT_TRUE(result.ok());

    return true;
}

TEST(LayerStack_InsertLayer) {
    LayerStack stack(4, 4);

    CompLayerDesc a;
    a.id = StableId::generate();
    a.name = "A";
    a.content = make_solid(4, 4, 1, 0, 0, 1);
    stack.add_layer(a);

    CompLayerDesc c;
    c.id = StableId::generate();
    c.name = "C";
    c.content = make_solid(4, 4, 0, 0, 1, 1);
    stack.add_layer(c);

    // Insert B between A and C
    CompLayerDesc b;
    b.id = StableId::generate();
    b.name = "B";
    b.content = make_solid(4, 4, 0, 1, 0, 1);
    stack.insert_layer(1, b);

    ASSERT_EQ(stack.layer_count(), 3);
    ASSERT_EQ(stack.layer(0).name, "A");
    ASSERT_EQ(stack.layer(1).name, "B");
    ASSERT_EQ(stack.layer(2).name, "C");

    return true;
}

TEST(LayerStack_EmptyComposite) {
    LayerStack stack(8, 8);
    auto result = stack.composite(0.0f, 0.0f, 0.0f, 1.0f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();
    ASSERT_TRUE(out != nullptr);
    ASSERT_EQ(out->width(), 8);
    ASSERT_EQ(out->height(), 8);

    return true;
}

// ============================================================================
// TrackerEngine tests
// ============================================================================

TEST(TrackerEngine_CreateTrack) {
    TrackerEngine engine;
    auto& track = engine.create_track("point1", 0, algo::Vec2(100.0f, 200.0f));

    ASSERT_EQ(track.name(), "point1");
    ASSERT_EQ(track.point_count(), 1);
    ASSERT_EQ(track.first_frame(), 0);
    ASSERT_EQ(track.last_frame(), 0);

    const TrackPoint* pt = track.point_at(0);
    ASSERT_TRUE(pt != nullptr);
    ASSERT_NEAR(pt->position.x, 100.0f, 1e-5f);
    ASSERT_NEAR(pt->position.y, 200.0f, 1e-5f);
    ASSERT_NEAR(pt->confidence, 1.0f, 1e-5f);
    ASSERT_TRUE(pt->is_keyframe);

    ASSERT_EQ(engine.tracks().size(), 1u);

    return true;
}

TEST(TrackerEngine_TrackForwardShiftedImages) {
    // Create a sequence of images where a feature moves right by 2px per frame
    // This tests the track_forward path; actual LK tracking depends on cv module
    TrackerEngine engine;
    engine.create_track("mover", 0, algo::Vec2(50.0f, 50.0f));

    // We can't fully test LK without real image content, but we can verify
    // the engine handles the call correctly and returns a result
    std::vector<std::shared_ptr<img::Image>> frames;
    for (i32 i = 0; i < 5; ++i) {
        auto img = make_solid(100, 100, 0.0f, 0.0f, 0.0f, 1.0f);
        if (img) frames.push_back(img);
    }

    if (frames.size() == 5) {
        // track_forward may fail due to uniform images (no features to track)
        // but it should not crash
        auto result = engine.track_forward("mover", frames, 0, 3);
        // Result may or may not be ok depending on LK behavior on uniform images
        // The important thing is it doesn't crash
        (void)result;
    }

    return true;
}

TEST(TrackerEngine_PositionAtInterpolation) {
    TrackerEngine engine;
    auto& track = engine.create_track("interp", 0, algo::Vec2(0.0f, 0.0f));

    // Add more points manually
    TrackPoint p10;
    p10.position = algo::Vec2(100.0f, 50.0f);
    p10.confidence = 0.9f;
    track.set_point(10, p10);

    TrackPoint p20;
    p20.position = algo::Vec2(200.0f, 100.0f);
    p20.confidence = 0.8f;
    track.set_point(20, p20);

    ASSERT_EQ(track.point_count(), 3);
    ASSERT_EQ(track.first_frame(), 0);
    ASSERT_EQ(track.last_frame(), 20);

    // Exact frames
    algo::Vec2 pos0 = track.position_at(0);
    ASSERT_NEAR(pos0.x, 0.0f, 1e-5f);
    ASSERT_NEAR(pos0.y, 0.0f, 1e-5f);

    algo::Vec2 pos10 = track.position_at(10);
    ASSERT_NEAR(pos10.x, 100.0f, 1e-5f);
    ASSERT_NEAR(pos10.y, 50.0f, 1e-5f);

    // Interpolated: frame 5 should be midpoint between frame 0 and frame 10
    algo::Vec2 pos5 = track.position_at(5);
    ASSERT_NEAR(pos5.x, 50.0f, 1e-5f);
    ASSERT_NEAR(pos5.y, 25.0f, 1e-5f);

    // Interpolated: frame 15 should be midpoint between frame 10 and frame 20
    algo::Vec2 pos15 = track.position_at(15);
    ASSERT_NEAR(pos15.x, 150.0f, 1e-5f);
    ASSERT_NEAR(pos15.y, 75.0f, 1e-5f);

    // Clamped: before first frame
    algo::Vec2 neg = track.position_at(-5);
    ASSERT_NEAR(neg.x, 0.0f, 1e-5f);
    ASSERT_NEAR(neg.y, 0.0f, 1e-5f);

    // Clamped: after last frame
    algo::Vec2 beyond = track.position_at(30);
    ASSERT_NEAR(beyond.x, 200.0f, 1e-5f);
    ASSERT_NEAR(beyond.y, 100.0f, 1e-5f);

    return true;
}

TEST(TrackerEngine_ComputeStabilizeTransform) {
    TrackerEngine engine;

    // Create two tracks that both move right by 10px from frame 0 to frame 10
    auto& t1 = engine.create_track("track1", 0, algo::Vec2(100.0f, 100.0f));
    TrackPoint p1;
    p1.position = algo::Vec2(110.0f, 100.0f);
    p1.confidence = 1.0f;
    t1.set_point(10, p1);

    auto& t2 = engine.create_track("track2", 0, algo::Vec2(200.0f, 200.0f));
    TrackPoint p2;
    p2.position = algo::Vec2(210.0f, 200.0f);
    p2.confidence = 1.0f;
    t2.set_point(10, p2);

    auto result = engine.compute_stabilize_transform(
        {"track1", "track2"}, 0, 10);
    ASSERT_TRUE(result.ok());

    auto mat = result.value();
    // The stabilization should produce a translation of (-10, 0)
    // Mat3 translation: m[0*3+2] = tx, m[1*3+2] = ty
    ASSERT_NEAR(mat.at(0, 2), -10.0f, 1e-3f);
    ASSERT_NEAR(mat.at(1, 2), 0.0f, 1e-3f);

    return true;
}

TEST(TrackerEngine_RemoveTrack) {
    TrackerEngine engine;
    engine.create_track("a", 0, algo::Vec2(0, 0));
    engine.create_track("b", 0, algo::Vec2(10, 10));
    engine.create_track("c", 0, algo::Vec2(20, 20));

    ASSERT_EQ(static_cast<i32>(engine.tracks().size()), 3);

    engine.remove_track("b");
    ASSERT_EQ(static_cast<i32>(engine.tracks().size()), 2);

    ASSERT_TRUE(engine.find_track("a") != nullptr);
    ASSERT_TRUE(engine.find_track("b") == nullptr);
    ASSERT_TRUE(engine.find_track("c") != nullptr);

    engine.clear();
    ASSERT_EQ(static_cast<i32>(engine.tracks().size()), 0);

    return true;
}

TEST(TrackerEngine_AverageConfidence) {
    TrackerEngine engine;
    auto& track = engine.create_track("conf", 0, algo::Vec2(0, 0));

    TrackPoint p1;
    p1.position = algo::Vec2(10, 10);
    p1.confidence = 0.8f;
    track.set_point(1, p1);

    TrackPoint p2;
    p2.position = algo::Vec2(20, 20);
    p2.confidence = 0.6f;
    track.set_point(2, p2);

    // 3 points: confidence 1.0, 0.8, 0.6 -> avg = 0.8
    ASSERT_NEAR(track.average_confidence(), 0.8f, 1e-5f);

    return true;
}

TEST(TrackerEngine_Frames) {
    TrackerEngine engine;
    auto& track = engine.create_track("frames_test", 5, algo::Vec2(0, 0));

    TrackPoint p;
    p.position = algo::Vec2(10, 10);
    p.confidence = 1.0f;
    track.set_point(2, p);
    track.set_point(8, p);
    track.set_point(1, p);

    auto frames = track.frames();
    ASSERT_EQ(static_cast<i32>(frames.size()), 4);
    // Should be sorted
    ASSERT_EQ(frames[0], 1);
    ASSERT_EQ(frames[1], 2);
    ASSERT_EQ(frames[2], 5);
    ASSERT_EQ(frames[3], 8);

    return true;
}

TEST(TrackerEngine_StabilizeNoTracks) {
    TrackerEngine engine;
    auto result = engine.compute_stabilize_transform({}, 0, 10);
    ASSERT_TRUE(!result.ok());

    return true;
}

TEST(TrackerEngine_FindTrack) {
    TrackerEngine engine;
    engine.create_track("alpha", 0, algo::Vec2(0, 0));
    engine.create_track("beta", 0, algo::Vec2(10, 10));

    ASSERT_TRUE(engine.find_track("alpha") != nullptr);
    ASSERT_TRUE(engine.find_track("beta") != nullptr);
    ASSERT_TRUE(engine.find_track("gamma") == nullptr);

    return true;
}
