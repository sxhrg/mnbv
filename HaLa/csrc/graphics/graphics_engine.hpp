#pragma once

#include "rasterizer.hpp"
#include "raytracer.hpp"
#include "pbr.hpp"
#include "neural_rendering.hpp"
#include "applications.hpp"

#ifdef __CUDACC__
#include "gpu_acceleration.cuh"
#endif

namespace hala {
namespace graphics {

// 统一的图形渲染引擎
class GraphicsEngine {
public:
    enum RenderMode {
        RASTERIZATION,
        PATH_TRACING,
        BIDIRECTIONAL_PATH_TRACING,
        PHOTON_MAPPING,
        NEURAL_RENDERING
    };

    GraphicsEngine(int width, int height)
        : width_(width), height_(height),
          renderMode_(RASTERIZATION),
          useGPU_(false) {
        rasterizer_ = std::make_shared<TriangleRasterizer>(width, height);
        pathTracer_ = std::make_shared<PathTracer>(width, height);
        pbrShader_ = std::make_shared<PBRShader>();
    }

    void setRenderMode(RenderMode mode) {
        renderMode_ = mode;
    }

    void enableGPU(bool enable) {
        useGPU_ = enable;
#ifdef __CUDACC__
        if (enable) {
            cudaRasterizer_ = std::make_shared<cuda::CUDARasterizer>(width_, height_);
            cudaPathTracer_ = std::make_shared<cuda::CUDAPathTracer>(width_, height_);
        }
#endif
    }

    void addMesh(const Mesh& mesh, const Mat4& transform = Mat4()) {
        meshes_.push_back({mesh, transform});
    }

    void addLight(const Light& light) {
        lights_.push_back(light);
    }

    void setCamera(const Camera& camera) {
        camera_ = std::make_shared<Camera>(camera);
    }

    void render() {
        switch (renderMode_) {
            case RASTERIZATION:
                renderRasterization();
                break;
            case PATH_TRACING:
                renderPathTracing();
                break;
            case BIDIRECTIONAL_PATH_TRACING:
                renderBidirectionalPathTracing();
                break;
            case PHOTON_MAPPING:
                renderPhotonMapping();
                break;
            case NEURAL_RENDERING:
                renderNeuralRendering();
                break;
        }
    }

    const FrameBuffer& getFrameBuffer() const {
        return rasterizer_->getFrameBuffer();
    }

    void clear(const Color& color = Color(0, 0, 0, 1)) {
        rasterizer_->clear(color);
    }

    // 设置PBR材质
    void setPBRMaterial(const PBRMaterial& material) {
        currentMaterial_ = material;
    }

    // 设置环境贴图
    void setEnvironmentMap(std::shared_ptr<EnvironmentMap> envMap) {
        envMap_ = envMap;
        iblRenderer_ = std::make_shared<IBLRenderer>(envMap);
    }

    // 启用抗锯齿
    void enableMSAA(bool enable, int samples = 4) {
        rasterizer_->enableMSAA(enable, samples);
    }

    // 应用后处理
    void applyFXAA() {
        FXAAFilter::apply(rasterizer_->getFrameBuffer());
    }

private:
    int width_, height_;
    RenderMode renderMode_;
    bool useGPU_;

    std::shared_ptr<TriangleRasterizer> rasterizer_;
    std::shared_ptr<PathTracer> pathTracer_;
    std::shared_ptr<PBRShader> pbrShader_;
    std::shared_ptr<Camera> camera_;
    std::shared_ptr<EnvironmentMap> envMap_;
    std::shared_ptr<IBLRenderer> iblRenderer_;

    std::vector<std::pair<Mesh, Mat4>> meshes_;
    std::vector<Light> lights_;
    PBRMaterial currentMaterial_;

#ifdef __CUDACC__
    std::shared_ptr<cuda::CUDARasterizer> cudaRasterizer_;
    std::shared_ptr<cuda::CUDAPathTracer> cudaPathTracer_;
#endif

    void renderRasterization() {
        rasterizer_->clear(Color(0.1f, 0.1f, 0.15f, 1));

        for (const auto& meshPair : meshes_) {
            const Mesh& mesh = meshPair.first;
            const Mat4& transform = meshPair.second;

            const auto& vertices = mesh.vertices();
            const auto& indices = mesh.indices();

            for (size_t i = 0; i < indices.size(); i += 3) {
                Vertex v0 = vertices[indices[i]];
                Vertex v1 = vertices[indices[i + 1]];
                Vertex v2 = vertices[indices[i + 2]];

                // 应用变换
                v0.position = transformPoint(v0.position, transform);
                v1.position = transformPoint(v1.position, transform);
                v2.position = transformPoint(v2.position, transform);

                // 应用光照
                if (!lights_.empty()) {
                    PhongShader shader;
                    Vec3 viewDir(0, 0, 1);

                    v0.color = shader.shade(v0.position, v0.normal, viewDir,
                                           lights_[0], v0.color);
                    v1.color = shader.shade(v1.position, v1.normal, viewDir,
                                           lights_[0], v1.color);
                    v2.color = shader.shade(v2.position, v2.normal, viewDir,
                                           lights_[0], v2.color);
                }

                rasterizer_->drawTriangle(v0, v1, v2);
            }
        }
    }

