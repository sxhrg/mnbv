#pragma once

#include "io_base.hpp"

namespace hala {
namespace io {

// Protocol Buffers消息接口
class ProtobufMessage {
public:
    virtual ~ProtobufMessage() = default;

    virtual bool serialize_to_array(void* buffer, size_t size) const = 0;
    virtual bool parse_from_array(const void* buffer, size_t size) = 0;
    virtual size_t byte_size() const = 0;
    virtual std::string serialize_to_string() const = 0;
    virtual bool parse_from_string(const std::string& data) = 0;
};

// Protocol Buffers读写器
class ProtobufIO {
public:
    static bool write_to_file(const std::string& filename, const ProtobufMessage& message);
    static bool read_from_file(const std::string& filename, ProtobufMessage& message);

    static bool write_delimited(StreamIO* stream, const ProtobufMessage& message);
    static bool read_delimited(StreamIO* stream, ProtobufMessage& message);
};

// MessagePack值类型
enum class MsgPackType {
    NIL,
    BOOLEAN,
    INTEGER,
    FLOAT,
    STRING,
    BINARY,
    ARRAY,
    MAP
};

// MessagePack值
class MsgPackValue {
public:
    MsgPackValue();
    explicit MsgPackValue(bool value);
    explicit MsgPackValue(int64_t value);
    explicit MsgPackValue(double value);
    explicit MsgPackValue(const std::string& value);
    ~MsgPackValue();

    MsgPackType type() const { return type_; }

    bool is_nil() const { return type_ == MsgPackType::NIL; }
    bool is_bool() const { return type_ == MsgPackType::BOOLEAN; }
    bool is_integer() const { return type_ == MsgPackType::INTEGER; }
    bool is_float() const { return type_ == MsgPackType::FLOAT; }
    bool is_string() const { return type_ == MsgPackType::STRING; }
    bool is_binary() const { return type_ == MsgPackType::BINARY; }
    bool is_array() const { return type_ == MsgPackType::ARRAY; }
    bool is_map() const { return type_ == MsgPackType::MAP; }

    bool as_bool() const;
    int64_t as_integer() const;
    double as_float() const;
    std::string as_string() const;
    std::vector<uint8_t> as_binary() const;

    // 数组操作
    size_t size() const;
    MsgPackValue& operator[](size_t index);
    const MsgPackValue& operator[](size_t index) const;
    void push_back(const MsgPackValue& value);

    // Map操作
    MsgPackValue& operator[](const std::string& key);
    const MsgPackValue& operator[](const std::string& key) const;
    bool has_key(const std::string& key) const;

private:
    MsgPackType type_;
    union {
        bool bool_value_;
        int64_t int_value_;
        double float_value_;
    };
    std::string string_value_;
    std::vector<uint8_t> binary_value_;
    std::vector<MsgPackValue>* array_value_;
    std::map<std::string, MsgPackValue>* map_value_;
};

// MessagePack序列化器
class MsgPackSerializer {
public:
    MsgPackSerializer();
    ~MsgPackSerializer();

    bool serialize(const MsgPackValue& value, std::vector<uint8_t>& output);
    bool deserialize(const std::vector<uint8_t>& input, MsgPackValue& value);

    bool serialize_to_file(const std::string& filename, const MsgPackValue& value);
    bool deserialize_from_file(const std::string& filename, MsgPackValue& value);

private:
    bool write_value(const MsgPackValue& value, std::vector<uint8_t>& output);
    bool read_value(const uint8_t*& data, size_t& remaining, MsgPackValue& value);
};

// 自定义二进制格式头
struct BinaryFormatHeader {
    uint32_t magic;           // 魔数
    uint16_t version_major;   // 主版本号
    uint16_t version_minor;   // 次版本号
    uint32_t flags;           // 标志位
    uint64_t data_size;       // 数据大小
    uint32_t checksum;        // 校验和
    uint8_t reserved[12];     // 保留字段

