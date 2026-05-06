// hola/media_fmt/exif.cpp - EXIF metadata parsing implementation
#include "hola/media_fmt/exif.h"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace hola::media_fmt {

// --- ExifData accessors ---

bool ExifData::has(std::string_view tag_name) const {
    return tags.find(std::string(tag_name)) != tags.end();
}

std::string ExifData::get_string(std::string_view tag_name, std::string_view default_val) const {
    auto it = tags.find(std::string(tag_name));
    if (it == tags.end()) return std::string(default_val);
    if (auto* s = std::get_if<std::string>(&it->second)) return *s;
    if (auto* v = std::get_if<i32>(&it->second)) return std::to_string(*v);
    if (auto* v = std::get_if<i64>(&it->second)) return std::to_string(*v);
    if (auto* v = std::get_if<f64>(&it->second)) return std::to_string(*v);
    return std::string(default_val);
}

i32 ExifData::get_int(std::string_view tag_name, i32 default_val) const {
    auto it = tags.find(std::string(tag_name));
    if (it == tags.end()) return default_val;
    if (auto* v = std::get_if<i32>(&it->second)) return *v;
    if (auto* v = std::get_if<i64>(&it->second)) return static_cast<i32>(*v);
    if (auto* v = std::get_if<f64>(&it->second)) return static_cast<i32>(*v);
    return default_val;
}

f64 ExifData::get_double(std::string_view tag_name, f64 default_val) const {
    auto it = tags.find(std::string(tag_name));
    if (it == tags.end()) return default_val;
    if (auto* v = std::get_if<f64>(&it->second)) return *v;
    if (auto* v = std::get_if<i32>(&it->second)) return static_cast<f64>(*v);
    if (auto* v = std::get_if<i64>(&it->second)) return static_cast<f64>(*v);
    return default_val;
}

std::string ExifData::camera_make() const { return get_string("Make"); }
std::string ExifData::camera_model() const { return get_string("Model"); }
std::string ExifData::date_time() const { return get_string("DateTime"); }
i32 ExifData::image_width() const { return get_int("ImageWidth"); }
i32 ExifData::image_height() const { return get_int("ImageHeight"); }
i32 ExifData::orientation() const { return get_int("Orientation", 1); }
f64 ExifData::exposure_time() const { return get_double("ExposureTime"); }
f64 ExifData::f_number() const { return get_double("FNumber"); }
i32 ExifData::iso_speed() const { return get_int("ISOSpeedRatings"); }
f64 ExifData::focal_length() const { return get_double("FocalLength"); }
std::string ExifData::lens_model() const { return get_string("LensModel"); }
f64 ExifData::gps_latitude() const { return get_double("GPSLatitude"); }
f64 ExifData::gps_longitude() const { return get_double("GPSLongitude"); }

// --- TIFF/EXIF binary parser ---

namespace {

// EXIF type sizes
enum ExifType : u16 {
    EXIF_BYTE      = 1,
    EXIF_ASCII     = 2,
    EXIF_SHORT     = 3,
    EXIF_LONG      = 4,
    EXIF_RATIONAL  = 5,
    EXIF_UNDEFINED = 7,
    EXIF_SLONG     = 9,
    EXIF_SRATIONAL = 10,
};

struct TiffReader {
    const u8* base = nullptr;
    size_t size = 0;
    bool big_endian = false;

    bool in_bounds(size_t offset, size_t len) const {
        return offset + len <= size && offset + len >= offset;
    }

    u16 read_u16(size_t offset) const {
        if (!in_bounds(offset, 2)) return 0;
        if (big_endian)
            return static_cast<u16>((base[offset] << 8) | base[offset + 1]);
        return static_cast<u16>(base[offset] | (base[offset + 1] << 8));
    }

    u32 read_u32(size_t offset) const {
        if (!in_bounds(offset, 4)) return 0;
        if (big_endian)
            return (static_cast<u32>(base[offset]) << 24) |
                   (static_cast<u32>(base[offset + 1]) << 16) |
                   (static_cast<u32>(base[offset + 2]) << 8) |
                    static_cast<u32>(base[offset + 3]);
        return  static_cast<u32>(base[offset]) |
               (static_cast<u32>(base[offset + 1]) << 8) |
               (static_cast<u32>(base[offset + 2]) << 16) |
               (static_cast<u32>(base[offset + 3]) << 24);
    }

    i32 read_i32(size_t offset) const {
        return static_cast<i32>(read_u32(offset));
    }

