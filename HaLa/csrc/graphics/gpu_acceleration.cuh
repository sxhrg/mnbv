#pragma once

#include "rasterizer.hpp"
#include "raytracer.hpp"
#include "pbr.hpp"
#include <cuda_runtime.h>
#include <device_launch_parameters.h>

namespace hala {
namespace graphics {
namespace cuda {

// CUDA错误检查宏
#define CUDA_CHECK(call) \
    do { \
        cudaError_t error = call; \
        if (error != cudaSuccess) { \
            fprintf(stderr, "CUDA error at %s:%d: %s\n", __FILE__, __LINE__, \
                    cudaGetErrorString(error)); \
        } \
    } while(0)

// GPU向量类型
struct __align__(16) Vec3GPU {
    float x, y, z;

    __device__ __host__ Vec3GPU(float x = 0, float y = 0, float z = 0)
        : x(x), y(y), z(z) {}

    __device__ __host__ Vec3GPU operator+(const Vec3GPU& v) const {
        return Vec3GPU(x + v.x, y + v.y, z + v.z);
    }

    __device__ __host__ Vec3GPU operator-(const Vec3GPU& v) const {
        return Vec3GPU(x - v.x, y - v.y, z - v.z);
    }

    __device__ __host__ Vec3GPU operator*(float s) const {
        return Vec3GPU(x * s, y * s, z * s);
    }

    __device__ __host__ float dot(const Vec3GPU& v) const {
        return x * v.x + y * v.y + z * v.z;
    }

    __device__ __host__ Vec3GPU cross(const Vec3GPU& v) const {
        return Vec3GPU(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
    }

    __device__ __host__ float length() const {
        return sqrtf(x * x + y * y + z * z);
    }

    __device__ __host__ Vec3GPU normalize() const {
        float len = length();
        return len > 0 ? Vec3GPU(x / len, y / len, z / len) : Vec3GPU(0, 0, 0);
    }
};

struct __align__(16) ColorGPU {
    float r, g, b, a;

    __device__ __host__ ColorGPU(float r = 0, float g = 0, float b = 0, float a = 1)
        : r(r), g(g), b(b), a(a) {}

    __device__ __host__ ColorGPU operator+(const ColorGPU& c) const {
        return ColorGPU(r + c.r, g + c.g, b + c.b, a + c.a);
    }

    __device__ __host__ ColorGPU operator*(float s) const {
        return ColorGPU(r * s, g * s, b * s, a * s);
    }
};

// GPU射线结构
struct RayGPU {
    Vec3GPU origin;
    Vec3GPU direction;

    __device__ __host__ RayGPU(const Vec3GPU& o, const Vec3GPU& d)
        : origin(o), direction(d) {}

    __device__ Vec3GPU at(float t) const {
        return origin + direction * t;
    }
};

// GPU球体
struct SphereGPU {
    Vec3GPU center;
    float radius;
    ColorGPU color;

    __device__ bool hit(const RayGPU& ray, float tMin, float tMax,
                       Vec3GPU& hitPoint, Vec3GPU& normal, float& t) const {
        Vec3GPU oc = ray.origin - center;
        float a = ray.direction.dot(ray.direction);
        float halfB = oc.dot(ray.direction);
        float c = oc.dot(oc) - radius * radius;
        float discriminant = halfB * halfB - a * c;

        if (discriminant < 0) return false;

        float sqrtd = sqrtf(discriminant);
        float root = (-halfB - sqrtd) / a;

        if (root < tMin || root > tMax) {
            root = (-halfB + sqrtd) / a;
            if (root < tMin || root > tMax) {
                return false;
            }
        }

        t = root;
        hitPoint = ray.at(t);
        normal = (hitPoint - center) * (1.0f / radius);

        return true;
    }
};

// GPU路径追踪内核
__global__ void pathTracingKernel(ColorGPU* output, int width, int height,
                                  SphereGPU* spheres, int numSpheres,
                                  Vec3GPU cameraPos, Vec3GPU cameraLookAt,
                                  int samplesPerPixel, int maxDepth) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height) return;

    // 简单的相机设置
    Vec3GPU forward = (cameraLookAt - cameraPos).normalize();
    Vec3GPU right = Vec3GPU(0, 1, 0).cross(forward).normalize();
    Vec3GPU up = forward.cross(right);

    float aspectRatio = static_cast<float>(width) / height;
    float viewportHeight = 2.0f;
    float viewportWidth = aspectRatio * viewportHeight;

    Vec3GPU horizontal = right * viewportWidth;
    Vec3GPU vertical = up * viewportHeight;
    Vec3GPU lowerLeft = cameraPos - horizontal * 0.5f - vertical * 0.5f + forward;

    ColorGPU pixelColor(0, 0, 0, 1);

