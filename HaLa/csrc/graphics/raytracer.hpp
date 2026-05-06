#pragma once

#include "rasterizer.hpp"
#include <random>
#include <limits>
#include <cmath>

namespace hala {
namespace graphics {

// 射线结构
struct Ray {
    Vec3 origin;
    Vec3 direction;

    Ray(const Vec3& o, const Vec3& d) : origin(o), direction(d.normalize()) {}

    Vec3 at(float t) const {
        return origin + direction * t;
    }
};

// 相交记录
struct HitRecord {
    Vec3 point;
    Vec3 normal;
    float t;
    bool frontFace;
    Color color;
    Vec2 texcoord;

    void setFaceNormal(const Ray& ray, const Vec3& outwardNormal) {
        frontFace = ray.direction.dot(outwardNormal) < 0;
        normal = frontFace ? outwardNormal : outwardNormal * -1.0f;
    }
};

// 材质基类
class Material {
public:
    virtual ~Material() = default;
    virtual bool scatter(const Ray& rayIn, const HitRecord& rec,
                        Color& attenuation, Ray& scattered) const = 0;
    virtual Color emitted() const { return Color(0, 0, 0, 1); }
};

// 漫反射材质
class LambertianMaterial : public Material {
public:
    LambertianMaterial(const Color& albedo) : albedo_(albedo) {}

    bool scatter(const Ray& rayIn, const HitRecord& rec,
                Color& attenuation, Ray& scattered) const override {
        Vec3 scatterDir = rec.normal + randomUnitVector();
        if (scatterDir.length() < 1e-8f) {
            scatterDir = rec.normal;
        }
        scattered = Ray(rec.point, scatterDir);
        attenuation = albedo_;
        return true;
    }

private:
    Color albedo_;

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

// 金属材质
class MetalMaterial : public Material {
public:
    MetalMaterial(const Color& albedo, float roughness)
        : albedo_(albedo), roughness_(std::clamp(roughness, 0.0f, 1.0f)) {}

    bool scatter(const Ray& rayIn, const HitRecord& rec,
                Color& attenuation, Ray& scattered) const override {
        Vec3 reflected = reflect(rayIn.direction, rec.normal);
        scattered = Ray(rec.point, reflected + randomInUnitSphere() * roughness_);
        attenuation = albedo_;
        return scattered.direction.dot(rec.normal) > 0;
    }

private:
    Color albedo_;
    float roughness_;

    static Vec3 reflect(const Vec3& v, const Vec3& n) {
        return v - n * (2.0f * v.dot(n));
    }

    static Vec3 randomInUnitSphere() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<float> dis(-1.0f, 1.0f);

        Vec3 v;
        do {
            v = Vec3(dis(gen), dis(gen), dis(gen));
        } while (v.length() > 1.0f);
        return v;
    }
};

// 电介质材质（玻璃等）
class DielectricMaterial : public Material {
public:
    DielectricMaterial(float ior) : ior_(ior) {}

    bool scatter(const Ray& rayIn, const HitRecord& rec,
                Color& attenuation, Ray& scattered) const override {
        attenuation = Color(1, 1, 1, 1);
        float refractionRatio = rec.frontFace ? (1.0f / ior_) : ior_;

        Vec3 unitDirection = rayIn.direction.normalize();
        float cosTheta = std::min((unitDirection * -1.0f).dot(rec.normal), 1.0f);
        float sinTheta = std::sqrt(1.0f - cosTheta * cosTheta);

        bool cannotRefract = refractionRatio * sinTheta > 1.0f;
        Vec3 direction;

        if (cannotRefract || reflectance(cosTheta, refractionRatio) > randomFloat()) {
            direction = reflect(unitDirection, rec.normal);
        } else {
            direction = refract(unitDirection, rec.normal, refractionRatio);
        }

        scattered = Ray(rec.point, direction);
        return true;
    }

private:
    float ior_;

    static Vec3 reflect(const Vec3& v, const Vec3& n) {
        return v - n * (2.0f * v.dot(n));
    }

