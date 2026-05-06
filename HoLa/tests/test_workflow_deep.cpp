// test_workflow_deep.cpp - Deep tests for EDL parser, XML exchange, scene detect, relink
#include "test_framework.h"
#include "hola/workflow/edl_parser.h"
#include "hola/workflow/xml_exchange.h"
#include "hola/workflow/scene_detect.h"
#include "hola/workflow/relink.h"
#include <filesystem>
#include <fstream>

using namespace hola;

// ============================================================
// EDL Parser
// ============================================================

static const char* k_test_edl =
    "TITLE: Test Project\r\n"
    "FCM: NON-DROP FRAME\r\n"
    "\r\n"
    "001  REEL01   V     C        01:00:00:00 01:00:10:00 01:00:00:00 01:00:10:00\r\n"
    "* FROM CLIP NAME: interview.mov\r\n"
    "* This is a comment\r\n"
    "002  REEL02   V     D 030    01:00:05:00 01:00:15:00 01:00:10:00 01:00:20:00\r\n"
    "* FROM CLIP NAME: broll.mov\r\n"
    "003  REEL03   A     W 001    01:00:10:00 01:00:20:00 01:00:20:00 01:00:30:00\r\n";

TEST(EdlParser_parse_three_events) {
    auto result = parse_edl(k_test_edl, Rational(25, 1));
    ASSERT_TRUE(result.ok());
    const auto& doc = result.value();

    ASSERT_EQ(doc.title, std::string("Test Project"));
    ASSERT_EQ(doc.drop_frame, false);
    ASSERT_EQ(static_cast<i32>(doc.events.size()), 3);

    // Event 1
    ASSERT_EQ(doc.events[0].event_number, 1);
    ASSERT_EQ(doc.events[0].reel_name, std::string("REEL01"));
    ASSERT_TRUE(doc.events[0].track == EdlEvent::TrackType::Video);
    ASSERT_TRUE(doc.events[0].edit == EdlEvent::EditType::Cut);
    ASSERT_EQ(doc.events[0].src_in.hours(), 1);
    ASSERT_EQ(doc.events[0].src_in.minutes(), 0);
    ASSERT_EQ(doc.events[0].src_in.seconds(), 0);
    ASSERT_EQ(doc.events[0].src_in.frames(), 0);
    ASSERT_EQ(doc.events[0].src_out.seconds(), 10);
    ASSERT_EQ(doc.events[0].clip_name, std::string("interview.mov"));
    ASSERT_EQ(doc.events[0].comment, std::string("This is a comment"));

    // Event 2
    ASSERT_EQ(doc.events[1].event_number, 2);
    ASSERT_EQ(doc.events[1].reel_name, std::string("REEL02"));
    ASSERT_TRUE(doc.events[1].edit == EdlEvent::EditType::Dissolve);
    ASSERT_EQ(doc.events[1].wipe_code, 30);
    ASSERT_EQ(doc.events[1].clip_name, std::string("broll.mov"));

    // Event 3
    ASSERT_EQ(doc.events[2].event_number, 3);
    ASSERT_EQ(doc.events[2].reel_name, std::string("REEL03"));
    ASSERT_TRUE(doc.events[2].track == EdlEvent::TrackType::Audio);
    ASSERT_TRUE(doc.events[2].edit == EdlEvent::EditType::Wipe);
    ASSERT_EQ(doc.events[2].wipe_code, 1);

    return true;
}

TEST(EdlParser_timecodes_correct) {
    auto result = parse_edl(k_test_edl, Rational(25, 1));
    ASSERT_TRUE(result.ok());
    const auto& doc = result.value();

    // Event 2: src_in = 01:00:05:00, rec_out = 01:00:20:00
    ASSERT_EQ(doc.events[1].src_in.hours(), 1);
    ASSERT_EQ(doc.events[1].src_in.seconds(), 5);
    ASSERT_EQ(doc.events[1].src_out.seconds(), 15);
    ASSERT_EQ(doc.events[1].rec_in.seconds(), 10);
    ASSERT_EQ(doc.events[1].rec_out.seconds(), 20);

    return true;
}

TEST(EdlParser_export_roundtrip) {
    auto result = parse_edl(k_test_edl, Rational(25, 1));
    ASSERT_TRUE(result.ok());
    const auto& doc = result.value();

    std::string exported = export_edl(doc);

    // Re-parse the exported EDL
    auto result2 = parse_edl(exported, Rational(25, 1));
    ASSERT_TRUE(result2.ok());
    const auto& doc2 = result2.value();

    ASSERT_EQ(doc2.title, doc.title);
    ASSERT_EQ(static_cast<i32>(doc2.events.size()), static_cast<i32>(doc.events.size()));

    for (i32 i = 0; i < static_cast<i32>(doc.events.size()); ++i) {
        ASSERT_EQ(doc2.events[i].event_number, doc.events[i].event_number);
        ASSERT_EQ(doc2.events[i].reel_name, doc.events[i].reel_name);
        ASSERT_EQ(doc2.events[i].clip_name, doc.events[i].clip_name);
    }

    return true;
}

