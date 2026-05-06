// test_workflow.cpp - Timecode (conform module) unit tests
#include "test_framework.h"
#include "hola/app/media_pool.h"
#include "hola/workflow/collaboration.h"
#include "hola/workflow/conform.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>

using namespace hola;

namespace {

std::string make_file_uri(const std::filesystem::path& path) {
    constexpr char kHex[] = "0123456789ABCDEF";

    const std::string generic = path.lexically_normal().generic_string();
    std::string encoded;
    encoded.reserve(generic.size() + 8);
    for (unsigned char ch : generic) {
        if (std::isalnum(ch) || ch == '/' || ch == ':' || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
            encoded.push_back(static_cast<char>(ch));
            continue;
        }

        encoded.push_back('%');
        encoded.push_back(kHex[(ch >> 4) & 0x0F]);
        encoded.push_back(kHex[ch & 0x0F]);
    }

    if (encoded.size() >= 2 && std::isalpha(static_cast<unsigned char>(encoded[0])) && encoded[1] == ':') {
        return "file:///" + encoded;
    }
    return "file://" + encoded;
}

std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream file(path);
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
}

} // namespace

TEST(Timecode_construction) {
    Timecode tc(1, 2, 3, 4, Rational{24, 1});
    ASSERT_EQ(tc.hours(),   1);
    ASSERT_EQ(tc.minutes(), 2);
    ASSERT_EQ(tc.seconds(), 3);
    ASSERT_EQ(tc.frames(),  4);
    ASSERT_EQ(tc.to_string(), std::string("01:02:03:04"));
    return true;
}

TEST(Timecode_from_frame_zero) {
    Timecode tc = Timecode::from_frame(0, Rational{24, 1}, false);
    ASSERT_EQ(tc.to_string(), std::string("00:00:00:00"));
    return true;
}

TEST(Timecode_from_frame_one_second) {
    Timecode tc = Timecode::from_frame(24, Rational{24, 1}, false);
    ASSERT_EQ(tc.to_string(), std::string("00:00:01:00"));
    return true;
}

TEST(Timecode_to_frame_roundtrip) {
    for (i64 n = 0; n < 240; ++n) {
        Timecode tc = Timecode::from_frame(n, Rational{24, 1}, false);
        ASSERT_EQ(tc.to_frame(), n);
    }
    return true;
}

TEST(Timecode_addition) {
    Timecode a(0, 0, 1, 0, Rational{24, 1});   // 00:00:01:00
    Timecode b(0, 0, 2, 12, Rational{24, 1});   // 00:00:02:12
    Timecode sum = a + b;                        // 00:00:03:12
    ASSERT_EQ(sum.hours(),   0);
    ASSERT_EQ(sum.minutes(), 0);
    ASSERT_EQ(sum.seconds(), 3);
    ASSERT_EQ(sum.frames(), 12);
    return true;
}

TEST(Timecode_comparison) {
    Timecode a(0, 0, 1, 0, Rational{24, 1});
    Timecode b(0, 0, 2, 0, Rational{24, 1});
    ASSERT_TRUE(a < b);
    ASSERT_TRUE(!(b < a));
    ASSERT_TRUE(a == a);
    ASSERT_TRUE(!(a == b));
    return true;
}

TEST(Timecode_from_string) {
    Timecode tc = Timecode::from_string("01:00:00:00", Rational{24, 1});
    ASSERT_EQ(tc.hours(),   1);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(),  0);
    ASSERT_EQ(tc.to_frame(), static_cast<i64>(1 * 60 * 60 * 24));
    return true;
}

TEST(Collaboration_lock_region_uses_stable_id) {
    CollaborationManager manager;
    manager.set_local_user({"local-user", "Local User", "#ff6600", true});

    bool locked = manager.lock_region("V1", TimeRange(Rational(0), Rational(10)), "trim");
    ASSERT_TRUE(locked);
    ASSERT_EQ(manager.all_locks().size(), 1u);
    ASSERT_TRUE(!manager.all_locks()[0].uid.is_nil());
    ASSERT_TRUE(manager.unlock_region(manager.all_locks()[0].uid));
    ASSERT_EQ(manager.all_locks().size(), 0u);
    return true;
}

TEST(BatchRenderManager_job_uses_stable_id) {
    BatchRenderManager manager;
    BatchRenderManager::RenderJob job;
    job.name = "Render 01";
    job.output_path = "output.mp4";
    job.frame_rate = Rational(24, 1);
    job.range = TimeRange(Rational(0), Rational(24));

    StableId job_id = manager.add_job(job);
    ASSERT_TRUE(!job_id.is_nil());

    auto* stored = manager.find_job(job_id);
    ASSERT_TRUE(stored != nullptr);
    ASSERT_EQ(stored->uid, job_id);
    ASSERT_EQ(manager.current_job_uid(), StableId{});
    return true;
}