    static Vec3 refract(const Vec3& uv, const Vec3& n, float etaiOverEtat) {
        float cosTheta = std::min((uv * -1.0f).dot(n), 1.0f);
        Vec3 rOutPerp = (uv + n * cosTheta) * etaiOverEtat;
        Vec3 rOutParallel = n * (-std::sqrt(std::abs(1.0f - rOutPerp.dot(rOutPerp))));
        return rOutPerp + rOutParallel;
    }

    static float reflectance(float cosine, float refIdx) {
        // Schlick's approximation
        float r0 = (1 - refIdx) / (1 + refIdx);
        r0 = r0 * r0;
        return r0 + (1 - r0) * std::pow((1 - cosine), 5);
    }

    static float randomFloat() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<float> dis(0.0f, 1.0f);
        return dis(gen);
    }
};

// 发光材质
class EmissiveMaterial : public Material {
public:
    EmissiveMaterial(const Color& emission, float intensity)
        : emission_(emission), intensity_(intensity) {}

    bool scatter(const Ray& rayIn, const HitRecord& rec,
                Color& attenuation, Ray& scattered) const override {
        return false;
    }

    Color emitted() const override {
        return emission_ * intensity_;
    }

private:
    Color emission_;
    float intensity_;
};

// 可相交对象基类
class Hittable {
public:
    virtual ~Hittable() = default;
    virtual bool hit(const Ray& ray, float tMin, float tMax, HitRecord& rec) const = 0;
    virtual void setMaterial(std::shared_ptr<Material> material) { material_ = material; }

protected:
    std::shared_ptr<Material> material_;
};

// 球体
class Sphere : public Hittable {
public:
    Sphere(const Vec3& center, float radius, std::shared_ptr<Material> material)
        : center_(center), radius_(radius) {
        material_ = material;
    }

    bool hit(const Ray& ray, float tMin, float tMax, HitRecord& rec) const override {
        Vec3 oc = ray.origin - center_;
        float a = ray.direction.dot(ray.direction);
        float halfB = oc.dot(ray.direction);
        float c = oc.dot(oc) - radius_ * radius_;
        float discriminant = halfB * halfB - a * c;

        if (discriminant < 0) return false;

        float sqrtd = std::sqrt(discriminant);
        float root = (-halfB - sqrtd) / a;

        if (root < tMin || root > tMax) {
            root = (-halfB + sqrtd) / a;
            if (root < tMin || root > tMax) {
                return false;
            }
        }

        rec.t = root;
        rec.point = ray.at(rec.t);
        Vec3 outwardNormal = (rec.point - center_) * (1.0f / radius_);
        rec.setFaceNormal(ray, outwardNormal);

        // 计算纹理坐标
        float theta = std::acos(-outwardNormal.y);
        float phi = std::atan2(-outwardNormal.z, outwardNormal.x) + M_PI;
        rec.texcoord.x = phi / (2 * M_PI);
        rec.texcoord.y = theta / M_PI;

        return true;
    }

private:
    Vec3 center_;
    float radius_;
};

// 三角形
class Triangle : public Hittable {
public:
    Triangle(const Vec3& v0, const Vec3& v1, const Vec3& v2,
            std::shared_ptr<Material> material)
        : v0_(v0), v1_(v1), v2_(v2) {
        material_ = material;
        normal_ = (v1 - v0).cross(v2 - v0).normalize();
    }

    bool hit(const Ray& ray, float tMin, float tMax, HitRecord& rec) const override {
        Vec3 edge1 = v1_ - v0_;
        Vec3 edge2 = v2_ - v0_;
        Vec3 h = ray.direction.cross(edge2);
        float a = edge1.dot(h);

        if (std::abs(a) < 1e-8f) return false;

        float f = 1.0f / a;
        Vec3 s = ray.origin - v0_;
        float u = f * s.dot(h);

        if (u < 0.0f || u > 1.0f) return false;

        Vec3 q = s.cross(edge1);
        float v = f * ray.direction.dot(q);

        if (v < 0.0f || u + v > 1.0f) return false;

        float t = f * edge2.dot(q);

        if (t < tMin || t > tMax) return false;

        rec.t = t;
        rec.point = ray.at(t);
        rec.setFaceNormal(ray, normal_);
        rec.texcoord = Vec2(u, v);

        return true;
    }

private:
    Vec3 v0_, v1_, v2_;
    Vec3 normal_;
};

// 场景
class Scene {
public:
    void add(std::shared_ptr<Hittable> object) {
        objects_.push_back(object);
    }

