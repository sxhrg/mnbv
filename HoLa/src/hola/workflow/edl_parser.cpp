// hola/workflow/edl_parser.cpp - CMX 3600 EDL parser/exporter
#include "hola/workflow/edl_parser.h"
#include <sstream>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace hola {

namespace {

std::string trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return std::string(s);
}

std::vector<std::string> split_whitespace(std::string_view line) {
    std::vector<std::string> tokens;
    std::string token;
    bool in_token = false;
    for (char c : line) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (in_token) { tokens.push_back(token); token.clear(); in_token = false; }
        } else {
            token += c;
            in_token = true;
        }
    }
    if (in_token) tokens.push_back(token);
    return tokens;
}

Timecode parse_timecode_string(std::string_view str, const Rational& fps) {
    // "HH:MM:SS:FF" or "HH:MM:SS;FF"
    if (str.size() < 11) return {};
    bool df = (str[8] == ';');
    i32 hh = std::stoi(std::string(str.substr(0, 2)));
    i32 mm = std::stoi(std::string(str.substr(3, 2)));
    i32 ss = std::stoi(std::string(str.substr(6, 2)));
    i32 ff = std::stoi(std::string(str.substr(9, 2)));
    (void)fps;
    return Timecode(hh, mm, ss, ff, df);
}

EdlEvent::TrackType parse_track_type(std::string_view t) {
    if (t == "V") return EdlEvent::TrackType::Video;
    if (t == "A" || t == "A1" || t == "A2" || t == "AA") return EdlEvent::TrackType::Audio;
    if (t == "B" || t == "AA/V") return EdlEvent::TrackType::AudioVideo;
    return EdlEvent::TrackType::Video;
}

std::string track_type_to_string(EdlEvent::TrackType t) {
    switch (t) {
        case EdlEvent::TrackType::Video: return "V";
        case EdlEvent::TrackType::Audio: return "A";
        case EdlEvent::TrackType::AudioVideo: return "B";
    }
    return "V";
}

std::string edit_type_to_string(EdlEvent::EditType t) {
    switch (t) {
        case EdlEvent::EditType::Cut: return "C";
        case EdlEvent::EditType::Dissolve: return "D";
        case EdlEvent::EditType::Wipe: return "W";
    }
    return "C";
}

} // anonymous namespace

