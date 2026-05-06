// hola/media_fmt/image_sequence.cpp - image sequence detection implementation
#include "hola/media_fmt/image_sequence.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <regex>
#include <set>
#include <unordered_map>

namespace hola::media_fmt {

namespace fs = std::filesystem;

std::string ImageSequence::frame_path(i32 frame) const {
    // Build the path: directory / prefix + padded_number + extension
    char num_buf[32];
    std::snprintf(num_buf, sizeof(num_buf), "%0*d", padding, frame);
    std::string filename = prefix + num_buf + extension;
    return path::join(directory, filename);
}

namespace {

// Parse a filename to extract prefix, numeric part, and extension.
// Returns false if no numeric portion found.
struct ParsedName {
    std::string prefix;
    std::string digits;
    std::string extension;
    i32 number = 0;
    i32 padding = 0;
};

bool parse_sequence_name(std::string_view filename, ParsedName& out) {
    // Find the last run of digits before the extension
    auto ext_sv = path::extension(filename);
    auto stem_sv = path::stem(filename);
    std::string stem(stem_sv);
    std::string ext(ext_sv);

    if (stem.empty()) return false;

    // Find last contiguous digit run in stem
    size_t digit_end = stem.size();
    while (digit_end > 0 && !std::isdigit(static_cast<unsigned char>(stem[digit_end - 1]))) {
        --digit_end;
    }
    if (digit_end == 0) return false;

    size_t digit_start = digit_end;
    while (digit_start > 0 && std::isdigit(static_cast<unsigned char>(stem[digit_start - 1]))) {
        --digit_start;
    }

    out.prefix = stem.substr(0, digit_start);
    out.digits = stem.substr(digit_start, digit_end - digit_start);
    out.extension = ext;
    out.padding = static_cast<i32>(out.digits.size());
    out.number = std::stoi(out.digits);

    // If there are non-digit characters after the digit run, it's not a clean sequence name
    if (digit_end != stem.size()) return false;

    return true;
}

} // anonymous namespace

Result<ImageSequence> detect_sequence(std::string_view sample_path) {
    auto fname = path::filename(sample_path);
    auto dir = path::parent(sample_path);

    ParsedName parsed;
    if (!parse_sequence_name(fname, parsed)) {
        return Status::parse_error(
            "Cannot detect sequence pattern from: " + std::string(fname), "media_fmt");
    }

    // Check that the format is an image type
    auto fmt = detect_by_extension(sample_path);
    if (!fmt.is_image) {
        return Status::invalid_argument(
            "File does not appear to be an image format: " + std::string(fname), "media_fmt");
    }

    std::string dir_str(dir);
    if (dir_str.empty()) dir_str = ".";

    std::error_code ec;
    if (!fs::is_directory(dir_str, ec)) {
        return Status::not_found("Directory not found: " + dir_str, "media_fmt");
    }

    // Scan directory for matching files
    std::set<i32> frame_numbers;
    for (auto& entry : fs::directory_iterator(dir_str, ec)) {
        if (!entry.is_regular_file()) continue;
        auto entry_name = entry.path().filename().string();
        ParsedName ep;
        if (parse_sequence_name(entry_name, ep) &&
            ep.prefix == parsed.prefix &&
            ep.extension == parsed.extension &&
            ep.padding == parsed.padding) {
            frame_numbers.insert(ep.number);
        }
    }

    if (frame_numbers.empty()) {
        return Status::not_found("No sequence files found", "media_fmt");
    }

    ImageSequence seq;
    seq.directory = dir_str;
    seq.prefix = parsed.prefix;
    seq.extension = parsed.extension;
    seq.padding = parsed.padding;
    seq.first_frame = *frame_numbers.begin();
    seq.last_frame = *frame_numbers.rbegin();
    seq.frame_count = static_cast<i32>(frame_numbers.size());

    // Build pattern string like "frame_%04d.exr"
    char pad_fmt[16];
    std::snprintf(pad_fmt, sizeof(pad_fmt), "%%0%dd", seq.padding);
    seq.pattern = seq.prefix + pad_fmt + seq.extension;

    // Find missing frames
    for (i32 f = seq.first_frame; f <= seq.last_frame; ++f) {
        if (frame_numbers.find(f) == frame_numbers.end()) {
            seq.missing_frames.push_back(f);
        }
    }

    return seq;
}

Result<std::vector<ImageSequence>> scan_directory(std::string_view dir_path) {
    std::string dir_str(dir_path);
    std::error_code ec;
    if (!fs::is_directory(dir_str, ec)) {
        return Status::not_found("Directory not found: " + dir_str, "media_fmt");
    }

    // Group files by (prefix, extension, padding)
    struct SeqKey {
        std::string prefix;
        std::string extension;
        i32 padding;
        bool operator==(const SeqKey& o) const {
            return prefix == o.prefix && extension == o.extension && padding == o.padding;
        }
    };
    struct SeqKeyHash {
        size_t operator()(const SeqKey& k) const {
            size_t h = std::hash<std::string>{}(k.prefix);
            h ^= std::hash<std::string>{}(k.extension) + 0x9e3779b9 + (h << 6) + (h >> 2);
            h ^= std::hash<i32>{}(k.padding) + 0x9e3779b9 + (h << 6) + (h >> 2);
            return h;
        }
    };

    std::unordered_map<SeqKey, std::set<i32>, SeqKeyHash> groups;

    for (auto& entry : fs::directory_iterator(dir_str, ec)) {
        if (!entry.is_regular_file()) continue;
        auto entry_name = entry.path().filename().string();

        // Only consider image files
        auto fmt = detect_by_extension(entry_name);
        if (!fmt.is_image) continue;

        ParsedName parsed;
        if (!parse_sequence_name(entry_name, parsed)) continue;

        SeqKey key{parsed.prefix, parsed.extension, parsed.padding};
        groups[key].insert(parsed.number);
    }

    std::vector<ImageSequence> sequences;
    for (auto& [key, frames] : groups) {
        if (frames.size() < 2) continue; // single file is not a sequence

        ImageSequence seq;
        seq.directory = dir_str;
        seq.prefix = key.prefix;
        seq.extension = key.extension;
        seq.padding = key.padding;
        seq.first_frame = *frames.begin();
        seq.last_frame = *frames.rbegin();
        seq.frame_count = static_cast<i32>(frames.size());

        char pad_fmt[16];
        std::snprintf(pad_fmt, sizeof(pad_fmt), "%%0%dd", seq.padding);
        seq.pattern = seq.prefix + pad_fmt + seq.extension;

        for (i32 f = seq.first_frame; f <= seq.last_frame; ++f) {
            if (frames.find(f) == frames.end()) {
                seq.missing_frames.push_back(f);
            }
        }

        sequences.push_back(std::move(seq));
    }

    // Sort by prefix for deterministic output
    std::sort(sequences.begin(), sequences.end(),
              [](const ImageSequence& a, const ImageSequence& b) {
                  return a.prefix < b.prefix;
              });

    return sequences;
}

} // namespace hola::media_fmt
