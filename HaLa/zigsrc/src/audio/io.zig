//! HaLa Audio I/O — Audio file reading/writing and real-time streaming.
//!
//! Supports WAV format natively. Other formats (FLAC, MP3, OGG) via
//! optional external libraries.

const std = @import("std");
const c = @cImport({
    @cInclude("hala.h");
    @cInclude("hala_array.h");
});

/// Audio format.
pub const AudioFormat = enum(u32) {
    wav = 0,
    flac = 1,
    mp3 = 2,
    ogg = 3,
};

/// WAV file header (44 bytes).
pub const WavHeader = packed struct {
    riff: [4]u8 = "RIFF".*,
    file_size: u32 = 0,
    wave: [4]u8 = "WAVE".*,
    fmt_marker: [4]u8 = "fmt ".*,
    fmt_size: u32 = 16,
    format: u16 = 1, // PCM
    channels: u16 = 1,
    sample_rate: u32 = 44100,
    byte_rate: u32 = 0,
    block_align: u16 = 0,
    bits_per_sample: u16 = 16,
    data_marker: [4]u8 = "data".*,
    data_size: u32 = 0,
};

/// Audio buffer info returned to C callers.
pub const AudioInfo = extern struct {
    sample_rate: u32 = 0,
    channels: u32 = 0,
    num_samples: u64 = 0,
    bits_per_sample: u32 = 0,
    format: u32 = 0,
};

// ═══════════════════════════════════════════════════════════════
//  C-ABI exports
// ═══════════════════════════════════════════════════════════════

/// Read a WAV file and return audio data as a hala_array_t.
/// Returns null on failure. Caller owns the returned array.
export fn hala_audio_read_wav(
    path: [*:0]const u8,
    info_out: *AudioInfo,
) callconv(.C) ?*c.hala_array_t {
    const file = std.fs.cwd().openFileZ(path, .{}) catch return null;
    defer file.close();

    var header: WavHeader = undefined;
    const header_bytes: *[@sizeOf(WavHeader)]u8 = @ptrCast(&header);
    _ = file.readAll(header_bytes) catch return null;

    // Validate RIFF/WAVE
    if (!std.mem.eql(u8, &header.riff, "RIFF") or
        !std.mem.eql(u8, &header.wave, "WAVE"))
    {
        return null;
    }

    const num_samples = header.data_size / (header.bits_per_sample / 8) / header.channels;

    info_out.* = .{
        .sample_rate = header.sample_rate,
        .channels = header.channels,
        .num_samples = num_samples,
        .bits_per_sample = header.bits_per_sample,
        .format = 0, // WAV
    };

    // Create output array: shape = [channels, num_samples]
    var shape = [2]i64{ @intCast(header.channels), @intCast(num_samples) };
    const arr = c.hala_array_zeros(2, &shape, c.HALA_F64) orelse return null;

    // Read PCM data and convert to f64
    const data_ptr: [*]f64 = @ptrCast(@alignCast(arr.*.data));
    const total = @as(usize, @intCast(header.channels)) * @as(usize, @intCast(num_samples));

    if (header.bits_per_sample == 16) {
        var buf: [4096]i16 = undefined;
        var written: usize = 0;
        while (written < total) {
            const to_read = @min(buf.len, total - written);
            const bytes: [*]u8 = @ptrCast(&buf);
            const n = file.read(bytes[0 .. to_read * 2]) catch break;
            if (n == 0) break;
            const samples_read = n / 2;
            for (0..samples_read) |i| {
                data_ptr[written + i] = @as(f64, @floatFromInt(buf[i])) / 32768.0;
            }
            written += samples_read;
        }
    }

    return arr;
}

/// Write audio data to a WAV file.
export fn hala_audio_write_wav(
    path: [*:0]const u8,
    data: ?*const c.hala_array_t,
    sample_rate: u32,
) callconv(.C) i32 {
    if (data == null) return -1;
    const arr = data.?;

    const channels: u16 = if (arr.ndim >= 2) @intCast(arr.shape[0]) else 1;
    const num_samples: u32 = if (arr.ndim >= 2)
        @intCast(arr.shape[1])
    else
        @intCast(arr.size);

    const data_size = @as(u32, num_samples) * channels * 2; // 16-bit PCM

    var header = WavHeader{
        .file_size = 36 + data_size,
        .channels = channels,
        .sample_rate = sample_rate,
        .byte_rate = sample_rate * @as(u32, channels) * 2,
        .block_align = channels * 2,
        .bits_per_sample = 16,
        .data_size = data_size,
    };

    const file = std.fs.cwd().createFileZ(path, .{}) catch return -1;
    defer file.close();

    const header_bytes: *const [@sizeOf(WavHeader)]u8 = @ptrCast(&header);
    file.writeAll(header_bytes) catch return -1;

    // Convert f64 -> i16 PCM and write
    const src: [*]const f64 = @ptrCast(@alignCast(arr.data));
    const total = @as(usize, @intCast(arr.size));
    var buf: [4096]i16 = undefined;
    var written: usize = 0;

    while (written < total) {
        const chunk = @min(buf.len, total - written);
        for (0..chunk) |i| {
            const sample = @max(-1.0, @min(1.0, src[written + i]));
            buf[i] = @intFromFloat(sample * 32767.0);
        }
        const bytes: [*]const u8 = @ptrCast(&buf);
        file.writeAll(bytes[0 .. chunk * 2]) catch return -1;
        written += chunk;
    }

    return 0;
}

// ═══════════════════════════════════════════════════════════════
//  Tests
// ═══════════════════════════════════════════════════════════════

test "wav_header_size" {
    try std.testing.expectEqual(@as(usize, 44), @sizeOf(WavHeader));
}
