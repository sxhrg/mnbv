#pragma once

#include "rasterizer.hpp"
#include "raytracer.hpp"
#include "pbr.hpp"
#include "neural_rendering.hpp"
#include <vector>
#include <memory>
#include <string>

namespace hala {
namespace graphics {

// 3D网格
class Mesh {
public:
    Mesh() {}

    void addVertex(const Vertex& vertex) {
        vertices_.push_back(vertex);
    }

    void addTriangle(int i0, int i1, int i2) {
        indices_.push_back(i0);
        indices_.push_back(i1);
        indices_.push_back(i2);
    }

    void computeNormals() {
        // 重置法线
        for (auto& v : vertices_) {
            v.normal = Vec3(0, 0, 0);
        }

        // 计算面法线并累加到顶点
        for (size_t i = 0; i < indices_.size(); i += 3) {
            int i0 = indices_[i];
            int i1 = indices_[i + 1];
            int i2 = indices_[i + 2];

            Vec3 v0 = vertices_[i0].position;
            Vec3 v1 = vertices_[i1].position;
            Vec3 v2 = vertices_[i2].position;

            Vec3 normal = (v1 - v0).cross(v2 - v0);

            vertices_[i0].normal = vertices_[i0].normal + normal;
            vertices_[i1].normal = vertices_[i1].normal + normal;
            vertices_[i2].normal = vertices_[i2].normal + normal;
        }

        // 归一化
        for (auto& v : vertices_) {
            v.normal = v.normal.normalize();
        }
    }

    const std::vector<Vertex>& vertices() const { return vertices_; }
    const std::vector<int>& indices() const { return indices_; }

    std::vector<Vertex>& vertices() { return vertices_; }
    std::vector<int>& indices() { return indices_; }

private:
    std::vector<Vertex> vertices_;
    std::vector<int> indices_;
};

// 网格生成器
class MeshGenerator {
public:
    // 生成立方体
    static Mesh createCube(float size = 1.0f) {
        Mesh mesh;
        float half = size * 0.5f;

        // 顶点
        Vec3 positions[8] = {
            Vec3(-half, -half, -half), Vec3(half, -half, -half),
            Vec3(half, half, -half), Vec3(-half, half, -half),
            Vec3(-half, -half, half), Vec3(half, -half, half),
            Vec3(half, half, half), Vec3(-half, half, half)
        };

        // 6个面，每个面4个顶点
        int faces[6][4] = {
            {0, 1, 2, 3}, // 前
            {5, 4, 7, 6}, // 后
            {4, 0, 3, 7}, // 左
            {1, 5, 6, 2}, // 右
            {3, 2, 6, 7}, // 上
            {4, 5, 1, 0}  // 下
        };

        Vec3 normals[6] = {
            Vec3(0, 0, -1), Vec3(0, 0, 1),
            Vec3(-1, 0, 0), Vec3(1, 0, 0),
            Vec3(0, 1, 0), Vec3(0, -1, 0)
        };

        for (int f = 0; f < 6; f++) {
            int baseIdx = mesh.vertices().size();

            for (int v = 0; v < 4; v++) {
                Vertex vertex;
                vertex.position = positions[faces[f][v]];
                vertex.normal = normals[f];
                vertex.texcoord = Vec2(v % 2, v / 2);
                vertex.color = Color(1, 1, 1, 1);
                mesh.addVertex(vertex);
            }

            mesh.addTriangle(baseIdx, baseIdx + 1, baseIdx + 2);
            mesh.addTriangle(baseIdx, baseIdx + 2, baseIdx + 3);
        }

        return mesh;
    }

