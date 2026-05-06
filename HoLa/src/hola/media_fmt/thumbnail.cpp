#include "hola/media_fmt/thumbnail.h"

#include "hola/core/path_utils.h"
#include "hola/media_fmt/exif.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/media_fmt/metadata.h"
#include "hola/img/io.h"
#include "hola/img/pixel.h"
#include "hola/img/resize.h"

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

#ifdef _WIN32
#include <Windows.h>
#include <objidl.h>
#include <wincodec.h>
#endif

namespace hola::media_fmt {

namespace {

std::pair<i32, i32> fit_dimensions(i32 src_w,
                                   i32 src_h,
                                   i32 max_w,
                                   i32 max_h,
                                   bool maintain_aspect) {
    max_w = std::max(1, max_w);
    max_h = std::max(1, max_h);

    if (!maintain_aspect) {
        return {max_w, max_h};
    }
    if (src_w <= 0 || src_h <= 0) {
        return {max_w, max_h};
    }

    const f64 scale_x = static_cast<f64>(max_w) / static_cast<f64>(src_w);
    const f64 scale_y = static_cast<f64>(max_h) / static_cast<f64>(src_h);
    f64 scale = std::min(scale_x, scale_y);
    if (scale > 1.0) {
        scale = 1.0;
    }

    const i32 dst_w = std::max(1, static_cast<i32>(src_w * scale + 0.5));
    const i32 dst_h = std::max(1, static_cast<i32>(src_h * scale + 0.5));
    return {dst_w, dst_h};
}

Result<std::vector<u8>> read_file_bytes(std::string_view path_value) {
    std::ifstream input(path::to_native(path_value), std::ios::binary | std::ios::ate);
    if (!input.is_open()) {
        return Status::io_error("Cannot open file: " + std::string(path_value), "media_fmt");
    }

    const std::streamsize size = input.tellg();
    if (size < 0) {
        return Status::io_error("Failed to size file: " + std::string(path_value), "media_fmt");
    }

    input.seekg(0, std::ios::beg);
    std::vector<u8> bytes(static_cast<std::size_t>(size));
    if (size > 0) {
        input.read(reinterpret_cast<char*>(bytes.data()), size);
        if (!input) {
            return Status::io_error("Failed to read file: " + std::string(path_value), "media_fmt");
        }
    }

    return bytes;
}

i32 read_orientation_tag_value(const std::map<std::string, std::string>& tags) {
    const auto it = tags.find("Orientation");
    if (it == tags.end() || it->second.empty()) {
        return 1;
    }

    char* end = nullptr;
    const long parsed = std::strtol(it->second.c_str(), &end, 10);
    if (end == it->second.c_str() || (end != nullptr && *end != '\0')) {
        return 1;
    }
    if (parsed < 1 || parsed > 8) {
        return 1;
    }
    return static_cast<i32>(parsed);
}

i32 read_still_orientation(std::string_view image_path) {
    auto metadata = probe(std::string(image_path));
    if (metadata.ok()) {
        const i32 orientation = read_orientation_tag_value(metadata.value().tags);
        if (orientation >= 1 && orientation <= 8) {
            return orientation;
        }
    }

    switch (detect_by_extension(image_path).format) {
        case ContainerFormat::JPEG: {
            auto exif = parse_exif_jpeg(image_path);
            if (exif.ok()) {
                return exif.value().orientation();
            }
            break;
        }
        case ContainerFormat::TIFF:
        case ContainerFormat::DNG: {
            auto exif = parse_exif_tiff(image_path);
            if (exif.ok()) {
                return exif.value().orientation();
            }
            break;
        }
        default:
            break;
    }

    return 1;
}

inline u16 read_u16_be(const u8* data) {
    return static_cast<u16>((static_cast<u16>(data[0]) << 8) | static_cast<u16>(data[1]));
}

Result<std::vector<u8>> read_jpeg_exif_tiff_data(std::string_view jpeg_path) {
    auto bytes_result = read_file_bytes(jpeg_path);
    if (!bytes_result.ok()) {
        return bytes_result.error();
    }

    const auto& bytes = bytes_result.value();
    if (bytes.size() < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8) {
        return Status::parse_error("JPEG file is missing the SOI marker", "media_fmt");
    }

    std::size_t offset = 2;
    while (offset + 4 <= bytes.size()) {
        while (offset < bytes.size() && bytes[offset] == 0xFF) {
            ++offset;
        }
        if (offset >= bytes.size()) {
            break;
        }

        const u8 marker = bytes[offset++];
        if (marker == 0xD9 || marker == 0xDA) {
            break;
        }
        if (marker >= 0xD0 && marker <= 0xD7) {
            continue;
        }
        if (offset + 2 > bytes.size()) {
            break;
        }

        const u16 segment_size = read_u16_be(bytes.data() + offset);
        if (segment_size < 2) {
            return Status::parse_error("JPEG segment length is invalid", "media_fmt");
        }
        offset += 2;

        const std::size_t payload_size = static_cast<std::size_t>(segment_size - 2);
        if (offset + payload_size > bytes.size()) {
            return Status::parse_error("JPEG segment exceeds file bounds", "media_fmt");
        }

        if (marker == 0xE1 && payload_size >= 6 &&
            std::memcmp(bytes.data() + offset, "Exif\0\0", 6) == 0) {
            return std::vector<u8>(bytes.begin() + static_cast<std::ptrdiff_t>(offset + 6),
                                   bytes.begin() + static_cast<std::ptrdiff_t>(offset + payload_size));
        }

        offset += payload_size;
    }

    return Status::not_found("JPEG file does not contain EXIF data", "media_fmt");
}

struct TiffReader {
    const u8* data = nullptr;
    std::size_t size = 0;
    bool big_endian = false;

