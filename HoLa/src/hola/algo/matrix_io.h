// hola/algo/matrix_io.h - Matrix Market format I/O and matrix exchange formats
// 专题13: 矩阵市场与交换格式
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/dense_matrix.h"
#include "hola/algo/sparse_matrix.h"
#include "hola/core/status.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace hola::algo {

// ============================================================================
// MatrixMarketHeader
// ============================================================================
struct MatrixMarketHeader {
    enum class ObjectType { Matrix, Vector };
    enum class FormatType { Coordinate, Array };
    enum class FieldType { Real, Double, Complex, Integer, Pattern };
    enum class SymmetryType { General, Symmetric, SkewSymmetric, Hermitian };

    ObjectType object = ObjectType::Matrix;
    FormatType format = FormatType::Coordinate;
    FieldType field = FieldType::Real;
    SymmetryType symmetry = SymmetryType::General;
    i64 rows = 0;
    i64 cols = 0;
    i64 nnz = 0;
    std::string comment;

    std::string to_banner() const {
        std::string banner = "%%MatrixMarket";
        switch (object) {
        case ObjectType::Matrix: banner += " matrix"; break;
        case ObjectType::Vector: banner += " vector"; break;
        }
        switch (format) {
        case FormatType::Coordinate: banner += " coordinate"; break;
        case FormatType::Array:      banner += " array"; break;
        }
        switch (field) {
        case FieldType::Real:    banner += " real"; break;
        case FieldType::Double:  banner += " double"; break;
        case FieldType::Complex: banner += " complex"; break;
        case FieldType::Integer: banner += " integer"; break;
        case FieldType::Pattern: banner += " pattern"; break;
        }
        switch (symmetry) {
        case SymmetryType::General:       banner += " general"; break;
        case SymmetryType::Symmetric:     banner += " symmetric"; break;
        case SymmetryType::SkewSymmetric: banner += " skew-symmetric"; break;
        case SymmetryType::Hermitian:     banner += " hermitian"; break;
        }
        return banner;
    }

    static Result<MatrixMarketHeader> parse_banner(const std::string& line) {
        MatrixMarketHeader hdr;
        if (line.size() < 15 || line.substr(0, 15) != "%%MatrixMarket ")
            return Status::parse_error("invalid Matrix Market banner", "MatrixMarketHeader");

        std::istringstream iss(line.substr(15));
        std::string obj_s, fmt_s, fld_s, sym_s;
        if (!(iss >> obj_s >> fmt_s >> fld_s))
            return Status::parse_error("incomplete banner line", "MatrixMarketHeader");
        iss >> sym_s;

        auto to_lower = [](std::string s) {
            for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        };
        obj_s = to_lower(obj_s);
        fmt_s = to_lower(fmt_s);
        fld_s = to_lower(fld_s);
        sym_s = to_lower(sym_s);

        if (obj_s == "matrix")      hdr.object = ObjectType::Matrix;
        else if (obj_s == "vector") hdr.object = ObjectType::Vector;
        else return Status::parse_error("unknown object type: " + obj_s, "MatrixMarketHeader");

        if (fmt_s == "coordinate")  hdr.format = FormatType::Coordinate;
        else if (fmt_s == "array")  hdr.format = FormatType::Array;
        else return Status::parse_error("unknown format type: " + fmt_s, "MatrixMarketHeader");

        if (fld_s == "real")         hdr.field = FieldType::Real;
        else if (fld_s == "double")  hdr.field = FieldType::Double;
        else if (fld_s == "complex") hdr.field = FieldType::Complex;
        else if (fld_s == "integer") hdr.field = FieldType::Integer;
        else if (fld_s == "pattern") hdr.field = FieldType::Pattern;
        else return Status::parse_error("unknown field type: " + fld_s, "MatrixMarketHeader");

        if (sym_s.empty() || sym_s == "general")       hdr.symmetry = SymmetryType::General;
        else if (sym_s == "symmetric")                  hdr.symmetry = SymmetryType::Symmetric;
        else if (sym_s == "skew-symmetric")             hdr.symmetry = SymmetryType::SkewSymmetric;
        else if (sym_s == "hermitian")                  hdr.symmetry = SymmetryType::Hermitian;
        else return Status::parse_error("unknown symmetry type: " + sym_s, "MatrixMarketHeader");

        return hdr;
    }

    std::string describe() const {
        std::ostringstream os;
        os << "MatrixMarket: " << rows << "x" << cols;
        if (format == FormatType::Coordinate) os << " nnz=" << nnz;
        os << " [";
        switch (field) {
        case FieldType::Real:    os << "real"; break;
        case FieldType::Double:  os << "double"; break;
        case FieldType::Complex: os << "complex"; break;
        case FieldType::Integer: os << "integer"; break;
        case FieldType::Pattern: os << "pattern"; break;
        }
        os << ", ";
        switch (symmetry) {
        case SymmetryType::General:       os << "general"; break;
        case SymmetryType::Symmetric:     os << "symmetric"; break;
        case SymmetryType::SkewSymmetric: os << "skew-symmetric"; break;
        case SymmetryType::Hermitian:     os << "hermitian"; break;
        }
        os << "]";
        return os.str();
    }
};

// ============================================================================
// Internal helpers
// ============================================================================
namespace mm_detail {

inline std::vector<std::string> split_lines(const std::string& content) {
    std::vector<std::string> lines;
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(std::move(line));
    }
    return lines;
}

inline std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

template <typename T>
T parse_value(const std::string& s) {
    if constexpr (std::is_same_v<T, f32>)
        return std::stof(s);
    else if constexpr (std::is_same_v<T, f64>)
        return std::stod(s);
    else
        return static_cast<T>(std::stod(s));
}

template <typename T>
std::string format_value(T v, i32 precision = 15) {
    std::ostringstream os;
    os << std::setprecision(precision) << v;
    return os.str();
}

