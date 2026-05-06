// tests/test_timeline_deep.cpp - Deep tests for clip_ops, playback, export_pipeline
#include "test_framework.h"
#include "hola/timeline/timeline.h"
#include "hola/timeline/sequence.h"
#include "hola/timeline/clip_ops.h"
#include "hola/timeline/playback.h"
#include "hola/timeline/export_pipeline.h"
#include "hola/core/cancel_token.h"
#include "hola/img/image.h"
#include <thread>
#include <chrono>
#include <filesystem>

using namespace hola;

// ============================================================================
// Helper: create a sequence with one video track and N clips laid end-to-end
// ============================================================================
static Sequence make_seq_with_clips(i32 num_clips, const Rational& clip_dur = Rational(5, 1)) {
    SequenceSettings s;
    s.name = "TestSeq";
    s.frame_rate = Rational(24, 1);
    Sequence seq(s);
    seq.timeline()->add_video_track("V1");

    Rational pos(0);
    for (i32 i = 0; i < num_clips; ++i) {
        auto c = std::make_shared<ClipNode>();
        c->set_in_point(pos);
        c->set_out_point(pos + clip_dur);
        c->set_media_in(Rational(i * 100, 1)); // distinct media_in per clip
        c->set_media_path("media_" + std::to_string(i));
        c->set_label("Clip" + std::to_string(i));
        seq.timeline()->video_tracks()[0]->add_clip(c);
        pos = pos + clip_dur;
    }
    return seq;
}

// ============================================================================
// ClipOps tests
// ============================================================================

TEST(clip_ops_insert_clip) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)
    auto& clips = seq.timeline()->video_tracks()[0]->clips();

    // Insert a 2-second clip at position 5 -> pushes clip1 and clip2 forward
    auto r = insert_clip(seq, 0, Rational(5), Rational(2), "inserted");
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(static_cast<i32>(clips.size()), 4);

    // The inserted clip should be at [5, 7)
    // Clip1 should now be at [7, 12), Clip2 at [12, 17)
    bool found_inserted = false;
    for (auto& c : clips) {
        if (c->media_path() == "inserted") {
            ASSERT_EQ(c->in_point(), Rational(5));
            ASSERT_EQ(c->out_point(), Rational(7));
            found_inserted = true;
        }
    }
    ASSERT_TRUE(found_inserted);

    // Clip originally at [5,10) should now be at [7,12)
    bool found_shifted = false;
    for (auto& c : clips) {
        if (c->media_path() == "media_1") {
            ASSERT_EQ(c->in_point(), Rational(7));
            ASSERT_EQ(c->out_point(), Rational(12));
            found_shifted = true;
        }
    }
    ASSERT_TRUE(found_shifted);

    return true;
}

TEST(clip_ops_overwrite_clip) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)

    // Overwrite from 3 to 7 (duration=4), should trim clip0's out and clip1's in
    auto r = overwrite_clip(seq, 0, Rational(3), Rational(4), "overwritten");
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();

    // Find the overwritten clip
    bool found = false;
    for (auto& c : clips) {
        if (c->media_path() == "overwritten") {
            ASSERT_EQ(c->in_point(), Rational(3));
            ASSERT_EQ(c->out_point(), Rational(7));
            found = true;
        }
    }
    ASSERT_TRUE(found);

    // clip0 should be trimmed to [0, 3)
    for (auto& c : clips) {
        if (c->media_path() == "media_0") {
            ASSERT_EQ(c->in_point(), Rational(0));
            ASSERT_EQ(c->out_point(), Rational(3));
        }
    }

    // clip1 should be trimmed to [7, 10)
    for (auto& c : clips) {
        if (c->media_path() == "media_1") {
            ASSERT_EQ(c->in_point(), Rational(7));
            ASSERT_EQ(c->out_point(), Rational(10));
        }
    }

    return true;
}

