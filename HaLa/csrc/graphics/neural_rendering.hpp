#pragma once

#include "rasterizer.hpp"
#include "raytracer.hpp"
#include <vector>
#include <memory>
#include <cmath>
#include <random>

namespace hala {
namespace graphics {

// NeRF（神经辐射场）网络
class NeRFNetwork {
public:
    struct NetworkParams {
        int positionEncodingLevels;
        int directionEncodingLevels;
        int hiddenDim;
        int numLayers;

        NetworkParams()
            : positionEncodingLevels(10), directionEncodingLevels(4),
              hiddenDim(256), numLayers(8) {}
    };

    NeRFNetwork(const NetworkParams& params = NetworkParams())
        : params_(params) {
        initializeWeights();
    }

    // 位置编码
    std::vector<float> positionalEncoding(const Vec3& pos, int levels) const {
        std::vector<float> encoded;
        encoded.reserve(levels * 6);

        for (int i = 0; i < levels; i++) {
            float freq = std::pow(2.0f, static_cast<float>(i));
            encoded.push_back(std::sin(freq * pos.x));
            encoded.push_back(std::cos(freq * pos.x));
            encoded.push_back(std::sin(freq * pos.y));
            encoded.push_back(std::cos(freq * pos.y));
            encoded.push_back(std::sin(freq * pos.z));
            encoded.push_back(std::cos(freq * pos.z));
        }

        return encoded;
    }

    // 前向传播
    struct NeRFOutput {
        Color color;
        float density;
    };

    NeRFOutput forward(const Vec3& position, const Vec3& direction) const {
        // 位置编码
        std::vector<float> posEncoded = positionalEncoding(position, params_.positionEncodingLevels);
        std::vector<float> dirEncoded = positionalEncoding(direction, params_.directionEncodingLevels);

        // 简化的MLP前向传播
        std::vector<float> hidden = posEncoded;

        // 多层感知机
        for (int layer = 0; layer < params_.numLayers; layer++) {
            hidden = mlpLayer(hidden, params_.hiddenDim);
        }

        // 输出密度
        float density = std::max(0.0f, hidden[0]);

        // 结合方向信息输出颜色
        std::vector<float> colorInput = hidden;
        colorInput.insert(colorInput.end(), dirEncoded.begin(), dirEncoded.end());
        std::vector<float> colorOutput = mlpLayer(colorInput, 3);

        Color color(
            sigmoid(colorOutput[0]),
            sigmoid(colorOutput[1]),
            sigmoid(colorOutput[2]),
            1.0f
        );

        return {color, density};
    }

    void train(const std::vector<Ray>& rays, const std::vector<Color>& targetColors) {
        // 简化的训练过程
        // 实际实现需要完整的反向传播和优化器
    }

private:
    NetworkParams params_;
    std::vector<std::vector<float>> weights_;

    void initializeWeights() {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::normal_distribution<float> dis(0.0f, 0.1f);

        // 初始化网络权重
        int totalWeights = params_.numLayers * params_.hiddenDim * params_.hiddenDim;
        weights_.resize(params_.numLayers);
        for (int i = 0; i < params_.numLayers; i++) {
            weights_[i].resize(params_.hiddenDim * params_.hiddenDim);
            for (auto& w : weights_[i]) {
                w = dis(gen);
            }
        }
    }

    std::vector<float> mlpLayer(const std::vector<float>& input, int outputDim) const {
        std::vector<float> output(outputDim, 0.0f);

        // 简化的线性层 + ReLU
        for (int i = 0; i < outputDim && i < input.size(); i++) {
            output[i] = std::max(0.0f, input[i]);
        }

        return output;
    }

    float sigmoid(float x) const {
        return 1.0f / (1.0f + std::exp(-x));
    }
};

// NeRF渲染器
class NeRFRenderer {
public:
    NeRFRenderer(int width, int height, std::shared_ptr<NeRFNetwork> network)
        : width_(width), height_(height), network_(network),
          frameBuffer_(width, height), numSamples_(64), near_(2.0f), far_(6.0f) {}