TEST(EdlParser_dissolve_wipe_parsing) {
    const char* edl =
        "TITLE: Transitions\r\n"
        "\r\n"
        "001  REEL01   V     D 060    00:00:00:00 00:00:10:00 00:00:00:00 00:00:10:00\r\n"
        "002  REEL02   V     W 015    00:00:05:00 00:00:15:00 00:00:10:00 00:00:20:00\r\n";

    auto result = parse_edl(edl, Rational(24, 1));
    ASSERT_TRUE(result.ok());
    const auto& doc = result.value();

    ASSERT_EQ(static_cast<i32>(doc.events.size()), 2);
    ASSERT_TRUE(doc.events[0].edit == EdlEvent::EditType::Dissolve);
    ASSERT_EQ(doc.events[0].wipe_code, 60);
    ASSERT_TRUE(doc.events[1].edit == EdlEvent::EditType::Wipe);
    ASSERT_EQ(doc.events[1].wipe_code, 15);

    return true;
}

TEST(EdlParser_drop_frame) {
    const char* edl =
        "TITLE: DF Test\r\n"
        "FCM: DROP FRAME\r\n"
        "\r\n"
        "001  REEL01   V     C        01:00:00;00 01:00:10;00 01:00:00;00 01:00:10;00\r\n";

    auto result = parse_edl(edl, Rational(30000, 1001));
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().drop_frame);
    ASSERT_TRUE(result.value().events[0].src_in.is_drop_frame());

    return true;
}

// ============================================================
// XML Exchange
// ============================================================

static const char* k_test_fcpxml =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<!DOCTYPE xmeml>\n"
    "<xmeml version=\"5\">\n"
    "  <name>Test Project</name>\n"
    "  <sequence>\n"
    "    <name>Main Sequence</name>\n"
    "    <duration>1000</duration>\n"
    "    <rate>\n"
    "      <timebase>24</timebase>\n"
    "      <ntsc>FALSE</ntsc>\n"
    "    </rate>\n"
    "    <media>\n"
    "      <video>\n"
    "        <track>\n"
    "          <clipitem>\n"
    "            <name>Clip A</name>\n"
    "            <start>0</start>\n"
    "            <end>100</end>\n"
    "            <duration>100</duration>\n"
    "            <in>0</in>\n"
    "            <out>100</out>\n"
    "            <file>\n"
    "              <pathurl>file:///media/clip_a.mov</pathurl>\n"
    "            </file>\n"
    "          </clipitem>\n"
    "          <clipitem>\n"
    "            <name>Clip B</name>\n"
    "            <start>100</start>\n"
    "            <end>250</end>\n"
    "            <duration>150</duration>\n"
    "            <in>10</in>\n"
    "            <out>160</out>\n"
    "            <file>\n"
    "              <pathurl>file:///media/clip_b.mov</pathurl>\n"
    "            </file>\n"
    "          </clipitem>\n"
    "        </track>\n"
    "      </video>\n"
    "      <audio>\n"
    "        <track>\n"
    "          <clipitem>\n"
    "            <name>Audio A</name>\n"
    "            <start>0</start>\n"
    "            <end>100</end>\n"
    "            <duration>100</duration>\n"
    "            <in>0</in>\n"
    "            <out>100</out>\n"
    "          </clipitem>\n"
    "        </track>\n"
    "      </audio>\n"
    "    </media>\n"
    "  </sequence>\n"
    "</xmeml>\n";

TEST(XmlExchange_parse_basic) {
    auto result = parse_fcpxml(k_test_fcpxml);
    ASSERT_TRUE(result.ok());
    const auto& proj = result.value();

    ASSERT_EQ(proj.name, std::string("Test Project"));
    ASSERT_EQ(static_cast<i32>(proj.sequences.size()), 1);

    const auto& seq = proj.sequences[0];
    ASSERT_EQ(seq.name, std::string("Main Sequence"));
    ASSERT_EQ(seq.frame_rate.num(), static_cast<i64>(24));
    ASSERT_EQ(seq.duration.num(), static_cast<i64>(1000));

    return true;
}