    bool in_bounds(std::size_t offset, std::size_t length) const {
        return offset <= size && length <= size - offset;
    }

    u16 read_u16(std::size_t offset) const {
        if (!in_bounds(offset, 2)) {
            return 0;
        }
        if (big_endian) {
            return static_cast<u16>((static_cast<u16>(data[offset]) << 8) |
                                    static_cast<u16>(data[offset + 1]));
        }
        return static_cast<u16>(data[offset] |
                                (static_cast<u16>(data[offset + 1]) << 8));
    }

    u32 read_u32(std::size_t offset) const {
        if (!in_bounds(offset, 4)) {
            return 0;
        }
        if (big_endian) {
            return (static_cast<u32>(data[offset]) << 24) |
                   (static_cast<u32>(data[offset + 1]) << 16) |
                   (static_cast<u32>(data[offset + 2]) << 8) |
                   static_cast<u32>(data[offset + 3]);
        }
        return static_cast<u32>(data[offset]) |
               (static_cast<u32>(data[offset + 1]) << 8) |
               (static_cast<u32>(data[offset + 2]) << 16) |
               (static_cast<u32>(data[offset + 3]) << 24);
    }
};

Result<TiffReader> make_tiff_reader(const std::vector<u8>& bytes) {
    if (bytes.size() < 8) {
        return Status::parse_error("EXIF TIFF payload is truncated", "media_fmt");
    }

    TiffReader reader;
    reader.data = bytes.data();
    reader.size = bytes.size();

    if (bytes[0] == 'I' && bytes[1] == 'I') {
        reader.big_endian = false;
    } else if (bytes[0] == 'M' && bytes[1] == 'M') {
        reader.big_endian = true;
    } else {
        return Status::parse_error("EXIF TIFF payload has an invalid byte order mark", "media_fmt");
    }

    if (reader.read_u16(2) != 42) {
        return Status::parse_error("EXIF TIFF payload is missing the 42 magic number", "media_fmt");
    }

    const u32 ifd0_offset = reader.read_u32(4);
    if (!reader.in_bounds(ifd0_offset, 2)) {
        return Status::parse_error("EXIF TIFF payload has an invalid IFD0 offset", "media_fmt");
    }

    return reader;
}

std::size_t ifd_value_size(u16 type) {
    switch (type) {
        case 1:
        case 2:
        case 7:
            return 1;
        case 3:
            return 2;
        case 4:
        case 9:
            return 4;
        case 5:
        case 10:
            return 8;
        default:
            return 0;
    }
}

Result<u32> read_ifd_scalar(const TiffReader& reader, std::size_t entry_offset) {
    if (!reader.in_bounds(entry_offset, 12)) {
        return Status::parse_error("IFD entry exceeds TIFF bounds", "media_fmt");
    }

    const u16 type = reader.read_u16(entry_offset + 2);
    const u32 count = reader.read_u32(entry_offset + 4);
    if (count != 1) {
        return Status::parse_error("IFD scalar entry has an unexpected element count", "media_fmt");
    }

    const std::size_t value_size = ifd_value_size(type);
    if (value_size == 0) {
        return Status::unsupported("Unsupported TIFF field type for thumbnail locator", "media_fmt");
    }

    const std::size_t value_offset =
        (value_size <= 4) ? (entry_offset + 8) : static_cast<std::size_t>(reader.read_u32(entry_offset + 8));
    if (!reader.in_bounds(value_offset, value_size)) {
        return Status::parse_error("IFD scalar value exceeds TIFF bounds", "media_fmt");
    }

    switch (type) {
        case 1:
        case 2:
        case 7:
            return static_cast<u32>(reader.data[value_offset]);
        case 3:
            return static_cast<u32>(reader.read_u16(value_offset));
        case 4:
        case 9:
            return reader.read_u32(value_offset);
        default:
            return Status::unsupported("Unsupported TIFF scalar type", "media_fmt");
    }
}

struct ThumbnailLocator {
    std::size_t offset = 0;
    std::size_t length = 0;
};

Result<ThumbnailLocator> locate_exif_thumbnail(const TiffReader& reader) {
    const std::size_t ifd0_offset = static_cast<std::size_t>(reader.read_u32(4));
    const u16 ifd0_count = reader.read_u16(ifd0_offset);
    const std::size_t ifd1_offset_pos = ifd0_offset + 2 + static_cast<std::size_t>(ifd0_count) * 12;
    if (!reader.in_bounds(ifd1_offset_pos, 4)) {
        return Status::not_found("EXIF data does not contain an IFD1 thumbnail", "media_fmt");
    }

    const std::size_t ifd1_offset = static_cast<std::size_t>(reader.read_u32(ifd1_offset_pos));
    if (ifd1_offset == 0 || !reader.in_bounds(ifd1_offset, 2)) {
        return Status::not_found("EXIF data does not contain an IFD1 thumbnail", "media_fmt");
    }

    const u16 entry_count = reader.read_u16(ifd1_offset);
    std::size_t jpeg_offset = 0;
    std::size_t jpeg_length = 0;

    for (u16 index = 0; index < entry_count; ++index) {
        const std::size_t entry_offset = ifd1_offset + 2 + static_cast<std::size_t>(index) * 12;
        if (!reader.in_bounds(entry_offset, 12)) {
            return Status::parse_error("IFD1 entry exceeds TIFF bounds", "media_fmt");
        }

        const u16 tag = reader.read_u16(entry_offset);
        if (tag != 0x0201 && tag != 0x0202) {
            continue;
        }

        auto value_result = read_ifd_scalar(reader, entry_offset);
        if (!value_result.ok()) {
            return value_result.error();
        }

        if (tag == 0x0201) {
            jpeg_offset = static_cast<std::size_t>(value_result.value());
        } else {
            jpeg_length = static_cast<std::size_t>(value_result.value());
        }
    }

    if (jpeg_offset == 0 || jpeg_length == 0) {
        return Status::not_found("EXIF data does not contain an embedded JPEG thumbnail", "media_fmt");
    }
    if (!reader.in_bounds(jpeg_offset, jpeg_length)) {
        return Status::parse_error("Embedded EXIF thumbnail exceeds TIFF bounds", "media_fmt");
    }

    ThumbnailLocator locator;
    locator.offset = jpeg_offset;
    locator.length = jpeg_length;
    return locator;
}

void blit(const img::Image& src, img::Image& dst, i32 dst_x, i32 dst_y) {
    if (dst.format() != src.format()) {
        return;
    }

    const i32 bytes_per_pixel = src.format_info().bytes_per_pixel;
    for (i32 y = 0; y < src.height(); ++y) {
        const i32 target_y = dst_y + y;
        if (target_y < 0 || target_y >= dst.height()) {
            continue;
        }

        const u8* src_row = src.row(y);
        u8* dst_row = dst.row(target_y);
        for (i32 x = 0; x < src.width(); ++x) {
            const i32 target_x = dst_x + x;
            if (target_x < 0 || target_x >= dst.width()) {
                continue;
            }

            std::memcpy(dst_row + static_cast<std::size_t>(target_x) * bytes_per_pixel,
                        src_row + static_cast<std::size_t>(x) * bytes_per_pixel,
                        static_cast<std::size_t>(bytes_per_pixel));
        }
    }
}

#ifdef _WIN32
template <typename T>
void release_com(T*& value) {
    if (value != nullptr) {
        value->Release();
        value = nullptr;
    }
}

std::string format_hresult(HRESULT hr) {
    char buffer[16] = {};
    std::snprintf(buffer, sizeof(buffer), "0x%08lX", static_cast<unsigned long>(hr));
    return buffer;
}

class ComApartment {
public:
    ComApartment() {
        hr_ = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (hr_ == RPC_E_CHANGED_MODE) {
            hr_ = S_OK;
            owns_apartment_ = false;
            return;
        }
        owns_apartment_ = hr_ == S_OK || hr_ == S_FALSE;
    }