inline std::string read_file_text(const std::string& path) {
    std::ifstream ifs(path, std::ios::in);
    if (!ifs.is_open()) return "";
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

inline bool write_file_text(const std::string& path, const std::string& content) {
    std::ofstream ofs(path, std::ios::out | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << content;
    return ofs.good();
}

inline std::vector<u8> read_file_binary(const std::string& path) {
    std::ifstream ifs(path, std::ios::in | std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) return {};
    auto size = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<u8> data(static_cast<size_t>(size));
    ifs.read(reinterpret_cast<char*>(data.data()), size);
    return data;
}

inline bool write_file_binary(const std::string& path, const std::vector<u8>& data) {
    std::ofstream ofs(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return ofs.good();
}

inline bool is_little_endian() {
    u32 val = 1;
    u8 byte;
    std::memcpy(&byte, &val, 1);
    return byte == 1;
}

template <typename V>
void write_le(std::vector<u8>& buf, V val) {
    u8 bytes[sizeof(V)];
    std::memcpy(bytes, &val, sizeof(V));
    if (!is_little_endian()) {
        for (size_t i = 0; i < sizeof(V) / 2; ++i)
            std::swap(bytes[i], bytes[sizeof(V) - 1 - i]);
    }
    buf.insert(buf.end(), bytes, bytes + sizeof(V));
}

template <typename V>
bool read_le(const std::vector<u8>& buf, size_t& offset, V& val) {
    if (offset + sizeof(V) > buf.size()) return false;
    u8 bytes[sizeof(V)];
    std::memcpy(bytes, buf.data() + offset, sizeof(V));
    if (!is_little_endian()) {
        for (size_t i = 0; i < sizeof(V) / 2; ++i)
            std::swap(bytes[i], bytes[sizeof(V) - 1 - i]);
    }
    std::memcpy(&val, bytes, sizeof(V));
    offset += sizeof(V);
    return true;
}

} // namespace mm_detail

// ============================================================================
// MatrixMarketIO<T>
// ============================================================================
template <typename T>
struct MatrixMarketIO {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>,
                  "MatrixMarketIO only supports f32 and f64");

    // Write dense matrix to Matrix Market array format
    static Result<std::string> write_dense(const DenseMatrix<T>& A, const std::string& comment = "") {
        MatrixMarketHeader hdr;
        hdr.object = MatrixMarketHeader::ObjectType::Matrix;
        hdr.format = MatrixMarketHeader::FormatType::Array;
        hdr.field = std::is_same_v<T, f64> ? MatrixMarketHeader::FieldType::Double
                                            : MatrixMarketHeader::FieldType::Real;
        hdr.symmetry = MatrixMarketHeader::SymmetryType::General;
        hdr.rows = A.rows();
        hdr.cols = A.cols();

        std::ostringstream os;
        os << hdr.to_banner() << "\n";
        if (!comment.empty()) {
            std::istringstream ciss(comment);
            std::string cline;
            while (std::getline(ciss, cline))
                os << "% " << cline << "\n";
        }
        os << A.rows() << " " << A.cols() << "\n";
        os << std::setprecision(15);
        for (i64 c = 0; c < A.cols(); ++c)
            for (i64 r = 0; r < A.rows(); ++r)
                os << A(r, c) << "\n";
        return os.str();
    }

    // Write sparse matrix to Matrix Market coordinate format
    static Result<std::string> write_sparse(const UnifiedSparseMatrix<T>& A, const std::string& comment = "") {
        MatrixMarketHeader hdr;
        hdr.object = MatrixMarketHeader::ObjectType::Matrix;
        hdr.format = MatrixMarketHeader::FormatType::Coordinate;
        hdr.field = std::is_same_v<T, f64> ? MatrixMarketHeader::FieldType::Double
                                            : MatrixMarketHeader::FieldType::Real;
        hdr.symmetry = MatrixMarketHeader::SymmetryType::General;
        hdr.rows = A.rows();
        hdr.cols = A.cols();
        hdr.nnz = A.nnz();

        std::ostringstream os;
        os << hdr.to_banner() << "\n";
        if (!comment.empty()) {
            std::istringstream ciss(comment);
            std::string cline;
            while (std::getline(ciss, cline))
                os << "% " << cline << "\n";
        }
        os << A.rows() << " " << A.cols() << " " << A.nnz() << "\n";

        auto csr = A.to_csr();
        os << std::setprecision(15);
        for (i64 r = 0; r < csr.rows(); ++r) {
            const auto& outer = csr.outer_ptr();
            const auto& inner = csr.inner_idx();
            const auto& vals = csr.values();
            i64 start = outer[static_cast<size_t>(r)];
            i64 end = outer[static_cast<size_t>(r + 1)];
            for (i64 j = start; j < end; ++j) {
                os << (r + 1) << " " << (inner[static_cast<size_t>(j)] + 1)
                   << " " << vals[static_cast<size_t>(j)] << "\n";
            }
        }
        return os.str();
    }

    // Read from Matrix Market string -> dense matrix
    static Result<DenseMatrix<T>> read_dense(const std::string& content) {
        auto lines = mm_detail::split_lines(content);
        if (lines.empty())
            return Status::parse_error("empty content", "MatrixMarketIO");

        auto hdr_result = MatrixMarketHeader::parse_banner(lines[0]);
        if (!hdr_result.ok()) return hdr_result.error();
        auto hdr = hdr_result.value();

        size_t idx = 1;
        while (idx < lines.size()) {
            auto trimmed = mm_detail::trim(lines[idx]);
            if (trimmed.empty() || trimmed[0] == '%') { ++idx; continue; }
            break;
        }
        if (idx >= lines.size())
            return Status::parse_error("missing size line", "MatrixMarketIO");

        {
            std::istringstream siss(lines[idx]);
            if (hdr.format == MatrixMarketHeader::FormatType::Array) {
                if (!(siss >> hdr.rows >> hdr.cols))
                    return Status::parse_error("invalid size line for array format", "MatrixMarketIO");
            } else {
                if (!(siss >> hdr.rows >> hdr.cols >> hdr.nnz))
                    return Status::parse_error("invalid size line for coordinate format", "MatrixMarketIO");
            }
            ++idx;
        }

        if (hdr.format == MatrixMarketHeader::FormatType::Array) {
            DenseMatrix<T> A(hdr.rows, hdr.cols);
            i64 count = 0;
            i64 total = hdr.rows * hdr.cols;
            for (; idx < lines.size() && count < total; ++idx) {
                auto trimmed = mm_detail::trim(lines[idx]);
                if (trimmed.empty() || trimmed[0] == '%') continue;
                T val = mm_detail::parse_value<T>(trimmed);
                i64 c = count / hdr.rows;
                i64 r = count % hdr.rows;
                A(r, c) = val;
                ++count;
            }
            if (count != total)
                return Status::parse_error("insufficient data entries: expected "
                    + std::to_string(total) + " got " + std::to_string(count), "MatrixMarketIO");
            return A;
        }

        // Coordinate format -> read into dense
        DenseMatrix<T> A(hdr.rows, hdr.cols);
        i64 count = 0;
        bool is_sym = (hdr.symmetry == MatrixMarketHeader::SymmetryType::Symmetric);
        bool is_skew = (hdr.symmetry == MatrixMarketHeader::SymmetryType::SkewSymmetric);
        bool is_herm = (hdr.symmetry == MatrixMarketHeader::SymmetryType::Hermitian);
        bool is_pattern = (hdr.field == MatrixMarketHeader::FieldType::Pattern);

        for (; idx < lines.size() && count < hdr.nnz; ++idx) {
            auto trimmed = mm_detail::trim(lines[idx]);
            if (trimmed.empty() || trimmed[0] == '%') continue;

            std::istringstream liss(trimmed);
            i64 r, c;
            T val = T(1);
            if (!(liss >> r >> c))
                return Status::parse_error("invalid coordinate entry at line " + std::to_string(idx + 1), "MatrixMarketIO");
            if (!is_pattern) {
                std::string vs;
                if (!(liss >> vs))
                    return Status::parse_error("missing value at line " + std::to_string(idx + 1), "MatrixMarketIO");
                val = mm_detail::parse_value<T>(vs);
            }
            r -= 1; c -= 1;
            if (r < 0 || r >= hdr.rows || c < 0 || c >= hdr.cols)
                return Status::parse_error("index out of range at line " + std::to_string(idx + 1), "MatrixMarketIO");

            A(r, c) = val;
            if (r != c) {
                if (is_sym || is_herm) A(c, r) = val;
                else if (is_skew) A(c, r) = -val;
            }
            ++count;
        }
        return A;
    }

    // Read from Matrix Market string -> sparse matrix
    static Result<UnifiedSparseMatrix<T>> read_sparse(const std::string& content) {
        auto lines = mm_detail::split_lines(content);
        if (lines.empty())
            return Status::parse_error("empty content", "MatrixMarketIO");

        auto hdr_result = MatrixMarketHeader::parse_banner(lines[0]);
        if (!hdr_result.ok()) return hdr_result.error();
        auto hdr = hdr_result.value();

        size_t idx = 1;
        while (idx < lines.size()) {
            auto trimmed = mm_detail::trim(lines[idx]);
            if (trimmed.empty() || trimmed[0] == '%') { ++idx; continue; }
            break;
        }
        if (idx >= lines.size())
            return Status::parse_error("missing size line", "MatrixMarketIO");

        {
            std::istringstream siss(lines[idx]);
            if (hdr.format == MatrixMarketHeader::FormatType::Array) {
                if (!(siss >> hdr.rows >> hdr.cols))
                    return Status::parse_error("invalid size line", "MatrixMarketIO");
            } else {
                if (!(siss >> hdr.rows >> hdr.cols >> hdr.nnz))
                    return Status::parse_error("invalid size line", "MatrixMarketIO");
            }
            ++idx;
        }

        if (hdr.format == MatrixMarketHeader::FormatType::Array) {
            DenseMatrix<T> A(hdr.rows, hdr.cols);
            i64 count = 0;
            i64 total = hdr.rows * hdr.cols;
            for (; idx < lines.size() && count < total; ++idx) {
                auto trimmed = mm_detail::trim(lines[idx]);
                if (trimmed.empty() || trimmed[0] == '%') continue;
                T val = mm_detail::parse_value<T>(trimmed);
                i64 c = count / hdr.rows;
                i64 r = count % hdr.rows;
                A(r, c) = val;
                ++count;
            }
            return UnifiedSparseMatrix<T>::from_dense(A);
        }

        // Coordinate format
        std::vector<i64> row_idx, col_idx;
        std::vector<T> values;
        row_idx.reserve(static_cast<size_t>(hdr.nnz));
        col_idx.reserve(static_cast<size_t>(hdr.nnz));
        values.reserve(static_cast<size_t>(hdr.nnz));

        bool is_sym = (hdr.symmetry == MatrixMarketHeader::SymmetryType::Symmetric);
        bool is_skew = (hdr.symmetry == MatrixMarketHeader::SymmetryType::SkewSymmetric);
        bool is_herm = (hdr.symmetry == MatrixMarketHeader::SymmetryType::Hermitian);
        bool is_pattern = (hdr.field == MatrixMarketHeader::FieldType::Pattern);

        i64 count = 0;
        for (; idx < lines.size() && count < hdr.nnz; ++idx) {
            auto trimmed = mm_detail::trim(lines[idx]);
            if (trimmed.empty() || trimmed[0] == '%') continue;

            std::istringstream liss(trimmed);
            i64 r, c;
            T val = T(1);
            if (!(liss >> r >> c))
                return Status::parse_error("invalid coordinate entry", "MatrixMarketIO");
            if (!is_pattern) {
                std::string vs;
                if (!(liss >> vs))
                    return Status::parse_error("missing value", "MatrixMarketIO");
                val = mm_detail::parse_value<T>(vs);
            }
            r -= 1; c -= 1;

            row_idx.push_back(r);
            col_idx.push_back(c);
            values.push_back(val);

            if (r != c) {
                if (is_sym || is_herm) {
                    row_idx.push_back(c);
                    col_idx.push_back(r);
                    values.push_back(val);
                } else if (is_skew) {
                    row_idx.push_back(c);
                    col_idx.push_back(r);
                    values.push_back(-val);
                }
            }
            ++count;
        }

        return UnifiedSparseMatrix<T>::from_triplets(hdr.rows, hdr.cols, row_idx, col_idx, values);
    }

    // Auto-detect and read
    struct ReadResult {
        bool is_sparse;
        DenseMatrix<T> dense;
        UnifiedSparseMatrix<T> sparse;
        MatrixMarketHeader header;
    };

    static Result<ReadResult> read_auto(const std::string& content) {
        auto lines = mm_detail::split_lines(content);
        if (lines.empty())
            return Status::parse_error("empty content", "MatrixMarketIO");

        auto hdr_result = MatrixMarketHeader::parse_banner(lines[0]);
        if (!hdr_result.ok()) return hdr_result.error();
        auto hdr = hdr_result.value();

        ReadResult result;
        result.header = hdr;

        if (hdr.format == MatrixMarketHeader::FormatType::Coordinate) {
            result.is_sparse = true;
            auto sp = read_sparse(content);
            if (!sp.ok()) return sp.error();
            result.sparse = std::move(sp.value());
        } else {
            result.is_sparse = false;
            auto dn = read_dense(content);
            if (!dn.ok()) return dn.error();
            result.dense = std::move(dn.value());
        }
        return result;
    }

    // File I/O wrappers
    static Result<std::string> write_dense_to_file(const DenseMatrix<T>& A, const std::string& path,
                                                    const std::string& comment = "") {
        auto content_result = write_dense(A, comment);
        if (!content_result.ok()) return content_result.error();
        if (!mm_detail::write_file_text(path, content_result.value()))
            return Status::io_error("failed to write file: " + path, "MatrixMarketIO");
        return content_result;
    }

    static Result<std::string> write_sparse_to_file(const UnifiedSparseMatrix<T>& A, const std::string& path,
                                                     const std::string& comment = "") {
        auto content_result = write_sparse(A, comment);
        if (!content_result.ok()) return content_result.error();
        if (!mm_detail::write_file_text(path, content_result.value()))
            return Status::io_error("failed to write file: " + path, "MatrixMarketIO");
        return content_result;
    }

    static Result<DenseMatrix<T>> read_dense_from_file(const std::string& path) {
        auto content = mm_detail::read_file_text(path);
        if (content.empty())
            return Status::io_error("failed to read file or file is empty: " + path, "MatrixMarketIO");
        return read_dense(content);
    }

    static Result<UnifiedSparseMatrix<T>> read_sparse_from_file(const std::string& path) {
        auto content = mm_detail::read_file_text(path);
        if (content.empty())
            return Status::io_error("failed to read file or file is empty: " + path, "MatrixMarketIO");
        return read_sparse(content);
    }
};

// ============================================================================
// CsvIO<T>
// ============================================================================
template <typename T>
struct CsvIO {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>,
                  "CsvIO only supports f32 and f64");

    // Write dense matrix to CSV
    static std::string write(const DenseMatrix<T>& A, char delimiter = ',', i32 precision = 6) {
        std::ostringstream os;
        os << std::setprecision(precision);
        for (i64 r = 0; r < A.rows(); ++r) {
            for (i64 c = 0; c < A.cols(); ++c) {
                if (c > 0) os << delimiter;
                os << A(r, c);
            }
            os << "\n";
        }
        return os.str();
    }

    // Read dense matrix from CSV
    static Result<DenseMatrix<T>> read(const std::string& content, char delimiter = ',', bool has_header = false) {
        auto lines = mm_detail::split_lines(content);
        if (lines.empty())
            return Status::parse_error("empty CSV content", "CsvIO");

        size_t start_line = 0;
        if (has_header && !lines.empty())
            start_line = 1;

        // First pass: determine dimensions
        i64 num_rows = 0;
        i64 num_cols = 0;
        for (size_t i = start_line; i < lines.size(); ++i) {
            auto trimmed = mm_detail::trim(lines[i]);
            if (trimmed.empty()) continue;
            ++num_rows;
            if (num_cols == 0) {
                // Count columns from first data row
                i64 cols = 1;
                bool in_quotes = false;
                for (char ch : trimmed) {
                    if (ch == '"') in_quotes = !in_quotes;
                    else if (ch == delimiter && !in_quotes) ++cols;
                }
                num_cols = cols;
            }
        }

        if (num_rows == 0 || num_cols == 0)
            return Status::parse_error("no data found in CSV", "CsvIO");

        DenseMatrix<T> A(num_rows, num_cols);
        i64 row = 0;
        for (size_t i = start_line; i < lines.size(); ++i) {
            auto trimmed = mm_detail::trim(lines[i]);
            if (trimmed.empty()) continue;

            // Parse fields handling quoted values
            std::vector<std::string> fields;
            std::string current;
            bool in_quotes = false;
            for (size_t ci = 0; ci < trimmed.size(); ++ci) {
                char ch = trimmed[ci];
                if (ch == '"') {
                    if (in_quotes && ci + 1 < trimmed.size() && trimmed[ci + 1] == '"') {
                        current += '"';
                        ++ci; // skip escaped quote
                    } else {
                        in_quotes = !in_quotes;
                    }
                } else if (ch == delimiter && !in_quotes) {
                    fields.push_back(mm_detail::trim(current));
                    current.clear();
                } else {
                    current += ch;
                }
            }
            fields.push_back(mm_detail::trim(current));

            for (i64 c = 0; c < num_cols && c < static_cast<i64>(fields.size()); ++c) {
                if (!fields[static_cast<size_t>(c)].empty()) {
                    try {
                        A(row, c) = mm_detail::parse_value<T>(fields[static_cast<size_t>(c)]);
                    } catch (...) {
                        A(row, c) = T(0);
                    }
                }
            }
            ++row;
        }
        return A;
    }

    // File I/O
    static Result<void> write_to_file(const DenseMatrix<T>& A, const std::string& path,
                                       char delimiter = ',', i32 precision = 6) {
        auto csv = write(A, delimiter, precision);
        if (!mm_detail::write_file_text(path, csv))
            return Status::io_error("failed to write CSV file: " + path, "CsvIO");
        return Result<void>();
    }

    static Result<DenseMatrix<T>> read_from_file(const std::string& path, char delimiter = ',',
                                                  bool has_header = false) {
        auto content = mm_detail::read_file_text(path);
        if (content.empty())
            return Status::io_error("failed to read CSV file or file is empty: " + path, "CsvIO");
        return read(content, delimiter, has_header);
    }
};
// ============================================================================
// HalaBinaryIO<T>
// ============================================================================
template <typename T>
struct HalaBinaryIO {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>,
                  "HalaBinaryIO only supports f32 and f64");

    static constexpr u32 kMagic = 0x48414C41;  // HALA
    static constexpr u32 kVersion = 1;

    struct BinaryHeader {
        u32 magic;
        u32 version;
        u32 flags;          // bit 0: sparse, bit 1: complex, bit 2: compressed
        u32 scalar_size;    // sizeof(T)
        i64 rows;
        i64 cols;
        i64 nnz;            // 0 for dense
        i64 data_offset;    // offset to data section
    };

    // Serialize dense matrix to binary
    static std::vector<u8> write_dense(const DenseMatrix<T>& A) {
        std::vector<u8> buf;
        buf.reserve(static_cast<size_t>(sizeof(BinaryHeader) + A.rows() * A.cols() * static_cast<i64>(sizeof(T))));

        mm_detail::write_le(buf, kMagic);
        mm_detail::write_le(buf, kVersion);
        u32 flags = 0;
        mm_detail::write_le(buf, flags);
        mm_detail::write_le(buf, static_cast<u32>(sizeof(T)));
        mm_detail::write_le(buf, A.rows());
        mm_detail::write_le(buf, A.cols());
        mm_detail::write_le(buf, static_cast<i64>(0));
        i64 data_offset = static_cast<i64>(buf.size() + sizeof(i64));
        mm_detail::write_le(buf, data_offset);

        for (i64 r = 0; r < A.rows(); ++r)
            for (i64 c = 0; c < A.cols(); ++c)
                mm_detail::write_le(buf, A(r, c));

        return buf;
    }

    // Serialize sparse matrix to binary
    static std::vector<u8> write_sparse(const UnifiedSparseMatrix<T>& A) {
        auto csr = A.to_csr();
        std::vector<u8> buf;

        mm_detail::write_le(buf, kMagic);
        mm_detail::write_le(buf, kVersion);
        u32 flags = 1;
        mm_detail::write_le(buf, flags);
        mm_detail::write_le(buf, static_cast<u32>(sizeof(T)));
        mm_detail::write_le(buf, csr.rows());
        mm_detail::write_le(buf, csr.cols());
        mm_detail::write_le(buf, csr.nnz());
        i64 data_offset = static_cast<i64>(buf.size() + sizeof(i64));
        mm_detail::write_le(buf, data_offset);

        const auto& outer = csr.outer_ptr();
        for (size_t i = 0; i < outer.size(); ++i)
            mm_detail::write_le(buf, outer[i]);

        const auto& inner = csr.inner_idx();
        for (size_t i = 0; i < inner.size(); ++i)
            mm_detail::write_le(buf, inner[i]);

        const auto& vals = csr.values();
        for (size_t i = 0; i < vals.size(); ++i)
            mm_detail::write_le(buf, vals[i]);

        return buf;
    }

    // Deserialize dense matrix from binary
    static Result<DenseMatrix<T>> read_dense(const std::vector<u8>& data) {
        size_t offset = 0;
        u32 magic, version, flags, scalar_size;
        i64 rows, cols, nnz, data_offset;

        if (!mm_detail::read_le(data, offset, magic) || magic != kMagic)
            return Status::parse_error("invalid HALA binary magic", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, version) || version > kVersion)
            return Status::parse_error("unsupported HALA binary version", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, flags))
            return Status::parse_error("truncated header", "HalaBinaryIO");
        if (flags & 1)
            return Status::parse_error("expected dense matrix but got sparse", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, scalar_size) || scalar_size != sizeof(T))
            return Status::parse_error("scalar size mismatch", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, rows) ||
            !mm_detail::read_le(data, offset, cols) ||
            !mm_detail::read_le(data, offset, nnz) ||
            !mm_detail::read_le(data, offset, data_offset))
            return Status::parse_error("truncated header", "HalaBinaryIO");

        offset = static_cast<size_t>(data_offset);
        DenseMatrix<T> A(rows, cols);
        for (i64 r = 0; r < rows; ++r) {
            for (i64 c = 0; c < cols; ++c) {
                T val;
                if (!mm_detail::read_le(data, offset, val))
                    return Status::parse_error("truncated data section", "HalaBinaryIO");
                A(r, c) = val;
            }
        }
        return A;
    }

    // Deserialize sparse matrix from binary
    static Result<UnifiedSparseMatrix<T>> read_sparse(const std::vector<u8>& data) {
        size_t offset = 0;
        u32 magic, version, flags, scalar_size;
        i64 rows, cols, nnz, data_offset;

        if (!mm_detail::read_le(data, offset, magic) || magic != kMagic)
            return Status::parse_error("invalid HALA binary magic", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, version) || version > kVersion)
            return Status::parse_error("unsupported HALA binary version", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, flags))
            return Status::parse_error("truncated header", "HalaBinaryIO");
        if (!(flags & 1))
            return Status::parse_error("expected sparse matrix but got dense", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, scalar_size) || scalar_size != sizeof(T))
            return Status::parse_error("scalar size mismatch", "HalaBinaryIO");
        if (!mm_detail::read_le(data, offset, rows) ||
            !mm_detail::read_le(data, offset, cols) ||
            !mm_detail::read_le(data, offset, nnz) ||
            !mm_detail::read_le(data, offset, data_offset))
            return Status::parse_error("truncated header", "HalaBinaryIO");

        offset = static_cast<size_t>(data_offset);

        std::vector<i64> outer_ptr(static_cast<size_t>(rows + 1));
        for (i64 i = 0; i <= rows; ++i) {
            if (!mm_detail::read_le(data, offset, outer_ptr[static_cast<size_t>(i)]))
                return Status::parse_error("truncated outer_ptr", "HalaBinaryIO");
        }

        std::vector<i64> inner_idx(static_cast<size_t>(nnz));
        for (i64 i = 0; i < nnz; ++i) {
            if (!mm_detail::read_le(data, offset, inner_idx[static_cast<size_t>(i)]))
                return Status::parse_error("truncated inner_idx", "HalaBinaryIO");
        }

        std::vector<T> values(static_cast<size_t>(nnz));
        for (i64 i = 0; i < nnz; ++i) {
            if (!mm_detail::read_le(data, offset, values[static_cast<size_t>(i)]))
                return Status::parse_error("truncated values", "HalaBinaryIO");
        }

        // Reconstruct via COO triplets
        std::vector<i64> row_idx, col_idx;
        std::vector<T> vals;
        row_idx.reserve(static_cast<size_t>(nnz));
        col_idx.reserve(static_cast<size_t>(nnz));
        vals.reserve(static_cast<size_t>(nnz));

        for (i64 r = 0; r < rows; ++r) {
            i64 start = outer_ptr[static_cast<size_t>(r)];
            i64 end = outer_ptr[static_cast<size_t>(r + 1)];
            for (i64 j = start; j < end; ++j) {
                row_idx.push_back(r);
                col_idx.push_back(inner_idx[static_cast<size_t>(j)]);
                vals.push_back(values[static_cast<size_t>(j)]);
            }
        }

        return UnifiedSparseMatrix<T>::from_triplets(rows, cols, row_idx, col_idx, vals);
    }

    // File I/O
    static Result<void> write_dense_to_file(const DenseMatrix<T>& A, const std::string& path) {
        auto buf = write_dense(A);
        if (!mm_detail::write_file_binary(path, buf))
            return Status::io_error("failed to write binary file: " + path, "HalaBinaryIO");
        return Result<void>();
    }

    static Result<void> write_sparse_to_file(const UnifiedSparseMatrix<T>& A, const std::string& path) {
        auto buf = write_sparse(A);
        if (!mm_detail::write_file_binary(path, buf))
            return Status::io_error("failed to write binary file: " + path, "HalaBinaryIO");
        return Result<void>();
    }

    static Result<DenseMatrix<T>> read_dense_from_file(const std::string& path) {
        auto data = mm_detail::read_file_binary(path);
        if (data.empty())
            return Status::io_error("failed to read binary file or file is empty: " + path, "HalaBinaryIO");
        return read_dense(data);
    }

    static Result<UnifiedSparseMatrix<T>> read_sparse_from_file(const std::string& path) {
        auto data = mm_detail::read_file_binary(path);
        if (data.empty())
            return Status::io_error("failed to read binary file or file is empty: " + path, "HalaBinaryIO");
        return read_sparse(data);
    }
};

