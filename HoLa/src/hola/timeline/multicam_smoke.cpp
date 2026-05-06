#include "hola/timeline/multicam.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace hola;

namespace {
namespace fs = std::filesystem;

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

CameraAngle make_angle(std::string name,
                       std::string path,
                       Rational sync_offset = Rational(0),
                       bool use_audio = false) {
    CameraAngle angle;
    angle.name = std::move(name);
    angle.media_path = std::move(path);
    angle.sync_offset = sync_offset;
    angle.use_audio = use_audio;
    return angle;
}

void write_u16_le(std::ofstream& stream, u16 value) {
    stream.put(static_cast<char>(value & 0xff));
    stream.put(static_cast<char>((value >> 8) & 0xff));
}

void write_u32_le(std::ofstream& stream, u32 value) {
    stream.put(static_cast<char>(value & 0xff));
    stream.put(static_cast<char>((value >> 8) & 0xff));
    stream.put(static_cast<char>((value >> 16) & 0xff));
    stream.put(static_cast<char>((value >> 24) & 0xff));
}

void write_test_bmp(const fs::path& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        fail("failed to create test BMP: " + path.string());
    }

    constexpr u32 k_file_size = 58;
    constexpr u32 k_pixel_offset = 54;
    constexpr u32 k_dib_size = 40;
    constexpr u32 k_image_size = 4;

    out.put('B');
    out.put('M');
    write_u32_le(out, k_file_size);
    write_u16_le(out, 0);
    write_u16_le(out, 0);
    write_u32_le(out, k_pixel_offset);
    write_u32_le(out, k_dib_size);
    write_u32_le(out, 1);
    write_u32_le(out, 1);
    write_u16_le(out, 1);
    write_u16_le(out, 24);
    write_u32_le(out, 0);
    write_u32_le(out, k_image_size);
    write_u32_le(out, 2835);
    write_u32_le(out, 2835);
    write_u32_le(out, 0);
    write_u32_le(out, 0);

    out.put(static_cast<char>(0xff));
    out.put(static_cast<char>(0xff));
    out.put(static_cast<char>(0xff));
    out.put(static_cast<char>(0x00));
}

void assert_angle_reindex_and_cuts() {
    MulticamClipNode clip;
    clip.set_in_point(Rational(0));
    clip.set_out_point(Rational(12, 1));
    clip.set_media_in(Rational(10, 1));

    clip.add_angle(make_angle("A", "a.mov", Rational(0)));
    clip.add_angle(make_angle("B", "b.mov", Rational(2, 1)));
    clip.add_angle(make_angle("C", "c.mov", Rational(4, 1), true));

    clip.set_active_angle(1);
    clip.set_audio_angle(2);
    clip.add_cut(Rational(5, 1), 2);
    clip.add_cut(Rational(8, 1), 0);

    require(clip.angle_at(Rational(1, 1)) == 1,
            "base angle should remain active before the first cut");
    require(clip.angle_at(Rational(6, 1)) == 2,
            "cut angle should resolve after the cut");
    require(clip.adjust_input_time(Rational(6, 1)) == Rational(20, 1),
            "adjust_input_time should include the active angle sync offset");

    clip.remove_angle(0);

    require(clip.angle_count() == 2,
            "removing an angle should shrink the angle list");
    require(clip.active_angle() == 0,
            "active angle should shift when a lower-index angle is removed");
    require(clip.audio_angle() == 1,
            "audio angle should shift when a lower-index angle is removed");
    require(clip.cuts().size() == 1,
            "cuts targeting a removed angle should be discarded");
    require(clip.cuts()[0].angle_index == 1,
            "remaining cuts should be reindexed after angle removal");
    require(clip.angle_at(Rational(6, 1)) == 1,
            "reindexed cuts should preserve the intended switched angle");
}