    bool hit(const Ray& ray, float tMin, float tMax, HitRecord& rec) const {
        HitRecord tempRec;
        bool hitAnything = false;
        float closest = tMax;

        for (const auto& object : objects_) {
            if (object->hit(ray, tMin, closest, tempRec)) {
                hitAnything = true;
                closest = tempRec.t;
                rec = tempRec;
            }
        }

        return hitAnything;
    }

    void clear() {
        objects_.clear();
    }

private:
    std::vector<std::shared_ptr<Hittable>> objects_;
};

// 相机
class Camera {
public:
    Camera(const Vec3& lookFrom, const Vec3& lookAt, const Vec3& vup,
          float vfov, float aspectRatio, float aperture = 0.0f, float focusDist = 1.0f) {
        float theta = vfov * M_PI / 180.0f;
        float h = std::tan(theta / 2.0f);
        float viewportHeight = 2.0f * h;
        float viewportWidth = aspectRatio * viewportHeight;

        w_ = (lookFrom - lookAt).normalize();
        u_ = vup.cross(w_).normalize();
        v_ = w_.cross(u_);

        origin_ = lookFrom;
        horizontal_ = u_ * (viewportWidth * focusDist);
        vertical_ = v_ * (viewportHeight * focusDist);
        lowerLeftCorner_ = origin_ - horizontal_ * 0.5f - vertical_ * 0.5f - w_ * focusDist;

        lensRadius_ = aperture / 2.0f;
    }

    Ray getRay(float s, float t) const {
        Vec3 rd = randomInUnitDisk() * lensRadius_;
        Vec3 offset = u_ * rd.x + v_ * rd.y;

        return Ray(origin_ + offset,
                  lowerLeftCorner_ + horizontal_ * s + vertical_ * t - origin_ - offset);
    }

private:
    Vec3 origin_;
    Vec3 lowerLeftCorner_;
    Vec3 horizontal_;
    Vec3 vertical_;
    Vec3 u_, v_, w_;
    float lensRadius_;

    static Vec3 randomInUnitDisk() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<float> dis(-1.0f, 1.0f);

        Vec3 p;
        do {
            p = Vec3(dis(gen), dis(gen), 0);
        } while (p.dot(p) >= 1.0f);
        return p;
    }
};

// 路径追踪渲染器
class PathTracer {
public:
    PathTracer(int width, int height, int samplesPerPixel = 100, int maxDepth = 50)
        : width_(width), height_(height),
          samplesPerPixel_(samplesPerPixel), maxDepth_(maxDepth),
          frameBuffer_(width, height) {}