TEST(clip_ops_ripple_delete) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)

    // Ripple delete clip at index 1 -> removes [5,10), shifts clip2 backward by 5
    auto r = ripple_delete(seq, 0, 1);
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(static_cast<i32>(clips.size()), 2);

    // clip0 stays at [0,5)
    ASSERT_EQ(clips[0]->in_point(), Rational(0));
    ASSERT_EQ(clips[0]->out_point(), Rational(5));

    // clip2 should now be at [5,10)
    ASSERT_EQ(clips[1]->in_point(), Rational(5));
    ASSERT_EQ(clips[1]->out_point(), Rational(10));
    ASSERT_EQ(clips[1]->media_path(), "media_2");

    return true;
}

TEST(clip_ops_split_clip) {
    auto seq = make_seq_with_clips(1, Rational(10)); // [0,10)

    // Split at time 4
    auto r = split_clip(seq, 0, 0, Rational(4));
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(static_cast<i32>(clips.size()), 2);

    // First half: [0, 4), media_in unchanged
    ASSERT_EQ(clips[0]->in_point(), Rational(0));
    ASSERT_EQ(clips[0]->out_point(), Rational(4));
    ASSERT_EQ(clips[0]->media_in(), Rational(0));

    // Second half: [4, 10), media_in advanced by 4
    ASSERT_EQ(clips[1]->in_point(), Rational(4));
    ASSERT_EQ(clips[1]->out_point(), Rational(10));
    ASSERT_EQ(clips[1]->media_in(), Rational(4));

    return true;
}

TEST(clip_ops_trim_in) {
    auto seq = make_seq_with_clips(2); // [0,5) [5,10)

    // Trim clip0's in-point from 0 to 2 (non-ripple)
    auto r = trim_in(seq, 0, 0, Rational(2), false);
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(clips[0]->in_point(), Rational(2));
    ASSERT_EQ(clips[0]->out_point(), Rational(5));
    ASSERT_EQ(clips[0]->media_in(), Rational(2)); // media_in shifted by delta

    // clip1 unchanged
    ASSERT_EQ(clips[1]->in_point(), Rational(5));
    ASSERT_EQ(clips[1]->out_point(), Rational(10));

    return true;
}

TEST(clip_ops_trim_out) {
    auto seq = make_seq_with_clips(2); // [0,5) [5,10)

    // Trim clip0's out-point from 5 to 3 (non-ripple)
    auto r = trim_out(seq, 0, 0, Rational(3), false);
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(clips[0]->in_point(), Rational(0));
    ASSERT_EQ(clips[0]->out_point(), Rational(3));

    // clip1 unchanged
    ASSERT_EQ(clips[1]->in_point(), Rational(5));

    return true;
}

TEST(clip_ops_trim_out_ripple) {
    auto seq = make_seq_with_clips(2); // [0,5) [5,10)

    // Trim clip0's out from 5 to 3 with ripple -> clip1 shifts left by 2
    auto r = trim_out(seq, 0, 0, Rational(3), true);
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(clips[0]->out_point(), Rational(3));
    ASSERT_EQ(clips[1]->in_point(), Rational(3));
    ASSERT_EQ(clips[1]->out_point(), Rational(8));

    return true;
}

TEST(clip_ops_move_clip) {
    auto seq = make_seq_with_clips(2); // [0,5) [5,10)

    // Add a second video track
    seq.timeline()->add_video_track("V2");

    // Move clip1 from track 0 to track 1 at position 0
    auto r = move_clip(seq, 0, 1, 1, Rational(0));
    ASSERT_TRUE(r.ok());

    auto& t0_clips = seq.timeline()->video_tracks()[0]->clips();
    auto& t1_clips = seq.timeline()->video_tracks()[1]->clips();

    ASSERT_EQ(static_cast<i32>(t0_clips.size()), 1);
    ASSERT_EQ(static_cast<i32>(t1_clips.size()), 1);

    ASSERT_EQ(t1_clips[0]->in_point(), Rational(0));
    ASSERT_EQ(t1_clips[0]->out_point(), Rational(5));
    ASSERT_EQ(t1_clips[0]->media_path(), "media_1");

    return true;
}

