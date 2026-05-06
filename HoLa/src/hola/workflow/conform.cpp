#include "hola/workflow/conform.h"

#include "hola/app/media_pool.h"
#include "hola/workflow/xml_exchange.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string_view>
#include <vector>

namespace hola {

namespace {

namespace fs = std::filesystem;

constexpr Rational kDefaultFps{24, 1};

Rational normalize_fps(const Rational& fps) {
    if (fps.is_null() || fps.num() == 0) {
        return kDefaultFps;
    }
    if (fps.to_double() > 0.0 && fps.to_double() < 1.0) {
        return Rational(fps.den(), fps.num());
    }
    return fps;
}

i32 nominal_fps(const Rational& fps) {
    return std::max<i32>(1, static_cast<i32>(std::llround(normalize_fps(fps).to_double())));
}

i32 drop_count(i32 fps) {
    if (fps == 30) {
        return 2;
    }
    if (fps == 60) {
        return 4;
    }
    return 0;
}

std::string trim_copy(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return std::string(text);
}

std::string lower_copy(std::string_view text) {
    std::string lowered;
    lowered.reserve(text.size());
    for (unsigned char ch : text) {
        lowered.push_back(static_cast<char>(std::tolower(ch)));
    }
    return lowered;
}

std::string normalize_lookup_token(std::string_view text) {
    const std::string trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return {};
    }

    const fs::path as_path(trimmed);
    const std::string filename = as_path.filename().string();
    return lower_copy(filename.empty() ? trimmed : filename);
}

std::string normalize_stem_token(std::string_view text) {
    const std::string filename = normalize_lookup_token(text);
    if (filename.empty()) {
        return {};
    }
    return lower_copy(fs::path(filename).stem().string());
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool starts_with_ci(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() && iequals(text.substr(0, prefix.size()), prefix);
}

std::optional<i32> parse_positive_int(std::string_view text) {
    const std::string trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return std::nullopt;
    }

    try {
        return static_cast<i32>(std::stoi(trimmed));
    } catch (...) {
        return std::nullopt;
    }
}

std::vector<std::string> split_whitespace(std::string_view line) {
    std::vector<std::string> tokens;
    std::string token;
    bool in_token = false;

    for (unsigned char ch : line) {
        if (std::isspace(ch)) {
            if (in_token) {
                tokens.push_back(token);
                token.clear();
                in_token = false;
            }
            continue;
        }

        token.push_back(static_cast<char>(ch));
        in_token = true;
    }

    if (in_token) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string percent_decode(std::string_view text) {
    auto hex_value = [](char ch) -> i32 {
        if (ch >= '0' && ch <= '9') {
            return ch - '0';
        }
        if (ch >= 'a' && ch <= 'f') {
            return 10 + (ch - 'a');
        }
        if (ch >= 'A' && ch <= 'F') {
            return 10 + (ch - 'A');
        }
        return -1;
    };

    std::string decoded;
    decoded.reserve(text.size());

    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            const i32 hi = hex_value(text[i + 1]);
            const i32 lo = hex_value(text[i + 2]);
            if (hi >= 0 && lo >= 0) {
                decoded.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }

        decoded.push_back(text[i]);
    }

    return decoded;
}

std::string decode_file_reference(std::string_view reference) {
    const std::string trimmed = trim_copy(reference);
    if (trimmed.empty()) {
        return {};
    }

    if (!starts_with_ci(trimmed, "file://")) {
        fs::path path(trimmed);
        path.make_preferred();
        return path.string();
    }

    std::string body = trimmed.substr(7);
    if (body.rfind("localhost/", 0) == 0) {
        body.erase(0, std::string("localhost").size());
    } else if (!body.empty() && body[0] != '/') {
        const auto slash = body.find('/');
        if (slash != std::string::npos) {
            body.erase(0, slash);
        }
    }

    body = percent_decode(body);
    if (body.size() >= 3 && body[0] == '/' &&
        std::isalpha(static_cast<unsigned char>(body[1])) &&
        body[2] == ':') {
        body.erase(body.begin());
    }

    fs::path path(body);
    path.make_preferred();
    return path.string();
}

std::string encode_file_uri(std::string_view path_text) {
    constexpr char kHex[] = "0123456789ABCDEF";

    fs::path path(path_text);
    path = path.lexically_normal();
    const std::string generic = path.generic_string();

    std::string encoded;
    encoded.reserve(generic.size() + 8);
    for (unsigned char ch : generic) {
        if (std::isalnum(ch) || ch == '/' || ch == ':' || ch == '-' ||
            ch == '_' || ch == '.' || ch == '~') {
            encoded.push_back(static_cast<char>(ch));
            continue;
        }

        encoded.push_back('%');
        encoded.push_back(kHex[(ch >> 4) & 0x0F]);
        encoded.push_back(kHex[ch & 0x0F]);
    }

    if (encoded.size() >= 2 && std::isalpha(static_cast<unsigned char>(encoded[0])) &&
        encoded[1] == ':') {
        return "file:///" + encoded;
    }
    return "file://" + encoded;
}

std::string xml_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        switch (ch) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out.push_back(ch); break;
        }
    }
    return out;
}

