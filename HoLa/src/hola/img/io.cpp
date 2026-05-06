#include "hola/img/io.h"
#include "hola/img/convert.h"
#include "hola/algo/math_utils.h"
#include <cstring>
#include <fstream>
#include <string>
#include <algorithm>
#include <vector>

namespace hola::img {

// ---- BMP structures ----

#pragma pack(push, 1)
struct BmpFileHeader {
    u16 type = 0x4D42; // 'BM'
    u32 size = 0;
    u16 reserved1 = 0;
    u16 reserved2 = 0;
    u32 offset = 0;
};

struct BmpInfoHeader {
    u32 size = 40;
    i32 width = 0;
    i32 height = 0;
    u16 planes = 1;
    u16 bit_count = 24;
    u32 compression = 0;
    u32 image_size = 0;
    i32 x_ppm = 0;
    i32 y_ppm = 0;
    u32 colors_used = 0;
    u32 colors_important = 0;
};
#pragma pack(pop)

// ---- TGA header ----

#pragma pack(push, 1)
struct TgaHeader {
    u8 id_length = 0;
    u8 color_map_type = 0;
    u8 image_type = 0;       // 2 = uncompressed true-color
    u16 cm_first_entry = 0;
    u16 cm_length = 0;
    u8 cm_entry_size = 0;
    u16 x_origin = 0;
    u16 y_origin = 0;
    u16 width = 0;
    u16 height = 0;
    u8 pixel_depth = 0;      // 24 or 32
    u8 image_descriptor = 0; // bit 5: top-to-bottom
};
#pragma pack(pop)

// ---- Helper: get file extension (lowercase) ----

static std::string get_extension(std::string_view path) {
    auto dot = path.rfind('.');
    if (dot == std::string_view::npos) return {};
    std::string ext(path.substr(dot));
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

// ---- BMP I/O ----

Result<std::shared_ptr<Image>> load_bmp(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file)
        return Status::io_error("Cannot open BMP file: " + std::string(path), "img");

    BmpFileHeader fh;
    file.read(reinterpret_cast<char*>(&fh), sizeof(fh));
    if (!file || fh.type != 0x4D42)
        return Status::parse_error("Invalid BMP file header", "img");

    BmpInfoHeader ih;
    file.read(reinterpret_cast<char*>(&ih), sizeof(ih));
    if (!file || ih.size < 40)
        return Status::parse_error("Invalid BMP info header", "img");

    // Skip extra header bytes if present
    if (ih.size > 40) {
        file.seekg(static_cast<std::streamoff>(ih.size - 40), std::ios::cur);
    }

    if (ih.compression != 0)
        return Status::unsupported("Compressed BMP not supported", "img");
    if (ih.bit_count != 24 && ih.bit_count != 32)
        return Status::unsupported("Only 24-bit and 32-bit BMP supported", "img");

    bool bottom_up = ih.height > 0;
    i32 w = ih.width;
    i32 h = bottom_up ? ih.height : -ih.height;
    if (w <= 0 || h <= 0)
        return Status::parse_error("Invalid BMP dimensions", "img");

    i32 src_bpp = ih.bit_count / 8;
    i32 row_bytes = w * src_bpp;
    i32 padded_row = (row_bytes + 3) & ~3;

    file.seekg(fh.offset, std::ios::beg);

    auto result = Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return result.error();
    auto img = result.value();

    std::vector<u8> row_buf(static_cast<size_t>(padded_row));
    for (i32 y = 0; y < h; ++y) {
        i32 dst_y = bottom_up ? (h - 1 - y) : y;
        file.read(reinterpret_cast<char*>(row_buf.data()), padded_row);
        if (!file)
            return Status::io_error("Unexpected end of BMP data", "img");

        u8* dp = img->row(dst_y);
        for (i32 x = 0; x < w; ++x) {
            const u8* sp = row_buf.data() + x * src_bpp;
            dp[x * 4 + 0] = sp[2]; // B->R
            dp[x * 4 + 1] = sp[1]; // G->G
            dp[x * 4 + 2] = sp[0]; // R->B
            dp[x * 4 + 3] = (src_bpp == 4) ? sp[3] : 255;
        }
    }
    return img;
}

Result<void> save_bmp(const Image& image, std::string_view path) {
    i32 w = image.width();
    i32 h = image.height();
    i32 row_bytes = w * 3;
    i32 padded_row = (row_bytes + 3) & ~3;
    i32 padding = padded_row - row_bytes;

    BmpFileHeader fh;
    fh.offset = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader);
    fh.size = fh.offset + static_cast<u32>(padded_row) * static_cast<u32>(h);