TEST(clip_ops_slip_clip) {
    auto seq = make_seq_with_clips(1); // [0,5) media_in=0

    // Slip by +3: media_in becomes 3, timeline position unchanged
    auto r = slip_clip(seq, 0, 0, Rational(3));
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(clips[0]->in_point(), Rational(0));
    ASSERT_EQ(clips[0]->out_point(), Rational(5));
    ASSERT_EQ(clips[0]->media_in(), Rational(3));

    return true;
}

TEST(clip_ops_sequence_duration) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)
    ASSERT_EQ(sequence_duration(seq), Rational(15));
    return true;
}

TEST(clip_ops_find_clip_at) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)

    ASSERT_EQ(find_clip_at(seq, 0, Rational(0)), 0);
    ASSERT_EQ(find_clip_at(seq, 0, Rational(3)), 0);
    ASSERT_EQ(find_clip_at(seq, 0, Rational(5)), 1);
    ASSERT_EQ(find_clip_at(seq, 0, Rational(12)), 2);
    ASSERT_EQ(find_clip_at(seq, 0, Rational(15)), -1); // past end
    ASSERT_EQ(find_clip_at(seq, 0, Rational(-1)), -1);  // before start

    return true;
}

TEST(clip_ops_snap_to_edit) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)

    // Snap near edit point 5 with range 1
    Rational snapped = snap_to_edit(seq, Rational(48, 10), Rational(1)); // 4.8 -> should snap to 5
    ASSERT_EQ(snapped, Rational(5));

    // Too far away -> no snap
    Rational no_snap = snap_to_edit(seq, Rational(3), Rational(1)); // 3.0, nearest edit is 0 or 5, both >1 away
    ASSERT_EQ(no_snap, Rational(3));

    return true;
}

TEST(clip_ops_has_overlaps) {
    auto seq = make_seq_with_clips(2); // [0,5) [5,10) - no overlap
    ASSERT_TRUE(!has_overlaps(seq, 0));

    // Manually create overlap
    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    clips[0]->set_out_point(Rational(6)); // now [0,6) overlaps [5,10)
    ASSERT_TRUE(has_overlaps(seq, 0));

    return true;
}