TEST(XmlExchange_parse_clips) {
    auto result = parse_fcpxml(k_test_fcpxml);
    ASSERT_TRUE(result.ok());
    const auto& seq = result.value().sequences[0];

    ASSERT_EQ(static_cast<i32>(seq.video_clips.size()), 2);
    ASSERT_EQ(seq.video_clips[0].name, std::string("Clip A"));
    ASSERT_EQ(seq.video_clips[0].start.num(), static_cast<i64>(0));
    ASSERT_EQ(seq.video_clips[0].duration.num(), static_cast<i64>(100));
    ASSERT_EQ(seq.video_clips[0].file_path, std::string("file:///media/clip_a.mov"));

    ASSERT_EQ(seq.video_clips[1].name, std::string("Clip B"));
    ASSERT_EQ(seq.video_clips[1].start.num(), static_cast<i64>(100));
    ASSERT_EQ(seq.video_clips[1].duration.num(), static_cast<i64>(150));
    ASSERT_EQ(seq.video_clips[1].in_point.num(), static_cast<i64>(10));
    ASSERT_EQ(seq.video_clips[1].out_point.num(), static_cast<i64>(160));

    ASSERT_EQ(static_cast<i32>(seq.audio_clips.size()), 1);
    ASSERT_EQ(seq.audio_clips[0].name, std::string("Audio A"));

    return true;
}

TEST(XmlExchange_media_files_collected) {
    auto result = parse_fcpxml(k_test_fcpxml);
    ASSERT_TRUE(result.ok());
    const auto& proj = result.value();

    ASSERT_EQ(static_cast<i32>(proj.media_files.size()), 2);

    return true;
}

TEST(XmlExchange_export_roundtrip) {
    auto result = parse_fcpxml(k_test_fcpxml);
    ASSERT_TRUE(result.ok());
    const auto& proj = result.value();

    std::string exported = export_fcpxml(proj);

    // Re-parse
    auto result2 = parse_fcpxml(exported);
    ASSERT_TRUE(result2.ok());
    const auto& proj2 = result2.value();

    ASSERT_EQ(static_cast<i32>(proj2.sequences.size()), 1);
    ASSERT_EQ(static_cast<i32>(proj2.sequences[0].video_clips.size()), 2);
    ASSERT_EQ(proj2.sequences[0].video_clips[0].name, std::string("Clip A"));
    ASSERT_EQ(proj2.sequences[0].video_clips[1].name, std::string("Clip B"));

    return true;
}

TEST(XmlExchange_invalid_content) {
    auto result = parse_fcpxml("this is not xml at all");
    ASSERT_TRUE(!result.ok());

    return true;
}

// ============================================================
// Scene Detect
// ============================================================

TEST(SceneDetect_identical_frames_no_cut) {
    // Create two identical black frames
    auto img_a = img::Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(img_a.ok());
    img_a.value()->fill(0.0f, 0.0f, 0.0f, 1.0f);

    auto img_b = img_a.value()->clone();

    std::vector<std::shared_ptr<img::Image>> frames = { img_a.value(), img_b };

    auto result = detect_scenes(frames, Rational(25, 1));
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(static_cast<i32>(result.value().size()), 0);

    return true;
}

TEST(SceneDetect_different_frames_cut_detected) {
    // Black frame and white frame should produce a hard cut
    auto img_a = img::Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(img_a.ok());
    img_a.value()->fill(0.0f, 0.0f, 0.0f, 1.0f);

    auto img_b = img::Image::create(16, 16, PixelFormat::RGBA8);
    ASSERT_TRUE(img_b.ok());
    img_b.value()->fill(1.0f, 1.0f, 1.0f, 1.0f);

    std::vector<std::shared_ptr<img::Image>> frames = { img_a.value(), img_b.value() };

    SceneDetectParams params;
    params.min_scene_length = 1;
    auto result = detect_scenes(frames, Rational(25, 1), params);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(static_cast<i32>(result.value().size()) >= 1);
    ASSERT_TRUE(result.value()[0].type == SceneCut::Type::HardCut);

    return true;
}

TEST(SceneDetect_compute_frame_difference_identical) {
    auto img_a = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img_a.ok());
    img_a.value()->fill(0.5f, 0.5f, 0.5f, 1.0f);

    auto img_b = img_a.value()->clone();

    f32 diff = compute_frame_difference(*img_a.value(), *img_b);
    ASSERT_NEAR(diff, 0.0f, 0.01f);

    return true;
}

TEST(SceneDetect_compute_frame_difference_different) {
    auto img_a = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img_a.ok());
    img_a.value()->fill(0.0f, 0.0f, 0.0f, 1.0f);

    auto img_b = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img_b.ok());
    img_b.value()->fill(1.0f, 1.0f, 1.0f, 1.0f);

    f32 diff = compute_frame_difference(*img_a.value(), *img_b.value());
    ASSERT_TRUE(diff > 10.0f);

    return true;
}

TEST(SceneDetect_is_fade_black_frame) {
    auto img = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img.ok());
    img.value()->fill(0.0f, 0.0f, 0.0f, 1.0f);

    ASSERT_TRUE(is_fade(*img.value()));

    return true;
}