TEST(ConformEngine_conform_from_edl_creates_tracks_and_imports_media) {
    namespace fs = std::filesystem;

    const Rational fps(24, 1);
    const fs::path temp_dir = fs::temp_directory_path() / "hola_conform_engine_tracks";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path video_file = temp_dir / "reel_a.mov";
    const fs::path audio_file = temp_dir / "reel_audio.wav";
    { std::ofstream(video_file.string()) << "video"; }
    { std::ofstream(audio_file.string()) << "audio"; }

    EDLParser::EDLData edl;
    edl.title = "Conform Test";
    edl.fps = fps;

    EDLParser::EDLEvent video_event;
    video_event.event_number = 1;
    video_event.reel_name = "REEL_A";
    video_event.track_type = "V";
    video_event.edit_type = "C";
    video_event.from_clip_name = "reel_a.mov";
    video_event.source_in = Timecode(0, 0, 10, 0, fps);
    video_event.source_out = Timecode(0, 0, 15, 0, fps);
    video_event.record_in = Timecode(0, 0, 0, 0, fps);
    video_event.record_out = Timecode(0, 0, 5, 0, fps);
    edl.events.push_back(video_event);

    EDLParser::EDLEvent audio_event;
    audio_event.event_number = 2;
    audio_event.reel_name = "REEL_AUDIO";
    audio_event.track_type = "A2";
    audio_event.edit_type = "C";
    audio_event.from_clip_name = "reel_audio.wav";
    audio_event.source_in = Timecode(0, 0, 1, 0, fps);
    audio_event.source_out = Timecode(0, 0, 6, 0, fps);
    audio_event.record_in = Timecode(0, 0, 0, 0, fps);
    audio_event.record_out = Timecode(0, 0, 5, 0, fps);
    edl.events.push_back(audio_event);

    ConformEngine engine;
    engine.add_search_path(temp_dir.string());

    TimelineNode timeline;
    MediaPool pool;
    const auto results = engine.conform_from_edl(edl, timeline, pool);

    ASSERT_EQ(results.size(), 2u);
    ASSERT_TRUE(results[0].matched);
    ASSERT_TRUE(results[1].matched);
    ASSERT_EQ(results[0].matched_file_path, video_file.string());
    ASSERT_EQ(results[1].matched_file_path, audio_file.string());

    ASSERT_EQ(pool.total_count(), 2);
    ASSERT_TRUE(pool.find_by_path(video_file.string()) != nullptr);
    ASSERT_TRUE(pool.find_by_path(audio_file.string()) != nullptr);

    ASSERT_EQ(timeline.video_tracks().size(), 1u);
    ASSERT_EQ(timeline.audio_tracks().size(), 2u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips().size(), 1u);
    ASSERT_EQ(timeline.audio_tracks()[1]->clips().size(), 1u);

    const auto& video_clip = timeline.video_tracks()[0]->clips()[0];
    ASSERT_EQ(video_clip->media_path(), video_file.string());
    ASSERT_EQ(video_clip->in_point(), Rational(0));
    ASSERT_EQ(video_clip->out_point(), Rational(5));
    ASSERT_EQ(video_clip->media_in(), Rational(10));

    const auto& audio_clip = timeline.audio_tracks()[1]->clips()[0];
    ASSERT_EQ(audio_clip->media_path(), audio_file.string());
    ASSERT_EQ(audio_clip->out_point(), Rational(5));

    fs::remove_all(temp_dir);
    return true;
}

TEST(ConformEngine_manual_relink_overrides_search_lookup) {
    namespace fs = std::filesystem;

    const Rational fps(24, 1);
    const fs::path temp_dir = fs::temp_directory_path() / "hola_conform_engine_manual";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path media_file = temp_dir / "manual_source.mov";
    { std::ofstream(media_file.string()) << "manual"; }

    EDLParser::EDLData edl;
    edl.title = "Manual Relink";
    edl.fps = fps;

    EDLParser::EDLEvent event;
    event.event_number = 1;
    event.reel_name = "MANUAL_REEL";
    event.track_type = "V";
    event.edit_type = "C";
    event.record_in = Timecode(0, 0, 0, 0, fps);
    event.record_out = Timecode(0, 0, 2, 0, fps);
    event.source_in = Timecode(0, 0, 3, 0, fps);
    event.source_out = Timecode(0, 0, 5, 0, fps);
    edl.events.push_back(event);

    ConformEngine engine;
    ASSERT_TRUE(engine.relink("MANUAL_REEL", media_file.string()));

    TimelineNode timeline;
    MediaPool pool;
    const auto results = engine.conform_from_edl(edl, timeline, pool);

    ASSERT_EQ(results.size(), 1u);
    ASSERT_TRUE(results[0].matched);
    ASSERT_EQ(results[0].matched_file_path, media_file.string());
    ASSERT_EQ(timeline.video_tracks().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->media_path(), media_file.string());
    ASSERT_TRUE(pool.find_by_path(media_file.string()) != nullptr);

    fs::remove_all(temp_dir);
    return true;
}