std::string format_seconds_attribute(const Rational& seconds) {
    if (seconds.den() == 1) {
        return std::to_string(seconds.num()) + "s";
    }
    return std::to_string(seconds.num()) + "/" + std::to_string(seconds.den()) + "s";
}

Rational frame_count_to_time(const Rational& frame_count, const Rational& fps) {
    return frame_count / normalize_fps(fps);
}

i64 time_to_frame_count(const Rational& time, const Rational& fps) {
    return static_cast<i64>(std::llround((time * normalize_fps(fps)).to_double()));
}

std::string clip_label_for_export(const ClipNode& clip) {
    const std::string label = clip.name();
    if (!label.empty() && label != "Clip") {
        return label;
    }
    if (!clip.media_path().empty()) {
        const std::string stem = fs::path(clip.media_path()).stem().string();
        if (!stem.empty()) {
            return stem;
        }
    }
    return "Clip";
}

void clear_timeline(TimelineNode& timeline) {
    while (!timeline.audio_tracks().empty()) {
        timeline.remove_track(timeline.audio_tracks().back().get());
    }
    while (!timeline.video_tracks().empty()) {
        timeline.remove_track(timeline.video_tracks().back().get());
    }
}

TrackNode* ensure_video_track(TimelineNode& timeline, i32 index) {
    while (static_cast<i32>(timeline.video_tracks().size()) <= index) {
        timeline.add_video_track();
    }
    return timeline.video_tracks()[index].get();
}

TrackNode* ensure_audio_track(TimelineNode& timeline, i32 index) {
    while (static_cast<i32>(timeline.audio_tracks().size()) <= index) {
        timeline.add_audio_track();
    }
    return timeline.audio_tracks()[index].get();
}

std::shared_ptr<ClipNode> make_clip(const std::string& media_path,
                                    const std::string& label,
                                    const Rational& timeline_in,
                                    const Rational& timeline_out,
                                    const Rational& media_in,
                                    const Rational& media_out) {
    auto clip = std::make_shared<ClipNode>();
    clip->set_media_path(media_path);
    clip->set_label(label.empty() ? (media_path.empty() ? "Offline" : fs::path(media_path).stem().string()) : label);
    clip->set_in_point(timeline_in);
    clip->set_out_point(timeline_out);
    clip->set_media_in(media_in);

    const Rational record_duration = timeline_out - timeline_in;
    const Rational source_duration = media_out - media_in;
    if (!record_duration.is_zero() && !source_duration.is_zero()) {
        clip->set_speed(source_duration.to_double() / record_duration.to_double());
    }

    return clip;
}

bool is_audio_track_type(std::string_view track_type) {
    const std::string lower = lower_copy(track_type);
    return !lower.empty() && lower[0] == 'a';
}

bool is_video_track_type(std::string_view track_type) {
    const std::string lower = lower_copy(track_type);
    return lower.find('v') != std::string::npos || lower == "b";
}

i32 parse_track_index(std::string_view track_type, char family) {
    const std::string lower = lower_copy(track_type);
    const auto pos = lower.find(static_cast<char>(std::tolower(static_cast<unsigned char>(family))));
    if (pos == std::string::npos) {
        return 0;
    }

    size_t digit_start = pos + 1;
    while (digit_start < lower.size() &&
           !std::isdigit(static_cast<unsigned char>(lower[digit_start]))) {
        ++digit_start;
    }
    if (digit_start >= lower.size()) {
        return 0;
    }

    size_t digit_end = digit_start;
    while (digit_end < lower.size() &&
           std::isdigit(static_cast<unsigned char>(lower[digit_end]))) {
        ++digit_end;
    }

    try {
        return std::max<i32>(0, std::stoi(lower.substr(digit_start, digit_end - digit_start)) - 1);
    } catch (...) {
        return 0;
    }
}

struct FileMatch {
    std::string path;
    f32 confidence = 0.0f;
};

f32 best_name_similarity(std::string_view query,
                         const fs::path& candidate,
                         const std::function<f32(const std::string&, const std::string&)>& similarity) {
    const std::string query_name = normalize_lookup_token(query);
    const std::string query_stem = normalize_stem_token(query);
    const std::string candidate_name = lower_copy(candidate.filename().string());
    const std::string candidate_stem = lower_copy(candidate.stem().string());

    f32 score = 0.0f;
    if (!query_name.empty()) {
        score = std::max(score, similarity(query_name, candidate_name));
    }
    if (!query_stem.empty()) {
        score = std::max(score, similarity(query_stem, candidate_stem));
    }
    return score;
}