    // Read a RATIONAL (two u32: numerator / denominator) as f64
    f64 read_rational(size_t offset) const {
        u32 num = read_u32(offset);
        u32 den = read_u32(offset + 4);
        if (den == 0) return 0.0;
        return static_cast<f64>(num) / static_cast<f64>(den);
    }

    // Read a SRATIONAL (two i32: numerator / denominator) as f64
    f64 read_srational(size_t offset) const {
        i32 num = read_i32(offset);
        i32 den = read_i32(offset + 4);
        if (den == 0) return 0.0;
        return static_cast<f64>(num) / static_cast<f64>(den);
    }

    // Size in bytes for one element of a given EXIF type
    static size_t type_size(u16 type) {
        switch (type) {
            case EXIF_BYTE:      return 1;
            case EXIF_ASCII:     return 1;
            case EXIF_SHORT:     return 2;
            case EXIF_LONG:      return 4;
            case EXIF_RATIONAL:  return 8;
            case EXIF_UNDEFINED: return 1;
            case EXIF_SLONG:     return 4;
            case EXIF_SRATIONAL: return 8;
            default: return 0;
        }
    }

    // Get offset to the value data for an IFD entry.
    // If total data fits in 4 bytes, it's stored inline at entry_offset+8.
    // Otherwise, the 4 bytes at entry_offset+8 are an offset into the TIFF data.
    size_t value_offset(size_t entry_offset, u16 type, u32 count) const {
        size_t total = type_size(type) * count;
        if (total <= 4) return entry_offset + 8;
        return read_u32(entry_offset + 8);
    }
};

// Map well-known EXIF tag IDs to human-readable names
const char* tag_name_for_id(u16 tag_id) {
    switch (tag_id) {
        case 0x010F: return "Make";
        case 0x0110: return "Model";
        case 0x0112: return "Orientation";
        case 0x011A: return "XResolution";
        case 0x011B: return "YResolution";
        case 0x0132: return "DateTime";
        case 0x010E: return "ImageDescription";
        case 0x0100: return "ImageWidth";
        case 0x0101: return "ImageHeight";
        case 0x0102: return "BitsPerSample";
        case 0x0103: return "Compression";
        case 0x0201: return "JPEGInterchangeFormat";
        case 0x0202: return "JPEGInterchangeFormatLength";
        case 0x829A: return "ExposureTime";
        case 0x829D: return "FNumber";
        case 0x8822: return "ExposureProgram";
        case 0x8827: return "ISOSpeedRatings";
        case 0x9003: return "DateTimeOriginal";
        case 0x9004: return "DateTimeDigitized";
        case 0x9204: return "ExposureBiasValue";
        case 0x920A: return "FocalLength";
        case 0xA405: return "FocalLengthIn35mmFilm";
        case 0xA434: return "LensModel";
        case 0xA002: return "PixelXDimension";
        case 0xA003: return "PixelYDimension";
        default: return nullptr;
    }
}

// GPS tag names
const char* gps_tag_name_for_id(u16 tag_id) {
    switch (tag_id) {
        case 0x0001: return "GPSLatitudeRef";
        case 0x0002: return "GPSLatitude";
        case 0x0003: return "GPSLongitudeRef";
        case 0x0004: return "GPSLongitude";
        case 0x0005: return "GPSAltitudeRef";
        case 0x0006: return "GPSAltitude";
        default: return nullptr;
    }
}

// Parse a single IFD entry and insert into tags map
void parse_ifd_entry(const TiffReader& reader, size_t entry_offset,
                     ExifData& exif, bool is_gps) {
    u16 tag_id = reader.read_u16(entry_offset);
    u16 type   = reader.read_u16(entry_offset + 2);
    u32 count  = reader.read_u32(entry_offset + 4);

    const char* name = is_gps ? gps_tag_name_for_id(tag_id) : tag_name_for_id(tag_id);
    if (!name) return; // skip unknown tags

    size_t val_off = reader.value_offset(entry_offset, type, count);
    if (!reader.in_bounds(val_off, TiffReader::type_size(type) * count)) return;

    std::string tag_str(name);

    switch (type) {
        case EXIF_ASCII: {
            // ASCII string, count includes null terminator
            size_t len = count;
            if (len > 0 && reader.base[val_off + len - 1] == 0) --len;
            // Trim trailing whitespace/nulls
            while (len > 0 && (reader.base[val_off + len - 1] == ' ' ||
                               reader.base[val_off + len - 1] == 0)) --len;
            exif.tags[tag_str] = std::string(
                reinterpret_cast<const char*>(reader.base + val_off), len);
            break;
        }
        case EXIF_BYTE:
            if (count == 1) {
                exif.tags[tag_str] = static_cast<i32>(reader.base[val_off]);
            } else {
                std::vector<u8> bytes(reader.base + val_off,
                                      reader.base + val_off + count);
                exif.tags[tag_str] = std::move(bytes);
            }
            break;
        case EXIF_SHORT:
            if (count == 1) {
                exif.tags[tag_str] = static_cast<i32>(reader.read_u16(val_off));
            } else {
                // Store first value as i32
                exif.tags[tag_str] = static_cast<i32>(reader.read_u16(val_off));
            }
            break;
        case EXIF_LONG:
            if (count == 1) {
                exif.tags[tag_str] = static_cast<i32>(reader.read_u32(val_off));
            } else {
                exif.tags[tag_str] = static_cast<i32>(reader.read_u32(val_off));
            }
            break;
        case EXIF_RATIONAL:
            if (is_gps && count == 3) {
                // GPS coordinates: degrees, minutes, seconds
                f64 deg = reader.read_rational(val_off);
                f64 min = reader.read_rational(val_off + 8);
                f64 sec = reader.read_rational(val_off + 16);
                exif.tags[tag_str] = deg + min / 60.0 + sec / 3600.0;
            } else {
                exif.tags[tag_str] = reader.read_rational(val_off);
            }
            break;
        case EXIF_SLONG:
            exif.tags[tag_str] = reader.read_i32(val_off);
            break;
        case EXIF_SRATIONAL:
            exif.tags[tag_str] = reader.read_srational(val_off);
            break;
        case EXIF_UNDEFINED:
            if (count > 0) {
                std::vector<u8> bytes(reader.base + val_off,
                                      reader.base + val_off + count);
                exif.tags[tag_str] = std::move(bytes);
            }
            break;
        default:
            break;
    }
}

// Parse an IFD (Image File Directory) at the given offset
void parse_ifd(const TiffReader& reader, size_t ifd_offset,
               ExifData& exif, bool is_gps) {
    if (!reader.in_bounds(ifd_offset, 2)) return;

    u16 entry_count = reader.read_u16(ifd_offset);
    size_t entries_start = ifd_offset + 2;

    for (u16 i = 0; i < entry_count; ++i) {
        size_t entry_off = entries_start + static_cast<size_t>(i) * 12;
        if (!reader.in_bounds(entry_off, 12)) break;
        parse_ifd_entry(reader, entry_off, exif, is_gps);
    }
}

// Find and parse sub-IFDs (EXIF IFD, GPS IFD) from IFD0
void parse_sub_ifds(const TiffReader& reader, size_t ifd0_offset, ExifData& exif) {
    if (!reader.in_bounds(ifd0_offset, 2)) return;

    u16 entry_count = reader.read_u16(ifd0_offset);
    size_t entries_start = ifd0_offset + 2;

    for (u16 i = 0; i < entry_count; ++i) {
        size_t entry_off = entries_start + static_cast<size_t>(i) * 12;
        if (!reader.in_bounds(entry_off, 12)) break;

        u16 tag_id = reader.read_u16(entry_off);

        // 0x8769 = EXIF IFD pointer
        if (tag_id == 0x8769) {
            u32 exif_ifd_offset = reader.read_u32(entry_off + 8);
            parse_ifd(reader, exif_ifd_offset, exif, false);
        }
        // 0x8825 = GPS IFD pointer
        else if (tag_id == 0x8825) {
            u32 gps_ifd_offset = reader.read_u32(entry_off + 8);
            parse_ifd(reader, gps_ifd_offset, exif, true);

            // Apply GPS reference signs (S = negative lat, W = negative lon)
            auto lat_ref_it = exif.tags.find("GPSLatitudeRef");
            auto lat_it = exif.tags.find("GPSLatitude");
            if (lat_ref_it != exif.tags.end() && lat_it != exif.tags.end()) {
                if (auto* ref = std::get_if<std::string>(&lat_ref_it->second)) {
                    if (*ref == "S") {
                        if (auto* val = std::get_if<f64>(&lat_it->second)) {
                            *val = -(*val);
                        }
                    }
                }
            }

            auto lon_ref_it = exif.tags.find("GPSLongitudeRef");
            auto lon_it = exif.tags.find("GPSLongitude");
            if (lon_ref_it != exif.tags.end() && lon_it != exif.tags.end()) {
                if (auto* ref = std::get_if<std::string>(&lon_ref_it->second)) {
                    if (*ref == "W") {
                        if (auto* val = std::get_if<f64>(&lon_it->second)) {
                            *val = -(*val);
                        }
                    }
                }
            }
        }
    }
}

} // anonymous namespace