TEST(XMLExchange_import_fcp_xml_populates_timeline_and_pool) {
    namespace fs = std::filesystem;

    const fs::path temp_dir = fs::temp_directory_path() / "hola_xml_exchange_import_fcp";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path video_file = temp_dir / "shot_a.mov";
    const fs::path audio_file = temp_dir / "shot_a.wav";
    { std::ofstream(video_file.string()) << "video"; }
    { std::ofstream(audio_file.string()) << "audio"; }

    const fs::path xml_file = temp_dir / "timeline.xml";
    std::ofstream xml(xml_file.string());
    xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<!DOCTYPE xmeml>\n"
        << "<xmeml version=\"5\">\n"
        << "  <name>Import Test</name>\n"
        << "  <sequence>\n"
        << "    <name>Main Sequence</name>\n"
        << "    <duration>120</duration>\n"
        << "    <rate><timebase>24</timebase><ntsc>FALSE</ntsc></rate>\n"
        << "    <media>\n"
        << "      <video>\n"
        << "        <track>\n"
        << "          <clipitem>\n"
        << "            <name>Shot A</name>\n"
        << "            <start>0</start>\n"
        << "            <end>120</end>\n"
        << "            <duration>120</duration>\n"
        << "            <in>24</in>\n"
        << "            <out>144</out>\n"
        << "            <file><pathurl>" << make_file_uri(video_file) << "</pathurl></file>\n"
        << "          </clipitem>\n"
        << "        </track>\n"
        << "      </video>\n"
        << "      <audio>\n"
        << "        <track>\n"
        << "          <clipitem>\n"
        << "            <name>Shot A Audio</name>\n"
        << "            <start>0</start>\n"
        << "            <end>120</end>\n"
        << "            <duration>120</duration>\n"
        << "            <in>0</in>\n"
        << "            <out>120</out>\n"
        << "            <file><pathurl>" << make_file_uri(audio_file) << "</pathurl></file>\n"
        << "          </clipitem>\n"
        << "        </track>\n"
        << "      </audio>\n"
        << "    </media>\n"
        << "  </sequence>\n"
        << "</xmeml>\n";
    xml.close();

    TimelineNode timeline;
    MediaPool pool;
    ASSERT_TRUE(XMLExchange::import_fcp_xml(xml_file.string(), timeline, pool));
    ASSERT_EQ(timeline.frame_rate(), Rational(24, 1));
    ASSERT_EQ(timeline.video_tracks().size(), 1u);
    ASSERT_EQ(timeline.audio_tracks().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips().size(), 1u);
    ASSERT_EQ(timeline.audio_tracks()[0]->clips().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->media_path(), video_file.string());
    ASSERT_EQ(timeline.audio_tracks()[0]->clips()[0]->media_path(), audio_file.string());
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->media_in(), Rational(1));
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->out_point(), Rational(5));
    ASSERT_EQ(pool.total_count(), 2);
    ASSERT_TRUE(pool.find_by_path(video_file.string()) != nullptr);
    ASSERT_TRUE(pool.find_by_path(audio_file.string()) != nullptr);

    fs::remove_all(temp_dir);
    return true;
}

