#pragma once

#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>

namespace hala {
namespace graphics {

// 向量和矩阵基础类型
struct Vec2 {
    float x, y;
    Vec2(float x = 0, float y = 0) : x(x), y(y) {}
    Vec2 operator+(const Vec2& v) const { return Vec2(x + v.x, y + v.y); }
    Vec2 operator-(const Vec2& v) const { return Vec2(x - v.x, y - v.y); }
    Vec2 operator*(float s) const { return Vec2(x * s, y * s); }
    float dot(const Vec2& v) const { return x * v.x + y * v.y; }
};

struct Vec3 {
    float x, y, z;
    Vec3(float x = 0, float y = 0, float z = 0) : x(x), y(y), z(z) {}
    Vec3 operator+(const Vec3& v) const { return Vec3(x + v.x, y + v.y, z + v.z); }
    Vec3 operator-(const Vec3& v) const { return Vec3(x - v.x, y - v.y, z - v.z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }
    float dot(const Vec3& v) const { return x * v.x + y * v.y + z * v.z; }
    Vec3 cross(const Vec3& v) const {
        return Vec3(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
    }
    float length() const { return std::sqrt(x * x + y * y + z * z); }
    Vec3 normalize() const {
        float len = length();
        return len > 0 ? Vec3(x / len, y / len, z / len) : Vec3(0, 0, 0);
    }
};

struct Vec4 {
    float x, y, z, w;
    Vec4(float x = 0, float y = 0, float z = 0, float w = 1) : x(x), y(y), z(z), w(w) {}
    Vec4(const Vec3& v, float w = 1) : x(v.x), y(v.y), z(v.z), w(w) {}
};

struct Mat4 {
    float m[16];
    Mat4() { for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1.0f : 0.0f; }

    Vec4 operator*(const Vec4& v) const {
        return Vec4(
            m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w,
            m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
            m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
            m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w
        );
    }

    Mat4 operator*(const Mat4& other) const {
        Mat4 result;
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                result.m[i * 4 + j] = 0;
                for (int k = 0; k < 4; k++) {
                    result.m[i * 4 + j] += m[i * 4 + k] * other.m[k * 4 + j];
                }
            }
        }
        return result;
    }
};

// 颜色类型
struct Color {
    float r, g, b, a;
    Color(float r = 0, float g = 0, float b = 0, float a = 1) : r(r), g(g), b(b), a(a) {}
    Color operator+(const Color& c) const { return Color(r + c.r, g + c.g, b + c.b, a + c.a); }
    Color operator*(float s) const { return Color(r * s, g * s, b * s, a * s); }
    uint32_t toRGBA() const {
        uint8_t ir = static_cast<uint8_t>(std::clamp(r * 255.0f, 0.0f, 255.0f));
        uint8_t ig = static_cast<uint8_t>(std::clamp(g * 255.0f, 0.0f, 255.0f));
        uint8_t ib = static_cast<uint8_t>(std::clamp(b * 255.0f, 0.0f, 255.0f));
        uint8_t ia = static_cast<uint8_t>(std::clamp(a * 255.0f, 0.0f, 255.0f));
        return (ia << 24) | (ib << 16) | (ig << 8) | ir;
    }
};

// 顶点结构
struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 texcoord;
    Color color;

    Vertex() : position(), normal(0, 0, 1), texcoord(), color(1, 1, 1, 1) {}
};

// 纹理类
class Texture {
public:
    Texture(int width, int height) : width_(width), height_(height) {
        data_.resize(width * height);
    }

    void setPixel(int x, int y, const Color& color) {
        if (x >= 0 && x < width_ && y >= 0 && y < height_) {
            data_[y * width_ + x] = color;
        }
    }

    Color sample(float u, float v) const {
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

        Color c00 = data_[y0 * width_ + x0];
        Color c10 = data_[y0 * width_ + x1];
        Color c01 = data_[y1 * width_ + x0];
        Color c11 = data_[y1 * width_ + x1];

        Color c0 = c00 * (1 - fx) + c10 * fx;
        Color c1 = c01 * (1 - fx) + c11 * fx;

        return c0 * (1 - fy) + c1 * fy;
    }