    // 简化：单样本
    float u = (x + 0.5f) / width;
    float v = (y + 0.5f) / height;

    Vec3GPU rayDir = (lowerLeft + horizontal * u + vertical * v - cameraPos).normalize();
    RayGPU ray(cameraPos, rayDir);

    // 简单的光线追踪
    float closestT = 1e10f;
    int hitSphere = -1;
    Vec3GPU hitPoint, hitNormal;
    float t;

    for (int i = 0; i < numSpheres; i++) {
        Vec3GPU hp, hn;
        if (spheres[i].hit(ray, 0.001f, closestT, hp, hn, t)) {
            closestT = t;
            hitSphere = i;
            hitPoint = hp;
            hitNormal = hn;
        }
    }

    if (hitSphere >= 0) {
        // 简单的漫反射着色
        float diffuse = fmaxf(0.0f, hitNormal.dot(Vec3GPU(0.5f, 1.0f, 0.3f).normalize()));
        pixelColor = spheres[hitSphere].color * (0.3f + 0.7f * diffuse);
    } else {
        // 天空颜色
        float t = 0.5f * (rayDir.y + 1.0f);
        pixelColor = ColorGPU(1, 1, 1, 1) * (1.0f - t) + ColorGPU(0.5f, 0.7f, 1.0f, 1) * t;
    }

    output[y * width + x] = pixelColor;
}

// GPU光栅化内核
__global__ void rasterizeTriangleKernel(ColorGPU* colorBuffer, float* depthBuffer,
                                       int width, int height,
                                       Vec3GPU v0, Vec3GPU v1, Vec3GPU v2,
                                       ColorGPU c0, ColorGPU c1, ColorGPU c2) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height) return;

    Vec3GPU p(x + 0.5f, y + 0.5f, 0);

    // 计算重心坐标
    Vec3GPU v0v1 = v1 - v0;
    Vec3GPU v0v2 = v2 - v0;
    Vec3GPU v0p = p - v0;

    float d00 = v0v1.x * v0v1.x + v0v1.y * v0v1.y;
    float d01 = v0v1.x * v0v2.x + v0v1.y * v0v2.y;
    float d11 = v0v2.x * v0v2.x + v0v2.y * v0v2.y;
    float d20 = v0p.x * v0v1.x + v0p.y * v0v1.y;
    float d21 = v0p.x * v0v2.x + v0p.y * v0v2.y;

    float denom = d00 * d11 - d01 * d01;
    if (fabsf(denom) < 1e-6f) return;

    float w1 = (d11 * d20 - d01 * d21) / denom;
    float w2 = (d00 * d21 - d01 * d20) / denom;
    float w0 = 1.0f - w1 - w2;

    if (w0 >= 0 && w1 >= 0 && w2 >= 0) {
        float depth = w0 * v0.z + w1 * v1.z + w2 * v2.z;
        int idx = y * width + x;

        // 深度测试
        if (depth < depthBuffer[idx]) {
            ColorGPU color = c0 * w0 + c1 * w1 + c2 * w2;
            colorBuffer[idx] = color;
            depthBuffer[idx] = depth;
        }
    }
}

// GPU PBR着色内核
__global__ void pbrShadingKernel(ColorGPU* output, int width, int height,
                                Vec3GPU* positions, Vec3GPU* normals,
                                ColorGPU* albedos, float* metallics,
                                float* roughnesses, Vec3GPU lightPos,
                                ColorGPU lightColor, Vec3GPU viewPos) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height) return;

    int idx = y * width + x;

    Vec3GPU pos = positions[idx];
    Vec3GPU N = normals[idx].normalize();
    Vec3GPU V = (viewPos - pos).normalize();
    Vec3GPU L = (lightPos - pos).normalize();
    Vec3GPU H = (V + L).normalize();

    float metallic = metallics[idx];
    float roughness = roughnesses[idx];
    ColorGPU albedo = albedos[idx];

    // Cook-Torrance BRDF
    float PI = 3.14159265359f;

    // NDF (GGX)
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = fmaxf(N.dot(H), 0.0f);
    float NdotH2 = NdotH * NdotH;
    float nom = a2;
    float denom = (NdotH2 * (a2 - 1.0f) + 1.0f);
    denom = PI * denom * denom;
    float NDF = nom / denom;

    // Geometry
    float NdotV = fmaxf(N.dot(V), 0.0f);
    float NdotL = fmaxf(N.dot(L), 0.0f);
    float k = (roughness + 1.0f) * (roughness + 1.0f) / 8.0f;
    float G1 = NdotV / (NdotV * (1.0f - k) + k);
    float G2 = NdotL / (NdotL * (1.0f - k) + k);
    float G = G1 * G2;

    // Fresnel
    Vec3GPU F0(0.04f, 0.04f, 0.04f);
    F0.x = F0.x * (1.0f - metallic) + albedo.r * metallic;
    F0.y = F0.y * (1.0f - metallic) + albedo.g * metallic;
    F0.z = F0.z * (1.0f - metallic) + albedo.b * metallic;

    float HdotV = fmaxf(H.dot(V), 0.0f);
    float factor = powf(1.0f - HdotV, 5.0f);
    Vec3GPU F(
        F0.x + (1.0f - F0.x) * factor,
        F0.y + (1.0f - F0.y) * factor,
        F0.z + (1.0f - F0.z) * factor
    );

    // 计算最终颜色
    Vec3GPU numerator(NDF * G * F.x, NDF * G * F.y, NDF * G * F.z);
    float denominator = 4.0f * NdotV * NdotL + 0.0001f;
    Vec3GPU specular = numerator * (1.0f / denominator);

    Vec3GPU kD(1.0f - F.x, 1.0f - F.y, 1.0f - F.z);
    kD = kD * (1.0f - metallic);

    ColorGPU Lo(
        (kD.x * albedo.r / PI + specular.x) * lightColor.r * NdotL,
        (kD.y * albedo.g / PI + specular.y) * lightColor.g * NdotL,
        (kD.z * albedo.b / PI + specular.z) * lightColor.b * NdotL,
        1.0f
    );

    ColorGPU ambient(0.03f * albedo.r, 0.03f * albedo.g, 0.03f * albedo.b, 1.0f);
    output[idx] = ambient + Lo;
}