void assert_recording_preserves_base_segment() {
    auto clip = std::make_shared<MulticamClipNode>();
    clip->set_in_point(Rational(0));
    clip->set_out_point(Rational(12, 1));
    clip->set_media_in(Rational(3, 1));
    clip->add_angle(make_angle("Wide", "wide.mov", Rational(0)));
    clip->add_angle(make_angle("Close", "close.mov", Rational(1, 1)));
    clip->set_active_angle(0);

    MulticamEditor editor;
    editor.set_clip(clip.get());

    std::vector<i32> switched;
    editor.angle_switched.connect([&switched](i32 angle_index) {
        switched.push_back(angle_index);
    });

    editor.start_recording();
    editor.switch_angle(1, Rational(4, 1));
    editor.stop_recording();

    require(clip->active_angle() == 0,
            "recording should not overwrite the clip base angle");
    require(clip->cuts().size() == 1,
            "recording a switch should append one cut");
    require(switched == std::vector<i32>({1}),
            "angle_switched should report the recorded switch");

    const auto flattened = editor.flatten();
    require(flattened.size() == 2,
            "flatten should split the clip at the recorded cut");

    require(flattened[0]->in_point() == Rational(0) &&
                flattened[0]->out_point() == Rational(4, 1),
            "first flattened segment should cover the base range");
    require(flattened[0]->media_path() == "wide.mov",
            "first flattened segment should use the base angle media");
    require(flattened[0]->media_in() == Rational(3, 1),
            "first flattened segment should preserve the base media in");

    require(flattened[1]->in_point() == Rational(4, 1) &&
                flattened[1]->out_point() == Rational(12, 1),
            "second flattened segment should cover the switched range");
    require(flattened[1]->media_path() == "close.mov",
            "second flattened segment should use the switched angle media");
    require(flattened[1]->media_in() == Rational(8, 1),
            "second flattened segment should include the switched sync offset");
}

void assert_flatten_preserves_enabled_state() {
    auto clip = std::make_shared<MulticamClipNode>();
    clip->set_in_point(Rational(2, 1));
    clip->set_out_point(Rational(6, 1));
    clip->add_angle(make_angle("Only", "only.mov", Rational(0)));
    clip->set_enabled(false);

    MulticamEditor editor;
    editor.set_clip(clip.get());

    const auto flattened = editor.flatten();
    require(flattened.size() == 1,
            "flatten should preserve a single-segment clip when there are no cuts");
    require(!flattened[0]->is_enabled(),
            "flattened clips should inherit the enabled state of the source multicam clip");
}

void assert_source_normalizes_negative_offsets(const fs::path& root) {
    const fs::path source_dir = root / "source";
    fs::create_directories(source_dir);

    const fs::path early_path = source_dir / "early.bmp";
    const fs::path late_path = source_dir / "late.bmp";
    write_test_bmp(early_path);
    write_test_bmp(late_path);

    MulticamSource source;
    source.add_angle(make_angle("Early", early_path.string(), Rational(-1, 2)));
    source.add_angle(make_angle("Late", late_path.string(), Rational(1, 4), true));

    auto clip = source.create_multicam_clip();

    require(source.total_duration() == Rational(7, 4),
            "source total duration should span from the earliest synced start to the latest end");
    require(clip->media_in() == Rational(1, 2),
            "created clips should normalize negative sync offsets into media_in");
    require(clip->out_point() == Rational(7, 4),
            "created clip duration should match the normalized multicam span");
    require(clip->audio_angle() == 1,
            "create_multicam_clip should default audio to the first use_audio angle");

    clip->set_active_angle(0);
    require(clip->adjust_input_time(Rational(0)) == Rational(0),
            "normalized earliest angle should begin at source time zero");

    clip->set_active_angle(1);
    require(clip->adjust_input_time(Rational(0)) == Rational(3, 4),
            "later-starting angles should retain their positive sync offset after normalization");
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "hola_multicam_smoke";
    std::error_code cleanup_ec;
    fs::remove_all(root, cleanup_ec);

    assert_angle_reindex_and_cuts();
    assert_recording_preserves_base_segment();
    assert_flatten_preserves_enabled_state();
    assert_source_normalizes_negative_offsets(root);

    fs::remove_all(root, cleanup_ec);
    std::cout << "multicam_smoke_ok" << std::endl;
    return 0;
}
