// hola/workflow/xml_exchange.cpp - FCP XML exchange parser/exporter
#include "hola/workflow/xml_exchange.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <optional>
#include <sstream>
#include <unordered_map>

namespace hola {

namespace {

std::string xml_trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return std::string(s);
}

std::string xml_unescape(std::string_view s) {
    std::string out;
    out.reserve(s.size());

    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') {
            out.push_back(s[i]);
            continue;
        }

        if (s.substr(i, 5) == "&amp;") {
            out.push_back('&');
            i += 4;
        } else if (s.substr(i, 4) == "&lt;") {
            out.push_back('<');
            i += 3;
        } else if (s.substr(i, 4) == "&gt;") {
            out.push_back('>');
            i += 3;
        } else if (s.substr(i, 6) == "&quot;") {
            out.push_back('"');
            i += 5;
        } else if (s.substr(i, 6) == "&apos;") {
            out.push_back('\'');
            i += 5;
        } else {
            out.push_back(s[i]);
        }
    }

    return out;
}

bool is_tag_boundary(char ch) {
    return std::isspace(static_cast<unsigned char>(ch)) || ch == '>' || ch == '/';
}

size_t find_tag_open(std::string_view xml, std::string_view tag, size_t pos = 0) {
    const std::string needle = "<" + std::string(tag);
    while (pos < xml.size()) {
        const auto start = xml.find(needle, pos);
        if (start == std::string_view::npos) {
            return start;
        }

        const size_t boundary = start + needle.size();
        if (boundary >= xml.size() || is_tag_boundary(xml[boundary])) {
            return start;
        }
        pos = boundary;
    }
    return std::string_view::npos;
}

// Extract text content between <tag...> and </tag>.
std::string extract_tag_content(std::string_view xml, std::string_view tag) {
    const auto start = find_tag_open(xml, tag);
    if (start == std::string_view::npos) {
        return {};
    }

    const auto tag_end = xml.find('>', start);
    if (tag_end == std::string_view::npos) {
        return {};
    }
    if (tag_end > start && xml[tag_end - 1] == '/') {
        return {};
    }

    const std::string close = "</" + std::string(tag) + ">";
    const auto end = xml.find(close, tag_end + 1);
    if (end == std::string_view::npos) {
        return {};
    }

    return std::string(xml.substr(tag_end + 1, end - (tag_end + 1)));
}

std::string extract_opening_tag(std::string_view block) {
    const auto tag_end = block.find('>');
    if (tag_end == std::string_view::npos) {
        return {};
    }
    return std::string(block.substr(0, tag_end + 1));
}

// Extract attribute value from a tag string: attr="value".
std::string extract_attribute(std::string_view tag_str, std::string_view attr) {
    const std::string needle = std::string(attr) + "=\"";
    auto pos = tag_str.find(needle);
    if (pos == std::string_view::npos) {
        return {};
    }
    pos += needle.size();
    const auto end = tag_str.find('"', pos);
    if (end == std::string_view::npos) {
        return {};
    }
    return xml_unescape(tag_str.substr(pos, end - pos));
}

// Find all occurrences of a block between <tag...> and </tag>.
std::vector<std::string> find_all_blocks(std::string_view xml, std::string_view tag) {
    std::vector<std::string> blocks;
    const std::string close_tag = "</" + std::string(tag) + ">";

    size_t pos = 0;
    while (pos < xml.size()) {
        const auto start = find_tag_open(xml, tag, pos);
        if (start == std::string_view::npos) {
            break;
        }

        const auto tag_end = xml.find('>', start);
        if (tag_end == std::string_view::npos) {
            break;
        }

        if (xml[tag_end - 1] == '/') {
            blocks.emplace_back(xml.substr(start, tag_end + 1 - start));
            pos = tag_end + 1;
            continue;
        }

        const auto close_pos = xml.find(close_tag, tag_end + 1);
        if (close_pos == std::string_view::npos) {
            break;
        }

        const auto block_end = close_pos + close_tag.size();
        blocks.emplace_back(xml.substr(start, block_end - start));
        pos = block_end;
    }
    return blocks;
}

// Escape XML special characters.
std::string xml_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:   out += c; break;
        }
    }
    return out;
}