    void render(const Camera& camera) {
        frameBuffer_.clear(Color(0, 0, 0, 1));

        for (int j = 0; j < height_; j++) {
            for (int i = 0; i < width_; i++) {
                float u = static_cast<float>(i) / (width_ - 1);
                float v = static_cast<float>(j) / (height_ - 1);

                Ray ray = camera.getRay(u, v);
                Color color = renderRay(ray);

                frameBuffer_.setPixel(i, j, color, 0.0f);
            }
        }
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

    void setNumSamples(int samples) { numSamples_ = samples; }
    void setNearFar(float near, float far) { near_ = near; far_ = far; }

private:
    int width_, height_;
    std::shared_ptr<NeRFNetwork> network_;
    FrameBuffer frameBuffer_;
    int numSamples_;
    float near_, far_;

    Color renderRay(const Ray& ray) const {
        Color accumulated(0, 0, 0, 1);
        float transmittance = 1.0f;

        float dt = (far_ - near_) / numSamples_;

        for (int i = 0; i < numSamples_; i++) {
            float t = near_ + (i + 0.5f) * dt;
            Vec3 pos = ray.at(t);

            auto output = network_->forward(pos, ray.direction);

            float alpha = 1.0f - std::exp(-output.density * dt);
            float weight = transmittance * alpha;

            accumulated.r += weight * output.color.r;
            accumulated.g += weight * output.color.g;
            accumulated.b += weight * output.color.b;

            transmittance *= (1.0f - alpha);

            if (transmittance < 0.01f) break;
        }

        return accumulated;
    }
};

// 神经纹理
class NeuralTexture {
public:
    NeuralTexture(int width, int height, int featureDim)
        : width_(width), height_(height), featureDim_(featureDim) {
        features_.resize(width * height * featureDim);
        initializeFeatures();
    }

    std::vector<float> sample(float u, float v) const {
        u = std::clamp(u, 0.0f, 1.0f);
        v = std::clamp(v, 0.0f, 1.0f);

        float x = u * (width_ - 1);
        float y = v * (height_ - 1);

        int x0 = static_cast<int>(x);
        int y0 = static_cast<int>(y);
        int x1 = std::min(x0 + 1, width_ - 1);
        int y1 = std::min(y0 + 1, height_ - 1);

        float fx = x - x0;
        float fy = y - y0;

        std::vector<float> result(featureDim_, 0.0f);

        for (int f = 0; f < featureDim_; f++) {
            float f00 = features_[(y0 * width_ + x0) * featureDim_ + f];
            float f10 = features_[(y0 * width_ + x1) * featureDim_ + f];
            float f01 = features_[(y1 * width_ + x0) * featureDim_ + f];
            float f11 = features_[(y1 * width_ + x1) * featureDim_ + f];

            float f0 = f00 * (1 - fx) + f10 * fx;
            float f1 = f01 * (1 - fx) + f11 * fx;

            result[f] = f0 * (1 - fy) + f1 * fy;
        }

        return result;
    }

    Color decode(const std::vector<float>& features) const {
        // 简化的解码器：将特征映射到颜色
        float r = std::clamp(features[0], 0.0f, 1.0f);
        float g = features.size() > 1 ? std::clamp(features[1], 0.0f, 1.0f) : 0.0f;
        float b = features.size() > 2 ? std::clamp(features[2], 0.0f, 1.0f) : 0.0f;

        return Color(r, g, b, 1.0f);
    }

    void updateFeatures(int x, int y, const std::vector<float>& newFeatures) {
        if (x >= 0 && x < width_ && y >= 0 && y < height_) {
            int idx = (y * width_ + x) * featureDim_;
            for (int f = 0; f < featureDim_ && f < newFeatures.size(); f++) {
                features_[idx + f] = newFeatures[f];
            }
        }
    }

private:
    int width_, height_, featureDim_;
    std::vector<float> features_;

    void initializeFeatures() {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::normal_distribution<float> dis(0.0f, 0.1f);

        for (auto& f : features_) {
            f = dis(gen);
        }
    }
};

// 可微分渲染器
class DifferentiableRenderer {
public:
    struct RenderParams {
        Mat4 modelMatrix;
        Mat4 viewMatrix;
        Mat4 projectionMatrix;
        std::vector<Light> lights;
    };

    DifferentiableRenderer(int width, int height)
        : width_(width), height_(height), frameBuffer_(width, height) {}