TEST(XMLExchange_export_fcp_xml_roundtrips_public_api) {
    namespace fs = std::filesystem;

    const fs::path temp_dir = fs::temp_directory_path() / "hola_xml_exchange_export_fcp";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path video_file = temp_dir / "export_video.mov";
    const fs::path audio_file = temp_dir / "export_audio.wav";
    const fs::path xml_file = temp_dir / "exported.xml";
    { std::ofstream(video_file.string()) << "video"; }
    { std::ofstream(audio_file.string()) << "audio"; }

    TimelineNode timeline;
    timeline.set_frame_rate(Rational(24, 1));
    auto video_params = timeline.video_params();
    video_params.width = 1280;
    video_params.height = 720;
    timeline.set_video_params(video_params);

    auto* video_track = timeline.add_video_track("V1");
    auto video_clip = std::make_shared<ClipNode>();
    video_clip->set_label("Export Video");
    video_clip->set_media_path(video_file.string());
    video_clip->set_in_point(Rational(0));
    video_clip->set_out_point(Rational(5));
    video_clip->set_media_in(Rational(1));
    video_track->add_clip(video_clip);

    auto* audio_track = timeline.add_audio_track("A1");
    auto audio_clip = std::make_shared<ClipNode>();
    audio_clip->set_label("Export Audio");
    audio_clip->set_media_path(audio_file.string());
    audio_clip->set_in_point(Rational(0));
    audio_clip->set_out_point(Rational(5));
    audio_clip->set_media_in(Rational(0));
    audio_track->add_clip(audio_clip);

    MediaPool pool;
    pool.import_file(video_file.string());
    pool.import_file(audio_file.string());

    ASSERT_TRUE(XMLExchange::export_fcp_xml(xml_file.string(), timeline, pool));
    const std::string xml_text = read_text_file(xml_file);
    ASSERT_TRUE(xml_text.find("<xmeml") != std::string::npos);
    ASSERT_TRUE(xml_text.find("Export Video") != std::string::npos);

    TimelineNode imported;
    MediaPool imported_pool;
    ASSERT_TRUE(XMLExchange::import_fcp_xml(xml_file.string(), imported, imported_pool));
    ASSERT_EQ(imported.video_tracks().size(), 1u);
    ASSERT_EQ(imported.audio_tracks().size(), 1u);
    ASSERT_EQ(imported.video_tracks()[0]->clips()[0]->media_path(), video_file.string());
    ASSERT_EQ(imported.video_tracks()[0]->clips()[0]->media_in(), Rational(1));
    ASSERT_EQ(imported.audio_tracks()[0]->clips()[0]->media_path(), audio_file.string());

    fs::remove_all(temp_dir);
    return true;
}

TEST(XMLExchange_import_fcpxml_populates_timeline_and_pool) {
    namespace fs = std::filesystem;

    const fs::path temp_dir = fs::temp_directory_path() / "hola_xml_exchange_import_fcpxml";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path video_file = temp_dir / "modern_video.mov";
    const fs::path audio_file = temp_dir / "modern_audio.wav";
    const fs::path xml_file = temp_dir / "modern.fcpxml";
    { std::ofstream(video_file.string()) << "video"; }
    { std::ofstream(audio_file.string()) << "audio"; }

    std::ofstream xml(xml_file.string());
    xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<!DOCTYPE fcpxml>\n"
        << "<fcpxml version=\"1.10\">\n"
        << "  <resources>\n"
        << "    <format id=\"r1\" frameDuration=\"1/24s\" width=\"1920\" height=\"1080\"/>\n"
        << "    <asset id=\"r2\" src=\"" << make_file_uri(video_file) << "\" hasVideo=\"1\" hasAudio=\"0\"/>\n"
        << "    <asset id=\"r3\" src=\"" << make_file_uri(audio_file) << "\" hasVideo=\"0\" hasAudio=\"1\"/>\n"
        << "  </resources>\n"
        << "  <library>\n"
        << "    <event name=\"Tests\">\n"
        << "      <project name=\"Modern Project\">\n"
        << "        <sequence format=\"r1\" duration=\"5s\">\n"
        << "          <spine>\n"
        << "            <asset-clip name=\"Modern Video\" ref=\"r2\" offset=\"0s\" start=\"1s\" duration=\"5s\"/>\n"
        << "            <asset-clip name=\"Modern Audio\" ref=\"r3\" offset=\"0s\" start=\"0s\" duration=\"5s\"/>\n"
        << "          </spine>\n"
        << "        </sequence>\n"
        << "      </project>\n"
        << "    </event>\n"
        << "  </library>\n"
        << "</fcpxml>\n";
    xml.close();

    TimelineNode timeline;
    MediaPool pool;
    ASSERT_TRUE(XMLExchange::import_fcpxml(xml_file.string(), timeline, pool));
    ASSERT_EQ(timeline.frame_rate(), Rational(24, 1));
    ASSERT_EQ(timeline.video_tracks().size(), 1u);
    ASSERT_EQ(timeline.audio_tracks().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->media_path(), video_file.string());
    ASSERT_EQ(timeline.audio_tracks()[0]->clips()[0]->media_path(), audio_file.string());
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->media_in(), Rational(1));
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->out_point(), Rational(5));
    ASSERT_EQ(pool.total_count(), 2);

    fs::remove_all(temp_dir);
    return true;
}