std::optional<FileMatch> find_best_file_match(
    const std::vector<std::string>& search_paths,
    std::string_view query,
    ConformEngine::MatchStrategy strategy,
    const std::function<f32(const std::string&, const std::string&)>& similarity) {
    const std::string query_name = normalize_lookup_token(query);
    const std::string query_stem = normalize_stem_token(query);
    if (query_name.empty() && query_stem.empty()) {
        return std::nullopt;
    }

    std::optional<FileMatch> best;

    auto consider_candidate = [&](const fs::path& candidate_path) {
        const std::string candidate_name = lower_copy(candidate_path.filename().string());
        const std::string candidate_stem = lower_copy(candidate_path.stem().string());

        f32 score = 0.0f;
        switch (strategy) {
            case ConformEngine::MatchStrategy::FileName:
                if (!query_name.empty() && candidate_name == query_name) {
                    score = 1.0f;
                } else if (!query_stem.empty() && candidate_stem == query_stem) {
                    score = 0.97f;
                }
                break;
            case ConformEngine::MatchStrategy::ReelName:
                if (!query_stem.empty() && candidate_stem == query_stem) {
                    score = 1.0f;
                } else if (!query_name.empty() && candidate_name == query_name) {
                    score = 0.95f;
                }
                break;
            case ConformEngine::MatchStrategy::Timecode:
                if (!query_stem.empty() && candidate_stem == query_stem) {
                    score = 0.9f;
                } else if (!query_name.empty() && candidate_name == query_name) {
                    score = 0.85f;
                } else {
                    score = 0.75f * best_name_similarity(query, candidate_path, similarity);
                }
                break;
            case ConformEngine::MatchStrategy::FileNameFuzzy:
                if (!query_name.empty() && candidate_name == query_name) {
                    score = 1.0f;
                } else if (!query_stem.empty() && candidate_stem == query_stem) {
                    score = 0.98f;
                } else {
                    score = best_name_similarity(query, candidate_path, similarity);
                }
                break;
        }

        const f32 threshold =
            (strategy == ConformEngine::MatchStrategy::FileNameFuzzy ||
             strategy == ConformEngine::MatchStrategy::Timecode)
                ? 0.6f
                : 0.9f;
        if (score < threshold) {
            return;
        }

        if (!best.has_value() || score > best->confidence) {
            best = FileMatch{candidate_path.string(), score};
        }
    };

    for (const auto& root_text : search_paths) {
        std::error_code ec;
        fs::path root(root_text);

        if (fs::is_regular_file(root, ec)) {
            consider_candidate(root);
            continue;
        }
        if (!fs::is_directory(root, ec)) {
            continue;
        }

        for (fs::recursive_directory_iterator it(root, ec), end; it != end; it.increment(ec)) {
            if (ec) {
                ec.clear();
                continue;
            }
            if (!it->is_regular_file(ec)) {
                continue;
            }
            consider_candidate(it->path());
            if (best.has_value() && best->confidence >= 1.0f) {
                return best;
            }
        }
    }

    return best;
}

XmlClip export_clip_to_xml(const ClipNode& clip, i32 track_index, const Rational& fps) {
    XmlClip xml_clip;
    xml_clip.name = clip_label_for_export(clip);
    xml_clip.file_path = clip.media_path().empty() ? std::string() : encode_file_uri(clip.media_path());
    xml_clip.start = Rational(time_to_frame_count(clip.in_point(), fps), 1);
    xml_clip.duration = Rational(time_to_frame_count(clip.out_point() - clip.in_point(), fps), 1);
    xml_clip.in_point = Rational(time_to_frame_count(clip.media_in(), fps), 1);
    xml_clip.out_point = xml_clip.in_point + xml_clip.duration;
    xml_clip.track_index = track_index;
    xml_clip.speed = static_cast<f32>(clip.speed());
    return xml_clip;
}

XmlProject build_legacy_xml_project(const TimelineNode& timeline) {
    XmlProject project;
    project.name = "Timeline";

    XmlSequence sequence;
    sequence.name = "Timeline";
    sequence.frame_rate = normalize_fps(timeline.frame_rate());
    sequence.width = timeline.video_params().width;
    sequence.height = timeline.video_params().height;
    sequence.duration = Rational(time_to_frame_count(timeline.duration(), sequence.frame_rate), 1);

    for (size_t track_index = 0; track_index < timeline.video_tracks().size(); ++track_index) {
        for (const auto& clip : timeline.video_tracks()[track_index]->clips()) {
            sequence.video_clips.push_back(export_clip_to_xml(*clip, static_cast<i32>(track_index), sequence.frame_rate));
        }
    }

    for (size_t track_index = 0; track_index < timeline.audio_tracks().size(); ++track_index) {
        for (const auto& clip : timeline.audio_tracks()[track_index]->clips()) {
            sequence.audio_clips.push_back(export_clip_to_xml(*clip, static_cast<i32>(track_index), sequence.frame_rate));
        }
    }

    project.sequences.push_back(std::move(sequence));
    return project;
}