// ============================================================================
// FormatDetector
// ============================================================================
struct FormatDetector {
    enum class DetectedFormat { Unknown, MatrixMarket, CSV, HalaBinary, TSV };

    // Detect format from text content
    static DetectedFormat detect(const std::string& content) {
        if (content.empty()) return DetectedFormat::Unknown;

        // Check for Matrix Market banner
        if (content.size() >= 15 && content.substr(0, 14) == "%%MatrixMarket")
            return DetectedFormat::MatrixMarket;

        // Check for HALA binary magic in text (unlikely but check first bytes)
        if (content.size() >= 4) {
            u32 magic = 0;
            std::memcpy(&magic, content.data(), 4);
            if (magic == 0x48414C41)
                return DetectedFormat::HalaBinary;
        }

        // Heuristic: check first non-empty line for delimiters
        auto lines = mm_detail::split_lines(content);
        for (const auto& line : lines) {
            auto trimmed = mm_detail::trim(line);
            if (trimmed.empty()) continue;

            // Count tabs vs commas
            i64 tabs = 0, commas = 0;
            for (char ch : trimmed) {
                if (ch == '\t') ++tabs;
                else if (ch == ',') ++commas;
            }
            if (tabs > 0 && tabs >= commas) return DetectedFormat::TSV;
            if (commas > 0) return DetectedFormat::CSV;
            break;
        }
        return DetectedFormat::Unknown;
    }