    void render(const Scene& scene, const Camera& camera) {
        frameBuffer_.clear(Color(0, 0, 0, 1));

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<float> dis(0.0f, 1.0f);

        for (int j = 0; j < height_; j++) {
            for (int i = 0; i < width_; i++) {
                Color pixelColor(0, 0, 0, 1);

                for (int s = 0; s < samplesPerPixel_; s++) {
                    float u = (i + dis(gen)) / (width_ - 1);
                    float v = (j + dis(gen)) / (height_ - 1);

                    Ray ray = camera.getRay(u, v);
                    pixelColor = pixelColor + rayColor(ray, scene, maxDepth_);
                }

                pixelColor = pixelColor * (1.0f / samplesPerPixel_);

                // Gamma校正
                pixelColor.r = std::sqrt(pixelColor.r);
                pixelColor.g = std::sqrt(pixelColor.g);
                pixelColor.b = std::sqrt(pixelColor.b);

                frameBuffer_.setPixel(i, j, pixelColor, 0.0f);
            }
        }
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

    void setSamplesPerPixel(int samples) { samplesPerPixel_ = samples; }
    void setMaxDepth(int depth) { maxDepth_ = depth; }

private:
    int width_, height_;
    int samplesPerPixel_;
    int maxDepth_;
    FrameBuffer frameBuffer_;

    Color rayColor(const Ray& ray, const Scene& scene, int depth) const {
        if (depth <= 0) {
            return Color(0, 0, 0, 1);
        }

        HitRecord rec;
        if (scene.hit(ray, 0.001f, std::numeric_limits<float>::infinity(), rec)) {
            Ray scattered;
            Color attenuation;

            // 检查发光材质
            // 这里简化处理，实际需要通过HitRecord传递材质信息

            Color emitted(0, 0, 0, 1);

            // 简化的散射
            Vec3 target = rec.point + rec.normal + randomUnitVector();
            Ray newRay(rec.point, target - rec.point);

            Color scattered_color = rayColor(newRay, scene, depth - 1);
            return Color(
                emitted.r + 0.5f * scattered_color.r,
                emitted.g + 0.5f * scattered_color.g,
                emitted.b + 0.5f * scattered_color.b,
                1.0f
            );
        }

        // 天空背景
        Vec3 unitDirection = ray.direction.normalize();
        float t = 0.5f * (unitDirection.y + 1.0f);
        Color white(1, 1, 1, 1);
        Color blue(0.5f, 0.7f, 1.0f, 1);
        return white * (1.0f - t) + blue * t;
    }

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

// 光子映射
class PhotonMap {
public:
    struct Photon {
        Vec3 position;
        Vec3 direction;
        Color power;
    };

    void addPhoton(const Vec3& position, const Vec3& direction, const Color& power) {
        photons_.push_back({position, direction, power});
    }

    Color estimateRadiance(const Vec3& position, const Vec3& normal, float radius) const {
        Color radiance(0, 0, 0, 1);
        int count = 0;

        for (const auto& photon : photons_) {
            Vec3 diff = photon.position - position;
            float distSq = diff.dot(diff);

            if (distSq < radius * radius) {
                float weight = std::max(0.0f, photon.direction.dot(normal));
                radiance = radiance + photon.power * weight;
                count++;
            }
        }

        if (count > 0) {
            float area = M_PI * radius * radius;
            radiance = radiance * (1.0f / (area * count));
        }

        return radiance;
    }

    void clear() {
        photons_.clear();
    }

    size_t size() const { return photons_.size(); }

private:
    std::vector<Photon> photons_;
};

// 双向路径追踪
class BidirectionalPathTracer {
public:
    BidirectionalPathTracer(int width, int height, int samplesPerPixel = 100)
        : width_(width), height_(height),
          samplesPerPixel_(samplesPerPixel),
          frameBuffer_(width, height) {}

    void render(const Scene& scene, const Camera& camera) {
        frameBuffer_.clear(Color(0, 0, 0, 1));

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<float> dis(0.0f, 1.0f);

        for (int j = 0; j < height_; j++) {
            for (int i = 0; i < width_; i++) {
                Color pixelColor(0, 0, 0, 1);

                for (int s = 0; s < samplesPerPixel_; s++) {
                    float u = (i + dis(gen)) / (width_ - 1);
                    float v = (j + dis(gen)) / (height_ - 1);

                    Ray cameraRay = camera.getRay(u, v);

                    // 简化的双向路径追踪
                    // 实际实现需要从光源和相机同时追踪路径
                    Color contribution = tracePath(cameraRay, scene);
                    pixelColor = pixelColor + contribution;
                }

                pixelColor = pixelColor * (1.0f / samplesPerPixel_);

                // Gamma校正
                pixelColor.r = std::sqrt(pixelColor.r);
                pixelColor.g = std::sqrt(pixelColor.g);
                pixelColor.b = std::sqrt(pixelColor.b);

                frameBuffer_.setPixel(i, j, pixelColor, 0.0f);
            }
        }
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

private:
    int width_, height_;
    int samplesPerPixel_;
    FrameBuffer frameBuffer_;

    Color tracePath(const Ray& ray, const Scene& scene) const {
        HitRecord rec;
        if (scene.hit(ray, 0.001f, std::numeric_limits<float>::infinity(), rec)) {
            return Color(0.5f, 0.5f, 0.5f, 1);
        }

        Vec3 unitDirection = ray.direction.normalize();
        float t = 0.5f * (unitDirection.y + 1.0f);
        Color white(1, 1, 1, 1);
        Color blue(0.5f, 0.7f, 1.0f, 1);
        return white * (1.0f - t) + blue * t;
    }
};

} // namespace graphics
} // namespace hala
