// hola/dsp/wav_io.cpp - WAV file read/write implementation
#include "hola/dsp/wav_io.h"
#include <fstream>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <limits>

namespace hola::dsp {

using namespace hola;

namespace {

constexpr const char* kDomain = "dsp";
constexpr u16 kWavFormatPcm = 1;
constexpr u16 kWavFormatIeeeFloat = 3;

// Little-endian read/write helpers
static u16 read_u16_le(const u8* p) { return static_cast<u16>(p[0]) | (static_cast<u16>(p[1]) << 8); }
static u32 read_u32_le(const u8* p) {
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8)
         | (static_cast<u32>(p[2]) << 16) | (static_cast<u32>(p[3]) << 24);
}
static void write_u16_le(u8* p, u16 v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; }
static void write_u32_le(u8* p, u32 v) {
    p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF;
    p[2] = (v >> 16) & 0xFF; p[3] = (v >> 24) & 0xFF;
}

static i32 read_i24_le(const u8* p) {
    i32 val = static_cast<i32>(p[0]) | (static_cast<i32>(p[1]) << 8) | (static_cast<i32>(p[2]) << 16);
    if (val & 0x800000) val |= ~0xFFFFFF; // sign extend
    return val;
}

static void write_i24_le(u8* p, i32 v) {
    p[0] = static_cast<u8>(v & 0xFF);
    p[1] = static_cast<u8>((v >> 8) & 0xFF);
    p[2] = static_cast<u8>((v >> 16) & 0xFF);
}

struct WavHeader {
    u16 format_tag = 0;
    u16 channels = 0;
    u32 sample_rate = 0;
    u16 bits_per_sample = 0;
    u32 data_offset = 0;
    u32 data_size = 0;
};

struct WavLayout {
    i32 bytes_per_sample = 0;
    i32 frame_size = 0;
    i64 total_frames = 0;
};

Result<void> read_exact(std::ifstream& file, void* dst, std::streamsize size, std::string_view label) {
    if (size <= 0) {
        return {};
    }

    file.read(reinterpret_cast<char*>(dst), size);
    if (!file || file.gcount() != size) {
        return Status::parse_error("Unexpected end of file while reading " + std::string(label),
                                   kDomain);
    }
    return {};
}

Result<std::streamoff> query_file_size(std::ifstream& file) {
    const auto current = file.tellg();
    if (current < 0) {
        return Status::io_error("Failed to determine file position", kDomain);
    }

    file.clear();
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size < 0) {
        return Status::io_error("Failed to determine file size", kDomain);
    }

    file.clear();
    file.seekg(current, std::ios::beg);
    if (!file) {
        return Status::io_error("Failed to restore file position", kDomain);
    }
    return size;
}

Result<void> skip_chunk_remainder(std::ifstream& file, u32 chunk_size, u32 consumed_bytes) {
    if (consumed_bytes > chunk_size) {
        return Status::parse_error("WAV chunk consumed more bytes than declared", kDomain);
    }

    const std::streamoff remaining = static_cast<std::streamoff>(chunk_size - consumed_bytes);
    const std::streamoff padding = (chunk_size & 1u) != 0u ? 1 : 0;
    if (remaining == 0 && padding == 0) {
        return {};
    }

    file.seekg(remaining + padding, std::ios::cur);
    if (!file) {
        return Status::parse_error("Failed to skip WAV chunk payload", kDomain);
    }
    return {};
}

Result<void> validate_wav_encoding(const WavHeader& hdr) {
    if (hdr.channels == 0) {
        return Status::parse_error("WAV channel count must be positive", kDomain);
    }
    if (hdr.sample_rate == 0) {
        return Status::parse_error("WAV sample rate must be positive", kDomain);
    }
    if (hdr.bits_per_sample == 0 || (hdr.bits_per_sample % 8u) != 0u) {
        return Status::parse_error("WAV bits-per-sample must be byte-aligned", kDomain);
    }

    switch (hdr.format_tag) {
    case kWavFormatPcm:
        if (hdr.bits_per_sample == 8 || hdr.bits_per_sample == 16 || hdr.bits_per_sample == 24) {
            return {};
        }
        return Status::unsupported("Unsupported PCM WAV bit depth", kDomain);
    case kWavFormatIeeeFloat:
        if (hdr.bits_per_sample == 32) {
            return {};
        }
        return Status::unsupported("Unsupported IEEE float WAV bit depth", kDomain);
    default:
        return Status::unsupported("Unsupported WAV format (only PCM and IEEE float)", kDomain);
    }
}