    BmpInfoHeader ih;
    ih.width = w;
    ih.height = h; // bottom-up
    ih.bit_count = 24;
    ih.image_size = static_cast<u32>(padded_row) * static_cast<u32>(h);

    std::ofstream file(std::string(path), std::ios::binary);
    if (!file)
        return Status::io_error("Cannot create BMP file: " + std::string(path), "img");

    file.write(reinterpret_cast<const char*>(&fh), sizeof(fh));
    file.write(reinterpret_cast<const char*>(&ih), sizeof(ih));

    const auto& info = image.format_info();
    i32 bpp = info.bytes_per_pixel;
    std::vector<u8> row_buf(static_cast<size_t>(padded_row), 0);

    for (i32 y = h - 1; y >= 0; --y) {
        const u8* sp = image.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * bpp, image.format(), r, g, b, a);
            row_buf[static_cast<size_t>(x * 3 + 0)] = static_cast<u8>(algo::clamp(b * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 3 + 1)] = static_cast<u8>(algo::clamp(g * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 3 + 2)] = static_cast<u8>(algo::clamp(r * 255.0f + 0.5f, 0.0f, 255.0f));
        }
        // Zero padding bytes
        for (i32 p = 0; p < padding; ++p)
            row_buf[static_cast<size_t>(row_bytes + p)] = 0;
        file.write(reinterpret_cast<const char*>(row_buf.data()), padded_row);
    }

    if (!file)
        return Status::io_error("Failed writing BMP data", "img");
    return {};
}

// ---- TGA I/O ----

Result<std::shared_ptr<Image>> load_tga(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file)
        return Status::io_error("Cannot open TGA file: " + std::string(path), "img");

    TgaHeader th;
    file.read(reinterpret_cast<char*>(&th), sizeof(th));
    if (!file)
        return Status::parse_error("Invalid TGA header", "img");

    if (th.image_type != 2)
        return Status::unsupported("Only uncompressed true-color TGA supported", "img");
    if (th.pixel_depth != 24 && th.pixel_depth != 32)
        return Status::unsupported("Only 24-bit and 32-bit TGA supported", "img");

    i32 w = th.width;
    i32 h = th.height;
    if (w <= 0 || h <= 0)
        return Status::parse_error("Invalid TGA dimensions", "img");

    // Skip ID field
    if (th.id_length > 0)
        file.seekg(th.id_length, std::ios::cur);

    i32 src_bpp = th.pixel_depth / 8;
    bool top_origin = (th.image_descriptor & 0x20) != 0;

    auto result = Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return result.error();
    auto img = result.value();

    std::vector<u8> row_buf(static_cast<size_t>(w * src_bpp));
    for (i32 y = 0; y < h; ++y) {
        i32 dst_y = top_origin ? y : (h - 1 - y);
        file.read(reinterpret_cast<char*>(row_buf.data()), static_cast<std::streamsize>(w * src_bpp));
        if (!file)
            return Status::io_error("Unexpected end of TGA data", "img");

        u8* dp = img->row(dst_y);
        for (i32 x = 0; x < w; ++x) {
            const u8* sp = row_buf.data() + x * src_bpp;
            dp[x * 4 + 0] = sp[2]; // B->R
            dp[x * 4 + 1] = sp[1]; // G->G
            dp[x * 4 + 2] = sp[0]; // R->B
            dp[x * 4 + 3] = (src_bpp == 4) ? sp[3] : 255;
        }
    }
    return img;
}

Result<void> save_tga(const Image& image, std::string_view path) {
    i32 w = image.width();
    i32 h = image.height();

    TgaHeader th;
    th.image_type = 2;
    th.width = static_cast<u16>(w);
    th.height = static_cast<u16>(h);
    th.pixel_depth = 32;
    th.image_descriptor = 0x28; // top-origin + 8 alpha bits

    std::ofstream file(std::string(path), std::ios::binary);
    if (!file)
        return Status::io_error("Cannot create TGA file: " + std::string(path), "img");

    file.write(reinterpret_cast<const char*>(&th), sizeof(th));

    const auto& info = image.format_info();
    i32 bpp = info.bytes_per_pixel;
    std::vector<u8> row_buf(static_cast<size_t>(w * 4));

    for (i32 y = 0; y < h; ++y) {
        const u8* sp = image.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * bpp, image.format(), r, g, b, a);
            row_buf[static_cast<size_t>(x * 4 + 0)] = static_cast<u8>(algo::clamp(b * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 4 + 1)] = static_cast<u8>(algo::clamp(g * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 4 + 2)] = static_cast<u8>(algo::clamp(r * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 4 + 3)] = static_cast<u8>(algo::clamp(a * 255.0f + 0.5f, 0.0f, 255.0f));
        }
        file.write(reinterpret_cast<const char*>(row_buf.data()), static_cast<std::streamsize>(w * 4));
    }

    if (!file)
        return Status::io_error("Failed writing TGA data", "img");
    return {};
}