    ~ComApartment() {
        if (owns_apartment_) {
            CoUninitialize();
        }
    }

    HRESULT result() const { return hr_; }

private:
    HRESULT hr_ = E_FAIL;
    bool owns_apartment_ = false;
};

Result<std::shared_ptr<img::Image>> decode_wic_image_bytes(const u8* encoded_bytes, std::size_t size) {
    if (encoded_bytes == nullptr || size == 0) {
        return Status::invalid_argument("Encoded image buffer is empty", "media_fmt");
    }

    ComApartment apartment;
    if (FAILED(apartment.result())) {
        return Status::internal(
            "CoInitializeEx failed: " + format_hresult(apartment.result()),
            "media_fmt");
    }

    IWICImagingFactory* factory = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&factory));
    if (FAILED(hr)) {
        return Status::internal(
            "WIC factory creation failed: " + format_hresult(hr),
            "media_fmt");
    }

    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (memory == nullptr) {
        release_com(factory);
        return Status::internal("Failed to allocate WIC decode buffer", "media_fmt");
    }

    void* locked = GlobalLock(memory);
    if (locked == nullptr) {
        GlobalFree(memory);
        release_com(factory);
        return Status::internal("Failed to lock WIC decode buffer", "media_fmt");
    }
    std::memcpy(locked, encoded_bytes, size);
    GlobalUnlock(memory);