bool import_xml_project(const XmlProject& project, TimelineNode& timeline, MediaPool& pool) {
    if (project.sequences.empty()) {
        return false;
    }

    clear_timeline(timeline);

    const XmlSequence& sequence = project.sequences.front();
    const Rational fps = normalize_fps(sequence.frame_rate);
    timeline.set_frame_rate(fps);

    auto video_params = timeline.video_params();
    video_params.width = sequence.width;
    video_params.height = sequence.height;
    timeline.set_video_params(video_params);

    for (const auto& clip_info : sequence.video_clips) {
        const std::string media_path = decode_file_reference(clip_info.file_path);
        if (!media_path.empty()) {
            pool.import_file(media_path);
        }

        auto* track = ensure_video_track(timeline, std::max(0, clip_info.track_index));
        track->add_clip(make_clip(
            media_path,
            clip_info.name,
            frame_count_to_time(clip_info.start, fps),
            frame_count_to_time(clip_info.start + clip_info.duration, fps),
            frame_count_to_time(clip_info.in_point, fps),
            frame_count_to_time(clip_info.out_point, fps)));
    }

    for (const auto& clip_info : sequence.audio_clips) {
        const std::string media_path = decode_file_reference(clip_info.file_path);
        if (!media_path.empty()) {
            pool.import_file(media_path);
        }

        auto* track = ensure_audio_track(timeline, std::max(0, clip_info.track_index));
        track->add_clip(make_clip(
            media_path,
            clip_info.name,
            frame_count_to_time(clip_info.start, fps),
            frame_count_to_time(clip_info.start + clip_info.duration, fps),
            frame_count_to_time(clip_info.in_point, fps),
            frame_count_to_time(clip_info.out_point, fps)));
    }

    return true;
}

std::string export_modern_fcpxml_document(const TimelineNode& timeline, const MediaPool& /*pool*/) {
    struct AssetResource {
        std::string key;
        std::string id;
        std::string uri;
        bool has_video = false;
        bool has_audio = false;
    };

    const Rational fps = normalize_fps(timeline.frame_rate());
    const Rational frame_duration = Rational(1, 1) / fps;

    std::vector<AssetResource> assets;
    auto ensure_asset = [&](const std::string& path, bool has_video, bool has_audio) -> std::string {
        const std::string key = lower_copy(path) + "|" + (has_video ? "video" : "audio");
        for (const auto& asset : assets) {
            if (asset.key == key) {
                return asset.id;
            }
        }

        AssetResource asset;
        asset.key = key;
        asset.id = "r" + std::to_string(assets.size() + 2);
        asset.uri = encode_file_uri(path);
        asset.has_video = has_video;
        asset.has_audio = has_audio;
        assets.push_back(asset);
        return assets.back().id;
    };

    std::ostringstream xml;
    xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    xml << "<!DOCTYPE fcpxml>\n";
    xml << "<fcpxml version=\"1.10\">\n";
    xml << "  <resources>\n";
    xml << "    <format id=\"r1\" frameDuration=\""
        << format_seconds_attribute(frame_duration)
        << "\" width=\"" << timeline.video_params().width
        << "\" height=\"" << timeline.video_params().height << "\"/>\n";

    for (const auto& track : timeline.video_tracks()) {
        for (const auto& clip : track->clips()) {
            if (clip->media_path().empty()) {
                continue;
            }
            (void)ensure_asset(clip->media_path(), true, false);
        }
    }

    for (const auto& track : timeline.audio_tracks()) {
        for (const auto& clip : track->clips()) {
            if (!clip->media_path().empty()) {
                (void)ensure_asset(clip->media_path(), false, true);
            }
        }
    }

    for (const auto& asset : assets) {
        xml << "    <asset id=\"" << asset.id
            << "\" src=\"" << xml_escape(asset.uri)
            << "\" hasVideo=\"" << (asset.has_video ? "1" : "0")
            << "\" hasAudio=\"" << (asset.has_audio ? "1" : "0") << "\"/>\n";
    }

    xml << "  </resources>\n";
    xml << "  <library>\n";
    xml << "    <event name=\"Hola\">\n";
    xml << "      <project name=\"Timeline\">\n";
    xml << "        <sequence format=\"r1\" duration=\"" << format_seconds_attribute(timeline.duration()) << "\">\n";
    xml << "          <spine>\n";

    for (size_t track_index = 0; track_index < timeline.video_tracks().size(); ++track_index) {
        for (const auto& clip : timeline.video_tracks()[track_index]->clips()) {
            const std::string asset_id =
                clip->media_path().empty() ? std::string() : ensure_asset(clip->media_path(), true, false);
            xml << "            <asset-clip name=\"" << xml_escape(clip_label_for_export(*clip)) << "\"";
            if (!asset_id.empty()) {
                xml << " ref=\"" << asset_id << "\"";
            }
            xml << " lane=\"" << track_index << "\"";
            xml << " offset=\"" << format_seconds_attribute(clip->in_point()) << "\"";
            xml << " start=\"" << format_seconds_attribute(clip->media_in()) << "\"";
            xml << " duration=\"" << format_seconds_attribute(clip->out_point() - clip->in_point()) << "\"/>\n";
        }
    }

    for (size_t track_index = 0; track_index < timeline.audio_tracks().size(); ++track_index) {
        for (const auto& clip : timeline.audio_tracks()[track_index]->clips()) {
            const std::string asset_id =
                clip->media_path().empty() ? std::string() : ensure_asset(clip->media_path(), false, true);
            xml << "            <asset-clip name=\"" << xml_escape(clip_label_for_export(*clip)) << "\"";
            if (!asset_id.empty()) {
                xml << " ref=\"" << asset_id << "\"";
            }
            xml << " lane=\"" << track_index << "\"";
            xml << " offset=\"" << format_seconds_attribute(clip->in_point()) << "\"";
            xml << " start=\"" << format_seconds_attribute(clip->media_in()) << "\"";
            xml << " duration=\"" << format_seconds_attribute(clip->out_point() - clip->in_point()) << "\"/>\n";
        }
    }

    xml << "          </spine>\n";
    xml << "        </sequence>\n";
    xml << "      </project>\n";
    xml << "    </event>\n";
    xml << "  </library>\n";
    xml << "</fcpxml>\n";
    return xml.str();
}

} // namespace

