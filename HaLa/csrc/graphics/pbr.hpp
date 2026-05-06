#pragma once

#include "rasterizer.hpp"
#include "raytracer.hpp"
#include <cmath>
#include <algorithm>

namespace hala {
namespace graphics {

// PBR材质参数
struct PBRMaterial {
    Color albedo;
    float metallic;
    float roughness;
    float ao;  // Ambient Occlusion
    Vec3 emission;
    float emissionStrength;

    PBRMaterial()
        : albedo(1, 1, 1, 1), metallic(0.0f), roughness(0.5f),
          ao(1.0f), emission(0, 0, 0), emissionStrength(0.0f) {}
};

// PBR着色器
class PBRShader {
public:
    PBRShader() : PI_(3.14159265359f) {}

    Color shade(const Vec3& position, const Vec3& normal, const Vec3& viewDir,
                const std::vector<Light>& lights, const PBRMaterial& material) const {
        Vec3 N = normal.normalize();
        Vec3 V = viewDir.normalize();

        Color Lo(0, 0, 0, 1);

        for (const auto& light : lights) {
            Vec3 L;
            float attenuation = 1.0f;

            if (light.type == Light::DIRECTIONAL) {
                L = (light.direction * -1.0f).normalize();
            } else {
                Vec3 toLight = light.position - position;
                float distance = toLight.length();
                L = toLight.normalize();
                attenuation = 1.0f / (distance * distance);
            }

            Vec3 H = (V + L).normalize();

            // Cook-Torrance BRDF
            float NDF = distributionGGX(N, H, material.roughness);
            float G = geometrySmith(N, V, L, material.roughness);
            Vec3 F = fresnelSchlick(std::max(H.dot(V), 0.0f), material.albedo, material.metallic);

            Vec3 numerator = Vec3(NDF * G * F.x, NDF * G * F.y, NDF * G * F.z);
            float denominator = 4.0f * std::max(N.dot(V), 0.0f) * std::max(N.dot(L), 0.0f) + 0.0001f;
            Vec3 specular = numerator * (1.0f / denominator);

            // kS是镜面反射比例，kD是漫反射比例
            Vec3 kS = F;
            Vec3 kD = Vec3(1.0f - kS.x, 1.0f - kS.y, 1.0f - kS.z);
            kD = kD * (1.0f - material.metallic);

            float NdotL = std::max(N.dot(L), 0.0f);

            Color radiance = light.color * (light.intensity * attenuation);

            Lo.r += (kD.x * material.albedo.r / PI_ + specular.x) * radiance.r * NdotL;
            Lo.g += (kD.y * material.albedo.g / PI_ + specular.y) * radiance.g * NdotL;
            Lo.b += (kD.z * material.albedo.b / PI_ + specular.z) * radiance.b * NdotL;
        }

        // Ambient lighting
        Color ambient = Color(0.03f, 0.03f, 0.03f, 1) * material.albedo * material.ao;
        Color finalColor = ambient + Lo;

        // 添加自发光
        if (material.emissionStrength > 0.0f) {
            finalColor.r += material.emission.x * material.emissionStrength;
            finalColor.g += material.emission.y * material.emissionStrength;
            finalColor.b += material.emission.z * material.emissionStrength;
        }

        return finalColor;
    }

private:
    const float PI_;

    // Trowbridge-Reitz GGX法线分布函数
    float distributionGGX(const Vec3& N, const Vec3& H, float roughness) const {
        float a = roughness * roughness;
        float a2 = a * a;
        float NdotH = std::max(N.dot(H), 0.0f);
        float NdotH2 = NdotH * NdotH;

        float nom = a2;
        float denom = (NdotH2 * (a2 - 1.0f) + 1.0f);
        denom = PI_ * denom * denom;

        return nom / denom;
    }

    // Smith's Schlick-GGX几何遮蔽函数
    float geometrySchlickGGX(float NdotV, float roughness) const {
        float r = (roughness + 1.0f);
        float k = (r * r) / 8.0f;

        float nom = NdotV;
        float denom = NdotV * (1.0f - k) + k;

        return nom / denom;
    }