std::optional<i64> parse_i64(std::string_view text) {
    const std::string trimmed = xml_trim(text);
    if (trimmed.empty()) {
        return std::nullopt;
    }

    try {
        return std::stoll(trimmed);
    } catch (...) {
        return std::nullopt;
    }
}

bool parse_bool_attribute(std::string_view text, bool default_value) {
    const std::string trimmed = xml_trim(text);
    if (trimmed.empty()) {
        return default_value;
    }

    std::string lowered(trimmed);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    if (lowered == "1" || lowered == "true" || lowered == "yes") {
        return true;
    }
    if (lowered == "0" || lowered == "false" || lowered == "no") {
        return false;
    }
    return default_value;
}

Rational default_frame_rate() {
    return Rational(24, 1);
}

Rational normalize_frame_rate(const Rational& frame_rate) {
    if (frame_rate.is_null() || frame_rate.num() == 0) {
        return default_frame_rate();
    }
    if (frame_rate.to_double() < 1.0) {
        return Rational(frame_rate.den(), frame_rate.num());
    }
    return frame_rate;
}

Rational parse_fcpx_time_seconds(std::string_view text) {
    std::string value = xml_trim(text);
    if (value.empty()) {
        return {};
    }

    if (!value.empty() && (value.back() == 's' || value.back() == 'S')) {
        value.pop_back();
    }

    try {
        const auto slash = value.find('/');
        if (slash != std::string::npos) {
            const i64 numerator = std::stoll(value.substr(0, slash));
            const i64 denominator = std::stoll(value.substr(slash + 1));
            if (denominator == 0) {
                return {};
            }
            return Rational(numerator, denominator);
        }

        if (value.find('.') != std::string::npos) {
            return Rational::from_double(std::stod(value));
        }

        return Rational(std::stoll(value), 1);
    } catch (...) {
        return {};
    }
}

void append_unique_media_file(XmlProject& project, const std::string& file_path) {
    if (file_path.empty()) {
        return;
    }
    if (std::find(project.media_files.begin(), project.media_files.end(), file_path)
        == project.media_files.end()) {
        project.media_files.push_back(file_path);
    }
}

void ensure_sequence_defaults(XmlSequence& seq) {
    seq.frame_rate = normalize_frame_rate(seq.frame_rate);
    if (seq.width <= 0) {
        seq.width = 1920;
    }
    if (seq.height <= 0) {
        seq.height = 1080;
    }

    if (!seq.duration.is_zero()) {
        return;
    }

    Rational max_end;
    for (const auto& clip : seq.video_clips) {
        const Rational end = clip.start + clip.duration;
        if (end > max_end) {
            max_end = end;
        }
    }
    for (const auto& clip : seq.audio_clips) {
        const Rational end = clip.start + clip.duration;
        if (end > max_end) {
            max_end = end;
        }
    }
    seq.duration = max_end;
}

XmlClip parse_clipitem(std::string_view block, i32 track_idx) {
    XmlClip clip;
    clip.track_index = track_idx;
    clip.name = xml_unescape(xml_trim(extract_tag_content(block, "name")));

    const std::string start_str = extract_tag_content(block, "start");
    const std::string end_str = extract_tag_content(block, "end");
    const std::string in_str = extract_tag_content(block, "in");
    const std::string out_str = extract_tag_content(block, "out");
    const std::string dur_str = extract_tag_content(block, "duration");

    if (const auto start = parse_i64(start_str)) {
        clip.start = Rational(*start, 1);
    }
    if (const auto duration = parse_i64(dur_str)) {
        clip.duration = Rational(*duration, 1);
    }
    if (const auto in_point = parse_i64(in_str)) {
        clip.in_point = Rational(*in_point, 1);
    }
    if (const auto out_point = parse_i64(out_str)) {
        clip.out_point = Rational(*out_point, 1);
    }

    if (clip.duration.is_zero()) {
        const auto start = parse_i64(start_str);
        const auto end = parse_i64(end_str);
        if (start && end) {
            clip.duration = Rational(*end - *start, 1);
        }
    }

    const std::string file_block = extract_tag_content(block, "file");
    if (!file_block.empty()) {
        clip.file_path = xml_unescape(xml_trim(extract_tag_content(file_block, "pathurl")));
        if (clip.file_path.empty()) {
            clip.file_path = xml_unescape(xml_trim(extract_tag_content(file_block, "name")));
        }
    }

    return clip;
}