Result<EdlDocument> parse_edl(std::string_view content, const Rational& frame_rate) {
    EdlDocument doc;
    doc.frame_rate = frame_rate;

    std::istringstream stream(std::string(content));
    std::string line;
    i32 current_event_idx = -1;

    while (std::getline(stream, line)) {
        // Strip trailing CR/whitespace
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
            line.pop_back();
        if (line.empty()) continue;

        // TITLE line
        if (line.size() >= 6 && line.substr(0, 6) == "TITLE:") {
            doc.title = trim(line.substr(6));
            continue;
        }

        // FCM line
        if (line.find("FCM:") != std::string::npos) {
            if (line.find("DROP FRAME") != std::string::npos)
                doc.drop_frame = true;
            continue;
        }

        // Comment lines (start with *)
        if (line[0] == '*') {
            if (current_event_idx >= 0 && current_event_idx < static_cast<i32>(doc.events.size())) {
                auto& evt = doc.events[current_event_idx];
                std::string comment_body = trim(line.substr(1));

                if (comment_body.find("FROM CLIP NAME:") != std::string::npos) {
                    auto pos = comment_body.find(':');
                    evt.clip_name = trim(comment_body.substr(pos + 1));
                } else if (comment_body.find("MOTION EFFECT") != std::string::npos) {
                    // Parse speed from "* MOTION EFFECT AT SPEED 050.0"
                    auto speed_pos = comment_body.find("SPEED");
                    if (speed_pos != std::string::npos) {
                        std::string speed_str = trim(comment_body.substr(speed_pos + 5));
                        try { evt.speed = std::stof(speed_str) / 100.0f; } catch (...) {}
                    }
                } else {
                    if (!evt.comment.empty()) evt.comment += "\n";
                    evt.comment += comment_body;
                }
            }
            continue;
        }

        // Try to parse as event line
        auto tokens = split_whitespace(line);
        if (tokens.size() < 8) continue;

        // First token must be a number (event number)
        i32 event_num = 0;
        try { event_num = std::stoi(tokens[0]); } catch (...) { continue; }

        EdlEvent evt;
        evt.event_number = event_num;
        evt.reel_name = tokens[1];
        evt.track = parse_track_type(tokens[2]);

        // Parse edit type (tokens[3], possibly tokens[4] for duration)
        std::string edit_str = tokens[3];
        i32 tc_start_idx = 4; // index where timecodes begin

        if (edit_str == "C") {
            evt.edit = EdlEvent::EditType::Cut;
        } else if (edit_str[0] == 'D') {
            evt.edit = EdlEvent::EditType::Dissolve;
            // Duration may be appended or in next token
            if (edit_str.size() > 1) {
                try { evt.wipe_code = std::stoi(edit_str.substr(1)); } catch (...) {}
            } else if (tokens.size() > 8) {
                try { evt.wipe_code = std::stoi(tokens[4]); tc_start_idx = 5; } catch (...) {}
            }
        } else if (edit_str[0] == 'W') {
            evt.edit = EdlEvent::EditType::Wipe;
            if (edit_str.size() > 1) {
                try { evt.wipe_code = std::stoi(edit_str.substr(1)); } catch (...) {}
            } else if (tokens.size() > 8) {
                try { evt.wipe_code = std::stoi(tokens[4]); tc_start_idx = 5; } catch (...) {}
            }
        }

        // Parse 4 timecodes
        if (tc_start_idx + 3 < static_cast<i32>(tokens.size())) {
            evt.src_in  = parse_timecode_string(tokens[tc_start_idx],     frame_rate);
            evt.src_out = parse_timecode_string(tokens[tc_start_idx + 1], frame_rate);
            evt.rec_in  = parse_timecode_string(tokens[tc_start_idx + 2], frame_rate);
            evt.rec_out = parse_timecode_string(tokens[tc_start_idx + 3], frame_rate);
        }

        doc.events.push_back(std::move(evt));
        current_event_idx = static_cast<i32>(doc.events.size()) - 1;
    }

    return doc;
}

Result<EdlDocument> load_edl(std::string_view path, const Rational& frame_rate) {
    std::ifstream file(std::string(path));
    if (!file.is_open())
        return Status::io_error("cannot open EDL file: " + std::string(path), "edl");

    std::string content((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
    return parse_edl(content, frame_rate);
}

std::string export_edl(const EdlDocument& doc) {
    std::string out;

    out += "TITLE: " + doc.title + "\r\n";
    if (doc.drop_frame)
        out += "FCM: DROP FRAME\r\n";
    else
        out += "FCM: NON-DROP FRAME\r\n";
    out += "\r\n";

    for (const auto& evt : doc.events) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%03d", evt.event_number);

        out += buf;
        out += "  ";
        // Pad reel name to 8 chars
        std::string reel = evt.reel_name;
        while (reel.size() < 8) reel += ' ';
        out += reel;

        out += track_type_to_string(evt.track);
        out += "     ";

        std::string edit = edit_type_to_string(evt.edit);
        out += edit;

        if (evt.edit != EdlEvent::EditType::Cut && evt.wipe_code > 0) {
            char dur[8];
            std::snprintf(dur, sizeof(dur), " %03d", evt.wipe_code);
            out += dur;
        }

        out += "        ";
        out += evt.src_in.to_string();
        out += " ";
        out += evt.src_out.to_string();
        out += " ";
        out += evt.rec_in.to_string();
        out += " ";
        out += evt.rec_out.to_string();
        out += "\r\n";

        if (!evt.clip_name.empty())
            out += "* FROM CLIP NAME: " + evt.clip_name + "\r\n";
        if (!evt.comment.empty())
            out += "* " + evt.comment + "\r\n";
    }

    return out;
}

Result<void> save_edl(const EdlDocument& doc, std::string_view path) {
    std::ofstream file(std::string(path));
    if (!file.is_open())
        return Status::io_error("cannot write EDL file: " + std::string(path), "edl");

    file << export_edl(doc);
    return {};
}

} // namespace hola