Result<WavLayout> derive_wav_layout(const WavHeader& hdr) {
    HOLA_TRY(validate_wav_encoding(hdr));

    WavLayout layout;
    layout.bytes_per_sample = static_cast<i32>(hdr.bits_per_sample / 8u);
    if (layout.bytes_per_sample <= 0) {
        return Status::parse_error("Invalid WAV bytes-per-sample", kDomain);
    }
    if (hdr.channels >
        static_cast<u16>(std::numeric_limits<i32>::max() / layout.bytes_per_sample)) {
        return Status::resource_exhausted("WAV frame size exceeds supported limits", kDomain);
    }

    layout.frame_size = layout.bytes_per_sample * static_cast<i32>(hdr.channels);
    if (layout.frame_size <= 0) {
        return Status::parse_error("Invalid WAV frame size", kDomain);
    }
    if ((hdr.data_size % static_cast<u32>(layout.frame_size)) != 0u) {
        return Status::parse_error("WAV data chunk is not aligned to whole frames", kDomain);
    }

    layout.total_frames = static_cast<i64>(hdr.data_size) / layout.frame_size;
    return layout;
}

static Result<WavHeader> parse_wav_header(std::ifstream& file) {
    auto file_size_res = query_file_size(file);
    if (!file_size_res.ok()) {
        return file_size_res.error();
    }
    const std::streamoff file_size = file_size_res.value();

    u8 buf[12];
    auto riff_res = read_exact(file, buf, 12, "RIFF header");
    if (!riff_res.ok()) {
        return riff_res.error();
    }
    if (std::memcmp(buf, "RIFF", 4) != 0) {
        return Status::parse_error("Not a RIFF file", kDomain);
    }
    if (std::memcmp(buf + 8, "WAVE", 4) != 0) {
        return Status::parse_error("Not a WAVE file", kDomain);
    }

    WavHeader hdr;
    bool found_fmt = false;
    bool found_data = false;

    // Parse chunks
    while (file && !(found_fmt && found_data)) {
        u8 chunk_hdr[8];
        auto chunk_res = read_exact(file, chunk_hdr, 8, "chunk header");
        if (!chunk_res.ok()) {
            break;
        }

        u32 chunk_size = read_u32_le(chunk_hdr + 4);

        if (std::memcmp(chunk_hdr, "fmt ", 4) == 0) {
            if (chunk_size < 16) {
                return Status::parse_error("fmt chunk too small", kDomain);
            }
            u8 fmt[16];
            auto fmt_res = read_exact(file, fmt, 16, "fmt chunk");
            if (!fmt_res.ok()) {
                return fmt_res.error();
            }

            hdr.format_tag = read_u16_le(fmt);
            hdr.channels = read_u16_le(fmt + 2);
            hdr.sample_rate = read_u32_le(fmt + 4);
            // bytes 8-11: byte rate, bytes 12-13: block align
            hdr.bits_per_sample = read_u16_le(fmt + 14);
            found_fmt = true;

            // Skip remaining fmt bytes
            auto skip_fmt_res = skip_chunk_remainder(file, chunk_size, 16);
            if (!skip_fmt_res.ok()) {
                return skip_fmt_res.error();
            }
        } else if (std::memcmp(chunk_hdr, "data", 4) == 0) {
            const auto data_offset = file.tellg();
            if (data_offset < 0 ||
                data_offset > static_cast<std::streamoff>(std::numeric_limits<u32>::max())) {
                return Status::parse_error("WAV data chunk offset exceeds supported limits",
                                           kDomain);
            }
            hdr.data_offset = static_cast<u32>(data_offset);
            hdr.data_size = chunk_size;
            found_data = true;

            auto skip_data_res = skip_chunk_remainder(file, chunk_size, 0);
            if (!skip_data_res.ok()) {
                return skip_data_res.error();
            }
        } else {
            // Skip unknown chunk
            auto skip_unknown_res = skip_chunk_remainder(file, chunk_size, 0);
            if (!skip_unknown_res.ok()) {
                return skip_unknown_res.error();
            }
        }
    }

    if (!found_fmt) return Status::parse_error("Missing fmt chunk", kDomain);
    if (!found_data) return Status::parse_error("Missing data chunk", kDomain);
    HOLA_TRY(validate_wav_encoding(hdr));

    const i64 data_end = static_cast<i64>(hdr.data_offset) + static_cast<i64>(hdr.data_size);
    if (data_end > static_cast<i64>(file_size)) {
        return Status::parse_error("WAV data chunk exceeds file size", kDomain);
    }

    return hdr;
}

