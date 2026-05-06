// tests/test_timeline.cpp
#include "test_framework.h"
#include "hola/timeline/timeline.h"

using namespace hola;

TEST(clip_node_basic) {
    ClipNode clip;
    clip.set_in_point(Rational(0));
    clip.set_out_point(Rational(5));
    clip.set_media_in(Rational(10));
    clip.set_media_path("/test/video.mp4");
    clip.set_label("Test Clip");

    ASSERT_EQ(clip.in_point(), Rational(0));
    ASSERT_EQ(clip.out_point(), Rational(5));
    ASSERT_EQ(clip.duration(), Rational(5));
    ASSERT_EQ(clip.media_in(), Rational(10));
    ASSERT_EQ(clip.name(), "Test Clip");

    // 时间重映射: 序列时间 2 -> 媒体时间 12
    auto media_time = clip.adjust_input_time(Rational(2));
    ASSERT_EQ(media_time, Rational(12));
    return true;
}

TEST(track_node_clips) {
    TrackNode track(TrackNode::Type::Video);

    auto c1 = std::make_shared<ClipNode>();
    c1->set_in_point(Rational(0));
    c1->set_out_point(Rational(3));
    c1->set_label("Clip 1");

    auto c2 = std::make_shared<ClipNode>();
    c2->set_in_point(Rational(3));
    c2->set_out_point(Rational(7));
    c2->set_label("Clip 2");

    track.add_clip(c1);
    track.add_clip(c2);

    ASSERT_EQ(track.clips().size(), 2u);

    auto* found = track.clip_at(Rational(1));
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name(), "Clip 1");

    found = track.clip_at(Rational(5));
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name(), "Clip 2");

    found = track.clip_at(Rational(8));
    ASSERT_TRUE(found == nullptr);
    return true;
}

TEST(timeline_node_basic) {
    TimelineNode timeline;

    auto* v1 = timeline.add_video_track("V1");
    auto* v2 = timeline.add_video_track("V2");
    auto* a1 = timeline.add_audio_track("A1");

    ASSERT_EQ(timeline.video_tracks().size(), 2u);
    ASSERT_EQ(timeline.audio_tracks().size(), 1u);
    ASSERT_EQ(v1->name(), "V1");
    ASSERT_EQ(v2->name(), "V2");
    ASSERT_EQ(a1->name(), "A1");

    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(Rational(0));
    clip->set_out_point(Rational(10));
    v1->add_clip(clip);

    ASSERT_EQ(timeline.duration(), Rational(10));
    return true;
}

TEST(timeline_copy) {
    TimelineNode timeline;
    auto* v1 = timeline.add_video_track("V1");

    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(Rational(0));
    clip->set_out_point(Rational(5));
    clip->set_label("Original");
    v1->add_clip(clip);

    auto copy = std::dynamic_pointer_cast<TimelineNode>(timeline.copy());
    ASSERT_TRUE(copy != nullptr);
    ASSERT_EQ(copy->video_tracks().size(), 1u);
    ASSERT_EQ(copy->video_tracks()[0]->clips().size(), 1u);
    ASSERT_EQ(copy->video_tracks()[0]->clips()[0]->name(), "Original");

    copy->video_tracks()[0]->clips()[0]->set_label("Modified");
    ASSERT_EQ(v1->clips()[0]->name(), "Original");
    return true;
}