Timecode::Timecode() = default;

Timecode::Timecode(i32 hours, i32 minutes, i32 seconds, i32 frames, const Rational& fps)
    : hours_(hours)
    , minutes_(minutes)
    , seconds_(seconds)
    , frames_(frames)
    , fps_(normalize_fps(fps)) {}

Timecode Timecode::from_string(const std::string& str, const Rational& fps) {
    if (str.size() < 11) {
        return Timecode(0, 0, 0, 0, fps);
    }

    const bool drop_frame = str[8] == ';';
    try {
        const i32 hours = std::stoi(str.substr(0, 2));
        const i32 minutes = std::stoi(str.substr(3, 2));
        const i32 seconds = std::stoi(str.substr(6, 2));
        const i32 frames = std::stoi(str.substr(9, 2));

        Timecode tc(hours, minutes, seconds, frames, fps);
        tc.drop_frame_ = drop_frame;
        return tc;
    } catch (...) {
        return Timecode(0, 0, 0, 0, fps);
    }
}

Timecode Timecode::from_frame(i64 frame_number, const Rational& fps, bool drop_frame) {
    const Rational normalized_fps = normalize_fps(fps);
    i64 frame = std::max<i64>(0, frame_number);
    const i32 fps_int = nominal_fps(normalized_fps);

    if (drop_frame) {
        const i32 dc = drop_count(fps_int);
        if (dc > 0) {
            const i64 frames_per_10_min = static_cast<i64>(fps_int) * 60 * 10 - 9 * dc;
            const i64 frames_per_min = static_cast<i64>(fps_int) * 60 - dc;

            const i64 ten_minute_blocks = frame / frames_per_10_min;
            const i64 remainder = frame % frames_per_10_min;

            i64 adjusted = frame + static_cast<i64>(dc) * ten_minute_blocks * 9;
            if (remainder >= static_cast<i64>(fps_int) * 60) {
                adjusted += static_cast<i64>(dc) *
                            (((remainder - static_cast<i64>(fps_int) * 60) / frames_per_min) + 1);
            }

            const i32 ff = static_cast<i32>(adjusted % fps_int);
            adjusted /= fps_int;
            const i32 ss = static_cast<i32>(adjusted % 60);
            adjusted /= 60;
            const i32 mm = static_cast<i32>(adjusted % 60);
            const i32 hh = static_cast<i32>(adjusted / 60);

            Timecode tc(hh, mm, ss, ff, normalized_fps);
            tc.drop_frame_ = true;
            return tc;
        }
    }

    const i64 frames_per_second = fps_int;
    const i64 frames_per_minute = frames_per_second * 60;
    const i64 frames_per_hour = frames_per_minute * 60;

    const i32 hh = static_cast<i32>(frame / frames_per_hour);
    frame %= frames_per_hour;
    const i32 mm = static_cast<i32>(frame / frames_per_minute);
    frame %= frames_per_minute;
    const i32 ss = static_cast<i32>(frame / frames_per_second);
    const i32 ff = static_cast<i32>(frame % frames_per_second);

    Timecode tc(hh, mm, ss, ff, normalized_fps);
    tc.drop_frame_ = drop_frame;
    return tc;
}

Timecode Timecode::from_time(const Rational& time, const Rational& fps, bool drop_frame) {
    const i64 frame_number = static_cast<i64>(std::floor((time * normalize_fps(fps)).to_double()));
    return from_frame(frame_number, fps, drop_frame);
}

std::string Timecode::to_string() const {
    std::ostringstream out;
    out << std::setfill('0')
        << std::setw(2) << hours_ << ':'
        << std::setw(2) << minutes_ << ':'
        << std::setw(2) << seconds_
        << (drop_frame_ ? ';' : ':')
        << std::setw(2) << frames_;
    return out.str();
}

i64 Timecode::to_frame() const {
    const Rational normalized_fps = normalize_fps(fps_);
    const i32 fps_int = nominal_fps(normalized_fps);

    if (drop_frame_) {
        const i32 dc = drop_count(fps_int);
        if (dc > 0) {
            const i64 total_minutes = static_cast<i64>(hours_) * 60 + minutes_;
            return static_cast<i64>(fps_int) * 3600 * hours_ +
                   static_cast<i64>(fps_int) * 60 * minutes_ +
                   static_cast<i64>(fps_int) * seconds_ +
                   frames_ -
                   static_cast<i64>(dc) * (total_minutes - total_minutes / 10);
        }
    }

    return static_cast<i64>(fps_int) * 3600 * hours_ +
           static_cast<i64>(fps_int) * 60 * minutes_ +
           static_cast<i64>(fps_int) * seconds_ +
           frames_;
}