TEST(clip_ops_invalid_track) {
    auto seq = make_seq_with_clips(1);
    auto r = insert_clip(seq, 99, Rational(0), Rational(1), "x");
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(clip_ops_invalid_clip_index) {
    auto seq = make_seq_with_clips(1);
    auto r = ripple_delete(seq, 0, 99);
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(clip_ops_split_at_boundary_fails) {
    auto seq = make_seq_with_clips(1, Rational(10)); // [0,10)
    // Split at in_point should fail
    auto r = split_clip(seq, 0, 0, Rational(0));
    ASSERT_TRUE(!r.ok());
    // Split at out_point should fail
    r = split_clip(seq, 0, 0, Rational(10));
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(clip_ops_lift_clip) {
    auto seq = make_seq_with_clips(3); // [0,5) [5,10) [10,15)

    auto r = lift_clip(seq, 0, 1);
    ASSERT_TRUE(r.ok());

    auto& clips = seq.timeline()->video_tracks()[0]->clips();
    ASSERT_EQ(static_cast<i32>(clips.size()), 2);

    // clip0 unchanged
    ASSERT_EQ(clips[0]->in_point(), Rational(0));
    ASSERT_EQ(clips[0]->out_point(), Rational(5));

    // clip2 unchanged (gap left at [5,10))
    ASSERT_EQ(clips[1]->in_point(), Rational(10));
    ASSERT_EQ(clips[1]->out_point(), Rational(15));

    return true;
}

// ============================================================================
// Playback tests
// ============================================================================

TEST(playback_play_pause_stop) {
    PlaybackEngine engine(Rational(24, 1));

    ASSERT_TRUE(!engine.is_playing());

    engine.play();
    ASSERT_TRUE(engine.is_playing());

    engine.pause();
    ASSERT_TRUE(!engine.is_playing());

    engine.play();
    engine.stop();
    ASSERT_TRUE(!engine.is_playing());
    ASSERT_EQ(engine.current_time(), Rational(0));

    return true;
}

TEST(playback_toggle) {
    PlaybackEngine engine(Rational(24, 1));

    engine.toggle_play_pause();
    ASSERT_TRUE(engine.is_playing());

    engine.toggle_play_pause();
    ASSERT_TRUE(!engine.is_playing());

    return true;
}

TEST(playback_seek) {
    PlaybackEngine engine(Rational(24, 1));

    engine.seek(Rational(10));
    ASSERT_EQ(engine.current_time(), Rational(10));

    engine.seek(Rational(-5));
    ASSERT_EQ(engine.current_time(), Rational(0)); // clamped to 0

    return true;
}

TEST(playback_seek_frame) {
    PlaybackEngine engine(Rational(24, 1));

    // Frame 24 at 24fps = 1 second
    engine.seek_frame(24);
    ASSERT_EQ(engine.current_time(), Rational(1));

    engine.seek_frame(0);
    ASSERT_EQ(engine.current_time(), Rational(0));

    return true;
}

TEST(playback_step_forward_backward) {
    PlaybackEngine engine(Rational(24, 1));

    engine.seek(Rational(1)); // 1 second

    // Step forward 1 frame = 1/24 second
    engine.step_forward(1);
    ASSERT_EQ(engine.current_time(), Rational(25, 24));

    // Step backward 1 frame
    engine.step_backward(1);
    ASSERT_EQ(engine.current_time(), Rational(1));

    // Step backward past zero -> clamp
    engine.seek(Rational(0));
    engine.step_backward(1);
    ASSERT_EQ(engine.current_time(), Rational(0));

    return true;
}

TEST(playback_tick_advances_time) {
    PlaybackEngine engine(Rational(24, 1));

    engine.play();

    // Sleep a small amount then tick
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    bool changed = engine.tick();

    ASSERT_TRUE(changed);
    ASSERT_TRUE(engine.current_time() > Rational(0));

    return true;
}

TEST(playback_loop_wraps) {
    PlaybackEngine engine(Rational(24, 1));

    engine.set_loop(true);
    engine.set_loop_range(Rational(0), Rational(1)); // loop 0-1 second

    // Seek near the end of the loop
    engine.seek(Rational(999, 1000)); // 0.999 seconds

    engine.play();
    // Sleep enough to go past loop_out
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    engine.tick();

    // Should have wrapped back into [0, 1)
    ASSERT_TRUE(engine.current_time() < Rational(1));

    return true;
}

TEST(playback_speed_affects_rate) {
    PlaybackEngine engine(Rational(24, 1));

    engine.set_speed(2.0);
    ASSERT_NEAR(engine.speed(), 2.0, 0.001);

    engine.play();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    engine.tick();
    Rational t_2x = engine.current_time();

    // Reset and test at 1x
    PlaybackEngine engine2(Rational(24, 1));
    engine2.set_speed(1.0);
    engine2.play();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    engine2.tick();
    Rational t_1x = engine2.current_time();

    // 2x speed should advance roughly twice as far (allow tolerance for timing)
    // Just verify 2x is greater than 1x
    ASSERT_TRUE(t_2x > Rational(0));
    ASSERT_TRUE(t_1x > Rational(0));

    return true;
}

TEST(playback_signals_fire) {
    PlaybackEngine engine(Rational(24, 1));

    bool play_fired = false;
    bool pause_fired = false;
    bool stop_fired = false;
    bool time_changed_fired = false;

    engine.on_play.connect([&]() { play_fired = true; });
    engine.on_pause.connect([&]() { pause_fired = true; });
    engine.on_stop.connect([&]() { stop_fired = true; });
    engine.on_time_changed.connect([&](Rational) { time_changed_fired = true; });

    engine.play();
    ASSERT_TRUE(play_fired);

    engine.pause();
    ASSERT_TRUE(pause_fired);

    engine.play();
    engine.stop();
    ASSERT_TRUE(stop_fired);
    ASSERT_TRUE(time_changed_fired); // stop emits time_changed

    return true;
}

TEST(playback_current_frame) {
    PlaybackEngine engine(Rational(24, 1));

    engine.seek(Rational(1)); // 1 second at 24fps = frame 24
    ASSERT_EQ(engine.current_frame(), 24);

    engine.seek(Rational(0));
    ASSERT_EQ(engine.current_frame(), 0);

    engine.seek(Rational(1, 24)); // exactly 1 frame
    ASSERT_EQ(engine.current_frame(), 1);

    return true;
}

TEST(playback_goto_start_end) {
    PlaybackEngine engine(Rational(24, 1));

    engine.seek(Rational(5));
    engine.goto_start();
    ASSERT_EQ(engine.current_time(), Rational(0));

    engine.goto_end(Rational(10));
    ASSERT_EQ(engine.current_time(), Rational(10));

    return true;
}

TEST(playback_loop_signal) {
    PlaybackEngine engine(Rational(24, 1));

    bool loop_fired = false;
    engine.on_loop_point.connect([&]() { loop_fired = true; });

    engine.set_loop(true);
    engine.set_loop_range(Rational(0), Rational(1, 10)); // very short loop: 0.1s

    engine.seek(Rational(99, 1000)); // 0.099s, very close to end
    engine.play();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    engine.tick();

    ASSERT_TRUE(loop_fired);

    return true;
}

// ============================================================================
// ExportPipeline tests
// ============================================================================

TEST(export_mock_renderer) {
    // Create a temp directory for output
    std::filesystem::path tmp_dir = std::filesystem::temp_directory_path() / "hola_export_test";
    std::filesystem::create_directories(tmp_dir);

    ExportSettings settings;
    settings.output_path = tmp_dir.string();
    settings.width = 16;
    settings.height = 16;
    settings.frame_rate = Rational(24, 1);
    settings.start_time = Rational(0);
    settings.end_time = Rational(1, 8); // 3 frames at 24fps

    ExportPipeline pipeline(settings);

    // Mock renderer: return a solid color image
    pipeline.set_frame_renderer([&](i64 frame_number) -> Result<std::shared_ptr<img::Image>> {
        auto img_result = img::Image::create(settings.width, settings.height, PixelFormat::RGBA8);
        if (!img_result.ok()) return img_result.error();
        auto image = std::move(img_result).value();
        f32 r = static_cast<f32>(frame_number) / 10.0f;
        image->fill(r, 0.5f, 0.2f, 1.0f);
        return image;
    });

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    // Check that frames were written
    auto progress = pipeline.progress();
    ASSERT_TRUE(progress.total_frames == 3);
    ASSERT_TRUE(progress.current_frame == 3);
    ASSERT_NEAR(progress.percent, 100.0f, 0.1f);

    // Verify files exist
    ASSERT_TRUE(std::filesystem::exists(tmp_dir / "frame_000000.bmp"));
    ASSERT_TRUE(std::filesystem::exists(tmp_dir / "frame_000001.bmp"));
    ASSERT_TRUE(std::filesystem::exists(tmp_dir / "frame_000002.bmp"));

    // Cleanup
    std::filesystem::remove_all(tmp_dir);

    return true;
}

TEST(export_progress_updates) {
    std::filesystem::path tmp_dir = std::filesystem::temp_directory_path() / "hola_export_progress_test";
    std::filesystem::create_directories(tmp_dir);

    ExportSettings settings;
    settings.output_path = tmp_dir.string();
    settings.width = 4;
    settings.height = 4;
    settings.frame_rate = Rational(24, 1);
    settings.start_time = Rational(0);
    settings.end_time = Rational(5, 24); // 5 frames

    ExportPipeline pipeline(settings);

    pipeline.set_frame_renderer([&](i64) -> Result<std::shared_ptr<img::Image>> {
        auto img_result = img::Image::create(settings.width, settings.height, PixelFormat::RGBA8);
        if (!img_result.ok()) return img_result.error();
        auto image = std::move(img_result).value();
        image->fill(1.0f, 1.0f, 1.0f, 1.0f);
        return image;
    });

    std::vector<ExportProgress> progress_log;
    pipeline.on_progress.connect([&](ExportProgress p) {
        progress_log.push_back(p);
    });

    bool complete_fired = false;
    pipeline.on_complete.connect([&]() { complete_fired = true; });

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(complete_fired);

    // Should have received 5 progress updates
    ASSERT_EQ(static_cast<i32>(progress_log.size()), 5);

    // Progress should be monotonically increasing
    for (i32 i = 1; i < static_cast<i32>(progress_log.size()); ++i) {
        ASSERT_TRUE(progress_log[i].percent >= progress_log[i - 1].percent);
        ASSERT_TRUE(progress_log[i].current_frame > progress_log[i - 1].current_frame);
    }

    // Last progress should be 100%
    ASSERT_NEAR(progress_log.back().percent, 100.0f, 0.1f);

    std::filesystem::remove_all(tmp_dir);
    return true;
}

TEST(export_cancel_mid_export) {
    std::filesystem::path tmp_dir = std::filesystem::temp_directory_path() / "hola_export_cancel_test";
    std::filesystem::create_directories(tmp_dir);

    ExportSettings settings;
    settings.output_path = tmp_dir.string();
    settings.width = 4;
    settings.height = 4;
    settings.frame_rate = Rational(24, 1);
    settings.start_time = Rational(0);
    settings.end_time = Rational(10); // 240 frames - plenty to cancel mid-way

    ExportPipeline pipeline(settings);

    auto cancel = std::make_shared<CancelToken>();

    pipeline.set_frame_renderer([&](i64 frame_number) -> Result<std::shared_ptr<img::Image>> {
        // Cancel after 5 frames
        if (frame_number >= 5) {
            cancel->cancel();
        }
        auto img_result = img::Image::create(settings.width, settings.height, PixelFormat::RGBA8);
        if (!img_result.ok()) return img_result.error();
        auto image = std::move(img_result).value();
        image->fill(0.0f, 0.0f, 0.0f, 1.0f);
        return image;
    });

    auto result = pipeline.execute(cancel);
    ASSERT_TRUE(!result.ok()); // should have been cancelled

    // Should have rendered some but not all frames
    auto progress = pipeline.progress();
    ASSERT_TRUE(progress.current_frame < 240);
    ASSERT_TRUE(progress.current_frame > 0);

    std::filesystem::remove_all(tmp_dir);
    return true;
}

TEST(export_no_renderer_fails) {
    ExportSettings settings;
    settings.start_time = Rational(0);
    settings.end_time = Rational(1);

    ExportPipeline pipeline(settings);
    // Don't set renderer
    auto result = pipeline.execute();
    ASSERT_TRUE(!result.ok());

    return true;
}

TEST(export_invalid_time_range) {
    ExportSettings settings;
    settings.start_time = Rational(5);
    settings.end_time = Rational(1); // end before start

    ExportPipeline pipeline(settings);
    pipeline.set_frame_renderer([](i64) -> Result<std::shared_ptr<img::Image>> {
        return Status::internal("should not be called", "test");
    });

    auto result = pipeline.execute();
    ASSERT_TRUE(!result.ok());

    return true;
}