    IStream* stream = nullptr;
    hr = CreateStreamOnHGlobal(memory, TRUE, &stream);
    if (FAILED(hr)) {
        GlobalFree(memory);
        release_com(factory);
        return Status::internal(
            "Failed to create COM stream for WIC decode: " + format_hresult(hr),
            "media_fmt");
    }

    IWICBitmapDecoder* decoder = nullptr;
    hr = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(hr)) {
        release_com(stream);
        release_com(factory);
        return Status::parse_error(
            "WIC could not decode the image stream: " + format_hresult(hr),
            "media_fmt");
    }

    IWICBitmapFrameDecode* frame = nullptr;
    hr = decoder->GetFrame(0, &frame);
    if (FAILED(hr)) {
        release_com(decoder);
        release_com(stream);
        release_com(factory);
        return Status::parse_error(
            "WIC could not access the first frame: " + format_hresult(hr),
            "media_fmt");
    }

    UINT width = 0;
    UINT height = 0;
    hr = frame->GetSize(&width, &height);
    if (FAILED(hr) || width == 0 || height == 0) {
        release_com(frame);
        release_com(decoder);
        release_com(stream);
        release_com(factory);
        return Status::parse_error(
            "WIC returned invalid image dimensions: " + format_hresult(hr),
            "media_fmt");
    }

    IWICFormatConverter* converter = nullptr;
    hr = factory->CreateFormatConverter(&converter);
    if (FAILED(hr)) {
        release_com(frame);
        release_com(decoder);
        release_com(stream);
        release_com(factory);
        return Status::internal(
            "Failed to create WIC format converter: " + format_hresult(hr),
            "media_fmt");
    }

    hr = converter->Initialize(frame,
                               GUID_WICPixelFormat32bppRGBA,
                               WICBitmapDitherTypeNone,
                               nullptr,
                               0.0,
                               WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) {
        release_com(converter);
        release_com(frame);
        release_com(decoder);
        release_com(stream);
        release_com(factory);
        return Status::unsupported(
            "WIC image pixel conversion failed: " + format_hresult(hr),
            "media_fmt");
    }

    auto image_result = img::Image::create(static_cast<i32>(width),
                                           static_cast<i32>(height),
                                           PixelFormat::RGBA8);
    if (!image_result.ok()) {
        release_com(converter);
        release_com(frame);
        release_com(decoder);
        release_com(stream);
        release_com(factory);
        return image_result.error();
    }

    auto image = image_result.value();
    hr = converter->CopyPixels(nullptr,
                               static_cast<UINT>(image->stride()),
                               static_cast<UINT>(image->stride() * image->height()),
                               image->data());
    if (FAILED(hr)) {
        release_com(converter);
        release_com(frame);
        release_com(decoder);
        release_com(stream);
        release_com(factory);
        return Status::parse_error(
            "Failed to copy WIC pixels: " + format_hresult(hr),
            "media_fmt");
    }

    release_com(converter);
    release_com(frame);
    release_com(decoder);
    release_com(stream);
    release_com(factory);
    return image;
}
#endif

