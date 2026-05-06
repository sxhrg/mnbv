#ifndef HALA_DATASET_IO_H
#define HALA_DATASET_IO_H

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <memory>
#include <H5Cpp.h>

namespace hala {
namespace datasets {

// CSV/TSV读取器
class CSVReader {
public:
    CSVReader(const std::string& filepath, char delimiter = ',', bool has_header = true)
        : filepath_(filepath), delimiter_(delimiter), has_header_(has_header) {}

    bool read(std::vector<std::vector<double>>& data,
              std::vector<std::string>& headers) {
        std::ifstream file(filepath_);
        if (!file.is_open()) {
            return false;
        }

        std::string line;
        bool first_line = true;

        while (std::getline(file, line)) {
            if (first_line && has_header_) {
                headers = parse_header(line);
                first_line = false;
                continue;
            }

            auto row = parse_row(line);
            if (!row.empty()) {
                data.push_back(row);
            }
            first_line = false;
        }

        return true;
    }

    bool read_with_labels(std::vector<std::vector<double>>& features,
                         std::vector<double>& labels,
                         int label_column = -1) {
        std::vector<std::vector<double>> data;
        std::vector<std::string> headers;

        if (!read(data, headers)) {
            return false;
        }

        if (data.empty()) {
            return false;
        }

        int label_idx = (label_column < 0) ? data[0].size() - 1 : label_column;

        for (const auto& row : data) {
            std::vector<double> feature_row;
            for (size_t i = 0; i < row.size(); ++i) {
                if (static_cast<int>(i) == label_idx) {
                    labels.push_back(row[i]);
                } else {
                    feature_row.push_back(row[i]);
                }
            }
            features.push_back(feature_row);
        }

        return true;
    }

private:
    std::vector<std::string> parse_header(const std::string& line) {
        std::vector<std::string> headers;
        std::stringstream ss(line);
        std::string cell;

        while (std::getline(ss, cell, delimiter_)) {
            // 移除空白字符
            cell.erase(0, cell.find_first_not_of(" \t\r\n"));
            cell.erase(cell.find_last_not_of(" \t\r\n") + 1);
            headers.push_back(cell);
        }

        return headers;
    }

    std::vector<double> parse_row(const std::string& line) {
        std::vector<double> row;
        std::stringstream ss(line);
        std::string cell;

        while (std::getline(ss, cell, delimiter_)) {
            try {
                row.push_back(std::stod(cell));
            } catch (...) {
                // 跳过无法转换的值
                row.push_back(std::nan(""));
            }
        }

        return row;
    }

    std::string filepath_;
    char delimiter_;
    bool has_header_;
};

// CSV/TSV写入器
class CSVWriter {
public:
    CSVWriter(const std::string& filepath, char delimiter = ',')
        : filepath_(filepath), delimiter_(delimiter) {}

    bool write(const std::vector<std::vector<double>>& data,
               const std::vector<std::string>& headers = {}) {
        std::ofstream file(filepath_);
        if (!file.is_open()) {
            return false;
        }

        // 写入表头
        if (!headers.empty()) {
            for (size_t i = 0; i < headers.size(); ++i) {
                file << headers[i];
                if (i < headers.size() - 1) {
                    file << delimiter_;
                }
            }
            file << "\n";
        }

        // 写入数据
        for (const auto& row : data) {
            for (size_t i = 0; i < row.size(); ++i) {
                file << row[i];
                if (i < row.size() - 1) {
                    file << delimiter_;
                }
            }
            file << "\n";
        }

        return true;
    }

private:
    std::string filepath_;
    char delimiter_;
};

// HDF5读取器
class HDF5Reader {
public:
    HDF5Reader(const std::string& filepath) : filepath_(filepath) {}

    bool read_dataset(const std::string& dataset_name,
                     std::vector<std::vector<double>>& data) {
        try {
            H5::H5File file(filepath_, H5F_ACC_RDONLY);
            H5::DataSet dataset = file.openDataSet(dataset_name);
            H5::DataSpace dataspace = dataset.getSpace();

            int rank = dataspace.getSimpleExtentNdims();
            std::vector<hsize_t> dims(rank);
            dataspace.getSimpleExtentDims(dims.data());

            if (rank == 2) {
                // 2D数据集
                size_t rows = dims[0];
                size_t cols = dims[1];

                std::vector<double> buffer(rows * cols);
                dataset.read(buffer.data(), H5::PredType::NATIVE_DOUBLE);

                data.resize(rows);
                for (size_t i = 0; i < rows; ++i) {
                    data[i].resize(cols);
                    for (size_t j = 0; j < cols; ++j) {
                        data[i][j] = buffer[i * cols + j];
                    }
                }
            } else if (rank == 1) {
                // 1D数据集
                size_t size = dims[0];
                std::vector<double> buffer(size);
                dataset.read(buffer.data(), H5::PredType::NATIVE_DOUBLE);

                data.resize(1);
                data[0] = buffer;
            }

            return true;
        } catch (H5::Exception& e) {
            return false;
        }
    }