    int width() const { return width_; }
    int height() const { return height_; }

private:
    int width_, height_;
    std::vector<Color> data_;
};

// 光照模型
struct Light {
    Vec3 position;
    Vec3 direction;
    Color color;
    float intensity;
    enum Type { DIRECTIONAL, POINT, SPOT } type;

    Light() : position(0, 10, 0), direction(0, -1, 0),
              color(1, 1, 1, 1), intensity(1.0f), type(DIRECTIONAL) {}
};

// Phong光照模型
class PhongShader {
public:
    PhongShader() : ambient_(0.1f), diffuse_(0.7f), specular_(0.3f), shininess_(32.0f) {}

    Color shade(const Vec3& position, const Vec3& normal, const Vec3& viewDir,
                const Light& light, const Color& baseColor) const {
        Vec3 lightDir;
        float attenuation = 1.0f;

        if (light.type == Light::DIRECTIONAL) {
            lightDir = (light.direction * -1.0f).normalize();
        } else {
            Vec3 toLight = light.position - position;
            float distance = toLight.length();
            lightDir = toLight.normalize();
            attenuation = 1.0f / (1.0f + 0.09f * distance + 0.032f * distance * distance);
        }

        // Ambient
        Color ambient = baseColor * ambient_;

        // Diffuse
        float diff = std::max(normal.dot(lightDir), 0.0f);
        Color diffuse = baseColor * (diffuse_ * diff);

        // Specular
        Vec3 reflectDir = (normal * (2.0f * normal.dot(lightDir)) - lightDir).normalize();
        float spec = std::pow(std::max(viewDir.dot(reflectDir), 0.0f), shininess_);
        Color specular = light.color * (specular_ * spec);

        return (ambient + (diffuse + specular) * attenuation) * light.intensity;
    }

    void setAmbient(float a) { ambient_ = a; }
    void setDiffuse(float d) { diffuse_ = d; }
    void setSpecular(float s) { specular_ = s; }
    void setShininess(float sh) { shininess_ = sh; }

private:
    float ambient_, diffuse_, specular_, shininess_;
};

// Blinn-Phong光照模型
class BlinnPhongShader {
public:
    BlinnPhongShader() : ambient_(0.1f), diffuse_(0.7f), specular_(0.3f), shininess_(32.0f) {}

    Color shade(const Vec3& position, const Vec3& normal, const Vec3& viewDir,
                const Light& light, const Color& baseColor) const {
        Vec3 lightDir;
        float attenuation = 1.0f;

        if (light.type == Light::DIRECTIONAL) {
            lightDir = (light.direction * -1.0f).normalize();
        } else {
            Vec3 toLight = light.position - position;
            float distance = toLight.length();
            lightDir = toLight.normalize();
            attenuation = 1.0f / (1.0f + 0.09f * distance + 0.032f * distance * distance);
        }

        // Ambient
        Color ambient = baseColor * ambient_;

        // Diffuse
        float diff = std::max(normal.dot(lightDir), 0.0f);
        Color diffuse = baseColor * (diffuse_ * diff);

        // Specular (Blinn-Phong)
        Vec3 halfDir = (lightDir + viewDir).normalize();
        float spec = std::pow(std::max(normal.dot(halfDir), 0.0f), shininess_);
        Color specular = light.color * (specular_ * spec);

        return (ambient + (diffuse + specular) * attenuation) * light.intensity;
    }

    void setAmbient(float a) { ambient_ = a; }
    void setDiffuse(float d) { diffuse_ = d; }
    void setSpecular(float s) { specular_ = s; }
    void setShininess(float sh) { shininess_ = sh; }

private:
    float ambient_, diffuse_, specular_, shininess_;
};

// 帧缓冲
class FrameBuffer {
public:
    FrameBuffer(int width, int height)
        : width_(width), height_(height) {
        colorBuffer_.resize(width * height, Color(0, 0, 0, 1));
        depthBuffer_.resize(width * height, 1.0f);
    }