    float geometrySmith(const Vec3& N, const Vec3& V, const Vec3& L, float roughness) const {
        float NdotV = std::max(N.dot(V), 0.0f);
        float NdotL = std::max(N.dot(L), 0.0f);
        float ggx2 = geometrySchlickGGX(NdotV, roughness);
        float ggx1 = geometrySchlickGGX(NdotL, roughness);

        return ggx1 * ggx2;
    }

    // Fresnel-Schlick近似
    Vec3 fresnelSchlick(float cosTheta, const Color& albedo, float metallic) const {
        Vec3 F0(0.04f, 0.04f, 0.04f);
        F0.x = F0.x * (1.0f - metallic) + albedo.r * metallic;
        F0.y = F0.y * (1.0f - metallic) + albedo.g * metallic;
        F0.z = F0.z * (1.0f - metallic) + albedo.b * metallic;

        float factor = std::pow(1.0f - cosTheta, 5.0f);
        return Vec3(
            F0.x + (1.0f - F0.x) * factor,
            F0.y + (1.0f - F0.y) * factor,
            F0.z + (1.0f - F0.z) * factor
        );
    }
};

// 环境贴图（用于IBL）
class EnvironmentMap {
public:
    EnvironmentMap(int width, int height)
        : width_(width), height_(height) {
        data_.resize(width * height);
    }

    void setPixel(int x, int y, const Color& color) {
        if (x >= 0 && x < width_ && y >= 0 && y < height_) {
            data_[y * width_ + x] = color;
        }
    }

    Color sample(const Vec3& direction) const {
        // 将方向转换为球面坐标
        float theta = std::acos(std::clamp(direction.y, -1.0f, 1.0f));
        float phi = std::atan2(direction.z, direction.x);

        float u = phi / (2.0f * M_PI) + 0.5f;
        float v = theta / M_PI;

        int x = static_cast<int>(u * (width_ - 1));
        int y = static_cast<int>(v * (height_ - 1));

        x = std::clamp(x, 0, width_ - 1);
        y = std::clamp(y, 0, height_ - 1);

        return data_[y * width_ + x];
    }

    void generateIrradianceMap(EnvironmentMap& irradianceMap) const {
        const int sampleCount = 1024;

        for (int y = 0; y < irradianceMap.height_; y++) {
            for (int x = 0; x < irradianceMap.width_; x++) {
                float u = static_cast<float>(x) / (irradianceMap.width_ - 1);
                float v = static_cast<float>(y) / (irradianceMap.height_ - 1);

                float phi = u * 2.0f * M_PI;
                float theta = v * M_PI;

                Vec3 normal(
                    std::sin(theta) * std::cos(phi),
                    std::cos(theta),
                    std::sin(theta) * std::sin(phi)
                );

                Color irradiance(0, 0, 0, 1);
                int validSamples = 0;

                // 对半球进行采样
                for (int i = 0; i < sampleCount; i++) {
                    float samplePhi = ((float)rand() / RAND_MAX) * 2.0f * M_PI;
                    float sampleTheta = ((float)rand() / RAND_MAX) * M_PI * 0.5f;

                    Vec3 sampleDir(
                        std::sin(sampleTheta) * std::cos(samplePhi),
                        std::cos(sampleTheta),
                        std::sin(sampleTheta) * std::sin(samplePhi)
                    );

                    // 转换到世界空间
                    Vec3 up = std::abs(normal.y) < 0.999f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
                    Vec3 tangent = up.cross(normal).normalize();
                    Vec3 bitangent = normal.cross(tangent);

                    Vec3 worldSampleDir(
                        tangent.x * sampleDir.x + bitangent.x * sampleDir.y + normal.x * sampleDir.z,
                        tangent.y * sampleDir.x + bitangent.y * sampleDir.y + normal.y * sampleDir.z,
                        tangent.z * sampleDir.x + bitangent.z * sampleDir.y + normal.z * sampleDir.z
                    );

                    Color sampleColor = sample(worldSampleDir);
                    float NdotL = std::max(normal.dot(worldSampleDir), 0.0f);

                    irradiance = irradiance + sampleColor * NdotL;
                    validSamples++;
                }

                if (validSamples > 0) {
                    irradiance = irradiance * (M_PI / validSamples);
                }

                irradianceMap.setPixel(x, y, irradiance);
            }
        }
    }

private:
    int width_, height_;
    std::vector<Color> data_;
};

// IBL（基于图像的光照）
class IBLRenderer {
public:
    IBLRenderer(std::shared_ptr<EnvironmentMap> envMap)
        : envMap_(envMap) {
        // 生成辐照度图
        irradianceMap_ = std::make_shared<EnvironmentMap>(64, 32);
        envMap_->generateIrradianceMap(*irradianceMap_);
    }