Result<std::shared_ptr<img::Image>> decode_platform_image(std::string_view image_path) {
    auto bytes_result = read_file_bytes(image_path);
    if (!bytes_result.ok()) {
        return bytes_result.error();
    }

#ifdef _WIN32
    return decode_wic_image_bytes(bytes_result.value().data(), bytes_result.value().size());
#else
    (void)image_path;
    return Status::unsupported(
        "Platform image decoding fallback is only available on Windows builds",
        "media_fmt");
#endif
}

} // namespace

Result<std::shared_ptr<img::Image>> generate_thumbnail_from_image(
    const img::Image& source,
    const ThumbnailParams& params) {

    auto [dst_w, dst_h] = fit_dimensions(source.width(),
                                         source.height(),
                                         params.max_width,
                                         params.max_height,
                                         params.maintain_aspect);

    img::ResizeParams resize_params;
    resize_params.dst_width = dst_w;
    resize_params.dst_height = dst_h;
    resize_params.filter = img::FilterMode::Bilinear;

    return img::resize(source, resize_params);
}

Result<std::shared_ptr<img::Image>> load_still_image(
    std::string_view image_path,
    bool apply_exif_orientation) {

    auto loaded = img::load_image(image_path);
    if (!loaded.ok()) {
        auto platform_decoded = decode_platform_image(image_path);
        if (platform_decoded.ok()) {
            loaded = std::move(platform_decoded);
        } else if (loaded.error().code() == StatusCode::Unsupported) {
            return platform_decoded.error();
        } else {
            return loaded.error();
        }
    }

    auto image = loaded.value();
    if (!apply_exif_orientation) {
        return image;
    }

    const i32 orientation = read_still_orientation(image_path);

    if (orientation > 1 && orientation <= 8) {
        auto rotated = apply_orientation(*image, orientation);
        if (rotated.ok()) {
            return rotated.value();
        }
    }

    return image;
}

Result<std::shared_ptr<img::Image>> generate_thumbnail(
    std::string_view image_path,
    const ThumbnailParams& params) {

    auto loaded = load_still_image(image_path, params.apply_orientation);
    if (!loaded.ok()) {
        auto exif_thumbnail = extract_exif_thumbnail(image_path);
        if (exif_thumbnail.ok()) {
            loaded = std::move(exif_thumbnail);
            if (params.apply_orientation) {
                const i32 orientation = read_still_orientation(image_path);
                if (orientation > 1 && orientation <= 8) {
                    auto rotated = apply_orientation(*loaded.value(), orientation);
                    if (rotated.ok()) {
                        loaded = std::move(rotated);
                    }
                }
            }
        } else {
            return loaded.error();
        }
    }

    return generate_thumbnail_from_image(*loaded.value(), params);
}

Result<std::shared_ptr<img::Image>> extract_exif_thumbnail(std::string_view jpeg_path) {
    auto tiff_result = read_jpeg_exif_tiff_data(jpeg_path);
    if (!tiff_result.ok()) {
        return tiff_result.error();
    }

    auto reader_result = make_tiff_reader(tiff_result.value());
    if (!reader_result.ok()) {
        return reader_result.error();
    }

    auto locator_result = locate_exif_thumbnail(reader_result.value());
    if (!locator_result.ok()) {
        return locator_result.error();
    }

    const auto locator = locator_result.value();
    const auto& tiff_bytes = tiff_result.value();
    const u8* thumbnail_data = tiff_bytes.data() + locator.offset;
    if (locator.length < 2 || thumbnail_data[0] != 0xFF || thumbnail_data[1] != 0xD8) {
        return Status::parse_error("EXIF thumbnail bytes are not a valid JPEG stream", "media_fmt");
    }

#ifdef _WIN32
    return decode_wic_image_bytes(thumbnail_data, locator.length);
#else
    return Status::unsupported(
        "Embedded EXIF thumbnail decoding is only available on Windows builds",
        "media_fmt");
#endif
}