    void clear(const Color& color = Color(0, 0, 0, 1)) {
        std::fill(colorBuffer_.begin(), colorBuffer_.end(), color);
        std::fill(depthBuffer_.begin(), depthBuffer_.end(), 1.0f);
    }

    void setPixel(int x, int y, const Color& color, float depth) {
        if (x >= 0 && x < width_ && y >= 0 && y < height_) {
            int idx = y * width_ + x;
            if (depth < depthBuffer_[idx]) {
                colorBuffer_[idx] = color;
                depthBuffer_[idx] = depth;
            }
        }
    }

    Color getPixel(int x, int y) const {
        if (x >= 0 && x < width_ && y >= 0 && y < height_) {
            return colorBuffer_[y * width_ + x];
        }
        return Color(0, 0, 0, 1);
    }

    float getDepth(int x, int y) const {
        if (x >= 0 && x < width_ && y >= 0 && y < height_) {
            return depthBuffer_[y * width_ + x];
        }
        return 1.0f;
    }

    int width() const { return width_; }
    int height() const { return height_; }
    const std::vector<Color>& colorBuffer() const { return colorBuffer_; }

private:
    int width_, height_;
    std::vector<Color> colorBuffer_;
    std::vector<float> depthBuffer_;
};

// 三角形光栅化器
class TriangleRasterizer {
public:
    TriangleRasterizer(int width, int height)
        : frameBuffer_(width, height), msaaEnabled_(false), msaaSamples_(4) {}

    void clear(const Color& color = Color(0, 0, 0, 1)) {
        frameBuffer_.clear(color);
    }

    // 绘制三角形
    void drawTriangle(const Vertex& v0, const Vertex& v1, const Vertex& v2,
                     const Texture* texture = nullptr) {
        if (msaaEnabled_) {
            drawTriangleMSAA(v0, v1, v2, texture);
        } else {
            drawTriangleBasic(v0, v1, v2, texture);
        }
    }

    void enableMSAA(bool enable, int samples = 4) {
        msaaEnabled_ = enable;
        msaaSamples_ = samples;
    }

    FrameBuffer& getFrameBuffer() { return frameBuffer_; }
    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

private:
    FrameBuffer frameBuffer_;
    bool msaaEnabled_;
    int msaaSamples_;

    // 基础三角形光栅化
    void drawTriangleBasic(const Vertex& v0, const Vertex& v1, const Vertex& v2,
                          const Texture* texture) {
        // 计算边界框
        int minX = static_cast<int>(std::min({v0.position.x, v1.position.x, v2.position.x}));
        int maxX = static_cast<int>(std::max({v0.position.x, v1.position.x, v2.position.x}));
        int minY = static_cast<int>(std::min({v0.position.y, v1.position.y, v2.position.y}));
        int maxY = static_cast<int>(std::max({v0.position.y, v1.position.y, v2.position.y}));

        minX = std::max(0, minX);
        maxX = std::min(frameBuffer_.width() - 1, maxX);
        minY = std::max(0, minY);
        maxY = std::min(frameBuffer_.height() - 1, maxY);

        // 遍历边界框内的像素
        for (int y = minY; y <= maxY; y++) {
            for (int x = minX; x <= maxX; x++) {
                Vec3 p(x + 0.5f, y + 0.5f, 0);

                // 计算重心坐标
                float w0, w1, w2;
                if (computeBarycentric(p, v0.position, v1.position, v2.position, w0, w1, w2)) {
                    // 插值深度
                    float depth = w0 * v0.position.z + w1 * v1.position.z + w2 * v2.position.z;

                    // 插值纹理坐标
                    Vec2 texcoord(
                        w0 * v0.texcoord.x + w1 * v1.texcoord.x + w2 * v2.texcoord.x,
                        w0 * v0.texcoord.y + w1 * v1.texcoord.y + w2 * v2.texcoord.y
                    );

                    // 获取颜色
                    Color color = v0.color * w0 + v1.color * w1 + v2.color * w2;
                    if (texture) {
                        color = texture->sample(texcoord.x, texcoord.y);
                    }

                    frameBuffer_.setPixel(x, y, color, depth);
                }
            }
        }
    }