Result<WavInfo> wav_probe(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file) return Status::io_error("Cannot open file: " + std::string(path), "dsp");

    auto hdr_result = parse_wav_header(file);
    if (!hdr_result.ok()) return hdr_result.error();
    auto& hdr = hdr_result.value();

    auto layout_res = derive_wav_layout(hdr);
    if (!layout_res.ok()) return layout_res.error();

    WavInfo info;
    info.channels = static_cast<i32>(hdr.channels);
    info.sample_rate = static_cast<i32>(hdr.sample_rate);
    info.bits_per_sample = static_cast<i32>(hdr.bits_per_sample);
    info.is_float = (hdr.format_tag == kWavFormatIeeeFloat);
    info.total_samples = layout_res.value().total_frames;
    if (hdr.sample_rate > 0) {
        info.duration_seconds = static_cast<f64>(info.total_samples) / static_cast<f64>(hdr.sample_rate);
    }
    return info;
}

// Convert raw bytes to f32 samples
static Result<void> decode_samples(const u8* src, f32* dst, i64 sample_count, i32 channels,
                                   i32 bits_per_sample, bool is_float) {
    i32 bytes_per_sample = bits_per_sample / 8;
    i64 total = sample_count * channels;

    for (i64 i = 0; i < total; ++i) {
        const u8* p = src + i * bytes_per_sample;
        if (is_float && bits_per_sample == 32) {
            f32 val;
            std::memcpy(&val, p, 4);
            dst[i] = val;
        } else if (bits_per_sample == 8) {
            // 8-bit unsigned
            dst[i] = (static_cast<f32>(p[0]) - 128.0f) / 128.0f;
        } else if (bits_per_sample == 16) {
            i16 val = static_cast<i16>(static_cast<u16>(p[0]) | (static_cast<u16>(p[1]) << 8));
            dst[i] = static_cast<f32>(val) / 32768.0f;
        } else if (bits_per_sample == 24) {
            i32 val = read_i24_le(p);
            dst[i] = static_cast<f32>(val) / 8388608.0f;
        } else {
            return Status::unsupported("Unsupported WAV sample encoding", kDomain);
        }
    }
    return {};
}

Result<std::shared_ptr<AudioBuffer>> wav_load(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file) return Status::io_error("Cannot open file: " + std::string(path), kDomain);

    auto hdr_result = parse_wav_header(file);
    if (!hdr_result.ok()) return hdr_result.error();
    auto& hdr = hdr_result.value();

    auto layout_res = derive_wav_layout(hdr);
    if (!layout_res.ok()) return layout_res.error();
    const WavLayout layout = layout_res.value();

    if (layout.total_frames <= 0) return Status::parse_error("No audio data", kDomain);

    // Read raw data
    file.seekg(hdr.data_offset, std::ios::beg);
    std::vector<u8> raw(static_cast<size_t>(hdr.data_size));
    auto raw_res = read_exact(file,
                              raw.data(),
                              static_cast<std::streamsize>(raw.size()),
                              "WAV sample data");
    if (!raw_res.ok()) {
        return raw_res.error();
    }

    auto buffer = AudioBuffer::create(
        static_cast<i32>(hdr.channels),
        static_cast<i32>(layout.total_frames),
        static_cast<i32>(hdr.sample_rate));
    if (!buffer) return Status::internal("Failed to allocate AudioBuffer", kDomain);

    auto decode_res = decode_samples(raw.data(),
                                     buffer->data(),
                                     layout.total_frames,
                                     static_cast<i32>(hdr.channels),
                                     static_cast<i32>(hdr.bits_per_sample),
                                     hdr.format_tag == kWavFormatIeeeFloat);
    if (!decode_res.ok()) {
        return decode_res.error();
    }

    return buffer;
}