    // 前向渲染
    void render(const std::vector<Vertex>& vertices,
               const std::vector<int>& indices,
               const RenderParams& params) {
        frameBuffer_.clear(Color(0, 0, 0, 1));

        // 变换顶点
        std::vector<Vertex> transformedVertices = transformVertices(vertices, params);

        // 光栅化三角形
        for (size_t i = 0; i < indices.size(); i += 3) {
            const Vertex& v0 = transformedVertices[indices[i]];
            const Vertex& v1 = transformedVertices[indices[i + 1]];
            const Vertex& v2 = transformedVertices[indices[i + 2]];

            rasterizeTriangle(v0, v1, v2, params);
        }
    }

    // 计算梯度（简化版）
    struct Gradients {
        std::vector<Vec3> vertexGradients;
        std::vector<Vec3> normalGradients;
    };

    Gradients computeGradients(const FrameBuffer& targetBuffer) const {
        Gradients grads;

        // 计算损失对输出的梯度
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                Color rendered = frameBuffer_.getPixel(x, y);
                Color target = targetBuffer.getPixel(x, y);

                // L2损失的梯度
                float dr = 2.0f * (rendered.r - target.r);
                float dg = 2.0f * (rendered.g - target.g);
                float db = 2.0f * (rendered.b - target.b);

                // 反向传播到顶点（简化）
                // 实际实现需要完整的反向传播链
            }
        }

        return grads;
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

private:
    int width_, height_;
    FrameBuffer frameBuffer_;

    std::vector<Vertex> transformVertices(const std::vector<Vertex>& vertices,
                                         const RenderParams& params) const {
        std::vector<Vertex> transformed = vertices;

        Mat4 mvp = params.projectionMatrix * params.viewMatrix * params.modelMatrix;

        for (auto& v : transformed) {
            Vec4 pos = mvp * Vec4(v.position, 1.0f);

            // 透视除法
            if (pos.w != 0.0f) {
                v.position.x = pos.x / pos.w;
                v.position.y = pos.y / pos.w;
                v.position.z = pos.z / pos.w;
            }

            // 转换到屏幕空间
            v.position.x = (v.position.x + 1.0f) * 0.5f * width_;
            v.position.y = (v.position.y + 1.0f) * 0.5f * height_;
        }

        return transformed;
    }

    void rasterizeTriangle(const Vertex& v0, const Vertex& v1, const Vertex& v2,
                          const RenderParams& params) {
        int minX = static_cast<int>(std::min({v0.position.x, v1.position.x, v2.position.x}));
        int maxX = static_cast<int>(std::max({v0.position.x, v1.position.x, v2.position.x}));
        int minY = static_cast<int>(std::min({v0.position.y, v1.position.y, v2.position.y}));
        int maxY = static_cast<int>(std::max({v0.position.y, v1.position.y, v2.position.y}));

        minX = std::max(0, minX);
        maxX = std::min(width_ - 1, maxX);
        minY = std::max(0, minY);
        maxY = std::min(height_ - 1, maxY);

        for (int y = minY; y <= maxY; y++) {
            for (int x = minX; x <= maxX; x++) {
                Vec3 p(x + 0.5f, y + 0.5f, 0);

                float w0, w1, w2;
                if (computeBarycentric(p, v0.position, v1.position, v2.position, w0, w1, w2)) {
                    float depth = w0 * v0.position.z + w1 * v1.position.z + w2 * v2.position.z;
                    Color color = v0.color * w0 + v1.color * w1 + v2.color * w2;

                    frameBuffer_.setPixel(x, y, color, depth);
                }
            }
        }
    }

    bool computeBarycentric(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c,
                           float& w0, float& w1, float& w2) const {
        Vec3 v0 = b - a;
        Vec3 v1 = c - a;
        Vec3 v2 = p - a;

        float d00 = v0.x * v0.x + v0.y * v0.y;
        float d01 = v0.x * v1.x + v0.y * v1.y;
        float d11 = v1.x * v1.x + v1.y * v1.y;
        float d20 = v2.x * v0.x + v2.y * v0.y;
        float d21 = v2.x * v1.x + v2.y * v1.y;

        float denom = d00 * d11 - d01 * d01;
        if (std::abs(denom) < 1e-6f) return false;

        w1 = (d11 * d20 - d01 * d21) / denom;
        w2 = (d00 * d21 - d01 * d20) / denom;
        w0 = 1.0f - w1 - w2;

        return w0 >= 0 && w1 >= 0 && w2 >= 0;
    }
};

// 神经光场
class NeuralLightField {
public:
    NeuralLightField(int spatialRes, int angularRes)
        : spatialRes_(spatialRes), angularRes_(angularRes) {
        int totalSize = spatialRes * spatialRes * spatialRes * angularRes * angularRes;
        lightField_.resize(totalSize);
        initializeLightField();
    }