    // MSAA三角形光栅化
    void drawTriangleMSAA(const Vertex& v0, const Vertex& v1, const Vertex& v2,
                         const Texture* texture) {
        int minX = static_cast<int>(std::min({v0.position.x, v1.position.x, v2.position.x}));
        int maxX = static_cast<int>(std::max({v0.position.x, v1.position.x, v2.position.x}));
        int minY = static_cast<int>(std::min({v0.position.y, v1.position.y, v2.position.y}));
        int maxY = static_cast<int>(std::max({v0.position.y, v1.position.y, v2.position.y}));

        minX = std::max(0, minX);
        maxX = std::min(frameBuffer_.width() - 1, maxX);
        minY = std::max(0, minY);
        maxY = std::min(frameBuffer_.height() - 1, maxY);

        // MSAA采样偏移
        std::vector<Vec2> sampleOffsets = {
            Vec2(0.25f, 0.25f), Vec2(0.75f, 0.25f),
            Vec2(0.25f, 0.75f), Vec2(0.75f, 0.75f)
        };

        for (int y = minY; y <= maxY; y++) {
            for (int x = minX; x <= maxX; x++) {
                Color accumulatedColor(0, 0, 0, 0);
                int sampleCount = 0;

                for (const auto& offset : sampleOffsets) {
                    Vec3 p(x + offset.x, y + offset.y, 0);

                    float w0, w1, w2;
                    if (computeBarycentric(p, v0.position, v1.position, v2.position, w0, w1, w2)) {
                        float depth = w0 * v0.position.z + w1 * v1.position.z + w2 * v2.position.z;

                        Vec2 texcoord(
                            w0 * v0.texcoord.x + w1 * v1.texcoord.x + w2 * v2.texcoord.x,
                            w0 * v0.texcoord.y + w1 * v1.texcoord.y + w2 * v2.texcoord.y
                        );

                        Color color = v0.color * w0 + v1.color * w1 + v2.color * w2;
                        if (texture) {
                            color = texture->sample(texcoord.x, texcoord.y);
                        }

                        accumulatedColor = accumulatedColor + color;
                        sampleCount++;
                    }
                }

                if (sampleCount > 0) {
                    Color finalColor = accumulatedColor * (1.0f / sampleCount);
                    float depth = (v0.position.z + v1.position.z + v2.position.z) / 3.0f;
                    frameBuffer_.setPixel(x, y, finalColor, depth);
                }
            }
        }
    }

    // 计算重心坐标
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

// FXAA后处理
class FXAAFilter {
public:
    static void apply(FrameBuffer& frameBuffer) {
        int width = frameBuffer.width();
        int height = frameBuffer.height();

        std::vector<Color> output(width * height);

        for (int y = 1; y < height - 1; y++) {
            for (int x = 1; x < width - 1; x++) {
                Color center = frameBuffer.getPixel(x, y);
                Color left = frameBuffer.getPixel(x - 1, y);
                Color right = frameBuffer.getPixel(x + 1, y);
                Color top = frameBuffer.getPixel(x, y - 1);
                Color bottom = frameBuffer.getPixel(x, y + 1);

                float lumCenter = luminance(center);
                float lumLeft = luminance(left);
                float lumRight = luminance(right);
                float lumTop = luminance(top);
                float lumBottom = luminance(bottom);

                float lumMin = std::min({lumCenter, lumLeft, lumRight, lumTop, lumBottom});
                float lumMax = std::max({lumCenter, lumLeft, lumRight, lumTop, lumBottom});
                float lumRange = lumMax - lumMin;

                if (lumRange < 0.05f) {
                    output[y * width + x] = center;
                } else {
                    Color blended = (center + left + right + top + bottom) * 0.2f;
                    output[y * width + x] = blended;
                }
            }
        }

        // 复制回帧缓冲
        for (int y = 1; y < height - 1; y++) {
            for (int x = 1; x < width - 1; x++) {
                frameBuffer.setPixel(x, y, output[y * width + x],
                                    frameBuffer.getDepth(x, y));
            }
        }
    }

private:
    static float luminance(const Color& c) {
        return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
    }
};

} // namespace graphics
} // namespace hala