// ---- PPM I/O (P6 binary) ----

Result<std::shared_ptr<Image>> load_ppm(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file)
        return Status::io_error("Cannot open PPM file: " + std::string(path), "img");

    // Read magic
    char magic[3] = {};
    file.read(magic, 2);
    if (!file || magic[0] != 'P' || magic[1] != '6')
        return Status::parse_error("Invalid PPM magic (expected P6)", "img");

    // Skip whitespace and comments
    auto skip_ws_comments = [&]() {
        while (file) {
            char c = static_cast<char>(file.peek());
            if (c == '#') {
                std::string line;
                std::getline(file, line);
            } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                file.get();
            } else {
                break;
            }
        }
    };

    skip_ws_comments();
    i32 w = 0, h = 0, maxval = 0;
    file >> w;
    skip_ws_comments();
    file >> h;
    skip_ws_comments();
    file >> maxval;
    if (!file || w <= 0 || h <= 0 || maxval <= 0 || maxval > 255)
        return Status::parse_error("Invalid PPM header values", "img");

    // Skip single whitespace after maxval
    file.get();

    auto result = Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return result.error();
    auto img = result.value();

    std::vector<u8> row_buf(static_cast<size_t>(w * 3));
    f32 scale = 1.0f / static_cast<f32>(maxval);
    for (i32 y = 0; y < h; ++y) {
        file.read(reinterpret_cast<char*>(row_buf.data()), static_cast<std::streamsize>(w * 3));
        if (!file)
            return Status::io_error("Unexpected end of PPM data", "img");

        u8* dp = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            dp[x * 4 + 0] = row_buf[static_cast<size_t>(x * 3 + 0)];
            dp[x * 4 + 1] = row_buf[static_cast<size_t>(x * 3 + 1)];
            dp[x * 4 + 2] = row_buf[static_cast<size_t>(x * 3 + 2)];
            dp[x * 4 + 3] = 255;
        }
    }
    return img;
}

Result<void> save_ppm(const Image& image, std::string_view path) {
    i32 w = image.width();
    i32 h = image.height();

    std::ofstream file(std::string(path), std::ios::binary);
    if (!file)
        return Status::io_error("Cannot create PPM file: " + std::string(path), "img");

    // Write header
    std::string header = "P6\n" + std::to_string(w) + " " + std::to_string(h) + "\n255\n";
    file.write(header.data(), static_cast<std::streamsize>(header.size()));

    const auto& info = image.format_info();
    i32 bpp = info.bytes_per_pixel;
    std::vector<u8> row_buf(static_cast<size_t>(w * 3));

    for (i32 y = 0; y < h; ++y) {
        const u8* sp = image.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * bpp, image.format(), r, g, b, a);
            row_buf[static_cast<size_t>(x * 3 + 0)] = static_cast<u8>(algo::clamp(r * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 3 + 1)] = static_cast<u8>(algo::clamp(g * 255.0f + 0.5f, 0.0f, 255.0f));
            row_buf[static_cast<size_t>(x * 3 + 2)] = static_cast<u8>(algo::clamp(b * 255.0f + 0.5f, 0.0f, 255.0f));
        }
        file.write(reinterpret_cast<const char*>(row_buf.data()), static_cast<std::streamsize>(w * 3));
    }

    if (!file)
        return Status::io_error("Failed writing PPM data", "img");
    return {};
}

// ---- load_image / save_image (dispatch by extension) ----

Result<std::shared_ptr<Image>> load_image(std::string_view path) {
    std::string ext = get_extension(path);
    if (ext == ".bmp") return load_bmp(path);
    if (ext == ".tga") return load_tga(path);
    if (ext == ".ppm") return load_ppm(path);
    return Status::unsupported("Unsupported image format: " + ext, "img");
}

Result<void> save_image(const Image& image, std::string_view path) {
    std::string ext = get_extension(path);
    if (ext == ".bmp") return save_bmp(image, path);
    if (ext == ".tga") return save_tga(image, path);
    if (ext == ".ppm") return save_ppm(image, path);
    return Status::unsupported("Unsupported image format: " + ext, "img");
}

} // namespace hola::img