    void renderPathTracing() {
        if (!camera_) return;

        Scene scene;

        // 将网格转换为场景对象
        for (const auto& meshPair : meshes_) {
            const Mesh& mesh = meshPair.first;
            const auto& vertices = mesh.vertices();
            const auto& indices = mesh.indices();

            for (size_t i = 0; i < indices.size(); i += 3) {
                Vec3 v0 = vertices[indices[i]].position;
                Vec3 v1 = vertices[indices[i + 1]].position;
                Vec3 v2 = vertices[indices[i + 2]].position;

                auto material = std::make_shared<LambertianMaterial>(
                    vertices[indices[i]].color
                );

                auto triangle = std::make_shared<Triangle>(v0, v1, v2, material);
                scene.add(triangle);
            }
        }

        pathTracer_->render(scene, *camera_);

        // 复制结果
        const auto& tracerBuffer = pathTracer_->getFrameBuffer();
        auto& rasterBuffer = rasterizer_->getFrameBuffer();

        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                const_cast<FrameBuffer&>(rasterBuffer).setPixel(
                    x, y, tracerBuffer.getPixel(x, y), tracerBuffer.getDepth(x, y)
                );
            }
        }
    }

    void renderBidirectionalPathTracing() {
        if (!camera_) return;

        Scene scene;

        for (const auto& meshPair : meshes_) {
            const Mesh& mesh = meshPair.first;
            const auto& vertices = mesh.vertices();
            const auto& indices = mesh.indices();

            for (size_t i = 0; i < indices.size(); i += 3) {
                Vec3 v0 = vertices[indices[i]].position;
                Vec3 v1 = vertices[indices[i + 1]].position;
                Vec3 v2 = vertices[indices[i + 2]].position;

                auto material = std::make_shared<LambertianMaterial>(
                    vertices[indices[i]].color
                );

                auto triangle = std::make_shared<Triangle>(v0, v1, v2, material);
                scene.add(triangle);
            }
        }

        BidirectionalPathTracer bdpt(width_, height_, 50);
        bdpt.render(scene, *camera_);

        const auto& bdptBuffer = bdpt.getFrameBuffer();
        auto& rasterBuffer = rasterizer_->getFrameBuffer();

        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                const_cast<FrameBuffer&>(rasterBuffer).setPixel(
                    x, y, bdptBuffer.getPixel(x, y), bdptBuffer.getDepth(x, y)
                );
            }
        }
    }

    void renderPhotonMapping() {
        // 简化的光子映射实现
        renderPathTracing();
    }

    void renderNeuralRendering() {
        if (!camera_) return;

        auto nerfNetwork = std::make_shared<NeRFNetwork>();
        NeRFRenderer nerfRenderer(width_, height_, nerfNetwork);

        nerfRenderer.render(*camera_);

        const auto& nerfBuffer = nerfRenderer.getFrameBuffer();
        auto& rasterBuffer = rasterizer_->getFrameBuffer();

        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                const_cast<FrameBuffer&>(rasterBuffer).setPixel(
                    x, y, nerfBuffer.getPixel(x, y), nerfBuffer.getDepth(x, y)
                );
            }
        }
    }

    Vec3 transformPoint(const Vec3& point, const Mat4& matrix) const {
        Vec4 p = matrix * Vec4(point, 1.0f);
        if (p.w != 0.0f) {
            return Vec3(p.x / p.w, p.y / p.w, p.z / p.w);
        }
        return Vec3(p.x, p.y, p.z);
    }
};

// 渲染管线
class RenderPipeline {
public:
    RenderPipeline(int width, int height)
        : engine_(width, height) {}

    void setup() {
        // 设置默认相机
        Camera camera(
            Vec3(0, 5, 10),
            Vec3(0, 0, 0),
            Vec3(0, 1, 0),
            45.0f,
            static_cast<float>(engine_.getFrameBuffer().width()) /
            engine_.getFrameBuffer().height()
        );
        engine_.setCamera(camera);

        // 添加默认光源
        Light light;
        light.type = Light::DIRECTIONAL;
        light.direction = Vec3(-0.5f, -1.0f, -0.3f);
        light.color = Color(1, 1, 1, 1);
        light.intensity = 1.0f;
        engine_.addLight(light);
    }

    void addMesh(const Mesh& mesh, const Mat4& transform = Mat4()) {
        engine_.addMesh(mesh, transform);
    }

    void setRenderMode(GraphicsEngine::RenderMode mode) {
        engine_.setRenderMode(mode);
    }

    void enableGPU(bool enable) {
        engine_.enableGPU(enable);
    }

    void enableMSAA(bool enable, int samples = 4) {
        engine_.enableMSAA(enable, samples);
    }

    void render() {
        engine_.clear();
        engine_.render();
    }

    void applyPostProcessing() {
        engine_.applyFXAA();
    }

    const FrameBuffer& getOutput() const {
        return engine_.getFrameBuffer();
    }

private:
    GraphicsEngine engine_;
};

} // namespace graphics
} // namespace hala