// GPU体积渲染内核
__global__ void volumeRenderingKernel(ColorGPU* output, int width, int height,
                                     float* volumeData, int volWidth, int volHeight, int volDepth,
                                     Vec3GPU cameraPos, Vec3GPU cameraLookAt,
                                     float stepSize, float densityScale) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;

    if (x >= width || y >= height) return;

    Vec3GPU forward = (cameraLookAt - cameraPos).normalize();
    Vec3GPU right = Vec3GPU(0, 1, 0).cross(forward).normalize();
    Vec3GPU up = forward.cross(right);

    float aspectRatio = static_cast<float>(width) / height;
    float viewportHeight = 2.0f;
    float viewportWidth = aspectRatio * viewportHeight;

    Vec3GPU horizontal = right * viewportWidth;
    Vec3GPU vertical = up * viewportHeight;
    Vec3GPU lowerLeft = cameraPos - horizontal * 0.5f - vertical * 0.5f + forward;

    float u = (x + 0.5f) / width;
    float v = (y + 0.5f) / height;

    Vec3GPU rayDir = (lowerLeft + horizontal * u + vertical * v - cameraPos).normalize();
    RayGPU ray(cameraPos, rayDir);

    ColorGPU accumulated(0, 0, 0, 0);
    float transmittance = 1.0f;

    float tMin = 0.0f;
    float tMax = 10.0f;

    for (float t = tMin; t < tMax; t += stepSize) {
        Vec3GPU pos = ray.at(t);

        int vx = static_cast<int>(pos.x);
        int vy = static_cast<int>(pos.y);
        int vz = static_cast<int>(pos.z);

        if (vx >= 0 && vx < volWidth && vy >= 0 && vy < volHeight && vz >= 0 && vz < volDepth) {
            int vidx = vz * volWidth * volHeight + vy * volWidth + vx;
            float density = volumeData[vidx] * densityScale;

            float absorption = expf(-density * stepSize);
            float contribution = transmittance * (1.0f - absorption);

            accumulated.r += contribution;
            accumulated.g += contribution * 0.8f;
            accumulated.b += contribution * 0.6f;
            accumulated.a += contribution;

            transmittance *= absorption;

            if (transmittance < 0.01f) break;
        }
    }

    output[y * width + x] = accumulated;
}

// GPU加速的路径追踪器
class CUDAPathTracer {
public:
    CUDAPathTracer(int width, int height)
        : width_(width), height_(height) {
        CUDA_CHECK(cudaMalloc(&d_output_, width * height * sizeof(ColorGPU)));
        CUDA_CHECK(cudaMalloc(&d_spheres_, 100 * sizeof(SphereGPU)));
        h_output_ = new ColorGPU[width * height];
    }

    ~CUDAPathTracer() {
        CUDA_CHECK(cudaFree(d_output_));
        CUDA_CHECK(cudaFree(d_spheres_));
        delete[] h_output_;
    }

    void addSphere(const Vec3& center, float radius, const Color& color) {
        SphereGPU sphere;
        sphere.center = Vec3GPU(center.x, center.y, center.z);
        sphere.radius = radius;
        sphere.color = ColorGPU(color.r, color.g, color.b, color.a);

        spheres_.push_back(sphere);
    }