    Color computeIBL(const Vec3& normal, const Vec3& viewDir,
                     const PBRMaterial& material) const {
        Vec3 N = normal.normalize();
        Vec3 V = viewDir.normalize();

        // 漫反射IBL
        Color irradiance = irradianceMap_->sample(N);
        Color diffuse = irradiance * material.albedo;

        // 镜面反射IBL（简化版）
        Vec3 R = reflect(V * -1.0f, N);
        Color prefilteredColor = envMap_->sample(R);

        Vec3 F = fresnelSchlickRoughness(std::max(N.dot(V), 0.0f),
                                         material.albedo, material.metallic,
                                         material.roughness);

        Color specular = prefilteredColor * Color(F.x, F.y, F.z, 1);

        Vec3 kD = Vec3(1.0f - F.x, 1.0f - F.y, 1.0f - F.z);
        kD = kD * (1.0f - material.metallic);

        Color ambient = Color(kD.x * diffuse.r, kD.y * diffuse.g, kD.z * diffuse.b, 1) + specular;
        return ambient * material.ao;
    }

private:
    std::shared_ptr<EnvironmentMap> envMap_;
    std::shared_ptr<EnvironmentMap> irradianceMap_;

    Vec3 reflect(const Vec3& I, const Vec3& N) const {
        return I - N * (2.0f * I.dot(N));
    }

    Vec3 fresnelSchlickRoughness(float cosTheta, const Color& albedo,
                                 float metallic, float roughness) const {
        Vec3 F0(0.04f, 0.04f, 0.04f);
        F0.x = F0.x * (1.0f - metallic) + albedo.r * metallic;
        F0.y = F0.y * (1.0f - metallic) + albedo.g * metallic;
        F0.z = F0.z * (1.0f - metallic) + albedo.b * metallic;

        float factor = std::pow(1.0f - cosTheta, 5.0f);
        return Vec3(
            F0.x + (std::max(Vec3(1.0f - roughness, 1.0f - roughness, 1.0f - roughness).x, F0.x) - F0.x) * factor,
            F0.y + (std::max(Vec3(1.0f - roughness, 1.0f - roughness, 1.0f - roughness).y, F0.y) - F0.y) * factor,
            F0.z + (std::max(Vec3(1.0f - roughness, 1.0f - roughness, 1.0f - roughness).z, F0.z) - F0.z) * factor
        );
    }
};

// 体积渲染
class VolumeRenderer {
public:
    struct VolumeData {
        int width, height, depth;
        std::vector<float> density;
        std::vector<Color> color;

        VolumeData(int w, int h, int d)
            : width(w), height(h), depth(d) {
            density.resize(w * h * d, 0.0f);
            color.resize(w * h * d, Color(1, 1, 1, 1));
        }

        float getDensity(int x, int y, int z) const {
            if (x >= 0 && x < width && y >= 0 && y < height && z >= 0 && z < depth) {
                return density[z * width * height + y * width + x];
            }
            return 0.0f;
        }

        Color getColor(int x, int y, int z) const {
            if (x >= 0 && x < width && y >= 0 && y < height && z >= 0 && z < depth) {
                return color[z * width * height + y * width + x];
            }
            return Color(0, 0, 0, 0);
        }
    };

