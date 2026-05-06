// hola/ml/onnx_loader.cpp - Basic ONNX model structure parsing implementation
// ONNX files use protobuf encoding. This is a best-effort minimal parser
// that reads enough wire format to extract metadata and tensor data.
// For production use, full protobuf support would be needed.
#include "hola/ml/onnx_loader.h"
#include <fstream>
#include <cstring>

namespace hola::ml {

// Protobuf wire types
static constexpr i32 kWireVarint = 0;
static constexpr i32 kWire64Bit = 1;
static constexpr i32 kWireLengthDelimited = 2;
static constexpr i32 kWire32Bit = 5;

// Read a varint from a byte buffer, advancing pos
static bool read_varint(const u8* data, i64 size, i64& pos, u64& out) {
    out = 0;
    i32 shift = 0;
    while (pos < size) {
        u8 b = data[pos++];
        out |= static_cast<u64>(b & 0x7F) << shift;
        if ((b & 0x80) == 0) return true;
        shift += 7;
        if (shift >= 64) return false;
    }
    return false;
}

// Read a protobuf field tag (field number + wire type)
static bool read_tag(const u8* data, i64 size, i64& pos, i32& field_number, i32& wire_type) {
    u64 tag = 0;
    if (!read_varint(data, size, pos, tag)) return false;
    wire_type = static_cast<i32>(tag & 0x07);
    field_number = static_cast<i32>(tag >> 3);
    return true;
}

// Skip a field based on wire type
static bool skip_field(const u8* data, i64 size, i64& pos, i32 wire_type) {
    switch (wire_type) {
        case kWireVarint: {
            u64 dummy;
            return read_varint(data, size, pos, dummy);
        }
        case kWire64Bit:
            pos += 8;
            return pos <= size;
        case kWireLengthDelimited: {
            u64 len;
            if (!read_varint(data, size, pos, len)) return false;
            pos += static_cast<i64>(len);
            return pos <= size;
        }
        case kWire32Bit:
            pos += 4;
            return pos <= size;
        default:
            return false;
    }
}

// Read a length-delimited field as string
static bool read_string_field(const u8* data, i64 size, i64& pos, std::string& out) {
    u64 len;
    if (!read_varint(data, size, pos, len)) return false;
    if (pos + static_cast<i64>(len) > size) return false;
    out.assign(reinterpret_cast<const char*>(data + pos), static_cast<size_t>(len));
    pos += static_cast<i64>(len);
    return true;
}

// Read a length-delimited field, returning start and length
static bool read_bytes_field(const u8* data, i64 size, i64& pos, i64& out_start, i64& out_len) {
    u64 len;
    if (!read_varint(data, size, pos, len)) return false;
    if (pos + static_cast<i64>(len) > size) return false;
    out_start = pos;
    out_len = static_cast<i64>(len);
    pos += static_cast<i64>(len);
    return true;
}

Result<void> validate_onnx(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file: " + std::string(path), "ml");
    }

    i64 file_size = file.tellg();
    if (file_size < 4) {
        return Status::parse_error("File too small to be ONNX", "ml");
    }
    file.seekg(0);

    // Read enough bytes to check the first protobuf field
    // ONNX ModelProto: field 1 = ir_version (int64, varint wire type)
    // The first tag should be 0x08 (field 1, wire type 0 = varint)
    u8 header[16];
    i64 to_read = std::min(file_size, static_cast<i64>(16));
    file.read(reinterpret_cast<char*>(header), to_read);
    if (!file.good()) {
        return Status::io_error("Failed to read file header", "ml");
    }

    i64 pos = 0;
    i32 field_number = 0;
    i32 wire_type = -1;
    if (!read_tag(header, to_read, pos, field_number, wire_type)) {
        return Status::parse_error("Cannot parse protobuf tag - not a valid ONNX file", "ml");
    }

    // The first field in ModelProto should be ir_version (field 1, varint)
    // or could be opset_import (field 8) or other fields.
    // We accept any valid protobuf structure as potentially ONNX.
    // But field 1 with varint is the strongest indicator.
    if (field_number == 1 && wire_type == kWireVarint) {
        u64 ir_version;
        if (!read_varint(header, to_read, pos, ir_version)) {
            return Status::parse_error("Cannot read ir_version", "ml");
        }
        // ONNX ir_version should be reasonable (1-10 range currently)
        if (ir_version < 1 || ir_version > 100) {
            return Status::parse_error("Unexpected ir_version: " + std::to_string(ir_version), "ml");
        }
        return {};
    }