Result<std::shared_ptr<AudioBuffer>> wav_load_range(
    std::string_view path, i64 start_sample, i64 num_samples)
{
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file) return Status::io_error("Cannot open file: " + std::string(path), kDomain);

    auto hdr_result = parse_wav_header(file);
    if (!hdr_result.ok()) return hdr_result.error();
    auto& hdr = hdr_result.value();

    auto layout_res = derive_wav_layout(hdr);
    if (!layout_res.ok()) return layout_res.error();
    const WavLayout layout = layout_res.value();

    if (start_sample < 0 || start_sample >= layout.total_frames) {
        return Status::invalid_argument("start_sample out of range", kDomain);
    }

    i64 available = layout.total_frames - start_sample;
    i64 to_read = std::min(num_samples, available);
    if (to_read <= 0) return Status::invalid_argument("num_samples must be positive", kDomain);

    // Seek to start position in data chunk
    i64 byte_offset = static_cast<i64>(hdr.data_offset) + start_sample * layout.frame_size;
    file.seekg(byte_offset, std::ios::beg);

    i64 raw_bytes = to_read * layout.frame_size;
    std::vector<u8> raw(static_cast<size_t>(raw_bytes));
    auto raw_res = read_exact(file,
                              raw.data(),
                              static_cast<std::streamsize>(raw.size()),
                              "WAV range sample data");
    if (!raw_res.ok()) {
        return raw_res.error();
    }

    auto buffer = AudioBuffer::create(
        static_cast<i32>(hdr.channels),
        static_cast<i32>(to_read),
        static_cast<i32>(hdr.sample_rate));
    if (!buffer) return Status::internal("Failed to allocate AudioBuffer", kDomain);

    auto decode_res = decode_samples(raw.data(),
                                     buffer->data(),
                                     to_read,
                                     static_cast<i32>(hdr.channels),
                                     static_cast<i32>(hdr.bits_per_sample),
                                     hdr.format_tag == kWavFormatIeeeFloat);
    if (!decode_res.ok()) {
        return decode_res.error();
    }

    return buffer;
}