Rational Timecode::to_time() const {
    return Rational(to_frame(), 1) / normalize_fps(fps_);
}

Timecode Timecode::operator+(const Timecode& other) const {
    return from_time(to_time() + other.to_time(), fps_, drop_frame_ || other.drop_frame_);
}

Timecode Timecode::operator-(const Timecode& other) const {
    const Rational difference = to_time() - other.to_time();
    if (difference < Rational(0, 1)) {
        return Timecode(0, 0, 0, 0, fps_);
    }
    return from_time(difference, fps_, drop_frame_ || other.drop_frame_);
}

bool Timecode::operator==(const Timecode& other) const {
    return to_time() == other.to_time();
}

bool Timecode::operator<(const Timecode& other) const {
    return to_time() < other.to_time();
}

bool Timecode::operator>(const Timecode& other) const {
    return other < *this;
}

EDLParser::EDLData EDLParser::parse(const std::string& path, const Rational& fps) {
    EDLData doc;
    doc.fps = normalize_fps(fps);

    std::ifstream file(path);
    if (!file.is_open()) {
        return doc;
    }

    std::string line;
    i32 current_event_index = -1;

    while (std::getline(file, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }

        if (starts_with_ci(line, "TITLE:")) {
            doc.title = trim_copy(std::string_view(line).substr(6));
            continue;
        }

        if (line.find("FCM:") != std::string::npos) {
            doc.drop_frame = line.find("DROP FRAME") != std::string::npos;
            continue;
        }

        if (line[0] == '*') {
            if (current_event_index >= 0 &&
                current_event_index < static_cast<i32>(doc.events.size())) {
                auto& event = doc.events[current_event_index];
                const std::string comment = trim_copy(std::string_view(line).substr(1));
                if (starts_with_ci(comment, "FROM CLIP NAME:")) {
                    const auto colon = comment.find(':');
                    if (colon != std::string::npos) {
                        event.from_clip_name = trim_copy(std::string_view(comment).substr(colon + 1));
                    }
                } else {
                    if (!event.comment.empty()) {
                        event.comment += "\n";
                    }
                    event.comment += comment;
                }
            }
            continue;
        }

        const auto tokens = split_whitespace(line);
        if (tokens.size() < 8) {
            continue;
        }

        i32 event_number = 0;
        try {
            event_number = std::stoi(tokens[0]);
        } catch (...) {
            continue;
        }

        EDLEvent event;
        event.event_number = event_number;
        event.reel_name = tokens[1];
        event.track_type = tokens[2];
        event.edit_type = tokens[3];

        i32 timecode_start = 4;
        if ((starts_with_ci(event.edit_type, "D") || starts_with_ci(event.edit_type, "W")) &&
            tokens.size() > 8) {
            const auto duration = parse_positive_int(tokens[4]);
            if (duration.has_value()) {
                event.transition_duration = *duration;
                timecode_start = 5;
            }
        }

        if (timecode_start + 3 < static_cast<i32>(tokens.size())) {
            event.source_in = Timecode::from_string(tokens[timecode_start], doc.fps);
            event.source_out = Timecode::from_string(tokens[timecode_start + 1], doc.fps);
            event.record_in = Timecode::from_string(tokens[timecode_start + 2], doc.fps);
            event.record_out = Timecode::from_string(tokens[timecode_start + 3], doc.fps);
        }

        doc.events.push_back(std::move(event));
        current_event_index = static_cast<i32>(doc.events.size()) - 1;
    }

    return doc;
}

bool EDLParser::write(const std::string& path, const EDLData& data) {
    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    file << "TITLE: " << data.title << "\r\n";
    file << "FCM: " << (data.drop_frame ? "DROP FRAME" : "NON-DROP FRAME") << "\r\n\r\n";

    for (const auto& event : data.events) {
        file << std::setw(3) << std::setfill('0') << event.event_number << "  ";

        std::string reel_name = event.reel_name;
        reel_name.resize(std::max<size_t>(8, reel_name.size()), ' ');
        file << reel_name << ' ' << event.track_type << "     " << event.edit_type;
        if (event.transition_duration > 0) {
            file << ' ' << std::setw(3) << std::setfill('0') << event.transition_duration;
        }
        file << "        "
             << event.source_in.to_string() << ' '
             << event.source_out.to_string() << ' '
             << event.record_in.to_string() << ' '
             << event.record_out.to_string() << "\r\n";

        if (!event.from_clip_name.empty()) {
            file << "* FROM CLIP NAME: " << event.from_clip_name << "\r\n";
        }
        if (!event.comment.empty()) {
            std::istringstream comments(event.comment);
            std::string comment_line;
            while (std::getline(comments, comment_line)) {
                file << "* " << comment_line << "\r\n";
            }
        }
    }

    return true;
}

bool XMLExchange::import_fcp_xml(const std::string& path, TimelineNode& timeline, MediaPool& pool) {
    auto project = hola::load_fcpxml(path);
    return project.ok() && import_xml_project(project.value(), timeline, pool);
}