Result<XmlProject> parse_xmeml_project(std::string_view content) {
    XmlProject project;
    project.name = xml_unescape(xml_trim(extract_tag_content(content, "name")));

    const auto seq_blocks = find_all_blocks(content, "sequence");
    for (const auto& seq_xml : seq_blocks) {
        XmlSequence seq;
        seq.name = xml_unescape(xml_trim(extract_tag_content(seq_xml, "name")));

        const std::string rate_block = extract_tag_content(seq_xml, "rate");
        if (!rate_block.empty()) {
            const auto timebase = parse_i64(extract_tag_content(rate_block, "timebase"));
            if (timebase && *timebase > 0) {
                seq.frame_rate = Rational(*timebase, 1);
            }
        }

        if (const auto duration = parse_i64(extract_tag_content(seq_xml, "duration"))) {
            seq.duration = Rational(*duration, 1);
        }

        const std::string video_block = extract_tag_content(seq_xml, "video");
        if (!video_block.empty()) {
            const auto track_blocks = find_all_blocks(video_block, "track");
            i32 track_idx = 0;
            for (const auto& track_xml : track_blocks) {
                const auto clip_blocks = find_all_blocks(track_xml, "clipitem");
                for (const auto& clip_xml : clip_blocks) {
                    XmlClip clip = parse_clipitem(clip_xml, track_idx);
                    append_unique_media_file(project, clip.file_path);
                    seq.video_clips.push_back(std::move(clip));
                }
                ++track_idx;
            }
        }

        const std::string audio_block = extract_tag_content(seq_xml, "audio");
        if (!audio_block.empty()) {
            const auto track_blocks = find_all_blocks(audio_block, "track");
            i32 track_idx = 0;
            for (const auto& track_xml : track_blocks) {
                const auto clip_blocks = find_all_blocks(track_xml, "clipitem");
                for (const auto& clip_xml : clip_blocks) {
                    XmlClip clip = parse_clipitem(clip_xml, track_idx);
                    append_unique_media_file(project, clip.file_path);
                    seq.audio_clips.push_back(std::move(clip));
                }
                ++track_idx;
            }
        }

        ensure_sequence_defaults(seq);
        project.sequences.push_back(std::move(seq));
    }

    if (project.name.empty() && !project.sequences.empty()) {
        project.name = project.sequences.front().name;
    }
    return project;
}

struct FormatInfo {
    Rational fps = default_frame_rate();
    i32 width = 1920;
    i32 height = 1080;
};

struct AssetInfo {
    std::string src;
    bool has_video = true;
    bool has_audio = false;
};