    static constexpr uint32_t MAGIC = 0x48414C41; // "HALA"
};

// 自定义二进制格式读写器
class BinaryFormatIO {
public:
    BinaryFormatIO();
    ~BinaryFormatIO();

    // 写入
    bool begin_write(const std::string& filename);
    bool write_header(const BinaryFormatHeader& header);
    bool write_section(const std::string& name, const void* data, size_t size);
    bool end_write();

    // 读取
    bool begin_read(const std::string& filename);
    bool read_header(BinaryFormatHeader& header);
    bool read_section(const std::string& name, void* data, size_t& size);
    std::vector<std::string> list_sections() const;
    bool end_read();

    // 校验
    static uint32_t calculate_checksum(const void* data, size_t size);
    bool verify_checksum() const;

private:
    std::unique_ptr<StreamIO> stream_;
    BinaryFormatHeader header_;
    std::map<std::string, std::pair<uint64_t, uint64_t>> section_index_; // name -> (offset, size)
    bool writing_;
};

// NumPy数组头信息
struct NumpyArrayHeader {
    std::string dtype;
    std::vector<size_t> shape;
    bool fortran_order;
    std::map<std::string, std::string> metadata;
};

// NumPy .npy文件读写器
class NumpyIO {
public:
    // 读取.npy文件
    static bool read_npy(const std::string& filename,
                        NumpyArrayHeader& header,
                        std::vector<uint8_t>& data);

    // 写入.npy文件
    static bool write_npy(const std::string& filename,
                         const NumpyArrayHeader& header,
                         const void* data,
                         size_t data_size);

    // 读取.npz文件（压缩的多数组）
    static bool read_npz(const std::string& filename,
                        std::map<std::string, std::pair<NumpyArrayHeader, std::vector<uint8_t>>>& arrays);

    // 写入.npz文件
    static bool write_npz(const std::string& filename,
                         const std::map<std::string, std::pair<NumpyArrayHeader, std::vector<uint8_t>>>& arrays);

private:
    static bool parse_header(const std::string& header_str, NumpyArrayHeader& header);
    static std::string format_header(const NumpyArrayHeader& header);
};

// MATLAB .mat文件读写器（简化版）
class MatlabIO {
public:
    MatlabIO();
    ~MatlabIO();

    // 读取
    bool open_read(const std::string& filename);
    std::vector<std::string> list_variables() const;
    bool read_variable(const std::string& name, void* data, size_t& size);

    // 写入
    bool open_write(const std::string& filename);
    bool write_variable(const std::string& name, const void* data,
                       DataType dtype, const std::vector<size_t>& shape);

    void close();

private:
    std::unique_ptr<StreamIO> stream_;
    bool writing_;
    std::map<std::string, std::pair<uint64_t, uint64_t>> var_index_;
};

// Parquet列式存储（框架）
class ParquetWriter {
public:
    ParquetWriter();
    ~ParquetWriter();

    bool open(const std::string& filename);
    void close();

    // 定义schema
    bool add_column(const std::string& name, DataType dtype);

    // 写入行组
    bool write_row_group(const std::map<std::string, std::vector<uint8_t>>& columns);

    // 设置压缩
    void set_compression(CompressionType type);

private:
    std::string filename_;
    std::vector<std::pair<std::string, DataType>> schema_;
    CompressionType compression_;
};

class ParquetReader {
public:
    ParquetReader();
    ~ParquetReader();

    bool open(const std::string& filename);
    void close();

    // 获取schema
    std::vector<std::pair<std::string, DataType>> get_schema() const;

    // 读取列
    bool read_column(const std::string& name, std::vector<uint8_t>& data);

    // 读取行组
    bool read_row_group(size_t index, std::map<std::string, std::vector<uint8_t>>& columns);

    size_t num_row_groups() const;
    size_t num_rows() const;

private:
    std::string filename_;
    std::vector<std::pair<std::string, DataType>> schema_;
    size_t num_row_groups_;
    size_t num_rows_;
};

} // namespace io
} // namespace hala