    // 生成球体
    static Mesh createSphere(float radius = 1.0f, int segments = 32, int rings = 16) {
        Mesh mesh;

        for (int ring = 0; ring <= rings; ring++) {
            float phi = M_PI * ring / rings;
            float y = radius * std::cos(phi);
            float ringRadius = radius * std::sin(phi);

            for (int seg = 0; seg <= segments; seg++) {
                float theta = 2.0f * M_PI * seg / segments;
                float x = ringRadius * std::cos(theta);
                float z = ringRadius * std::sin(theta);

                Vertex vertex;
                vertex.position = Vec3(x, y, z);
                vertex.normal = Vec3(x, y, z).normalize();
                vertex.texcoord = Vec2(static_cast<float>(seg) / segments,
                                      static_cast<float>(ring) / rings);
                vertex.color = Color(1, 1, 1, 1);
                mesh.addVertex(vertex);
            }
        }

        for (int ring = 0; ring < rings; ring++) {
            for (int seg = 0; seg < segments; seg++) {
                int current = ring * (segments + 1) + seg;
                int next = current + segments + 1;

                mesh.addTriangle(current, next, current + 1);
                mesh.addTriangle(current + 1, next, next + 1);
            }
        }

        return mesh;
    }

    // 生成平面
    static Mesh createPlane(float width = 1.0f, float height = 1.0f,
                           int segmentsX = 1, int segmentsY = 1) {
        Mesh mesh;

        float halfW = width * 0.5f;
        float halfH = height * 0.5f;

        for (int y = 0; y <= segmentsY; y++) {
            for (int x = 0; x <= segmentsX; x++) {
                float u = static_cast<float>(x) / segmentsX;
                float v = static_cast<float>(y) / segmentsY;

                Vertex vertex;
                vertex.position = Vec3(
                    -halfW + width * u,
                    0,
                    -halfH + height * v
                );
                vertex.normal = Vec3(0, 1, 0);
                vertex.texcoord = Vec2(u, v);
                vertex.color = Color(1, 1, 1, 1);
                mesh.addVertex(vertex);
            }
        }

        for (int y = 0; y < segmentsY; y++) {
            for (int x = 0; x < segmentsX; x++) {
                int i0 = y * (segmentsX + 1) + x;
                int i1 = i0 + 1;
                int i2 = i0 + segmentsX + 1;
                int i3 = i2 + 1;

                mesh.addTriangle(i0, i2, i1);
                mesh.addTriangle(i1, i2, i3);
            }
        }

        return mesh;
    }

    // 生成圆柱体
    static Mesh createCylinder(float radius = 1.0f, float height = 2.0f, int segments = 32) {
        Mesh mesh;
        float halfH = height * 0.5f;

        // 侧面
        for (int i = 0; i <= segments; i++) {
            float theta = 2.0f * M_PI * i / segments;
            float x = radius * std::cos(theta);
            float z = radius * std::sin(theta);

            Vertex topVertex;
            topVertex.position = Vec3(x, halfH, z);
            topVertex.normal = Vec3(x, 0, z).normalize();
            topVertex.texcoord = Vec2(static_cast<float>(i) / segments, 1);
            topVertex.color = Color(1, 1, 1, 1);
            mesh.addVertex(topVertex);

            Vertex bottomVertex;
            bottomVertex.position = Vec3(x, -halfH, z);
            bottomVertex.normal = Vec3(x, 0, z).normalize();
            bottomVertex.texcoord = Vec2(static_cast<float>(i) / segments, 0);
            bottomVertex.color = Color(1, 1, 1, 1);
            mesh.addVertex(bottomVertex);
        }

        for (int i = 0; i < segments; i++) {
            int i0 = i * 2;
            int i1 = i0 + 1;
            int i2 = i0 + 2;
            int i3 = i0 + 3;

            mesh.addTriangle(i0, i1, i2);
            mesh.addTriangle(i2, i1, i3);
        }

        return mesh;
    }
};

// 动画关键帧
struct Keyframe {
    float time;
    Vec3 position;
    Vec3 rotation;  // 欧拉角
    Vec3 scale;

    Keyframe() : time(0), position(0, 0, 0), rotation(0, 0, 0), scale(1, 1, 1) {}
};

// 动画轨道
class AnimationTrack {
public:
    void addKeyframe(const Keyframe& keyframe) {
        keyframes_.push_back(keyframe);
        std::sort(keyframes_.begin(), keyframes_.end(),
                 [](const Keyframe& a, const Keyframe& b) { return a.time < b.time; });
    }

