#include "hola/text/subtitle.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::text;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_close(f64 actual,
                   f64 expected,
                   f64 tolerance,
                   const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void assert_parse_srt_and_query_entries() {
    const std::string srt =
        "2\n"
        "00:00:02.250 --> 00:00:04,000\n"
        "Second line\n"
        "\n"
        "1\n"
        "00:00:00,500 --> 00:00:02,000\n"
        "First line\n"
        "continued\n";

    const auto track =
        require_ok(SubtitleTrack::parse_srt(srt),
                   "SubtitleTrack::parse_srt should accept comma and dot milliseconds");
    const auto& entries = track.entries();

    require(entries.size() == 2,
            "SRT parsing should produce both subtitle entries");
    require(entries[0].index == 1 && entries[1].index == 2,
            "SRT parsing should preserve entry indices while sorting by start time");
    require(entries[0].text == "First line\ncontinued",
            "SRT parsing should preserve multi-line cue text");
    require_close(entries[0].start_time, 0.5, 1e-6,
                  "SRT parsing should decode cue start times");
    require_close(entries[1].start_time, 2.25, 1e-6,
                  "SRT parsing should support dotted millisecond fallback");

    const SubtitleEntry* early = track.entry_at(1.25);
    require(early != nullptr && early->index == 1,
            "entry_at should find the active cue inside its time span");
    require(track.entry_at(2.0) == nullptr,
            "entry_at should treat cue end times as exclusive");
    const SubtitleEntry* later = track.entry_at(2.5);
    require(later != nullptr && later->index == 2,
            "entry_at should find later cues after a gap");

    const std::string exported = track.to_srt();
    require(exported.find("00:00:00,500 --> 00:00:02,000") != std::string::npos,
            "SRT export should normalize timestamps to comma milliseconds");
    require(exported.find("First line\ncontinued") != std::string::npos,
            "SRT export should preserve multi-line cue text");
}

void assert_parse_vtt_with_identifiers_and_settings() {
    const std::string vtt =
        "WEBVTT\n"
        "\n"
        "intro\n"
        "00:00.750 --> 00:02.250 align:middle line:85%\n"
        "<b>Hello</b>\n"
        "\n"
        "NOTE this block should be ignored\n"
        "still ignored\n"
        "\n"
        "2\n"
        "00:02:03.000 --> 00:02:05.500 position:50%\n"
        "Second cue\n";

    const auto track =
        require_ok(SubtitleTrack::parse_vtt(vtt),
                   "SubtitleTrack::parse_vtt should accept cue identifiers and settings");
    const auto& entries = track.entries();

    require(entries.size() == 2,
            "VTT parsing should skip NOTE blocks and keep only cues");
    require(entries[0].index == 1 && entries[1].index == 2,
            "VTT parsing should assign sequential indices when cue identifiers are non-numeric");
    require(entries[0].text == "<b>Hello</b>",
            "VTT parsing should preserve cue text content verbatim");
    require_close(entries[0].start_time, 0.75, 1e-6,
                  "VTT parsing should accept MM:SS.mmm timestamps");
    require_close(entries[1].end_time, 125.5, 1e-6,
                  "VTT parsing should accept HH:MM:SS.mmm timestamps");

    const std::string exported = track.to_vtt();
    require(exported.rfind("WEBVTT\n\n", 0) == 0,
            "VTT export should include the WEBVTT header");
    require(exported.find("00:00:00.750 --> 00:00:02.250") != std::string::npos,
            "VTT export should emit normalized cue timestamps");
    require(exported.find("align:middle") == std::string::npos,
            "VTT export should drop parse-only cue settings from the public track model");
}

void assert_mutation_helpers_keep_track_consistent() {
    SubtitleTrack track;
    track.add_entry({3, 3.0, 4.0, "third"});
    track.add_entry({1, 1.0, 2.0, "first"});
    track.add_entry({2, 2.0, 3.0, "second"});

    const auto& sorted = track.entries();
    require(sorted.size() == 3,
            "add_entry should append all cues");
    require(sorted[0].index == 1 && sorted[1].index == 2 && sorted[2].index == 3,
            "add_entry should keep cues sorted by start time");

    track.shift_time(-1.5);
    require_close(track.entries()[0].start_time, 0.0, 1e-6,
                  "shift_time should clamp negative starts to zero");
    require_close(track.entries()[0].end_time, 0.5, 1e-6,
                  "shift_time should shift cue end times by the same offset");

    track.scale_time(2.0);
    require_close(track.entries()[1].start_time, 1.0, 1e-6,
                  "scale_time should scale shifted cue starts");
    require_close(track.entries()[2].end_time, 5.0, 1e-6,
                  "scale_time should scale shifted cue ends");

    track.remove_entry(2);
    require(track.entry_count() == 2,
            "remove_entry should erase the matching cue index");
    require(track.entries()[0].index == 1 && track.entries()[1].index == 3,
            "remove_entry should leave the remaining cues in sorted order");

    track.clear();
    require(track.entry_count() == 0,
            "clear should remove every cue from the track");
}

void assert_invalid_inputs_fail_fast() {
    require(!SubtitleTrack::parse_vtt("").ok(),
            "parse_vtt should reject empty content");
    require(!SubtitleTrack::parse_vtt("NOTVTT\n").ok(),
            "parse_vtt should reject missing WEBVTT headers");
    require(!SubtitleTrack::parse_srt("1\n00:00:01,000 - 00:00:02,000\nbad\n").ok(),
            "parse_srt should reject malformed time range separators");
}

} // namespace

int main() {
    assert_parse_srt_and_query_entries();
    assert_parse_vtt_with_identifiers_and_settings();
    assert_mutation_helpers_keep_track_consistent();
    assert_invalid_inputs_fail_fast();
    std::cout << "subtitle_smoke_ok" << std::endl;
    return 0;
}