    VolumeRenderer() : stepSize_(0.1f), densityScale_(1.0f) {}

    Color rayMarch(const Ray& ray, const VolumeData& volume,
                   float tMin, float tMax) const {
        Color accumulated(0, 0, 0, 0);
        float transmittance = 1.0f;

        for (float t = tMin; t < tMax; t += stepSize_) {
            Vec3 pos = ray.at(t);

            // 转换到体积空间
            int x = static_cast<int>(pos.x);
            int y = static_cast<int>(pos.y);
            int z = static_cast<int>(pos.z);

            float density = volume.getDensity(x, y, z) * densityScale_;
            Color color = volume.getColor(x, y, z);

            // Beer-Lambert定律
            float absorption = std::exp(-density * stepSize_);
            float contribution = transmittance * (1.0f - absorption);

            accumulated.r += color.r * contribution;
            accumulated.g += color.g * contribution;
            accumulated.b += color.b * contribution;
            accumulated.a += contribution;

            transmittance *= absorption;

            if (transmittance < 0.01f) break;
        }

        return accumulated;
    }

    void setStepSize(float size) { stepSize_ = size; }
    void setDensityScale(float scale) { densityScale_ = scale; }

private:
    float stepSize_;
    float densityScale_;
};

// 次表面散射（SSS）
class SubsurfaceScattering {
public:
    SubsurfaceScattering() : scatterDistance_(1.0f), scatterColor_(1, 0.8f, 0.6f, 1) {}

    Color compute(const Vec3& position, const Vec3& normal,
                  const std::vector<Light>& lights,
                  const FrameBuffer& depthBuffer) const {
        Color scattered(0, 0, 0, 1);

        for (const auto& light : lights) {
            Vec3 lightDir;
            if (light.type == Light::DIRECTIONAL) {
                lightDir = (light.direction * -1.0f).normalize();
            } else {
                lightDir = (light.position - position).normalize();
            }

            // 简化的次表面散射近似
            float NdotL = normal.dot(lightDir);
            float wrap = std::max(0.0f, (NdotL + scatterDistance_) / (1.0f + scatterDistance_));

            Color contribution = light.color * (light.intensity * wrap);
            scattered.r += contribution.r * scatterColor_.r;
            scattered.g += contribution.g * scatterColor_.g;
            scattered.b += contribution.b * scatterColor_.b;
        }

        return scattered;
    }

    void setScatterDistance(float distance) { scatterDistance_ = distance; }
    void setScatterColor(const Color& color) { scatterColor_ = color; }

private:
    float scatterDistance_;
    Color scatterColor_;
};

// 全局光照（简化版）
class GlobalIllumination {
public:
    GlobalIllumination(int bounces = 3) : maxBounces_(bounces) {}

    Color compute(const Ray& ray, const Scene& scene, int depth = 0) const {
        if (depth >= maxBounces_) {
            return Color(0, 0, 0, 1);
        }

        HitRecord rec;
        if (scene.hit(ray, 0.001f, std::numeric_limits<float>::infinity(), rec)) {
            // 直接光照
            Color direct(0.5f, 0.5f, 0.5f, 1);

            // 间接光照（简化）
            Vec3 randomDir = rec.normal + randomUnitVector();
            Ray bounceRay(rec.point, randomDir);
            Color indirect = compute(bounceRay, scene, depth + 1) * 0.5f;

            return direct + indirect;
        }

        // 天空颜色
        Vec3 unitDirection = ray.direction.normalize();
        float t = 0.5f * (unitDirection.y + 1.0f);
        return Color(1, 1, 1, 1) * (1.0f - t) + Color(0.5f, 0.7f, 1.0f, 1) * t;
    }

    void setMaxBounces(int bounces) { maxBounces_ = bounces; }

private:
    int maxBounces_;

    static Vec3 randomUnitVector() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<float> dis(-1.0f, 1.0f);

        Vec3 v;
        do {
            v = Vec3(dis(gen), dis(gen), dis(gen));
        } while (v.length() > 1.0f);
        return v.normalize();
    }
};

} // namespace graphics
} // namespace hala