bool XMLExchange::export_fcp_xml(const std::string& path,
                                 const TimelineNode& timeline,
                                 const MediaPool& /*pool*/) {
    const XmlProject project = build_legacy_xml_project(timeline);
    return hola::save_fcpxml(project, path).ok();
}

bool XMLExchange::import_fcpxml(const std::string& path, TimelineNode& timeline, MediaPool& pool) {
    auto project = hola::load_fcpxml(path);
    return project.ok() && import_xml_project(project.value(), timeline, pool);
}

bool XMLExchange::export_fcpxml(const std::string& path,
                                const TimelineNode& timeline,
                                const MediaPool& pool) {
    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    file << export_modern_fcpxml_document(timeline, pool);
    return true;
}

bool XMLExchange::import_resolve_xml(const std::string& path, TimelineNode& timeline, MediaPool& pool) {
    return import_fcp_xml(path, timeline, pool);
}

bool AAFExchange::import_aaf(const std::string& /*path*/, TimelineNode& /*timeline*/, MediaPool& /*pool*/) {
    return false;
}

bool AAFExchange::export_aaf(const std::string& /*path*/,
                             const TimelineNode& /*timeline*/,
                             const MediaPool& /*pool*/) {
    return false;
}

SceneDetector::SceneDetector() = default;

void SceneDetector::analyze_frame(const f32* rgba_data,
                                  i32 width,
                                  i32 height,
                                  i64 frame_number,
                                  const Rational& time) {
    if (rgba_data == nullptr || width <= 0 || height <= 0) {
        return;
    }

    const size_t element_count = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    if (!has_prev_frame_) {
        prev_frame_data_.assign(rgba_data, rgba_data + element_count);
        prev_width_ = width;
        prev_height_ = height;
        has_prev_frame_ = true;
        return;
    }

    const f32 difference = compute_frame_difference(prev_frame_data_.data(), rgba_data, width, height);
    const bool long_enough = cuts_.empty() ||
                             (frame_number - cuts_.back().frame_number) >= min_scene_frames_;
    if (difference >= threshold_ && long_enough) {
        CutPoint cut;
        cut.time = time;
        cut.frame_number = frame_number;
        cut.confidence = std::min<f32>(1.0f, difference);
        cut.type = CutPoint::Type::HardCut;
        cuts_.push_back(cut);
        cut_detected.emit(cut);
    }

    prev_frame_data_.assign(rgba_data, rgba_data + element_count);
    prev_width_ = width;
    prev_height_ = height;
}

void SceneDetector::reset() {
    prev_histogram_.clear();
    prev_frame_data_.clear();
    prev_width_ = 0;
    prev_height_ = 0;
    cuts_.clear();
    has_prev_frame_ = false;
}

void SceneDetector::apply_to_timeline(TimelineNode& /*timeline*/, TrackNode* track) const {
    if (track == nullptr || cuts_.empty()) {
        return;
    }

    for (const auto& cut : cuts_) {
        for (const auto& clip : track->clips()) {
            if (cut.time <= clip->in_point() || cut.time >= clip->out_point()) {
                continue;
            }

            auto tail = std::dynamic_pointer_cast<ClipNode>(clip->copy());
            if (!tail) {
                continue;
            }

            const Rational original_in = clip->in_point();
            const Rational original_out = clip->out_point();
            tail->set_in_point(cut.time);
            tail->set_out_point(original_out);
            tail->set_media_in(clip->media_in() + (cut.time - original_in));
            clip->set_out_point(cut.time);
            track->add_clip(std::move(tail));
            break;
        }
    }
}

f32 SceneDetector::compute_frame_difference(const f32* frame_a,
                                            const f32* frame_b,
                                            i32 width,
                                            i32 height) {
    if (frame_a == nullptr || frame_b == nullptr || width <= 0 || height <= 0) {
        return 0.0f;
    }

    const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
    const size_t element_count = pixel_count * 4;
    f64 total_difference = 0.0;

    for (size_t index = 0; index + 3 < element_count; index += 4) {
        const f32 dr = std::abs(frame_a[index] - frame_b[index]);
        const f32 dg = std::abs(frame_a[index + 1] - frame_b[index + 1]);
        const f32 db = std::abs(frame_a[index + 2] - frame_b[index + 2]);
        total_difference += (dr + dg + db) / 3.0;
    }

    return static_cast<f32>(total_difference / static_cast<f64>(pixel_count));
}

ConformEngine::ConformEngine() = default;

void ConformEngine::add_search_path(const std::string& dir) {
    if (dir.empty()) {
        return;
    }

    fs::path normalized(dir);
    normalized = normalized.lexically_normal();
    normalized.make_preferred();
    const std::string value = normalized.string();

    const auto duplicate = std::find_if(
        search_paths_.begin(),
        search_paths_.end(),
        [&](const std::string& existing) { return iequals(existing, value); });
    if (duplicate == search_paths_.end()) {
        search_paths_.push_back(value);
    }
}

void ConformEngine::clear_search_paths() {
    search_paths_.clear();
}

