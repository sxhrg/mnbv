/**
 * HaLa WASM - JavaScript Bindings
 * JavaScript绑定层
 */

#include <emscripten/bind.h>
#include <emscripten.h>
#include <vector>
#include <memory>

using namespace emscripten;

// ============================================================================
// Vector类包装
// ============================================================================

class Vector {
private:
    std::vector<double> data_;

public:
    Vector(size_t size) : data_(size, 0.0) {}
    Vector(const std::vector<double>& data) : data_(data) {}

    size_t size() const { return data_.size(); }
    double get(size_t i) const { return data_[i]; }
    void set(size_t i, double value) { data_[i] = value; }

    double* ptr() { return data_.data(); }
    const double* ptr() const { return data_.data(); }

    std::vector<double> toArray() const { return data_; }
};

// ============================================================================
// Matrix类包装
// ============================================================================

class Matrix {
private:
    std::vector<double> data_;
    size_t rows_;
    size_t cols_;

public:
    Matrix(size_t rows, size_t cols)
        : data_(rows * cols, 0.0), rows_(rows), cols_(cols) {}

    size_t rows() const { return rows_; }
    size_t cols() const { return cols_; }

    double get(size_t i, size_t j) const {
        return data_[i * cols_ + j];
    }

    void set(size_t i, size_t j, double value) {
        data_[i * cols_ + j] = value;
    }

    double* ptr() { return data_.data(); }
    const double* ptr() const { return data_.data(); }
};

// ============================================================================
// Image类包装
// ============================================================================

class Image {
private:
    std::vector<double> data_;
    size_t height_;
    size_t width_;

public:
    Image(size_t height, size_t width)
        : data_(height * width, 0.0), height_(height), width_(width) {}

    size_t height() const { return height_; }
    size_t width() const { return width_; }

    double get(size_t i, size_t j) const {
        return data_[i * width_ + j];
    }

    void set(size_t i, size_t j, double value) {
        data_[i * width_ + j] = value;
    }

    double* ptr() { return data_.data(); }
    const double* ptr() const { return data_.data(); }
};

// ============================================================================
// 辅助函数
// ============================================================================

Vector createVectorFromArray(const std::vector<double>& arr) {
    return Vector(arr);
}

Matrix createMatrixFromArray(const std::vector<double>& arr, size_t rows, size_t cols) {
    Matrix mat(rows, cols);
    for (size_t i = 0; i < rows; i++) {
        for (size_t j = 0; j < cols; j++) {
            mat.set(i, j, arr[i * cols + j]);
        }
    }
    return mat;
}

Image createImageFromArray(const std::vector<double>& arr, size_t height, size_t width) {
    Image img(height, width);
    for (size_t i = 0; i < height; i++) {
        for (size_t j = 0; j < width; j++) {
            img.set(i, j, arr[i * width + j]);
        }
    }
    return img;
}

// ============================================================================
// Embind绑定
// ============================================================================

EMSCRIPTEN_BINDINGS(hala_module) {
    // Vector类
    class_<Vector>("Vector")
        .constructor<size_t>()
        .function("size", &Vector::size)
        .function("get", &Vector::get)
        .function("set", &Vector::set)
        .function("toArray", &Vector::toArray);

    // Matrix类
    class_<Matrix>("Matrix")
        .constructor<size_t, size_t>()
        .function("rows", &Matrix::rows)
        .function("cols", &Matrix::cols)
        .function("get", &Matrix::get)
        .function("set", &Matrix::set);

    // Image类
    class_<Image>("Image")
        .constructor<size_t, size_t>()
        .function("height", &Image::height)
        .function("width", &Image::width)
        .function("get", &Image::get)
        .function("set", &Image::set);

    // 辅助函数
    function("createVectorFromArray", &createVectorFromArray);
    function("createMatrixFromArray", &createMatrixFromArray);
    function("createImageFromArray", &createImageFromArray);

    // 注册std::vector<double>
    register_vector<double>("VectorDouble");
}