    // Detect format from binary data
    static DetectedFormat detect_binary(const std::vector<u8>& data) {
        if (data.size() >= 4) {
            u32 magic = 0;
            std::memcpy(&magic, data.data(), 4);
            if (!mm_detail::is_little_endian()) {
                u8* b = reinterpret_cast<u8*>(&magic);
                std::swap(b[0], b[3]);
                std::swap(b[1], b[2]);
            }
            if (magic == 0x48414C41)
                return DetectedFormat::HalaBinary;
        }
        // Try interpreting as text
        if (data.size() >= 15) {
            std::string start(reinterpret_cast<const char*>(data.data()),
                              std::min(data.size(), size_t(15)));
            if (start.substr(0, 14) == "%%MatrixMarket")
                return DetectedFormat::MatrixMarket;
        }
        return DetectedFormat::Unknown;
    }

    // Detect format from file extension
    static DetectedFormat detect_from_extension(const std::string& path) {
        auto dot = path.rfind('.');
        if (dot == std::string::npos) return DetectedFormat::Unknown;
        std::string ext = path.substr(dot);
        for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

        if (ext == ".mtx" || ext == ".mm") return DetectedFormat::MatrixMarket;
        if (ext == ".csv") return DetectedFormat::CSV;
        if (ext == ".tsv") return DetectedFormat::TSV;
        if (ext == ".hala" || ext == ".hbin") return DetectedFormat::HalaBinary;
        return DetectedFormat::Unknown;
    }