Result<XmlProject> parse_modern_fcpxml_project(std::string_view content) {
    XmlProject project;

    const auto project_blocks = find_all_blocks(content, "project");
    if (!project_blocks.empty()) {
        project.name = extract_attribute(extract_opening_tag(project_blocks.front()), "name");
    }
    if (project.name.empty()) {
        project.name = xml_unescape(xml_trim(extract_tag_content(content, "name")));
    }

    std::unordered_map<std::string, FormatInfo> format_map;
    for (const auto& format_xml : find_all_blocks(content, "format")) {
        const std::string tag = extract_opening_tag(format_xml);
        const std::string id = extract_attribute(tag, "id");
        if (id.empty()) {
            continue;
        }

        FormatInfo info;
        const Rational frame_duration =
            parse_fcpx_time_seconds(extract_attribute(tag, "frameDuration"));
        if (!frame_duration.is_zero()) {
            info.fps = normalize_frame_rate(Rational(frame_duration.den(), frame_duration.num()));
        }
        if (const auto width = parse_i64(extract_attribute(tag, "width"))) {
            info.width = static_cast<i32>(*width);
        }
        if (const auto height = parse_i64(extract_attribute(tag, "height"))) {
            info.height = static_cast<i32>(*height);
        }
        format_map[id] = info;
    }

    std::unordered_map<std::string, AssetInfo> asset_map;
    for (const auto& asset_xml : find_all_blocks(content, "asset")) {
        const std::string tag = extract_opening_tag(asset_xml);
        const std::string id = extract_attribute(tag, "id");
        if (id.empty()) {
            continue;
        }

        AssetInfo asset;
        asset.src = extract_attribute(tag, "src");
        asset.has_video = parse_bool_attribute(extract_attribute(tag, "hasVideo"), true);
        asset.has_audio = parse_bool_attribute(extract_attribute(tag, "hasAudio"), false);
        asset_map[id] = std::move(asset);
    }

    const auto sequence_blocks = find_all_blocks(content, "sequence");
    for (const auto& seq_xml : sequence_blocks) {
        XmlSequence seq;
        const std::string seq_tag = extract_opening_tag(seq_xml);
        seq.name = extract_attribute(seq_tag, "name");

        const std::string format_ref = extract_attribute(seq_tag, "format");
        const auto format_it = format_map.find(format_ref);
        if (format_it != format_map.end()) {
            seq.frame_rate = format_it->second.fps;
            seq.width = format_it->second.width;
            seq.height = format_it->second.height;
        } else {
            seq.frame_rate = default_frame_rate();
        }

        const Rational seq_duration_seconds =
            parse_fcpx_time_seconds(extract_attribute(seq_tag, "duration"));
        if (!seq_duration_seconds.is_zero()) {
            seq.duration = seq_duration_seconds * seq.frame_rate;
        }

        const std::string spine_xml = extract_tag_content(seq_xml, "spine");
        if (!spine_xml.empty()) {
            const auto clip_blocks = find_all_blocks(spine_xml, "asset-clip");
            for (const auto& clip_xml : clip_blocks) {
                const std::string clip_tag = extract_opening_tag(clip_xml);
                XmlClip clip;
                clip.name = extract_attribute(clip_tag, "name");
                clip.track_index = 0;

                if (const auto lane = parse_i64(extract_attribute(clip_tag, "lane"))) {
                    clip.track_index = std::max<i32>(0, static_cast<i32>(*lane));
                }

                const Rational offset_seconds =
                    parse_fcpx_time_seconds(extract_attribute(clip_tag, "offset"));
                const Rational start_seconds =
                    parse_fcpx_time_seconds(extract_attribute(clip_tag, "start"));
                const Rational duration_seconds =
                    parse_fcpx_time_seconds(extract_attribute(clip_tag, "duration"));

                clip.start = offset_seconds * seq.frame_rate;
                clip.duration = duration_seconds * seq.frame_rate;
                clip.in_point = start_seconds * seq.frame_rate;
                clip.out_point = clip.in_point + clip.duration;

                const std::string ref = extract_attribute(clip_tag, "ref");
                auto asset_it = asset_map.find(ref);
                bool has_video = true;
                bool has_audio = false;
                if (asset_it != asset_map.end()) {
                    clip.file_path = asset_it->second.src;
                    has_video = asset_it->second.has_video;
                    has_audio = asset_it->second.has_audio;
                }

                append_unique_media_file(project, clip.file_path);

                if (has_video || !has_audio) {
                    seq.video_clips.push_back(clip);
                }
                if (has_audio) {
                    seq.audio_clips.push_back(std::move(clip));
                }
            }
        }

        if (seq.name.empty()) {
            seq.name = project.name.empty() ? std::string("Sequence") : project.name;
        }

        ensure_sequence_defaults(seq);
        project.sequences.push_back(std::move(seq));
    }

    if (project.name.empty() && !project.sequences.empty()) {
        project.name = project.sequences.front().name;
    }
    return project;
}

} // anonymous namespace

Result<XmlProject> parse_fcpxml(std::string_view content) {
    if (content.find("<xmeml") == std::string_view::npos &&
        content.find("<fcpxml") == std::string_view::npos) {
        return Status::parse_error("not a valid FCP XML document", "xml_exchange");
    }

    if (content.find("<fcpxml") != std::string_view::npos &&
        content.find("<xmeml") == std::string_view::npos) {
        return parse_modern_fcpxml_project(content);
    }

    return parse_xmeml_project(content);
}

Result<XmlProject> load_fcpxml(std::string_view path) {
    std::ifstream file(std::string(path));
    if (!file.is_open())
        return Status::io_error("cannot open FCP XML file: " + std::string(path), "xml_exchange");

    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    return parse_fcpxml(content);
}