    Keyframe interpolate(float time) const {
        if (keyframes_.empty()) return Keyframe();
        if (keyframes_.size() == 1) return keyframes_[0];

        if (time <= keyframes_.front().time) return keyframes_.front();
        if (time >= keyframes_.back().time) return keyframes_.back();

        for (size_t i = 0; i < keyframes_.size() - 1; i++) {
            if (time >= keyframes_[i].time && time <= keyframes_[i + 1].time) {
                float t = (time - keyframes_[i].time) /
                         (keyframes_[i + 1].time - keyframes_[i].time);

                Keyframe result;
                result.time = time;
                result.position = lerp(keyframes_[i].position, keyframes_[i + 1].position, t);
                result.rotation = lerp(keyframes_[i].rotation, keyframes_[i + 1].rotation, t);
                result.scale = lerp(keyframes_[i].scale, keyframes_[i + 1].scale, t);

                return result;
            }
        }

        return keyframes_.back();
    }

    const std::vector<Keyframe>& keyframes() const { return keyframes_; }

private:
    std::vector<Keyframe> keyframes_;

    Vec3 lerp(const Vec3& a, const Vec3& b, float t) const {
        return Vec3(
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t
        );
    }
};

// 骨骼动画
class Skeleton {
public:
    struct Bone {
        std::string name;
        int parentIndex;
        Mat4 offsetMatrix;
        Mat4 localTransform;
        Mat4 globalTransform;

        Bone() : name(""), parentIndex(-1) {}
    };

    void addBone(const Bone& bone) {
        bones_.push_back(bone);
    }

    void updateTransforms() {
        for (size_t i = 0; i < bones_.size(); i++) {
            if (bones_[i].parentIndex >= 0) {
                bones_[i].globalTransform =
                    bones_[bones_[i].parentIndex].globalTransform * bones_[i].localTransform;
            } else {
                bones_[i].globalTransform = bones_[i].localTransform;
            }
        }
    }

    const std::vector<Bone>& bones() const { return bones_; }
    std::vector<Bone>& bones() { return bones_; }

private:
    std::vector<Bone> bones_;
};

// VR渲染器
class VRRenderer {
public:
    enum Eye { LEFT, RIGHT };

    VRRenderer(int width, int height)
        : width_(width), height_(height),
          leftFrameBuffer_(width, height),
          rightFrameBuffer_(width, height),
          ipd_(0.064f) {}  // 瞳距64mm

    void render(const Scene& scene, const Vec3& position, const Vec3& forward, const Vec3& up) {
        Vec3 right = forward.cross(up).normalize();

        // 左眼位置
        Vec3 leftEyePos = position - right * (ipd_ * 0.5f);
        Camera leftCamera(leftEyePos, leftEyePos + forward, up, 90.0f, 1.0f);

        // 右眼位置
        Vec3 rightEyePos = position + right * (ipd_ * 0.5f);
        Camera rightCamera(rightEyePos, rightEyePos + forward, up, 90.0f, 1.0f);

        // 渲染两个视图
        renderEye(scene, leftCamera, leftFrameBuffer_);
        renderEye(scene, rightCamera, rightFrameBuffer_);
    }

    const FrameBuffer& getLeftFrameBuffer() const { return leftFrameBuffer_; }
    const FrameBuffer& getRightFrameBuffer() const { return rightFrameBuffer_; }

    void setIPD(float ipd) { ipd_ = ipd; }

private:
    int width_, height_;
    FrameBuffer leftFrameBuffer_;
    FrameBuffer rightFrameBuffer_;
    float ipd_;

    void renderEye(const Scene& scene, const Camera& camera, FrameBuffer& frameBuffer) {
        frameBuffer.clear(Color(0, 0, 0, 1));

        PathTracer tracer(width_, height_, 10, 5);
        tracer.render(scene, camera);

        // 复制结果
        const auto& tracerBuffer = tracer.getFrameBuffer();
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                frameBuffer.setPixel(x, y, tracerBuffer.getPixel(x, y),
                                    tracerBuffer.getDepth(x, y));
            }
        }
    }
};

// AR渲染器
class ARRenderer {
public:
    ARRenderer(int width, int height)
        : width_(width), height_(height),
          frameBuffer_(width, height),
          backgroundBuffer_(width, height) {}