TEST(XMLExchange_export_fcpxml_roundtrips_public_api) {
    namespace fs = std::filesystem;

    const fs::path temp_dir = fs::temp_directory_path() / "hola_xml_exchange_export_fcpxml";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path video_file = temp_dir / "fcpx_video.mov";
    const fs::path audio_file = temp_dir / "fcpx_audio.wav";
    const fs::path xml_file = temp_dir / "exported.fcpxml";
    { std::ofstream(video_file.string()) << "video"; }
    { std::ofstream(audio_file.string()) << "audio"; }

    TimelineNode timeline;
    timeline.set_frame_rate(Rational(24, 1));

    auto* video_track = timeline.add_video_track("V1");
    auto video_clip = std::make_shared<ClipNode>();
    video_clip->set_label("Primary Video");
    video_clip->set_media_path(video_file.string());
    video_clip->set_in_point(Rational(0));
    video_clip->set_out_point(Rational(4));
    video_clip->set_media_in(Rational(2));
    video_track->add_clip(video_clip);

    auto* audio_track = timeline.add_audio_track("A1");
    auto audio_clip = std::make_shared<ClipNode>();
    audio_clip->set_label("Primary Audio");
    audio_clip->set_media_path(audio_file.string());
    audio_clip->set_in_point(Rational(0));
    audio_clip->set_out_point(Rational(4));
    audio_clip->set_media_in(Rational(0));
    audio_track->add_clip(audio_clip);

    MediaPool pool;
    pool.import_file(video_file.string());
    pool.import_file(audio_file.string());

    ASSERT_TRUE(XMLExchange::export_fcpxml(xml_file.string(), timeline, pool));
    const std::string xml_text = read_text_file(xml_file);
    ASSERT_TRUE(xml_text.find("<fcpxml") != std::string::npos);
    ASSERT_TRUE(xml_text.find("<asset-clip") != std::string::npos);

    TimelineNode imported;
    MediaPool imported_pool;
    ASSERT_TRUE(XMLExchange::import_fcpxml(xml_file.string(), imported, imported_pool));
    ASSERT_EQ(imported.video_tracks().size(), 1u);
    ASSERT_EQ(imported.audio_tracks().size(), 1u);
    ASSERT_EQ(imported.video_tracks()[0]->clips()[0]->media_path(), video_file.string());
    ASSERT_EQ(imported.video_tracks()[0]->clips()[0]->media_in(), Rational(2));
    ASSERT_EQ(imported.audio_tracks()[0]->clips()[0]->media_path(), audio_file.string());

    fs::remove_all(temp_dir);
    return true;
}

TEST(XMLExchange_import_resolve_xml_accepts_wrapped_xmeml) {
    namespace fs = std::filesystem;

    const fs::path temp_dir = fs::temp_directory_path() / "hola_xml_exchange_resolve_wrapper";
    fs::remove_all(temp_dir);
    fs::create_directories(temp_dir);

    const fs::path video_file = temp_dir / "resolve_clip.mov";
    const fs::path xml_file = temp_dir / "resolve.xml";
    { std::ofstream(video_file.string()) << "video"; }

    std::ofstream xml(xml_file.string());
    xml << "<DaVinciResolve>\n"
        << "  <xmeml version=\"5\">\n"
        << "    <sequence>\n"
        << "      <name>Resolve Sequence</name>\n"
        << "      <duration>48</duration>\n"
        << "      <rate><timebase>24</timebase><ntsc>FALSE</ntsc></rate>\n"
        << "      <media>\n"
        << "        <video>\n"
        << "          <track>\n"
        << "            <clipitem>\n"
        << "              <name>Resolve Clip</name>\n"
        << "              <start>0</start>\n"
        << "              <end>48</end>\n"
        << "              <duration>48</duration>\n"
        << "              <in>0</in>\n"
        << "              <out>48</out>\n"
        << "              <file><pathurl>" << make_file_uri(video_file) << "</pathurl></file>\n"
        << "            </clipitem>\n"
        << "          </track>\n"
        << "        </video>\n"
        << "      </media>\n"
        << "    </sequence>\n"
        << "  </xmeml>\n"
        << "</DaVinciResolve>\n";
    xml.close();

    TimelineNode timeline;
    MediaPool pool;
    ASSERT_TRUE(XMLExchange::import_resolve_xml(xml_file.string(), timeline, pool));
    ASSERT_EQ(timeline.video_tracks().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips().size(), 1u);
    ASSERT_EQ(timeline.video_tracks()[0]->clips()[0]->media_path(), video_file.string());

    fs::remove_all(temp_dir);
    return true;
}