    static std::string format_name(DetectedFormat fmt) {
        switch (fmt) {
        case DetectedFormat::Unknown:      return "Unknown";
        case DetectedFormat::MatrixMarket: return "MatrixMarket";
        case DetectedFormat::CSV:          return "CSV";
        case DetectedFormat::HalaBinary:   return "HalaBinary";
        case DetectedFormat::TSV:          return "TSV";
        }
        return "Unknown";
    }
};

// ============================================================================
// MatrixCollection<T>
// ============================================================================
template <typename T>
struct MatrixCollection {
    static_assert(std::is_same_v<T, f32> || std::is_same_v<T, f64>,
                  "MatrixCollection only supports f32 and f64");

    struct MatrixInfo {
        std::string name;
        i64 rows, cols, nnz;
        bool is_symmetric;
        bool is_spd;
        std::string description;
    };

    // Hilbert matrix: H[i][j] = 1/(i+j+1)
    static DenseMatrix<T> hilbert(i64 n) {
        DenseMatrix<T> H(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j)
                H(i, j) = T(1) / T(i + j + 1);
        return H;
    }

    // Vandermonde matrix from nodes x
    static DenseMatrix<T> vandermonde(const std::vector<T>& x) {
        i64 n = static_cast<i64>(x.size());
        DenseMatrix<T> V(n, n);
        for (i64 i = 0; i < n; ++i) {
            T val = T(1);
            for (i64 j = 0; j < n; ++j) {
                V(i, j) = val;
                val *= x[static_cast<size_t>(i)];
            }
        }
        return V;
    }

