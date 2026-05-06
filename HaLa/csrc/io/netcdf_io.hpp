#pragma once

#include "io_base.hpp"
#include <map>

namespace hala {
namespace io {

// NetCDF维度信息
struct NetCDFDimension {
    std::string name;
    size_t size;
    bool unlimited;
};

// NetCDF变量信息
struct NetCDFVariable {
    std::string name;
    DataType dtype;
    std::vector<std::string> dimensions;
    std::map<std::string, std::string> attributes;
};

// NetCDF全局属性
using NetCDFAttributes = std::map<std::string, std::string>;

// NetCDF文件读取器
class NetCDFReader {
public:
    NetCDFReader();
    ~NetCDFReader();

    bool open(const std::string& filename);
    void close();

    // 维度操作
    std::vector<NetCDFDimension> list_dimensions() const;
    NetCDFDimension get_dimension(const std::string& name) const;

    // 变量操作
    std::vector<std::string> list_variables() const;
    NetCDFVariable get_variable_info(const std::string& name) const;

    template<typename T>
    std::vector<T> read_variable(const std::string& name);

    bool read_variable_raw(const std::string& name, void* buffer, size_t buffer_size);

    // 读取变量的子集（hyperslab）
    bool read_variable_slice(const std::string& name, void* buffer,
                            const std::vector<size_t>& start,
                            const std::vector<size_t>& count);

    // 属性操作
    NetCDFAttributes get_global_attributes() const;
    std::string get_attribute(const std::string& name, const std::string& var_name = "") const;

    bool is_open() const { return ncid_ >= 0; }

private:
    int ncid_;
    std::string filename_;
};

// NetCDF文件写入器
class NetCDFWriter {
public:
    NetCDFWriter();
    ~NetCDFWriter();

    bool create(const std::string& filename, bool netcdf4 = true);
    void close();

    // 维度定义
    bool define_dimension(const std::string& name, size_t size, bool unlimited = false);

    // 变量定义
    bool define_variable(const std::string& name, DataType dtype,
                        const std::vector<std::string>& dimensions);

    // 变量写入
    template<typename T>
    bool write_variable(const std::string& name, const std::vector<T>& data);

    bool write_variable_raw(const std::string& name, const void* data, size_t size);

    // 写入变量的子集
    bool write_variable_slice(const std::string& name, const void* data,
                             const std::vector<size_t>& start,
                             const std::vector<size_t>& count);

    // 属性写入
    bool put_attribute(const std::string& name, const std::string& value,
                      const std::string& var_name = "");

    template<typename T>
    bool put_attribute(const std::string& name, const T& value,
                      const std::string& var_name = "");

    // 压缩设置（NetCDF-4）
    bool set_compression(const std::string& var_name, int level = 6);
    bool set_chunking(const std::string& var_name, const std::vector<size_t>& chunk_sizes);

    bool is_open() const { return ncid_ >= 0; }

private:
    int ncid_;
    std::string filename_;
    bool define_mode_;
};

// NetCDF流式读取器
class NetCDFStreamReader {
public:
    NetCDFStreamReader();
    ~NetCDFStreamReader();

    bool open(const std::string& filename, const std::string& var_name);
    void close();

    size_t read_records(void* buffer, size_t num_records);
    void seek_record(size_t record_index);

    const NetCDFVariable& get_variable_info() const { return var_info_; }
    size_t get_num_records() const { return num_records_; }

private:
    int ncid_;
    int varid_;
    NetCDFVariable var_info_;
    size_t num_records_;
    size_t current_record_;
    size_t record_size_;
};

} // namespace io
} // namespace hala