Result<void> wav_save(const AudioBuffer& buffer, std::string_view path, i32 bits_per_sample) {
    if (bits_per_sample != 8 && bits_per_sample != 16 && bits_per_sample != 24) {
        return Status::invalid_argument("bits_per_sample must be 8, 16, or 24", kDomain);
    }

    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    i32 sr = buffer.sample_rate();
    if (ch <= 0 || n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid buffer", kDomain);
    }

    i32 bytes_per_sample = bits_per_sample / 8;
    i32 block_align = ch * bytes_per_sample;
    u32 data_size = static_cast<u32>(n) * static_cast<u32>(block_align);
    u32 file_size = 36 + data_size;

    std::ofstream file(std::string(path), std::ios::binary);
    if (!file) return Status::io_error("Cannot create file: " + std::string(path), kDomain);

    // RIFF header (12 bytes)
    u8 riff[12];
    std::memcpy(riff, "RIFF", 4);
    write_u32_le(riff + 4, file_size);
    std::memcpy(riff + 8, "WAVE", 4);
    file.write(reinterpret_cast<char*>(riff), 12);

    // fmt chunk (24 bytes: 8 header + 16 data)
    u8 fmt[24];
    std::memcpy(fmt, "fmt ", 4);
    write_u32_le(fmt + 4, 16); // chunk size
    write_u16_le(fmt + 8, 1);  // PCM format
    write_u16_le(fmt + 10, static_cast<u16>(ch));
    write_u32_le(fmt + 12, static_cast<u32>(sr));
    write_u32_le(fmt + 16, static_cast<u32>(sr * block_align)); // byte rate
    write_u16_le(fmt + 20, static_cast<u16>(block_align));
    write_u16_le(fmt + 22, static_cast<u16>(bits_per_sample));
    file.write(reinterpret_cast<char*>(fmt), 24);

    // data chunk header (8 bytes)
    u8 data_hdr[8];
    std::memcpy(data_hdr, "data", 4);
    write_u32_le(data_hdr + 4, data_size);
    file.write(reinterpret_cast<char*>(data_hdr), 8);

    // Write sample data
    const f32* src = buffer.data();
    i64 total = static_cast<i64>(n) * ch;
    std::vector<u8> raw(static_cast<size_t>(total) * bytes_per_sample);

    for (i64 i = 0; i < total; ++i) {
        f32 s = std::clamp(src[i], -1.0f, 1.0f);
        u8* p = raw.data() + i * bytes_per_sample;

        if (bits_per_sample == 8) {
            p[0] = static_cast<u8>(std::clamp(static_cast<i32>(std::round(s * 128.0f + 128.0f)), 0, 255));
        } else if (bits_per_sample == 16) {
            i16 val = static_cast<i16>(std::clamp(
                static_cast<i32>(std::round(s * 32767.0f)), -32768, 32767));
            write_u16_le(p, static_cast<u16>(val));
        } else if (bits_per_sample == 24) {
            i32 val = std::clamp(
                static_cast<i32>(std::round(s * 8388607.0f)), -8388608, 8388607);
            write_i24_le(p, val);
        }
    }

    file.write(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
    if (!file) return Status::io_error("Failed to write data", kDomain);

    return {};
}

Result<void> wav_save_float(const AudioBuffer& buffer, std::string_view path) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    i32 sr = buffer.sample_rate();
    if (ch <= 0 || n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid buffer", kDomain);
    }

    i32 bytes_per_sample = 4;
    i32 block_align = ch * bytes_per_sample;
    u32 data_size = static_cast<u32>(n) * static_cast<u32>(block_align);
    u32 file_size = 36 + data_size;

    std::ofstream file(std::string(path), std::ios::binary);
    if (!file) return Status::io_error("Cannot create file: " + std::string(path), kDomain);

    // RIFF header
    u8 riff[12];
    std::memcpy(riff, "RIFF", 4);
    write_u32_le(riff + 4, file_size);
    std::memcpy(riff + 8, "WAVE", 4);
    file.write(reinterpret_cast<char*>(riff), 12);

    // fmt chunk - format tag 3 = IEEE float
    u8 fmt[24];
    std::memcpy(fmt, "fmt ", 4);
    write_u32_le(fmt + 4, 16);
    write_u16_le(fmt + 8, 3); // IEEE float
    write_u16_le(fmt + 10, static_cast<u16>(ch));
    write_u32_le(fmt + 12, static_cast<u32>(sr));
    write_u32_le(fmt + 16, static_cast<u32>(sr * block_align));
    write_u16_le(fmt + 20, static_cast<u16>(block_align));
    write_u16_le(fmt + 22, 32);
    file.write(reinterpret_cast<char*>(fmt), 24);

    // data chunk header
    u8 data_hdr[8];
    std::memcpy(data_hdr, "data", 4);
    write_u32_le(data_hdr + 4, data_size);
    file.write(reinterpret_cast<char*>(data_hdr), 8);

    // Canonicalize float samples to little-endian bytes before writing.
    std::vector<u8> raw(static_cast<size_t>(data_size), 0u);
    const f32* src = buffer.data();
    for (i64 sample_index = 0; sample_index < static_cast<i64>(n) * ch; ++sample_index) {
        u32 bits = 0;
        static_assert(sizeof(bits) == sizeof(src[sample_index]));
        std::memcpy(&bits, &src[sample_index], sizeof(bits));
        write_u32_le(raw.data() + sample_index * sizeof(bits), bits);
    }

    file.write(reinterpret_cast<const char*>(raw.data()), data_size);
    if (!file) return Status::io_error("Failed to write data", kDomain);

    return {};
}

} // namespace

} // namespace hola::dsp