    // Symmetric Toeplitz matrix from first row
    static DenseMatrix<T> toeplitz(const std::vector<T>& first_row) {
        i64 n = static_cast<i64>(first_row.size());
        DenseMatrix<T> A(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j) {
                i64 idx = (i >= j) ? (i - j) : (j - i);
                A(i, j) = first_row[static_cast<size_t>(idx)];
            }
        return A;
    }

    // Frank matrix
    static DenseMatrix<T> frank(i64 n) {
        DenseMatrix<T> F(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j) {
                if (j >= i)
                    F(i, j) = T(n - j);
                else if (j == i - 1)
                    F(i, j) = T(n - j - 1);
                else
                    F(i, j) = T(0);
            }
        return F;
    }

    // Lehmer matrix (SPD): L[i][j] = (min(i,j)+1)/(max(i,j)+1)
    static DenseMatrix<T> lehmer(i64 n) {
        DenseMatrix<T> A(n, n);
        for (i64 i = 0; i < n; ++i)
            for (i64 j = 0; j < n; ++j) {
                i64 mn = (i < j) ? i : j;
                i64 mx = (i > j) ? i : j;
                A(i, j) = T(mn + 1) / T(mx + 1);
            }
        return A;
    }

    // Pascal matrix (SPD): P[i][j] = C(i+j, i)
    static DenseMatrix<T> pascal_matrix(i64 n) {
        DenseMatrix<T> P(n, n);
        for (i64 i = 0; i < n; ++i)
            P(i, 0) = T(1);
        for (i64 j = 0; j < n; ++j)
            P(0, j) = T(1);
        for (i64 i = 1; i < n; ++i)
            for (i64 j = 1; j < n; ++j)
                P(i, j) = P(i - 1, j) + P(i, j - 1);
        return P;
    }