std::string export_fcpxml(const XmlProject& project) {
    std::string out;
    out += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    out += "<!DOCTYPE xmeml>\n";
    out += "<xmeml version=\"5\">\n";
    if (!project.name.empty()) {
        out += "  <name>" + xml_escape(project.name) + "</name>\n";
    }

    for (const auto& original_seq : project.sequences) {
        XmlSequence seq = original_seq;
        ensure_sequence_defaults(seq);

        out += "  <sequence>\n";
        out += "    <name>" + xml_escape(seq.name) + "</name>\n";
        out += "    <duration>" + std::to_string(seq.duration.num()) + "</duration>\n";
        out += "    <rate>\n";
        out += "      <timebase>" + std::to_string(seq.frame_rate.num()) + "</timebase>\n";
        out += "      <ntsc>FALSE</ntsc>\n";
        out += "    </rate>\n";
        out += "    <media>\n";

        // Video
        out += "      <video>\n";
        // Group clips by track index
        i32 max_track = 0;
        for (const auto& c : seq.video_clips) {
            if (c.track_index > max_track) {
                max_track = c.track_index;
            }
        }

        for (i32 t = 0; t <= max_track; ++t) {
            out += "        <track>\n";
            for (const auto& c : seq.video_clips) {
                if (c.track_index != t) {
                    continue;
                }
                out += "          <clipitem>\n";
                out += "            <name>" + xml_escape(c.name) + "</name>\n";
                out += "            <start>" + std::to_string(c.start.num()) + "</start>\n";
                out += "            <end>"
                    + std::to_string((c.start + c.duration).num())
                    + "</end>\n";
                out += "            <duration>" + std::to_string(c.duration.num()) + "</duration>\n";
                out += "            <in>" + std::to_string(c.in_point.num()) + "</in>\n";
                out += "            <out>" + std::to_string(c.out_point.num()) + "</out>\n";
                if (!c.file_path.empty()) {
                    out += "            <file>\n";
                    out += "              <pathurl>" + xml_escape(c.file_path) + "</pathurl>\n";
                    out += "            </file>\n";
                }
                out += "          </clipitem>\n";
            }
            out += "        </track>\n";
        }
        if (seq.video_clips.empty()) {
            out += "        <track/>\n";
        }
        out += "      </video>\n";

        // Audio
        out += "      <audio>\n";
        max_track = 0;
        for (const auto& c : seq.audio_clips) {
            if (c.track_index > max_track) {
                max_track = c.track_index;
            }
        }

        for (i32 t = 0; t <= max_track; ++t) {
            out += "        <track>\n";
            for (const auto& c : seq.audio_clips) {
                if (c.track_index != t) {
                    continue;
                }
                out += "          <clipitem>\n";
                out += "            <name>" + xml_escape(c.name) + "</name>\n";
                out += "            <start>" + std::to_string(c.start.num()) + "</start>\n";
                out += "            <end>"
                    + std::to_string((c.start + c.duration).num())
                    + "</end>\n";
                out += "            <duration>" + std::to_string(c.duration.num()) + "</duration>\n";
                out += "            <in>" + std::to_string(c.in_point.num()) + "</in>\n";
                out += "            <out>" + std::to_string(c.out_point.num()) + "</out>\n";
                if (!c.file_path.empty()) {
                    out += "            <file>\n";
                    out += "              <pathurl>" + xml_escape(c.file_path) + "</pathurl>\n";
                    out += "            </file>\n";
                }
                out += "          </clipitem>\n";
            }
            out += "        </track>\n";
        }
        if (seq.audio_clips.empty()) {
            out += "        <track/>\n";
        }
        out += "      </audio>\n";

        out += "    </media>\n";
        out += "  </sequence>\n";
    }

    out += "</xmeml>\n";
    return out;
}

Result<void> save_fcpxml(const XmlProject& project, std::string_view path) {
    std::ofstream file(std::string(path));
    if (!file.is_open())
        return Status::io_error("cannot write FCP XML file: " + std::string(path), "xml_exchange");

    file << export_fcpxml(project);
    return {};
}

} // namespace hola
