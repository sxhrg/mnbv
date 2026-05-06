#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>
#include "../graphics_engine.hpp"

namespace py = pybind11;

namespace hala {
namespace graphics {

PYBIND11_MODULE(graphics, m) {
    m.doc() = "HaLa Graphics and Rendering Module";

    // Vec2
    py::class_<Vec2>(m, "Vec2")
        .def(py::init<float, float>(), py::arg("x") = 0, py::arg("y") = 0)
        .def_readwrite("x", &Vec2::x)
        .def_readwrite("y", &Vec2::y)
        .def("dot", &Vec2::dot);

    // Vec3
    py::class_<Vec3>(m, "Vec3")
        .def(py::init<float, float, float>(), py::arg("x") = 0, py::arg("y") = 0, py::arg("z") = 0)
        .def_readwrite("x", &Vec3::x)
        .def_readwrite("y", &Vec3::y)
        .def_readwrite("z", &Vec3::z)
        .def("dot", &Vec3::dot)
        .def("cross", &Vec3::cross)
        .def("length", &Vec3::length)
        .def("normalize", &Vec3::normalize);

    // Vec4
    py::class_<Vec4>(m, "Vec4")
        .def(py::init<float, float, float, float>(),
             py::arg("x") = 0, py::arg("y") = 0, py::arg("z") = 0, py::arg("w") = 1)
        .def_readwrite("x", &Vec4::x)
        .def_readwrite("y", &Vec4::y)
        .def_readwrite("z", &Vec4::z)
        .def_readwrite("w", &Vec4::w);

    // Color
    py::class_<Color>(m, "Color")
        .def(py::init<float, float, float, float>(),
             py::arg("r") = 0, py::arg("g") = 0, py::arg("b") = 0, py::arg("a") = 1)
        .def_readwrite("r", &Color::r)
        .def_readwrite("g", &Color::g)
        .def_readwrite("b", &Color::b)
        .def_readwrite("a", &Color::a)
        .def("to_rgba", &Color::toRGBA);

    // Vertex
    py::class_<Vertex>(m, "Vertex")
        .def(py::init<>())
        .def_readwrite("position", &Vertex::position)
        .def_readwrite("normal", &Vertex::normal)
        .def_readwrite("texcoord", &Vertex::texcoord)
        .def_readwrite("color", &Vertex::color);

    // Texture
    py::class_<Texture>(m, "Texture")
        .def(py::init<int, int>())
        .def("set_pixel", &Texture::setPixel)
        .def("sample", &Texture::sample)
        .def("width", &Texture::width)
        .def("height", &Texture::height);

    // Light
    py::class_<Light>(m, "Light")
        .def(py::init<>())
        .def_readwrite("position", &Light::position)
        .def_readwrite("direction", &Light::direction)
        .def_readwrite("color", &Light::color)
        .def_readwrite("intensity", &Light::intensity)
        .def_readwrite("type", &Light::type);

    py::enum_<Light::Type>(m, "LightType")
        .value("DIRECTIONAL", Light::DIRECTIONAL)
        .value("POINT", Light::POINT)
        .value("SPOT", Light::SPOT)
        .export_values();

    // FrameBuffer
    py::class_<FrameBuffer>(m, "FrameBuffer")
        .def(py::init<int, int>())
        .def("clear", &FrameBuffer::clear, py::arg("color") = Color(0, 0, 0, 1))
        .def("set_pixel", &FrameBuffer::setPixel)
        .def("get_pixel", &FrameBuffer::getPixel)
        .def("get_depth", &FrameBuffer::getDepth)
        .def("width", &FrameBuffer::width)
        .def("height", &FrameBuffer::height)
        .def("get_color_buffer", [](const FrameBuffer& fb) {
            const auto& buffer = fb.colorBuffer();
            py::array_t<float> result({fb.height(), fb.width(), 4});
            auto r = result.mutable_unchecked<3>();
            for (int y = 0; y < fb.height(); y++) {
                for (int x = 0; x < fb.width(); x++) {
                    Color c = fb.getPixel(x, y);
                    r(y, x, 0) = c.r;
                    r(y, x, 1) = c.g;
                    r(y, x, 2) = c.b;
                    r(y, x, 3) = c.a;
                }
            }
            return result;
        });

    // PhongShader
    py::class_<PhongShader>(m, "PhongShader")
        .def(py::init<>())
        .def("shade", &PhongShader::shade)
        .def("set_ambient", &PhongShader::setAmbient)
        .def("set_diffuse", &PhongShader::setDiffuse)
        .def("set_specular", &PhongShader::setSpecular)
        .def("set_shininess", &PhongShader::setShininess);

    // BlinnPhongShader
    py::class_<BlinnPhongShader>(m, "BlinnPhongShader")
        .def(py::init<>())
        .def("shade", &BlinnPhongShader::shade)
        .def("set_ambient", &BlinnPhongShader::setAmbient)
        .def("set_diffuse", &BlinnPhongShader::setDiffuse)
        .def("set_specular", &BlinnPhongShader::setSpecular)
        .def("set_shininess", &BlinnPhongShader::setShininess);

    // TriangleRasterizer
    py::class_<TriangleRasterizer>(m, "TriangleRasterizer")
        .def(py::init<int, int>())
        .def("clear", &TriangleRasterizer::clear, py::arg("color") = Color(0, 0, 0, 1))
        .def("draw_triangle", &TriangleRasterizer::drawTriangle,
             py::arg("v0"), py::arg("v1"), py::arg("v2"), py::arg("texture") = nullptr)
        .def("enable_msaa", &TriangleRasterizer::enableMSAA,
             py::arg("enable"), py::arg("samples") = 4)
        .def("get_frame_buffer", &TriangleRasterizer::getFrameBuffer,
             py::return_value_policy::reference_internal);

    // FXAAFilter
    py::class_<FXAAFilter>(m, "FXAAFilter")
        .def_static("apply", &FXAAFilter::apply);

    // Camera
    py::class_<Camera>(m, "Camera")
        .def(py::init<const Vec3&, const Vec3&, const Vec3&, float, float, float, float>(),
             py::arg("look_from"), py::arg("look_at"), py::arg("vup"),
             py::arg("vfov"), py::arg("aspect_ratio"),
             py::arg("aperture") = 0.0f, py::arg("focus_dist") = 1.0f)
        .def("get_ray", &Camera::getRay);

    // Ray
    py::class_<Ray>(m, "Ray")
        .def(py::init<const Vec3&, const Vec3&>())
        .def_readwrite("origin", &Ray::origin)
        .def_readwrite("direction", &Ray::direction)
        .def("at", &Ray::at);

    // Material (abstract base)
    py::class_<Material, std::shared_ptr<Material>>(m, "Material")
        .def("emitted", &Material::emitted);

    // LambertianMaterial
    py::class_<LambertianMaterial, Material, std::shared_ptr<LambertianMaterial>>(m, "LambertianMaterial")
        .def(py::init<const Color&>());

    // MetalMaterial
    py::class_<MetalMaterial, Material, std::shared_ptr<MetalMaterial>>(m, "MetalMaterial")
        .def(py::init<const Color&, float>());

    // DielectricMaterial
    py::class_<DielectricMaterial, Material, std::shared_ptr<DielectricMaterial>>(m, "DielectricMaterial")
        .def(py::init<float>());

    // EmissiveMaterial
    py::class_<EmissiveMaterial, Material, std::shared_ptr<EmissiveMaterial>>(m, "EmissiveMaterial")
        .def(py::init<const Color&, float>());

    // Hittable (abstract base)
    py::class_<Hittable, std::shared_ptr<Hittable>>(m, "Hittable")
        .def("set_material", &Hittable::setMaterial);

    // Sphere
    py::class_<Sphere, Hittable, std::shared_ptr<Sphere>>(m, "Sphere")
        .def(py::init<const Vec3&, float, std::shared_ptr<Material>>());

    // Triangle
    py::class_<Triangle, Hittable, std::shared_ptr<Triangle>>(m, "Triangle")
        .def(py::init<const Vec3&, const Vec3&, const Vec3&, std::shared_ptr<Material>>());

    // Scene
    py::class_<Scene>(m, "Scene")
        .def(py::init<>())
        .def("add", &Scene::add)
        .def("clear", &Scene::clear);

    // PathTracer
    py::class_<PathTracer>(m, "PathTracer")
        .def(py::init<int, int, int, int>(),
             py::arg("width"), py::arg("height"),
             py::arg("samples_per_pixel") = 100, py::arg("max_depth") = 50)
        .def("render", &PathTracer::render)
        .def("get_frame_buffer", &PathTracer::getFrameBuffer,
             py::return_value_policy::reference_internal)
        .def("set_samples_per_pixel", &PathTracer::setSamplesPerPixel)
        .def("set_max_depth", &PathTracer::setMaxDepth);

    // BidirectionalPathTracer
    py::class_<BidirectionalPathTracer>(m, "BidirectionalPathTracer")
        .def(py::init<int, int, int>(),
             py::arg("width"), py::arg("height"), py::arg("samples_per_pixel") = 100)
        .def("render", &BidirectionalPathTracer::render)
        .def("get_frame_buffer", &BidirectionalPathTracer::getFrameBuffer,
             py::return_value_policy::reference_internal);

    // PhotonMap
    py::class_<PhotonMap>(m, "PhotonMap")
        .def(py::init<>())
        .def("add_photon", &PhotonMap::addPhoton)
        .def("estimate_radiance", &PhotonMap::estimateRadiance)
        .def("clear", &PhotonMap::clear)
        .def("size", &PhotonMap::size);

    // PBRMaterial
    py::class_<PBRMaterial>(m, "PBRMaterial")
        .def(py::init<>())
        .def_readwrite("albedo", &PBRMaterial::albedo)
        .def_readwrite("metallic", &PBRMaterial::metallic)
        .def_readwrite("roughness", &PBRMaterial::roughness)
        .def_readwrite("ao", &PBRMaterial::ao)
        .def_readwrite("emission", &PBRMaterial::emission)
        .def_readwrite("emission_strength", &PBRMaterial::emissionStrength);

    // PBRShader
    py::class_<PBRShader>(m, "PBRShader")
        .def(py::init<>())
        .def("shade", &PBRShader::shade);

    // EnvironmentMap
    py::class_<EnvironmentMap, std::shared_ptr<EnvironmentMap>>(m, "EnvironmentMap")
        .def(py::init<int, int>())
        .def("set_pixel", &EnvironmentMap::setPixel)
        .def("sample", &EnvironmentMap::sample)
        .def("generate_irradiance_map", &EnvironmentMap::generateIrradianceMap);

    // IBLRenderer
    py::class_<IBLRenderer>(m, "IBLRenderer")
        .def(py::init<std::shared_ptr<EnvironmentMap>>())
        .def("compute_ibl", &IBLRenderer::computeIBL);

    // VolumeRenderer
    py::class_<VolumeRenderer>(m, "VolumeRenderer")
        .def(py::init<>())
        .def("ray_march", &VolumeRenderer::rayMarch)
        .def("set_step_size", &VolumeRenderer::setStepSize)
        .def("set_density_scale", &VolumeRenderer::setDensityScale);

    py::class_<VolumeRenderer::VolumeData>(m, "VolumeData")
        .def(py::init<int, int, int>())
        .def("get_density", &VolumeRenderer::VolumeData::getDensity)
        .def("get_color", &VolumeRenderer::VolumeData::getColor);

    // SubsurfaceScattering
    py::class_<SubsurfaceScattering>(m, "SubsurfaceScattering")
        .def(py::init<>())
        .def("compute", &SubsurfaceScattering::compute)
        .def("set_scatter_distance", &SubsurfaceScattering::setScatterDistance)
        .def("set_scatter_color", &SubsurfaceScattering::setScatterColor);

    // GlobalIllumination
    py::class_<GlobalIllumination>(m, "GlobalIllumination")
        .def(py::init<int>(), py::arg("bounces") = 3)
        .def("compute", &GlobalIllumination::compute)
        .def("set_max_bounces", &GlobalIllumination::setMaxBounces);

    // NeRFNetwork
    py::class_<NeRFNetwork, std::shared_ptr<NeRFNetwork>>(m, "NeRFNetwork")
        .def(py::init<>())
        .def("forward", &NeRFNetwork::forward)
        .def("train", &NeRFNetwork::train);

    // NeRFRenderer
    py::class_<NeRFRenderer>(m, "NeRFRenderer")
        .def(py::init<int, int, std::shared_ptr<NeRFNetwork>>())
        .def("render", &NeRFRenderer::render)
        .def("get_frame_buffer", &NeRFRenderer::getFrameBuffer,
             py::return_value_policy::reference_internal)
        .def("set_num_samples", &NeRFRenderer::setNumSamples)
        .def("set_near_far", &NeRFRenderer::setNearFar);

    // NeuralTexture
    py::class_<NeuralTexture, std::shared_ptr<NeuralTexture>>(m, "NeuralTexture")
        .def(py::init<int, int, int>())
        .def("sample", &NeuralTexture::sample)
        .def("decode", &NeuralTexture::decode)
        .def("update_features", &NeuralTexture::updateFeatures);

    // DifferentiableRenderer
    py::class_<DifferentiableRenderer>(m, "DifferentiableRenderer")
        .def(py::init<int, int>())
        .def("render", &DifferentiableRenderer::render)
        .def("compute_gradients", &DifferentiableRenderer::computeGradients)
        .def("get_frame_buffer", &DifferentiableRenderer::getFrameBuffer,
             py::return_value_policy::reference_internal);

    // NeuralLightField
    py::class_<NeuralLightField, std::shared_ptr<NeuralLightField>>(m, "NeuralLightField")
        .def(py::init<int, int>())
        .def("query", &NeuralLightField::query)
        .def("update", &NeuralLightField::update);

    // NeuralLightFieldRenderer
    py::class_<NeuralLightFieldRenderer>(m, "NeuralLightFieldRenderer")
        .def(py::init<int, int, std::shared_ptr<NeuralLightField>>())
        .def("render", &NeuralLightFieldRenderer::render)
        .def("get_frame_buffer", &NeuralLightFieldRenderer::getFrameBuffer,
             py::return_value_policy::reference_internal);

    // Mesh
    py::class_<Mesh>(m, "Mesh")
        .def(py::init<>())
        .def("add_vertex", &Mesh::addVertex)
        .def("add_triangle", &Mesh::addTriangle)
        .def("compute_normals", &Mesh::computeNormals)
        .def("vertices", py::overload_cast<>(&Mesh::vertices),
             py::return_value_policy::reference_internal)
        .def("indices", py::overload_cast<>(&Mesh::indices),
             py::return_value_policy::reference_internal);

    // MeshGenerator
    py::class_<MeshGenerator>(m, "MeshGenerator")
        .def_static("create_cube", &MeshGenerator::createCube, py::arg("size") = 1.0f)
        .def_static("create_sphere", &MeshGenerator::createSphere,
                   py::arg("radius") = 1.0f, py::arg("segments") = 32, py::arg("rings") = 16)
        .def_static("create_plane", &MeshGenerator::createPlane,
                   py::arg("width") = 1.0f, py::arg("height") = 1.0f,
                   py::arg("segments_x") = 1, py::arg("segments_y") = 1)
        .def_static("create_cylinder", &MeshGenerator::createCylinder,
                   py::arg("radius") = 1.0f, py::arg("height") = 2.0f,
                   py::arg("segments") = 32);

    // Keyframe
    py::class_<Keyframe>(m, "Keyframe")
        .def(py::init<>())
        .def_readwrite("time", &Keyframe::time)
        .def_readwrite("position", &Keyframe::position)
        .def_readwrite("rotation", &Keyframe::rotation)
        .def_readwrite("scale", &Keyframe::scale);

    // AnimationTrack
    py::class_<AnimationTrack>(m, "AnimationTrack")
        .def(py::init<>())
        .def("add_keyframe", &AnimationTrack::addKeyframe)
        .def("interpolate", &AnimationTrack::interpolate)
        .def("keyframes", &AnimationTrack::keyframes,
             py::return_value_policy::reference_internal);

    // VRRenderer
    py::class_<VRRenderer>(m, "VRRenderer")
        .def(py::init<int, int>())
        .def("render", &VRRenderer::render)
        .def("get_left_frame_buffer", &VRRenderer::getLeftFrameBuffer,
             py::return_value_policy::reference_internal)
        .def("get_right_frame_buffer", &VRRenderer::getRightFrameBuffer,
             py::return_value_policy::reference_internal)
        .def("set_ipd", &VRRenderer::setIPD);

    // ARRenderer
    py::class_<ARRenderer>(m, "ARRenderer")
        .def(py::init<int, int>())
        .def("set_background", &ARRenderer::setBackground)
        .def("render", &ARRenderer::render)
        .def("get_frame_buffer", &ARRenderer::getFrameBuffer,
             py::return_value_policy::reference_internal);

    // DigitalTwinRenderer
    py::class_<DigitalTwinRenderer>(m, "DigitalTwinRenderer")
        .def(py::init<int, int>())
        .def("update_sensor_data", &DigitalTwinRenderer::updateSensorData)
        .def("render", &DigitalTwinRenderer::render)
        .def("get_frame_buffer", &DigitalTwinRenderer::getFrameBuffer,
             py::return_value_policy::reference_internal);

    // GraphicsEngine
    py::class_<GraphicsEngine>(m, "GraphicsEngine")
        .def(py::init<int, int>())
        .def("set_render_mode", &GraphicsEngine::setRenderMode)
        .def("enable_gpu", &GraphicsEngine::enableGPU)
        .def("add_mesh", &GraphicsEngine::addMesh,
             py::arg("mesh"), py::arg("transform") = Mat4())
        .def("add_light", &GraphicsEngine::addLight)
        .def("set_camera", &GraphicsEngine::setCamera)
        .def("render", &GraphicsEngine::render)
        .def("get_frame_buffer", &GraphicsEngine::getFrameBuffer,
             py::return_value_policy::reference_internal)
        .def("clear", &GraphicsEngine::clear, py::arg("color") = Color(0, 0, 0, 1))
        .def("set_pbr_material", &GraphicsEngine::setPBRMaterial)
        .def("set_environment_map", &GraphicsEngine::setEnvironmentMap)
        .def("enable_msaa", &GraphicsEngine::enableMSAA,
             py::arg("enable"), py::arg("samples") = 4)
        .def("apply_fxaa", &GraphicsEngine::applyFXAA);

    py::enum_<GraphicsEngine::RenderMode>(m, "RenderMode")
        .value("RASTERIZATION", GraphicsEngine::RASTERIZATION)
        .value("PATH_TRACING", GraphicsEngine::PATH_TRACING)
        .value("BIDIRECTIONAL_PATH_TRACING", GraphicsEngine::BIDIRECTIONAL_PATH_TRACING)
        .value("PHOTON_MAPPING", GraphicsEngine::PHOTON_MAPPING)
        .value("NEURAL_RENDERING", GraphicsEngine::NEURAL_RENDERING)
        .export_values();

    // RenderPipeline
    py::class_<RenderPipeline>(m, "RenderPipeline")
        .def(py::init<int, int>())
        .def("setup", &RenderPipeline::setup)
        .def("add_mesh", &RenderPipeline::addMesh,
             py::arg("mesh"), py::arg("transform") = Mat4())
        .def("set_render_mode", &RenderPipeline::setRenderMode)
        .def("enable_gpu", &RenderPipeline::enableGPU)
        .def("enable_msaa", &RenderPipeline::enableMSAA,
             py::arg("enable"), py::arg("samples") = 4)
        .def("render", &RenderPipeline::render)
        .def("apply_post_processing", &RenderPipeline::applyPostProcessing)
        .def("get_output", &RenderPipeline::getOutput,
             py::return_value_policy::reference_internal);
}

} // namespace graphics
} // namespace hala