    // Hadamard matrix (n must be power of 2), Sylvester construction
    static DenseMatrix<T> hadamard(i64 n) {
        // Verify n is a power of 2
        if (n <= 0 || (n & (n - 1)) != 0) {
            // Return 1x1 identity if invalid
            return DenseMatrix<T>::identity(1);
        }
        if (n == 1) {
            DenseMatrix<T> H(1, 1);
            H(0, 0) = T(1);
            return H;
        }
        // Recursive Sylvester construction:
        // H(2n) = [ H(n)  H(n) ]
        //          [ H(n) -H(n) ]
        auto Hprev = hadamard(n / 2);
        i64 half = n / 2;
        DenseMatrix<T> H(n, n);
        for (i64 i = 0; i < half; ++i) {
            for (i64 j = 0; j < half; ++j) {
                T val = Hprev(i, j);
                H(i, j) = val;              // top-left
                H(i, j + half) = val;       // top-right
                H(i + half, j) = val;       // bottom-left
                H(i + half, j + half) = -val; // bottom-right
            }
        }
        return H;
    }

    // Companion matrix from polynomial coefficients
    // coeffs = [c0, c1, ..., c_{n-1}] for p(x) = x^n + c_{n-1}*x^{n-1} + ... + c0
    static DenseMatrix<T> companion(const std::vector<T>& coeffs) {
        i64 n = static_cast<i64>(coeffs.size());
        if (n == 0) return DenseMatrix<T>(0, 0);
        DenseMatrix<T> C(n, n);
        // Sub-diagonal ones
        for (i64 i = 1; i < n; ++i)
            C(i, i - 1) = T(1);
        // Last column = -coefficients
        for (i64 i = 0; i < n; ++i)
            C(i, n - 1) = -coeffs[static_cast<size_t>(i)];
        return C;
    }

    // ---- Sparse test matrices ----

    // 1D Laplacian (tridiagonal): [-1, 2, -1]
    static UnifiedSparseMatrix<T> laplacian_1d(i64 n) {
        std::vector<i64> row_idx, col_idx;
        std::vector<T> values;
        row_idx.reserve(static_cast<size_t>(3 * n));
        col_idx.reserve(static_cast<size_t>(3 * n));
        values.reserve(static_cast<size_t>(3 * n));

        for (i64 i = 0; i < n; ++i) {
            if (i > 0) {
                row_idx.push_back(i); col_idx.push_back(i - 1); values.push_back(T(-1));
            }
            row_idx.push_back(i); col_idx.push_back(i); values.push_back(T(2));
            if (i < n - 1) {
                row_idx.push_back(i); col_idx.push_back(i + 1); values.push_back(T(-1));
            }
        }
        return UnifiedSparseMatrix<T>::from_triplets(n, n, row_idx, col_idx, values);
    }