    // If first field is not ir_version, check if it's at least valid protobuf
    if (wire_type < 0 || wire_type > 5) {
        return Status::parse_error("Invalid protobuf wire type - not a valid ONNX file", "ml");
    }

    // Could be a valid ONNX file with fields in different order
    return {};
}

Result<OnnxModelInfo> probe_onnx(std::string_view path) {
    auto val = validate_onnx(path);
    if (!val.ok()) return val.error();

    std::ifstream file(std::string(path), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file: " + std::string(path), "ml");
    }

    i64 file_size = file.tellg();
    file.seekg(0);

    // Read entire file into memory for parsing
    std::vector<u8> buf(static_cast<size_t>(file_size));
    file.read(reinterpret_cast<char*>(buf.data()), file_size);
    if (!file.good()) {
        return Status::io_error("Failed to read file", "ml");
    }

    const u8* data = buf.data();
    i64 size = file_size;
    i64 pos = 0;

    OnnxModelInfo info;

    // Parse top-level ModelProto fields
    // Field 1: ir_version (int64)
    // Field 2: opset_import (repeated, length-delimited)
    // Field 3: producer_name (string)
    // Field 4: producer_version (string)
    // Field 5: domain (string)
    // Field 6: model_version (int64)
    // Field 7: doc_string (string)
    // Field 8: graph (GraphProto, length-delimited)

    while (pos < size) {
        i64 tag_pos = pos;
        i32 field_number, wire_type;
        if (!read_tag(data, size, pos, field_number, wire_type)) break;

        switch (field_number) {
            case 1: // ir_version
                if (wire_type == kWireVarint) {
                    u64 v;
                    if (read_varint(data, size, pos, v))
                        info.ir_version = static_cast<i32>(v);
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            case 3: // producer_name
                if (wire_type == kWireLengthDelimited) {
                    read_string_field(data, size, pos, info.producer_name);
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            case 4: // producer_version
                if (wire_type == kWireLengthDelimited) {
                    read_string_field(data, size, pos, info.producer_version);
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            case 5: // domain
                if (wire_type == kWireLengthDelimited) {
                    read_string_field(data, size, pos, info.domain);
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            case 6: // model_version
                if (wire_type == kWireVarint) {
                    u64 v;
                    if (read_varint(data, size, pos, v))
                        info.model_version = static_cast<i64>(v);
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            case 7: // doc_string
                if (wire_type == kWireLengthDelimited) {
                    read_string_field(data, size, pos, info.doc_string);
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            case 8: // graph (GraphProto)
                if (wire_type == kWireLengthDelimited) {
                    i64 graph_start, graph_len;
                    i64 save_pos = pos;
                    if (read_bytes_field(data, size, pos, graph_start, graph_len)) {
                        // Parse graph sub-message for name, inputs, outputs, node count
                        i64 gpos = graph_start;
                        i64 gend = graph_start + graph_len;
                        while (gpos < gend) {
                            i32 gfield, gwire;
                            if (!read_tag(data, gend, gpos, gfield, gwire)) break;

                            switch (gfield) {
                                case 1: // node (repeated NodeProto)
                                    if (gwire == kWireLengthDelimited) {
                                        i64 ns, nl;
                                        if (read_bytes_field(data, gend, gpos, ns, nl))
                                            info.node_count++;
                                        else
                                            gpos = gend;
                                    } else {
                                        skip_field(data, gend, gpos, gwire);
                                    }
                                    break;
                                case 2: // name
                                    if (gwire == kWireLengthDelimited) {
                                        read_string_field(data, gend, gpos, info.graph_name);
                                    } else {
                                        skip_field(data, gend, gpos, gwire);
                                    }
                                    break;
                                case 5: // initializer (repeated TensorProto)
                                    if (gwire == kWireLengthDelimited) {
                                        i64 is, il;
                                        if (read_bytes_field(data, gend, gpos, is, il))
                                            info.initializer_count++;
                                        else
                                            gpos = gend;
                                    } else {
                                        skip_field(data, gend, gpos, gwire);
                                    }
                                    break;
                                case 11: // input (repeated ValueInfoProto)
                                    if (gwire == kWireLengthDelimited) {
                                        i64 vs, vl;
                                        if (read_bytes_field(data, gend, gpos, vs, vl)) {
                                            // Parse ValueInfoProto for name (field 1)
                                            i64 vpos = vs;
                                            i64 vend = vs + vl;
                                            while (vpos < vend) {
                                                i32 vf, vw;
                                                if (!read_tag(data, vend, vpos, vf, vw)) break;
                                                if (vf == 1 && vw == kWireLengthDelimited) {
                                                    std::string iname;
                                                    if (read_string_field(data, vend, vpos, iname))
                                                        info.input_names.push_back(std::move(iname));
                                                } else {
                                                    skip_field(data, vend, vpos, vw);
                                                }
                                            }
                                        }
                                    } else {
                                        skip_field(data, gend, gpos, gwire);
                                    }
                                    break;
                                case 12: // output (repeated ValueInfoProto)
                                    if (gwire == kWireLengthDelimited) {
                                        i64 vs, vl;
                                        if (read_bytes_field(data, gend, gpos, vs, vl)) {
                                            i64 vpos = vs;
                                            i64 vend = vs + vl;
                                            while (vpos < vend) {
                                                i32 vf, vw;
                                                if (!read_tag(data, vend, vpos, vf, vw)) break;
                                                if (vf == 1 && vw == kWireLengthDelimited) {
                                                    std::string oname;
                                                    if (read_string_field(data, vend, vpos, oname))
                                                        info.output_names.push_back(std::move(oname));
                                                } else {
                                                    skip_field(data, vend, vpos, vw);
                                                }
                                            }
                                        }
                                    } else {
                                        skip_field(data, gend, gpos, gwire);
                                    }
                                    break;
                                default:
                                    if (!skip_field(data, gend, gpos, gwire))
                                        gpos = gend;
                                    break;
                            }
                        }
                    }
                } else {
                    skip_field(data, size, pos, wire_type);
                }
                break;

            default:
                if (!skip_field(data, size, pos, wire_type)) {
                    pos = size; // bail out
                }
                break;
        }
    }

    return info;
}

Result<TensorStore> load_onnx_weights(std::string_view path) {
    auto val = validate_onnx(path);
    if (!val.ok()) return val.error();

    std::ifstream file(std::string(path), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return Status::io_error("Cannot open file: " + std::string(path), "ml");
    }

    i64 file_size = file.tellg();
    file.seekg(0);

    std::vector<u8> buf(static_cast<size_t>(file_size));
    file.read(reinterpret_cast<char*>(buf.data()), file_size);
    if (!file.good()) {
        return Status::io_error("Failed to read file", "ml");
    }

    const u8* data = buf.data();
    i64 size = file_size;
    i64 pos = 0;

    TensorStore store;

    // Find the graph field (field 8) in ModelProto
    while (pos < size) {
        i32 field_number, wire_type;
        if (!read_tag(data, size, pos, field_number, wire_type)) break;

        if (field_number == 8 && wire_type == kWireLengthDelimited) {
            i64 graph_start, graph_len;
            if (!read_bytes_field(data, size, pos, graph_start, graph_len)) break;

            // Parse GraphProto for initializers (field 5)
            i64 gpos = graph_start;
            i64 gend = graph_start + graph_len;
            while (gpos < gend) {
                i32 gfield, gwire;
                if (!read_tag(data, gend, gpos, gfield, gwire)) break;

                if (gfield == 5 && gwire == kWireLengthDelimited) {
                    // TensorProto initializer
                    i64 tstart, tlen;
                    if (!read_bytes_field(data, gend, gpos, tstart, tlen)) break;

                    // Parse TensorProto
                    // Field 1: dims (repeated int64, can be packed)
                    // Field 2: data_type (int32)
                    // Field 4: float_data (repeated float, packed)
                    // Field 5: int32_data (repeated int32, packed)
                    // Field 8: name (string)
                    // Field 13: raw_data (bytes)
                    i64 tpos = tstart;
                    i64 tend = tstart + tlen;

                    std::string tensor_name;
                    std::vector<i32> dims;
                    i32 data_type = 1; // FLOAT by default
                    const u8* raw_data_ptr = nullptr;
                    i64 raw_data_len = 0;
                    std::vector<f32> float_data;

                    while (tpos < tend) {
                        i32 tf, tw;
                        if (!read_tag(data, tend, tpos, tf, tw)) break;

                        switch (tf) {
                            case 1: // dims
                                if (tw == kWireVarint) {
                                    u64 d;
                                    if (read_varint(data, tend, tpos, d))
                                        dims.push_back(static_cast<i32>(d));
                                } else if (tw == kWireLengthDelimited) {
                                    // packed repeated int64
                                    i64 ds, dl;
                                    if (read_bytes_field(data, tend, tpos, ds, dl)) {
                                        i64 dp = ds;
                                        while (dp < ds + dl) {
                                            u64 d;
                                            if (!read_varint(data, ds + dl, dp, d)) break;
                                            dims.push_back(static_cast<i32>(d));
                                        }
                                    }
                                } else {
                                    skip_field(data, tend, tpos, tw);
                                }
                                break;
                            case 2: // data_type
                                if (tw == kWireVarint) {
                                    u64 dt;
                                    if (read_varint(data, tend, tpos, dt))
                                        data_type = static_cast<i32>(dt);
                                } else {
                                    skip_field(data, tend, tpos, tw);
                                }
                                break;
                            case 4: // float_data (packed)
                                if (tw == kWireLengthDelimited) {
                                    i64 fs, fl;
                                    if (read_bytes_field(data, tend, tpos, fs, fl)) {
                                        i64 count = fl / 4;
                                        for (i64 i = 0; i < count; ++i) {
                                            f32 v;
                                            std::memcpy(&v, data + fs + i * 4, 4);
                                            float_data.push_back(v);
                                        }
                                    }
                                } else if (tw == kWire32Bit) {
                                    if (tpos + 4 <= tend) {
                                        f32 v;
                                        std::memcpy(&v, data + tpos, 4);
                                        float_data.push_back(v);
                                        tpos += 4;
                                    }
                                } else {
                                    skip_field(data, tend, tpos, tw);
                                }
                                break;
                            case 8: // name
                                if (tw == kWireLengthDelimited) {
                                    read_string_field(data, tend, tpos, tensor_name);
                                } else {
                                    skip_field(data, tend, tpos, tw);
                                }
                                break;
                            case 13: // raw_data
                                if (tw == kWireLengthDelimited) {
                                    i64 rs, rl;
                                    if (read_bytes_field(data, tend, tpos, rs, rl)) {
                                        raw_data_ptr = data + rs;
                                        raw_data_len = rl;
                                    }
                                } else {
                                    skip_field(data, tend, tpos, tw);
                                }
                                break;
                            default:
                                if (!skip_field(data, tend, tpos, tw))
                                    tpos = tend;
                                break;
                        }
                    }

                    // Build tensor if we have a name and shape
                    if (!tensor_name.empty() && !dims.empty()) {
                        // Only handle float tensors (data_type 1 = FLOAT)
                        if (data_type == 1) {
                            auto tr = Tensor::create(dims, DataType::Float32);
                            if (tr.ok()) {
                                auto& tensor = tr.value();
                                if (raw_data_ptr && raw_data_len > 0) {
                                    i64 copy_len = std::min(raw_data_len, tensor.byte_size());
                                    std::memcpy(tensor.data(), raw_data_ptr, static_cast<size_t>(copy_len));
                                } else if (!float_data.empty()) {
                                    i64 copy_count = std::min(static_cast<i64>(float_data.size()), tensor.numel());
                                    std::memcpy(tensor.data(), float_data.data(),
                                                static_cast<size_t>(copy_count) * sizeof(f32));
                                }
                                store.add(tensor_name, tensor);
                            }
                        }
                    }
                } else {
                    if (!skip_field(data, gend, gpos, gwire))
                        gpos = gend;
                }
            }
        } else {
            if (!skip_field(data, size, pos, wire_type))
                pos = size;
        }
    }

    return store;
}

std::vector<i32> supported_opsets() {
    // We support basic parsing of ONNX opset versions 7 through 21
    return {7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21};
}

} // namespace hola::ml
