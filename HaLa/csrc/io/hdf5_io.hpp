#pragma once

#include "io_base.hpp"
#include <map>
#include <vector>

namespace hala {
namespace io {

// HDF5数据集信息
struct HDF5DatasetInfo {
    std::string name;
    DataType dtype;
    std::vector<size_t> shape;
    size_t total_size;
    CompressionType compression;
};

// HDF5属性
struct HDF5Attribute {
    std::string name;
    DataType dtype;
    std::vector<uint8_t> data;
};

// HDF5文件读写器
class HDF5Reader {
public:
    HDF5Reader();
    ~HDF5Reader();

    bool open(const std::string& filename);
    void close();

    // 数据集操作
    std::vector<std::string> list_datasets() const;
    HDF5DatasetInfo get_dataset_info(const std::string& name) const;

    template<typename T>
    std::vector<T> read_dataset(const std::string& name);

    bool read_dataset_raw(const std::string& name, void* buffer, size_t buffer_size);

    // 属性操作
    std::vector<std::string> list_attributes(const std::string& dataset_name = "") const;
    HDF5Attribute read_attribute(const std::string& name, const std::string& dataset_name = "") const;

    // 组操作
    std::vector<std::string> list_groups() const;
    bool group_exists(const std::string& name) const;

    bool is_open() const { return file_id_ >= 0; }

private:
    int64_t file_id_;
    std::string filename_;
};

class HDF5Writer {
public:
    HDF5Writer();
    ~HDF5Writer();

    bool create(const std::string& filename, bool overwrite = false);
    void close();

    // 数据集写入
    template<typename T>
    bool write_dataset(const std::string& name, const std::vector<T>& data,
                      const std::vector<size_t>& shape,
                      CompressionType compression = CompressionType::NONE);

    bool write_dataset_raw(const std::string& name, const void* data,
                          DataType dtype, const std::vector<size_t>& shape,
                          CompressionType compression = CompressionType::NONE);

    // 属性写入
    template<typename T>
    bool write_attribute(const std::string& name, const T& value,
                        const std::string& dataset_name = "");

    bool write_attribute_raw(const std::string& name, const void* data,
                            DataType dtype, size_t size,
                            const std::string& dataset_name = "");

    // 组操作
    bool create_group(const std::string& name);
    bool delete_group(const std::string& name);

    bool is_open() const { return file_id_ >= 0; }

private:
    int64_t file_id_;
    std::string filename_;
};

// HDF5流式读取器（用于大文件）
class HDF5StreamReader {
public:
    HDF5StreamReader();
    ~HDF5StreamReader();

    bool open(const std::string& filename, const std::string& dataset_name);
    void close();

    size_t read_chunk(void* buffer, size_t chunk_size);
    void seek(size_t offset);
    size_t tell() const { return current_offset_; }
    bool eof() const { return current_offset_ >= total_size_; }

    const HDF5DatasetInfo& get_info() const { return info_; }

private:
    int64_t file_id_;
    int64_t dataset_id_;
    HDF5DatasetInfo info_;
    size_t current_offset_;
    size_t total_size_;
};

} // namespace io
} // namespace hala