TEST(SceneDetect_is_fade_white_frame) {
    auto img = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img.ok());
    img.value()->fill(1.0f, 1.0f, 1.0f, 1.0f);

    ASSERT_TRUE(is_fade(*img.value()));

    return true;
}

TEST(SceneDetect_is_fade_normal_frame) {
    auto img = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img.ok());
    img.value()->fill(0.5f, 0.5f, 0.5f, 1.0f);

    ASSERT_TRUE(!is_fade(*img.value()));

    return true;
}

// ============================================================
// Relink Engine
// ============================================================

TEST(Relink_add_references_and_check_missing) {
    RelinkEngine engine;
    engine.add_reference("/nonexistent/path/clip_a.mov", 1024);
    engine.add_reference("/nonexistent/path/clip_b.mov", 2048);

    ASSERT_EQ(engine.total_count(), 2);

    engine.check_all();

    ASSERT_EQ(engine.missing_count(), 2);
    ASSERT_EQ(engine.found_count(), 0);

    auto missing = engine.missing_entries();
    ASSERT_EQ(static_cast<i32>(missing.size()), 2);

    return true;
}

TEST(Relink_manual_relink) {
    namespace fs = std::filesystem;

    // Create a temp file to relink to
    std::string temp_dir = (fs::temp_directory_path() / "hola_relink_test").string();
    fs::create_directories(temp_dir);
    std::string temp_file = (fs::path(temp_dir) / "clip_a.mov").string();
    { std::ofstream f(temp_file); f << "dummy"; }

    RelinkEngine engine;
    engine.add_reference("/original/path/clip_a.mov");

    engine.check_all();
    ASSERT_EQ(engine.missing_count(), 1);

    auto result = engine.relink("/original/path/clip_a.mov", temp_file);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(engine.missing_count(), 0);
    ASSERT_EQ(engine.found_count(), 1);

    auto map = engine.relink_map();
    ASSERT_EQ(static_cast<i32>(map.size()), 1);
    ASSERT_TRUE(map.count("/original/path/clip_a.mov") > 0);

    // Cleanup
    fs::remove_all(temp_dir);

    return true;
}

TEST(Relink_search_directory_finds_file) {
    namespace fs = std::filesystem;

    std::string temp_dir = (fs::temp_directory_path() / "hola_relink_search").string();
    fs::create_directories(temp_dir);
    std::string temp_file = (fs::path(temp_dir) / "footage.mov").string();
    { std::ofstream f(temp_file); f << "video data"; }

    RelinkEngine engine;
    engine.add_reference("/old/project/footage.mov");

    engine.check_all();
    ASSERT_EQ(engine.missing_count(), 1);

    auto result = engine.search_directory(temp_dir);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 1);
    ASSERT_EQ(engine.missing_count(), 0);

    // Cleanup
    fs::remove_all(temp_dir);

    return true;
}

TEST(Relink_auto_relink_multiple_paths) {
    namespace fs = std::filesystem;

    std::string dir1 = (fs::temp_directory_path() / "hola_relink_auto1").string();
    std::string dir2 = (fs::temp_directory_path() / "hola_relink_auto2").string();
    fs::create_directories(dir1);
    fs::create_directories(dir2);

    { std::ofstream f((fs::path(dir1) / "alpha.mov").string()); f << "a"; }
    { std::ofstream f((fs::path(dir2) / "beta.mov").string()); f << "b"; }

    RelinkEngine engine;
    engine.add_reference("/missing/alpha.mov");
    engine.add_reference("/missing/beta.mov");

    engine.check_all();
    ASSERT_EQ(engine.missing_count(), 2);

    auto result = engine.auto_relink({dir1, dir2});
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value(), 2);
    ASSERT_EQ(engine.missing_count(), 0);

    // Cleanup
    fs::remove_all(dir1);
    fs::remove_all(dir2);

    return true;
}

TEST(Relink_relink_nonexistent_target_fails) {
    RelinkEngine engine;
    engine.add_reference("/original/clip.mov");

    auto result = engine.relink("/original/clip.mov", "/does/not/exist.mov");
    ASSERT_TRUE(!result.ok());

    return true;
}

TEST(Relink_missing_entries_returns_correct_pointers) {
    RelinkEngine engine;
    engine.add_reference("/a.mov");
    engine.add_reference("/b.mov");
    engine.add_reference("/c.mov");

    engine.check_all();
    auto missing = engine.missing_entries();
    ASSERT_EQ(static_cast<i32>(missing.size()), 3);

    for (const auto* entry : missing) {
        ASSERT_TRUE(entry->status == RelinkEntry::Status::Missing);
    }

    return true;
}