Result<std::shared_ptr<img::Image>> generate_filmstrip(
    const std::vector<std::shared_ptr<img::Image>>& frames,
    const FilmstripParams& params) {

    if (frames.empty()) {
        return Status::invalid_argument("No frames provided for filmstrip", "media_fmt");
    }
    if (params.frame_count <= 0 || params.frame_width <= 0 || params.frame_height <= 0) {
        return Status::invalid_argument("Filmstrip parameters are invalid", "media_fmt");
    }

    const PixelFormat format = frames.front()->format();
    for (const auto& frame : frames) {
        if (!frame) {
            return Status::invalid_argument("Filmstrip frame is null", "media_fmt");
        }
        if (frame->format() != format) {
            return Status::invalid_argument("Filmstrip frames must share a pixel format", "media_fmt");
        }
    }

    const i32 count = std::min<i32>(params.frame_count, static_cast<i32>(frames.size()));
    const i32 total_width =
        count * params.frame_width + std::max(0, count - 1) * std::max(0, params.spacing);
    const i32 total_height = params.frame_height;

    auto strip_result = img::Image::create(total_width, total_height, format);
    if (!strip_result.ok()) {
        return strip_result.error();
    }
    auto strip = strip_result.value();
    strip->fill(0.0f, 0.0f, 0.0f, 1.0f);

    for (i32 index = 0; index < count; ++index) {
        img::ResizeParams resize_params;
        resize_params.dst_width = params.frame_width;
        resize_params.dst_height = params.frame_height;
        resize_params.filter = img::FilterMode::Bilinear;

        auto resized = img::resize(*frames[static_cast<std::size_t>(index)], resize_params);
        if (!resized.ok()) {
            return resized.error();
        }

        const i32 x_offset = index * (params.frame_width + std::max(0, params.spacing));
        blit(*resized.value(), *strip, x_offset, 0);
    }

    return strip;
}

Result<std::shared_ptr<img::Image>> apply_orientation(
    const img::Image& image,
    i32 exif_orientation) {

    if (exif_orientation < 1 || exif_orientation > 8) {
        return Status::invalid_argument(
            "Invalid EXIF orientation: " + std::to_string(exif_orientation), "media_fmt");
    }
    if (exif_orientation == 1) {
        return std::shared_ptr<img::Image>(image.clone());
    }

    const i32 src_w = image.width();
    const i32 src_h = image.height();
    const i32 bytes_per_pixel = image.format_info().bytes_per_pixel;
    const bool swap_dims = exif_orientation >= 5;
    const i32 dst_w = swap_dims ? src_h : src_w;
    const i32 dst_h = swap_dims ? src_w : src_h;

    auto dst_result = img::Image::create(dst_w, dst_h, image.format());
    if (!dst_result.ok()) {
        return dst_result.error();
    }
    auto dst = dst_result.value();

    for (i32 sy = 0; sy < src_h; ++sy) {
        const u8* src_row = image.row(sy);
        for (i32 sx = 0; sx < src_w; ++sx) {
            i32 dx = 0;
            i32 dy = 0;

            switch (exif_orientation) {
                case 2:
                    dx = src_w - 1 - sx;
                    dy = sy;
                    break;
                case 3:
                    dx = src_w - 1 - sx;
                    dy = src_h - 1 - sy;
                    break;
                case 4:
                    dx = sx;
                    dy = src_h - 1 - sy;
                    break;
                case 5:
                    dx = sy;
                    dy = sx;
                    break;
                case 6:
                    dx = src_h - 1 - sy;
                    dy = sx;
                    break;
                case 7:
                    dx = src_h - 1 - sy;
                    dy = src_w - 1 - sx;
                    break;
                case 8:
                    dx = sy;
                    dy = src_w - 1 - sx;
                    break;
                case 1:
                default:
                    dx = sx;
                    dy = sy;
                    break;
            }

            std::memcpy(dst->row(dy) + static_cast<std::size_t>(dx) * bytes_per_pixel,
                        src_row + static_cast<std::size_t>(sx) * bytes_per_pixel,
                        static_cast<std::size_t>(bytes_per_pixel));
        }
    }

    return dst;
}

} // namespace hola::media_fmt