    void setBackground(const FrameBuffer& background) {
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                backgroundBuffer_.setPixel(x, y, background.getPixel(x, y),
                                          background.getDepth(x, y));
            }
        }
    }

    void render(const Scene& scene, const Camera& camera) {
        frameBuffer_.clear(Color(0, 0, 0, 0));

        // 渲染虚拟对象
        PathTracer tracer(width_, height_, 10, 5);
        tracer.render(scene, camera);

        // 合成背景和虚拟对象
        const auto& tracerBuffer = tracer.getFrameBuffer();
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                Color virtualColor = tracerBuffer.getPixel(x, y);
                Color bgColor = backgroundBuffer_.getPixel(x, y);

                // Alpha混合
                float alpha = virtualColor.a;
                Color finalColor(
                    virtualColor.r * alpha + bgColor.r * (1 - alpha),
                    virtualColor.g * alpha + bgColor.g * (1 - alpha),
                    virtualColor.b * alpha + bgColor.b * (1 - alpha),
                    1.0f
                );

                frameBuffer_.setPixel(x, y, finalColor, tracerBuffer.getDepth(x, y));
            }
        }
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

private:
    int width_, height_;
    FrameBuffer frameBuffer_;
    FrameBuffer backgroundBuffer_;
};

// 数字孪生渲染器
class DigitalTwinRenderer {
public:
    struct TwinObject {
        Mesh mesh;
        Mat4 transform;
        PBRMaterial material;
        std::vector<float> sensorData;

        TwinObject() {}
    };

    DigitalTwinRenderer(int width, int height)
        : width_(width), height_(height),
          frameBuffer_(width, height) {}

    void addObject(const TwinObject& object) {
        objects_.push_back(object);
    }

    void updateSensorData(int objectIndex, const std::vector<float>& data) {
        if (objectIndex >= 0 && objectIndex < objects_.size()) {
            objects_[objectIndex].sensorData = data;
            updateVisualization(objectIndex);
        }
    }

    void render(const Camera& camera, const std::vector<Light>& lights) {
        frameBuffer_.clear(Color(0.1f, 0.1f, 0.15f, 1));

        TriangleRasterizer rasterizer(width_, height_);
        PBRShader shader;

        for (const auto& object : objects_) {
            renderObject(object, camera, lights, rasterizer, shader);
        }

        // 复制结果
        const auto& rasterBuffer = rasterizer.getFrameBuffer();
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                frameBuffer_.setPixel(x, y, rasterBuffer.getPixel(x, y),
                                     rasterBuffer.getDepth(x, y));
            }
        }
    }

    const FrameBuffer& getFrameBuffer() const { return frameBuffer_; }

private:
    int width_, height_;
    FrameBuffer frameBuffer_;
    std::vector<TwinObject> objects_;

    void updateVisualization(int objectIndex) {
        // 根据传感器数据更新可视化
        // 例如：温度数据映射到颜色
        if (!objects_[objectIndex].sensorData.empty()) {
            float value = objects_[objectIndex].sensorData[0];
            float normalized = std::clamp(value / 100.0f, 0.0f, 1.0f);

            // 热力图颜色映射
            objects_[objectIndex].material.albedo = Color(
                normalized,
                1.0f - normalized,
                0.0f,
                1.0f
            );
        }
    }

    void renderObject(const TwinObject& object, const Camera& camera,
                     const std::vector<Light>& lights,
                     TriangleRasterizer& rasterizer, PBRShader& shader) {
        // 简化的对象渲染
        const auto& vertices = object.mesh.vertices();
        const auto& indices = object.mesh.indices();

        for (size_t i = 0; i < indices.size(); i += 3) {
            Vertex v0 = vertices[indices[i]];
            Vertex v1 = vertices[indices[i + 1]];
            Vertex v2 = vertices[indices[i + 2]];

            // 应用变换
            v0.position = transformPoint(v0.position, object.transform);
            v1.position = transformPoint(v1.position, object.transform);
            v2.position = transformPoint(v2.position, object.transform);

            rasterizer.drawTriangle(v0, v1, v2);
        }
    }

    Vec3 transformPoint(const Vec3& point, const Mat4& matrix) const {
        Vec4 p = matrix * Vec4(point, 1.0f);
        return Vec3(p.x, p.y, p.z);
    }
};

} // namespace graphics
} // namespace hala