    void render(const Vec3& cameraPos, const Vec3& cameraLookAt) {
        // 上传球体数据
        CUDA_CHECK(cudaMemcpy(d_spheres_, spheres_.data(),
                             spheres_.size() * sizeof(SphereGPU),
                             cudaMemcpyHostToDevice));

        // 启动内核
        dim3 blockSize(16, 16);
        dim3 gridSize((width_ + blockSize.x - 1) / blockSize.x,
                     (height_ + blockSize.y - 1) / blockSize.y);

        Vec3GPU camPos(cameraPos.x, cameraPos.y, cameraPos.z);
        Vec3GPU camLookAt(cameraLookAt.x, cameraLookAt.y, cameraLookAt.z);

        pathTracingKernel<<<gridSize, blockSize>>>(
            d_output_, width_, height_, d_spheres_, spheres_.size(),
            camPos, camLookAt, 1, 5
        );

        CUDA_CHECK(cudaDeviceSynchronize());

        // 下载结果
        CUDA_CHECK(cudaMemcpy(h_output_, d_output_,
                             width_ * height_ * sizeof(ColorGPU),
                             cudaMemcpyDeviceToHost));
    }

    void copyToFrameBuffer(FrameBuffer& frameBuffer) {
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                ColorGPU c = h_output_[y * width_ + x];
                frameBuffer.setPixel(x, y, Color(c.r, c.g, c.b, c.a), 0.0f);
            }
        }
    }

private:
    int width_, height_;
    ColorGPU* d_output_;
    ColorGPU* h_output_;
    SphereGPU* d_spheres_;
    std::vector<SphereGPU> spheres_;
};

// GPU加速的光栅化器
class CUDARasterizer {
public:
    CUDARasterizer(int width, int height)
        : width_(width), height_(height) {
        CUDA_CHECK(cudaMalloc(&d_colorBuffer_, width * height * sizeof(ColorGPU)));
        CUDA_CHECK(cudaMalloc(&d_depthBuffer_, width * height * sizeof(float)));
        h_colorBuffer_ = new ColorGPU[width * height];
    }

    ~CUDARasterizer() {
        CUDA_CHECK(cudaFree(d_colorBuffer_));
        CUDA_CHECK(cudaFree(d_depthBuffer_));
        delete[] h_colorBuffer_;
    }

    void clear(const Color& color) {
        ColorGPU clearColor(color.r, color.g, color.b, color.a);
        std::vector<ColorGPU> clearData(width_ * height_, clearColor);
        std::vector<float> clearDepth(width_ * height_, 1.0f);

        CUDA_CHECK(cudaMemcpy(d_colorBuffer_, clearData.data(),
                             width_ * height_ * sizeof(ColorGPU),
                             cudaMemcpyHostToDevice));
        CUDA_CHECK(cudaMemcpy(d_depthBuffer_, clearDepth.data(),
                             width_ * height_ * sizeof(float),
                             cudaMemcpyHostToDevice));
    }

    void drawTriangle(const Vertex& v0, const Vertex& v1, const Vertex& v2) {
        dim3 blockSize(16, 16);
        dim3 gridSize((width_ + blockSize.x - 1) / blockSize.x,
                     (height_ + blockSize.y - 1) / blockSize.y);

        Vec3GPU p0(v0.position.x, v0.position.y, v0.position.z);
        Vec3GPU p1(v1.position.x, v1.position.y, v1.position.z);
        Vec3GPU p2(v2.position.x, v2.position.y, v2.position.z);

        ColorGPU c0(v0.color.r, v0.color.g, v0.color.b, v0.color.a);
        ColorGPU c1(v1.color.r, v1.color.g, v1.color.b, v1.color.a);
        ColorGPU c2(v2.color.r, v2.color.g, v2.color.b, v2.color.a);

        rasterizeTriangleKernel<<<gridSize, blockSize>>>(
            d_colorBuffer_, d_depthBuffer_, width_, height_,
            p0, p1, p2, c0, c1, c2
        );

        CUDA_CHECK(cudaDeviceSynchronize());
    }

    void copyToFrameBuffer(FrameBuffer& frameBuffer) {
        CUDA_CHECK(cudaMemcpy(h_colorBuffer_, d_colorBuffer_,
                             width_ * height_ * sizeof(ColorGPU),
                             cudaMemcpyDeviceToHost));

        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                ColorGPU c = h_colorBuffer_[y * width_ + x];
                frameBuffer.setPixel(x, y, Color(c.r, c.g, c.b, c.a), 0.0f);
            }
        }
    }

private:
    int width_, height_;
    ColorGPU* d_colorBuffer_;
    float* d_depthBuffer_;
    ColorGPU* h_colorBuffer_;
};

} // namespace cuda
} // namespace graphics
} // namespace hala