// --- Public API ---

Result<ExifData> parse_exif_bytes(const u8* data, size_t size) {
    if (!data || size < 8) {
        return Status::parse_error("EXIF data too small", "media_fmt");
    }

    TiffReader reader;
    reader.base = data;
    reader.size = size;

    // Check byte order: "II" = little-endian, "MM" = big-endian
    if (data[0] == 'I' && data[1] == 'I') {
        reader.big_endian = false;
    } else if (data[0] == 'M' && data[1] == 'M') {
        reader.big_endian = true;
    } else {
        return Status::parse_error("Invalid TIFF byte order marker", "media_fmt");
    }

    // Verify TIFF magic number 42
    u16 magic = reader.read_u16(2);
    if (magic != 42) {
        return Status::parse_error("Invalid TIFF magic number", "media_fmt");
    }

    // Read IFD0 offset
    u32 ifd0_offset = reader.read_u32(4);
    if (ifd0_offset == 0 || !reader.in_bounds(ifd0_offset, 2)) {
        return Status::parse_error("Invalid IFD0 offset", "media_fmt");
    }

    ExifData exif;

    // Parse IFD0 (main image tags)
    parse_ifd(reader, ifd0_offset, exif, false);

    // Parse sub-IFDs (EXIF IFD, GPS IFD)
    parse_sub_ifds(reader, ifd0_offset, exif);

    return exif;
}