    std::vector<std::string> list_datasets() {
        std::vector<std::string> datasets;
        try {
            H5::H5File file(filepath_, H5F_ACC_RDONLY);
            hsize_t num_objs = file.getNumObjs();

            for (hsize_t i = 0; i < num_objs; ++i) {
                datasets.push_back(file.getObjnameByIdx(i));
            }
        } catch (H5::Exception& e) {
            // 忽略错误
        }
        return datasets;
    }

private:
    std::string filepath_;
};

// HDF5写入器
class HDF5Writer {
public:
    HDF5Writer(const std::string& filepath) : filepath_(filepath) {}

    bool write_dataset(const std::string& dataset_name,
                      const std::vector<std::vector<double>>& data) {
        if (data.empty()) {
            return false;
        }

        try {
            H5::H5File file(filepath_, H5F_ACC_TRUNC);

            size_t rows = data.size();
            size_t cols = data[0].size();

            // 展平数据
            std::vector<double> buffer(rows * cols);
            for (size_t i = 0; i < rows; ++i) {
                for (size_t j = 0; j < cols; ++j) {
                    buffer[i * cols + j] = data[i][j];
                }
            }

            // 创建数据空间
            hsize_t dims[2] = {rows, cols};
            H5::DataSpace dataspace(2, dims);

            // 创建数据集
            H5::DataSet dataset = file.createDataSet(
                dataset_name,
                H5::PredType::NATIVE_DOUBLE,
                dataspace
            );

            // 写入数据
            dataset.write(buffer.data(), H5::PredType::NATIVE_DOUBLE);

            return true;
        } catch (H5::Exception& e) {
            return false;
        }
    }

private:
    std::string filepath_;
};

// 内存映射文件读取器
class MemoryMappedReader {
public:
    MemoryMappedReader(const std::string& filepath)
        : filepath_(filepath), data_(nullptr), size_(0) {}

    ~MemoryMappedReader() {
        close();
    }

    bool open() {
#ifdef _WIN32
        // Windows实现
        file_handle_ = CreateFileA(
            filepath_.c_str(),
            GENERIC_READ,
            FILE_SHARE_READ,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        );

        if (file_handle_ == INVALID_HANDLE_VALUE) {
            return false;
        }

        LARGE_INTEGER file_size;
        if (!GetFileSizeEx(file_handle_, &file_size)) {
            CloseHandle(file_handle_);
            return false;
        }
        size_ = file_size.QuadPart;

        map_handle_ = CreateFileMappingA(
            file_handle_,
            nullptr,
            PAGE_READONLY,
            0, 0,
            nullptr
        );

        if (map_handle_ == nullptr) {
            CloseHandle(file_handle_);
            return false;
        }

        data_ = MapViewOfFile(map_handle_, FILE_MAP_READ, 0, 0, 0);
        if (data_ == nullptr) {
            CloseHandle(map_handle_);
            CloseHandle(file_handle_);
            return false;
        }
#else
        // POSIX实现
        int fd = ::open(filepath_.c_str(), O_RDONLY);
        if (fd == -1) {
            return false;
        }

        struct stat sb;
        if (fstat(fd, &sb) == -1) {
            ::close(fd);
            return false;
        }
        size_ = sb.st_size;

        data_ = mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd, 0);
        ::close(fd);

        if (data_ == MAP_FAILED) {
            data_ = nullptr;
            return false;
        }
#endif
        return true;
    }

    void close() {
        if (data_ != nullptr) {
#ifdef _WIN32
            UnmapViewOfFile(data_);
            CloseHandle(map_handle_);
            CloseHandle(file_handle_);
#else
            munmap(data_, size_);
#endif
            data_ = nullptr;
            size_ = 0;
        }
    }

    const void* data() const { return data_; }
    size_t size() const { return size_; }

private:
    std::string filepath_;
    void* data_;
    size_t size_;

#ifdef _WIN32
    HANDLE file_handle_;
    HANDLE map_handle_;
#endif
};

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_IO_H
