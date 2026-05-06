#pragma once

#include <vector>
#include <memory>
#include <cstring>
#include <stdexcept>
#include <cmath>
#include <algorithm>

namespace hala {
namespace federated {

// 简单的张量实现用于联邦学习
template<typename T>
class Tensor {
private:
    std::vector<T> data_;
    std::vector<size_t> shape_;
    size_t size_;

public:
    Tensor() : size_(0) {}

    Tensor(const std::vector<size_t>& shape) : shape_(shape) {
        size_ = 1;
        for (auto dim : shape_) {
            size_ *= dim;
        }
        data_.resize(size_);
    }

    Tensor(const std::vector<size_t>& shape, T value) : shape_(shape) {
        size_ = 1;
        for (auto dim : shape_) {
            size_ *= dim;
        }
        data_.resize(size_, value);
    }

    // 访问器
    T& operator[](size_t idx) { return data_[idx]; }
    const T& operator[](size_t idx) const { return data_[idx]; }

    T* data() { return data_.data(); }
    const T* data() const { return data_.data(); }

    size_t size() const { return size_; }
    const std::vector<size_t>& shape() const { return shape_; }

    // 张量操作
    Tensor<T> operator+(const Tensor<T>& other) const {
        if (size_ != other.size_) {
            throw std::runtime_error("Tensor size mismatch");
        }
        Tensor<T> result(shape_);
        for (size_t i = 0; i < size_; ++i) {
            result.data_[i] = data_[i] + other.data_[i];
        }
        return result;
    }

    Tensor<T> operator-(const Tensor<T>& other) const {
        if (size_ != other.size_) {
            throw std::runtime_error("Tensor size mismatch");
        }
        Tensor<T> result(shape_);
        for (size_t i = 0; i < size_; ++i) {
            result.data_[i] = data_[i] - other.data_[i];
        }
        return result;
    }

    Tensor<T> operator*(T scalar) const {
        Tensor<T> result(shape_);
        for (size_t i = 0; i < size_; ++i) {
            result.data_[i] = data_[i] * scalar;
        }
        return result;
    }

    Tensor<T> operator/(T scalar) const {
        Tensor<T> result(shape_);
        for (size_t i = 0; i < size_; ++i) {
            result.data_[i] = data_[i] / scalar;
        }
        return result;
    }

    // 就地操作
    void operator+=(const Tensor<T>& other) {
        if (size_ != other.size_) {
            throw std::runtime_error("Tensor size mismatch");
        }
        for (size_t i = 0; i < size_; ++i) {
            data_[i] += other.data_[i];
        }
    }

    void operator*=(T scalar) {
        for (size_t i = 0; i < size_; ++i) {
            data_[i] *= scalar;
        }
    }

    // 统计操作
    T sum() const {
        T result = 0;
        for (const auto& val : data_) {
            result += val;
        }
        return result;
    }

    T mean() const {
        return sum() / static_cast<T>(size_);
    }

    T norm() const {
        T result = 0;
        for (const auto& val : data_) {
            result += val * val;
        }
        return std::sqrt(result);
    }

    // 裁剪
    void clip(T min_val, T max_val) {
        for (auto& val : data_) {
            val = std::max(min_val, std::min(max_val, val));
        }
    }

    // 归一化
    void normalize() {
        T n = norm();
        if (n > 0) {
            *this *= (1.0 / n);
        }
    }

    // 填充
    void fill(T value) {
        std::fill(data_.begin(), data_.end(), value);
    }

    void zeros() {
        fill(0);
    }

    void ones() {
        fill(1);
    }

    // 复制
    Tensor<T> clone() const {
        Tensor<T> result(shape_);
        result.data_ = data_;
        return result;
    }
};

} // namespace federated
} // namespace hala