Result<ExifData> parse_exif_jpeg(std::string_view path) {
    std::string path_str(path);
    std::ifstream file(path_str, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file: " + path_str, "media_fmt");
    }

    auto file_size = static_cast<size_t>(file.tellg());
    file.seekg(0);

    if (file_size < 4) {
        return Status::parse_error("File too small for JPEG", "media_fmt");
    }

    // Verify JPEG SOI marker
    u8 soi[2];
    file.read(reinterpret_cast<char*>(soi), 2);
    if (soi[0] != 0xFF || soi[1] != 0xD8) {
        return Status::parse_error("Not a valid JPEG file", "media_fmt");
    }

    // Scan for APP1 marker (0xFFE1) containing EXIF
    while (file.good()) {
        u8 marker[2];
        file.read(reinterpret_cast<char*>(marker), 2);
        if (file.gcount() < 2) break;

        if (marker[0] != 0xFF) break;

        // Read segment length
        u8 len_bytes[2];
        file.read(reinterpret_cast<char*>(len_bytes), 2);
        if (file.gcount() < 2) break;
        u16 seg_len = static_cast<u16>((len_bytes[0] << 8) | len_bytes[1]);
        if (seg_len < 2) break;

        u16 data_len = seg_len - 2;

        if (marker[1] == 0xE1) {
            // APP1 - check for "Exif\0\0" header
            if (data_len < 6) {
                file.seekg(data_len, std::ios::cur);
                continue;
            }

            u8 exif_header[6];
            file.read(reinterpret_cast<char*>(exif_header), 6);
            if (file.gcount() < 6) break;

            if (std::memcmp(exif_header, "Exif\0\0", 6) == 0) {
                // Read the TIFF data
                size_t tiff_size = data_len - 6;
                std::vector<u8> tiff_data(tiff_size);
                file.read(reinterpret_cast<char*>(tiff_data.data()),
                           static_cast<std::streamsize>(tiff_size));
                if (static_cast<size_t>(file.gcount()) < tiff_size) {
                    return Status::parse_error("Truncated EXIF data", "media_fmt");
                }
                return parse_exif_bytes(tiff_data.data(), tiff_size);
            }

            // Not EXIF APP1, skip remaining
            file.seekg(data_len - 6, std::ios::cur);
        } else if (marker[1] == 0xDA) {
            // SOS (Start of Scan) - no more metadata segments
            break;
        } else {
            // Skip other segments
            file.seekg(data_len, std::ios::cur);
        }
    }

    return Status::not_found("No EXIF data found in JPEG", "media_fmt");
}

Result<ExifData> parse_exif_tiff(std::string_view path) {
    std::string path_str(path);
    std::ifstream file(path_str, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file: " + path_str, "media_fmt");
    }

    auto file_size = static_cast<size_t>(file.tellg());
    file.seekg(0);

    // Read entire file (TIFF offsets are relative to file start)
    // Limit to a reasonable size for metadata parsing
    size_t read_size = std::min(file_size, static_cast<size_t>(16 * 1024 * 1024));
    std::vector<u8> data(read_size);
    file.read(reinterpret_cast<char*>(data.data()),
               static_cast<std::streamsize>(read_size));

    return parse_exif_bytes(data.data(), data.size());
}

} // namespace hola::media_fmt