    // 2D Laplacian (5-point stencil) on nx x ny grid
    // Matrix size: N = nx*ny, stencil: [0,-1,0; -1,4,-1; 0,-1,0]
    static UnifiedSparseMatrix<T> laplacian_2d(i64 nx, i64 ny) {
        i64 N = nx * ny;
        std::vector<i64> row_idx, col_idx;
        std::vector<T> values;
        row_idx.reserve(static_cast<size_t>(5 * N));
        col_idx.reserve(static_cast<size_t>(5 * N));
        values.reserve(static_cast<size_t>(5 * N));

        for (i64 iy = 0; iy < ny; ++iy) {
            for (i64 ix = 0; ix < nx; ++ix) {
                i64 idx = iy * nx + ix;
                // South neighbor
                if (iy > 0) {
                    row_idx.push_back(idx); col_idx.push_back(idx - nx); values.push_back(T(-1));
                }
                // West neighbor
                if (ix > 0) {
                    row_idx.push_back(idx); col_idx.push_back(idx - 1); values.push_back(T(-1));
                }
                // Diagonal
                row_idx.push_back(idx); col_idx.push_back(idx); values.push_back(T(4));
                // East neighbor
                if (ix < nx - 1) {
                    row_idx.push_back(idx); col_idx.push_back(idx + 1); values.push_back(T(-1));
                }
                // North neighbor
                if (iy < ny - 1) {
                    row_idx.push_back(idx); col_idx.push_back(idx + nx); values.push_back(T(-1));
                }
            }
        }
        return UnifiedSparseMatrix<T>::from_triplets(N, N, row_idx, col_idx, values);
    }

    // Diagonal sparse matrix
    static UnifiedSparseMatrix<T> diagonal_sparse(const std::vector<T>& diag) {
        i64 n = static_cast<i64>(diag.size());
        std::vector<i64> row_idx(static_cast<size_t>(n));
        std::vector<i64> col_idx(static_cast<size_t>(n));
        for (i64 i = 0; i < n; ++i) {
            row_idx[static_cast<size_t>(i)] = i;
            col_idx[static_cast<size_t>(i)] = i;
        }
        return UnifiedSparseMatrix<T>::from_triplets(n, n, row_idx, col_idx, diag);
    }

    // Random sparse matrix with given density
    static UnifiedSparseMatrix<T> random_sparse(i64 n, i64 m, f64 density, u64 seed = 42) {
        std::mt19937_64 rng(seed);
        std::uniform_real_distribution<f64> dist_val(-1.0, 1.0);
        std::uniform_real_distribution<f64> dist_prob(0.0, 1.0);

        std::vector<i64> row_idx, col_idx;
        std::vector<T> values;
        for (i64 i = 0; i < n; ++i) {
            for (i64 j = 0; j < m; ++j) {
                if (dist_prob(rng) < density) {
                    row_idx.push_back(i);
                    col_idx.push_back(j);
                    values.push_back(static_cast<T>(dist_val(rng)));
                }
            }
        }
        return UnifiedSparseMatrix<T>::from_triplets(n, m, row_idx, col_idx, values);
    }

    // Random SPD sparse matrix: A = B*B^T + n*I where B is random sparse
    static UnifiedSparseMatrix<T> random_spd(i64 n, f64 density, u64 seed = 42) {
        auto B = random_sparse(n, n, density, seed);
        auto Bt = B.transpose();
        auto BBt = B.spmm(Bt);
        // Add n*I to ensure positive definiteness
        auto I = UnifiedSparseMatrix<T>::identity(n);
        return BBt + I * static_cast<T>(n);
    }

    // List available test matrices
    static std::vector<MatrixInfo> catalog() {
        std::vector<MatrixInfo> info;
        info.push_back({"hilbert",      0, 0, 0, true,  false, "Hilbert matrix (ill-conditioned)"});
        info.push_back({"vandermonde",   0, 0, 0, false, false, "Vandermonde matrix"});
        info.push_back({"toeplitz",      0, 0, 0, true,  false, "Symmetric Toeplitz matrix"});
        info.push_back({"frank",         0, 0, 0, false, false, "Frank matrix"});
        info.push_back({"lehmer",        0, 0, 0, true,  true,  "Lehmer matrix (SPD)"});
        info.push_back({"pascal",        0, 0, 0, true,  true,  "Pascal matrix (SPD)"});
        info.push_back({"hadamard",      0, 0, 0, false, false, "Hadamard matrix (power of 2)"});
        info.push_back({"companion",     0, 0, 0, false, false, "Companion matrix"});
        info.push_back({"laplacian_1d",  0, 0, 0, true,  true,  "1D Laplacian (tridiagonal)"});
        info.push_back({"laplacian_2d",  0, 0, 0, true,  true,  "2D Laplacian (5-point stencil)"});
        info.push_back({"diagonal",      0, 0, 0, true,  false, "Diagonal sparse matrix"});
        info.push_back({"random_sparse", 0, 0, 0, false, false, "Random sparse matrix"});
        info.push_back({"random_spd",    0, 0, 0, true,  true,  "Random SPD sparse matrix"});
        return info;
    }
};

// ---- Common type aliases ----
using MatrixMarketIOF32 = MatrixMarketIO<f32>;
using MatrixMarketIOF64 = MatrixMarketIO<f64>;
using CsvIOF32 = CsvIO<f32>;
using CsvIOF64 = CsvIO<f64>;
using HalaBinaryIOF32 = HalaBinaryIO<f32>;
using HalaBinaryIOF64 = HalaBinaryIO<f64>;
using MatrixCollectionF32 = MatrixCollection<f32>;
using MatrixCollectionF64 = MatrixCollection<f64>;

} // namespace hola::algo