std::vector<ConformEngine::MatchResult> ConformEngine::conform_from_edl(const EDLParser::EDLData& edl,
                                                                        TimelineNode& timeline,
                                                                        MediaPool& pool) {
    timeline.set_frame_rate(normalize_fps(edl.fps));

    std::vector<MatchResult> results;
    results.reserve(edl.events.size());

    auto resolve_manual = [&](const std::string& key) -> std::optional<FileMatch> {
        const auto it = manual_relinks_.find(lower_copy(key));
        if (it == manual_relinks_.end()) {
            return std::nullopt;
        }

        std::error_code ec;
        if (!fs::exists(it->second, ec)) {
            return std::nullopt;
        }
        return FileMatch{it->second, 1.0f};
    };

    for (const auto& event : edl.events) {
        MatchResult result;
        result.edl_reel_name = event.reel_name;

        std::optional<FileMatch> match = resolve_manual(event.reel_name);
        if (!match.has_value() && !event.from_clip_name.empty()) {
            match = resolve_manual(event.from_clip_name);
        }

        if (!match.has_value() && !event.from_clip_name.empty()) {
            const auto clip_strategy =
                strategy_ == MatchStrategy::FileNameFuzzy ? MatchStrategy::FileNameFuzzy : MatchStrategy::FileName;
            match = find_best_file_match(
                search_paths_,
                event.from_clip_name,
                clip_strategy,
                [this](const std::string& a, const std::string& b) { return filename_similarity(a, b); });
        }

        if (!match.has_value()) {
            match = find_best_file_match(
                search_paths_,
                event.reel_name,
                strategy_,
                [this](const std::string& a, const std::string& b) { return filename_similarity(a, b); });
        }

        result.matched = match.has_value();
        if (match.has_value()) {
            result.matched_file_path = match->path;
            result.confidence = match->confidence;
            pool.import_file(match->path);
            match_found.emit(result);
        }

        const std::string label =
            !event.from_clip_name.empty() ? event.from_clip_name :
            (!event.reel_name.empty() ? event.reel_name : "Offline");
        const std::string media_path = match.has_value() ? match->path : std::string();

        const Rational record_in = event.record_in.to_time();
        const Rational record_out = event.record_out.to_time();
        const Rational source_in = event.source_in.to_time();
        const Rational source_out = event.source_out.to_time();

        const bool wants_video = is_video_track_type(event.track_type) || !is_audio_track_type(event.track_type);
        const bool wants_audio = is_audio_track_type(event.track_type);

        if (wants_video) {
            auto* track = ensure_video_track(timeline, parse_track_index(event.track_type, 'V'));
            track->add_clip(make_clip(media_path, label, record_in, record_out, source_in, source_out));
        }

        if (wants_audio) {
            auto* track = ensure_audio_track(timeline, parse_track_index(event.track_type, 'A'));
            track->add_clip(make_clip(media_path, label, record_in, record_out, source_in, source_out));
        }

        results.push_back(std::move(result));
    }

    return results;
}

bool ConformEngine::relink(const std::string& reel_name, const std::string& file_path) {
    if (reel_name.empty() || file_path.empty()) {
        return false;
    }

    std::error_code ec;
    if (!fs::exists(file_path, ec)) {
        return false;
    }

    fs::path normalized(file_path);
    normalized = normalized.lexically_normal();
    normalized.make_preferred();
    manual_relinks_[lower_copy(reel_name)] = normalized.string();
    return true;
}

std::string ConformEngine::find_matching_file(const std::string& reel_name) const {
    const auto manual = manual_relinks_.find(lower_copy(reel_name));
    if (manual != manual_relinks_.end()) {
        std::error_code ec;
        if (fs::exists(manual->second, ec)) {
            return manual->second;
        }
    }

    const auto match = find_best_file_match(
        search_paths_,
        reel_name,
        strategy_,
        [this](const std::string& a, const std::string& b) { return filename_similarity(a, b); });
    return match.has_value() ? match->path : std::string();
}

f32 ConformEngine::filename_similarity(const std::string& a, const std::string& b) const {
    const std::string lhs = lower_copy(a);
    const std::string rhs = lower_copy(b);

    if (lhs.empty() || rhs.empty()) {
        return 0.0f;
    }
    if (lhs == rhs) {
        return 1.0f;
    }

    std::vector<size_t> previous(rhs.size() + 1);
    std::vector<size_t> current(rhs.size() + 1);

    for (size_t j = 0; j <= rhs.size(); ++j) {
        previous[j] = j;
    }

    for (size_t i = 1; i <= lhs.size(); ++i) {
        current[0] = i;
        for (size_t j = 1; j <= rhs.size(); ++j) {
            const size_t cost = lhs[i - 1] == rhs[j - 1] ? 0 : 1;
            current[j] = std::min({previous[j] + 1, current[j - 1] + 1, previous[j - 1] + cost});
        }
        previous.swap(current);
    }

    const size_t max_len = std::max(lhs.size(), rhs.size());
    return max_len == 0 ? 1.0f : 1.0f - static_cast<f32>(previous[rhs.size()]) / static_cast<f32>(max_len);
}

} // namespace hola
