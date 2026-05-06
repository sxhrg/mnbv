// hola/vis/image_export.cpp - 图像导出实现
// 支持 BMP、TGA、PPM 格式，不依赖外部库
#include "hola/vis/chart_renderer.h"

#include <cstdio>
#include <cstdint>
#include <cstring>

namespace hola::vis {

// ---- 小端写入辅助 ----

static void write_u16_le(uint8_t* buf, uint16_t v) {
    buf[0] = static_cast<uint8_t>(v & 0xFF);
    buf[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

static void write_u32_le(uint8_t* buf, uint32_t v) {
    buf[0] = static_cast<uint8_t>(v & 0xFF);
    buf[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    buf[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    buf[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

static void write_i32_le(uint8_t* buf, int32_t v) {
    write_u32_le(buf, static_cast<uint32_t>(v));
}

// ============================================================
// export_bmp
// ============================================================
VisStatus export_bmp(const FrameBuffer& fb, const char* path) {
    if (fb.empty())
        return VisStatus::error(VisError::InvalidParam, "FrameBuffer is empty");
    if (!path || path[0] == '\0')
        return VisStatus::error(VisError::InvalidParam, "path is null or empty");

    const int32_t w = fb.width();
    const int32_t h = fb.height();

    // 每行 4 字节对齐（32bpp 天然对齐，无需填充）
    const uint32_t row_bytes    = static_cast<uint32_t>(w) * 4u;
    const uint32_t pixel_data   = 14u + 40u;          // BITMAPFILEHEADER + BITMAPINFOHEADER
    const uint32_t file_size    = pixel_data + row_bytes * static_cast<uint32_t>(h);

    // BITMAPFILEHEADER (14 bytes)
    uint8_t file_hdr[14] = {};
    file_hdr[0] = 'B';
    file_hdr[1] = 'M';
    write_u32_le(file_hdr + 2,  file_size);
    write_u16_le(file_hdr + 6,  0);   // reserved1
    write_u16_le(file_hdr + 8,  0);   // reserved2
    write_u32_le(file_hdr + 10, pixel_data);

    // BITMAPINFOHEADER (40 bytes)
    uint8_t info_hdr[40] = {};
    write_u32_le(info_hdr + 0,  40u);                          // biSize
    write_i32_le(info_hdr + 4,  w);                            // biWidth
    write_i32_le(info_hdr + 8,  h);                            // biHeight (正值 = 自底向上)
    write_u16_le(info_hdr + 12, 1u);                           // biPlanes
    write_u16_le(info_hdr + 14, 32u);                          // biBitCount
    write_u32_le(info_hdr + 16, 0u);                           // biCompression = BI_RGB
    write_u32_le(info_hdr + 20, row_bytes * static_cast<uint32_t>(h)); // biSizeImage
    write_i32_le(info_hdr + 24, 2835);                         // biXPelsPerMeter (~72 dpi)
    write_i32_le(info_hdr + 28, 2835);                         // biYPelsPerMeter
    write_u32_le(info_hdr + 32, 0u);                           // biClrUsed
    write_u32_le(info_hdr + 36, 0u);                           // biClrImportant

    FILE* fp = std::fopen(path, "wb");
    if (!fp)
        return VisStatus::error(VisError::IoError, "failed to open file for writing");

    std::fwrite(file_hdr, 1, sizeof(file_hdr), fp);
    std::fwrite(info_hdr, 1, sizeof(info_hdr), fp);

    // BMP 自底向上，且像素格式为 BGRA
    std::vector<uint8_t> row_buf(static_cast<size_t>(w) * 4);
    for (int32_t y = h - 1; y >= 0; --y) {
        const uint8_t* src = fb.row(y);
        for (int32_t x = 0; x < w; ++x) {
            // RGBA -> BGRA
            row_buf[static_cast<size_t>(x) * 4 + 0] = src[x * 4 + 2]; // B
            row_buf[static_cast<size_t>(x) * 4 + 1] = src[x * 4 + 1]; // G
            row_buf[static_cast<size_t>(x) * 4 + 2] = src[x * 4 + 0]; // R
            row_buf[static_cast<size_t>(x) * 4 + 3] = src[x * 4 + 3]; // A
        }
        std::fwrite(row_buf.data(), 1, row_buf.size(), fp);
    }

    std::fclose(fp);
    return VisStatus::success();
}

// ============================================================
// export_tga
// ============================================================
VisStatus export_tga(const FrameBuffer& fb, const char* path) {
    if (fb.empty())
        return VisStatus::error(VisError::InvalidParam, "FrameBuffer is empty");
    if (!path || path[0] == '\0')
        return VisStatus::error(VisError::InvalidParam, "path is null or empty");

    const int32_t  w = fb.width();
    const int32_t  h = fb.height();

    // TGA Header (18 bytes)
    uint8_t hdr[18] = {};
    hdr[0]  = 0;    // id_length
    hdr[1]  = 0;    // colormap_type = no colormap
    hdr[2]  = 2;    // image_type = uncompressed true-color
    // colormap spec: bytes 3-7, all zero
    write_u16_le(hdr + 8,  0);                          // x_origin
    write_u16_le(hdr + 10, 0);                          // y_origin
    write_u16_le(hdr + 12, static_cast<uint16_t>(w));   // width
    write_u16_le(hdr + 14, static_cast<uint16_t>(h));   // height
    hdr[16] = 32;   // bpp
    hdr[17] = 0x28; // image_descriptor: bit5=1 (top-left origin), bits3-0=8 (alpha depth)

    FILE* fp = std::fopen(path, "wb");
    if (!fp)
        return VisStatus::error(VisError::IoError, "failed to open file for writing");

    std::fwrite(hdr, 1, sizeof(hdr), fp);

    // 自顶向下，像素格式 BGRA
    std::vector<uint8_t> row_buf(static_cast<size_t>(w) * 4);
    for (int32_t y = 0; y < h; ++y) {
        const uint8_t* src = fb.row(y);
        for (int32_t x = 0; x < w; ++x) {
            row_buf[static_cast<size_t>(x) * 4 + 0] = src[x * 4 + 2]; // B
            row_buf[static_cast<size_t>(x) * 4 + 1] = src[x * 4 + 1]; // G
            row_buf[static_cast<size_t>(x) * 4 + 2] = src[x * 4 + 0]; // R
            row_buf[static_cast<size_t>(x) * 4 + 3] = src[x * 4 + 3]; // A
        }
        std::fwrite(row_buf.data(), 1, row_buf.size(), fp);
    }

    std::fclose(fp);
    return VisStatus::success();
}

// ============================================================
// export_ppm
// ============================================================
VisStatus export_ppm(const FrameBuffer& fb, const char* path) {
    if (fb.empty())
        return VisStatus::error(VisError::InvalidParam, "FrameBuffer is empty");
    if (!path || path[0] == '\0')
        return VisStatus::error(VisError::InvalidParam, "path is null or empty");

    const int32_t w = fb.width();
    const int32_t h = fb.height();

    FILE* fp = std::fopen(path, "wb");
    if (!fp)
        return VisStatus::error(VisError::IoError, "failed to open file for writing");

    // PPM P6 文本头
    std::fprintf(fp, "P6\n%d %d\n255\n", w, h);

    // 像素数据：RGB，丢弃 Alpha
    std::vector<uint8_t> row_buf(static_cast<size_t>(w) * 3);
    for (int32_t y = 0; y < h; ++y) {
        const uint8_t* src = fb.row(y);
        for (int32_t x = 0; x < w; ++x) {
            row_buf[static_cast<size_t>(x) * 3 + 0] = src[x * 4 + 0]; // R
            row_buf[static_cast<size_t>(x) * 3 + 1] = src[x * 4 + 1]; // G
            row_buf[static_cast<size_t>(x) * 3 + 2] = src[x * 4 + 2]; // B
        }
        std::fwrite(row_buf.data(), 1, row_buf.size(), fp);
    }

    std::fclose(fp);
    return VisStatus::success();
}

} // namespace hola::vis