    Color query(const Vec3& position, const Vec3& direction) const {
        // 将位置和方向映射到光场索引
        int sx = static_cast<int>(std::clamp(position.x, 0.0f, 1.0f) * (spatialRes_ - 1));
        int sy = static_cast<int>(std::clamp(position.y, 0.0f, 1.0f) * (spatialRes_ - 1));
        int sz = static_cast<int>(std::clamp(position.z, 0.0f, 1.0f) * (spatialRes_ - 1));

        // 将方向转换为球面坐标
        float theta = std::acos(std::clamp(direction.y, -1.0f, 1.0f));
        float phi = std::atan2(direction.z, direction.x);

        int ax = static_cast<int>((phi / (2.0f * M_PI) + 0.5f) * (angularRes_ - 1));
        int ay = static_cast<int>((theta / M_PI) * (angularRes_ - 1));

        ax = std::clamp(ax, 0, angularRes_ - 1);
        ay = std::clamp(ay, 0, angularRes_ - 1);

        int idx = ((sz * spatialRes_ * spatialRes_ + sy * spatialRes_ + sx) * angularRes_ + ay) * angularRes_ + ax;

        if (idx >= 0 && idx < lightField_.size()) {
            return lightField_[idx];
        }

        return Color(0, 0, 0, 1);
    }

    void update(const Vec3& position, const Vec3& direction, const Color& color) {
        int sx = static_cast<int>(std::clamp(position.x, 0.0f, 1.0f) * (spatialRes_ - 1));
        int sy = static_cast<int>(std::clamp(position.y, 0.0f, 1.0f) * (spatialRes_ - 1));
        int sz = static_cast<int>(std::clamp(position.z, 0.0f, 1.0f) * (spatialRes_ - 1));

        float theta = std::acos(std::clamp(direction.y, -1.0f, 1.0f));
        float phi = std::atan2(direction.z, direction.x);

        int ax = static_cast<int>((phi / (2.0f * M_PI) + 0.5f) * (angularRes_ - 1));
        int ay = static_cast<int>((theta / M_PI) * (angularRes_ - 1));

        ax = std::clamp(ax, 0, angularRes_ - 1);
        ay = std::clamp(ay, 0, angularRes_ - 1);

        int idx = ((sz * spatialRes_ * spatialRes_ + sy * spatialRes_ + sx) * angularRes_ + ay) * angularRes_ + ax;

        if (idx >= 0 && idx < lightField_.size()) {
            lightField_[idx] = color;
        }
    }

private:
    int spatialRes_, angularRes_;
    std::vector<Color> lightField_;

    void initializeLightField() {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<float> dis(0.0f, 1.0f);

        for (auto& color : lightField_) {
            color = Color(dis(gen), dis(gen), dis(gen), 1.0f);
        }
    }
};

// 神经光场渲染器
class NeuralLightFieldRenderer {
public:
    NeuralLightFieldRenderer(int width, int height,
                            std::shared_ptr<NeuralLightField> lightField)
        : width_(width), height_(height), lightField_(lightField),
          frameBuffer_(width, height) {}

    void render(const Camera& camera) {
        frameBuffer_.clear(Color(0, 0, 0, 1));

        for (int j = 0; j < height_; j++) {
            for (int i = 0; i < width_; i++) {
                float u = static_cast<float>(i) / (width_ - 1);
                float v = static_cast<float>(j) / (height_ - 1);

                Ray ray = camera.getRay(u, v);

                // 在光场中查询颜色
                Vec3 samplePos = ray.at(5.0f);  // 固定距离采样
                Color color = lightField_->query(samplePos, ray.direction);

                frameBuffer_.setPixel(i, j, color, 0.0f);
            }
        }
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

private:
    int width_, height_;
    std::shared_ptr<NeuralLightField> lightField_;
    FrameBuffer frameBuffer_;
};

} // namespace graphics
} // namespace hala
