// test_scene3d.cpp - Unit tests for scene3d module

#include "test_framework.h"
#include "hola/scene3d/scene.h"

using namespace hola;
using namespace hola::scene3d;

// ============================================================================
// SceneGraph tests
// ============================================================================

TEST(Scene3D_SceneNode_Create) {
    SceneNode node("test_node");
    ASSERT_EQ(node.name(), std::string("test_node"));
    ASSERT_EQ(node.type(), SceneNode::Type::Empty);
    ASSERT_TRUE(node.visible);
    ASSERT_TRUE(node.parent() == nullptr);
    ASSERT_EQ(node.children().size(), 0u);
    return true;
}

TEST(Scene3D_SceneNode_Hierarchy) {
    auto parent = std::make_shared<SceneNode>("parent");
    auto child1 = std::make_shared<SceneNode>("child1");
    auto child2 = std::make_shared<SceneNode>("child2");

    parent->add_child(child1);
    parent->add_child(child2);

    ASSERT_EQ(parent->children().size(), 2u);
    ASSERT_TRUE(child1->parent() == parent.get());
    ASSERT_TRUE(child2->parent() == parent.get());

    // find_child
    ASSERT_TRUE(parent->find_child("child1") == child1.get());
    ASSERT_TRUE(parent->find_child("child2") == child2.get());
    ASSERT_TRUE(parent->find_child("nonexistent") == nullptr);

    // remove_child
    parent->remove_child("child1");
    ASSERT_EQ(parent->children().size(), 1u);
    ASSERT_TRUE(child1->parent() == nullptr);

    return true;
}

TEST(Scene3D_Scene_Find) {
    Scene scene;
    auto cam = std::make_shared<Camera>("main_camera");
    auto light = std::make_shared<Light>("sun");
    auto group = std::make_shared<SceneNode>("group");
    auto mesh = std::make_shared<MeshNode>("cube");

    scene.root().add_child(cam);
    scene.root().add_child(light);
    scene.root().add_child(group);
    group->add_child(mesh);

    ASSERT_TRUE(scene.find("root") != nullptr);
    ASSERT_TRUE(scene.find("main_camera") == cam.get());
    ASSERT_TRUE(scene.find("sun") == light.get());
    ASSERT_TRUE(scene.find("cube") == mesh.get());
    ASSERT_TRUE(scene.find("nonexistent") == nullptr);

    return true;
}

TEST(Scene3D_Scene_NodeCount) {
    Scene scene;
    ASSERT_EQ(scene.node_count(), 1); // root only

    scene.root().add_child(std::make_shared<SceneNode>("a"));
    scene.root().add_child(std::make_shared<SceneNode>("b"));
    ASSERT_EQ(scene.node_count(), 3);

    auto c = std::make_shared<SceneNode>("c");
    c->add_child(std::make_shared<SceneNode>("d"));
    scene.root().add_child(c);
    ASSERT_EQ(scene.node_count(), 5);

    return true;
}

TEST(Scene3D_Scene_NodesOfType) {
    Scene scene;
    scene.root().add_child(std::make_shared<Camera>("cam1"));
    scene.root().add_child(std::make_shared<Light>("light1"));
    scene.root().add_child(std::make_shared<MeshNode>("mesh1"));
    scene.root().add_child(std::make_shared<ParticleEmitterNode>("fx1"));
    scene.root().add_child(std::make_shared<Camera>("cam2"));

    auto cameras = scene.nodes_of_type(SceneNode::Type::Camera);
    ASSERT_EQ(static_cast<i32>(cameras.size()), 2);

    auto lights = scene.nodes_of_type(SceneNode::Type::Light);
    ASSERT_EQ(static_cast<i32>(lights.size()), 1);

    auto meshes = scene.nodes_of_type(SceneNode::Type::Mesh);
    ASSERT_EQ(static_cast<i32>(meshes.size()), 1);

    auto emitters = scene.nodes_of_type(SceneNode::Type::Particles);
    ASSERT_EQ(static_cast<i32>(emitters.size()), 1);

    return true;
}

TEST(Scene3D_Transform_Identity) {
    auto t = Transform3D::identity();
    ASSERT_NEAR(t.position.x, 0.0f, 1e-5f);
    ASSERT_NEAR(t.scale.x, 1.0f, 1e-5f);
    ASSERT_NEAR(t.scale.y, 1.0f, 1e-5f);
    ASSERT_NEAR(t.scale.z, 1.0f, 1e-5f);

    auto m = t.to_matrix();
    auto id = algo::Mat4::identity();
    for (int i = 0; i < 16; ++i) {
        ASSERT_NEAR(m.m[i], id.m[i], 1e-5f);
    }
    return true;
}

TEST(Scene3D_WorldMatrix_Accumulation) {
    auto parent = std::make_shared<SceneNode>("parent");
    parent->transform().position = {10, 0, 0};

    auto child = std::make_shared<SceneNode>("child");
    child->transform().position = {0, 5, 0};

    parent->add_child(child);

    // Child world position should be (10, 5, 0)
    algo::Mat4 wm = child->world_matrix();
    algo::Vec3 world_pos = wm.transform_point({0, 0, 0});
    ASSERT_NEAR(world_pos.x, 10.0f, 1e-4f);
    ASSERT_NEAR(world_pos.y, 5.0f, 1e-4f);
    ASSERT_NEAR(world_pos.z, 0.0f, 1e-4f);

    return true;
}

// ============================================================================
// Camera tests
// ============================================================================

TEST(Scene3D_Camera_Defaults) {
    Camera cam("cam");
    ASSERT_EQ(cam.type(), SceneNode::Type::Camera);
    ASSERT_EQ(cam.projection(), Camera::Projection::Perspective);
    ASSERT_NEAR(cam.fov_degrees(), 60.0f, 1e-5f);
    ASSERT_NEAR(cam.near_clip(), 0.1f, 1e-5f);
    ASSERT_NEAR(cam.far_clip(), 1000.0f, 1e-5f);
    return true;
}

TEST(Scene3D_Camera_ViewMatrix) {
    Camera cam("cam");
    // Camera at origin, no rotation: view matrix should be identity
    auto view = cam.view_matrix();
    auto id = algo::Mat4::identity();
    for (int i = 0; i < 16; ++i) {
        ASSERT_NEAR(view.m[i], id.m[i], 1e-4f);
    }
    return true;
}

TEST(Scene3D_Camera_PerspectiveProjection) {
    Camera cam("cam");
    cam.set_fov(90.0f);
    cam.set_clip(1.0f, 100.0f);
    auto proj = cam.projection_matrix(1.0f);
    // For 90 degree FOV, aspect 1.0: proj[0][0] should be 1/tan(45deg) = 1.0
    ASSERT_NEAR(proj.at(0, 0), 1.0f, 1e-4f);
    return true;
}

TEST(Scene3D_Camera_OrthoProjection) {
    Camera cam("cam");
    cam.set_projection(Camera::Projection::Orthographic);
    cam.set_ortho_size(10.0f);
    auto proj = cam.projection_matrix(2.0f); // aspect 2:1
    // ortho half_h=5, half_w=10, so proj[0][0] = 2/20 = 0.1
    ASSERT_NEAR(proj.at(0, 0), 0.1f, 1e-4f);
    return true;
}

TEST(Scene3D_Camera_ViewProjection) {
    Camera cam("cam");
    auto vp = cam.view_projection(1.0f);
    // With identity view, vp should equal projection
    auto proj = cam.projection_matrix(1.0f);
    for (int i = 0; i < 16; ++i) {
        ASSERT_NEAR(vp.m[i], proj.m[i], 1e-4f);
    }
    return true;
}

// ============================================================================
// Light tests
// ============================================================================

TEST(Scene3D_Light_Defaults) {
    Light light("light");
    ASSERT_EQ(light.type(), SceneNode::Type::Light);
    ASSERT_EQ(light.light_type(), Light::LightType::Point);
    ASSERT_NEAR(light.intensity, 1.0f, 1e-5f);
    ASSERT_NEAR(light.color.x, 1.0f, 1e-5f);
    ASSERT_NEAR(light.color.y, 1.0f, 1e-5f);
    ASSERT_NEAR(light.color.z, 1.0f, 1e-5f);
    return true;
}

TEST(Scene3D_Light_Types) {
    Light light("light");

    light.set_light_type(Light::LightType::Directional);
    ASSERT_EQ(light.light_type(), Light::LightType::Directional);

    light.set_light_type(Light::LightType::Spot);
    ASSERT_EQ(light.light_type(), Light::LightType::Spot);

    light.set_light_type(Light::LightType::Ambient);
    ASSERT_EQ(light.light_type(), Light::LightType::Ambient);

    return true;
}

TEST(Scene3D_Light_Attenuation) {
    Light light("light");
    ASSERT_NEAR(light.attenuation_constant, 1.0f, 1e-5f);
    ASSERT_NEAR(light.attenuation_linear, 0.09f, 1e-5f);
    ASSERT_NEAR(light.attenuation_quadratic, 0.032f, 1e-5f);

    // At distance 1: atten = 1/(1 + 0.09 + 0.032) = ~0.891
    f32 d = 1.0f;
    f32 atten = 1.0f / (light.attenuation_constant +
                         light.attenuation_linear * d +
                         light.attenuation_quadratic * d * d);
    ASSERT_NEAR(atten, 1.0f / 1.122f, 1e-3f);

    return true;
}

// ============================================================================
// Mesh tests
// ============================================================================

TEST(Scene3D_Mesh_Cube) {
    auto cube = MeshData::cube(1.0f);
    ASSERT_EQ(cube.vertex_count(), 24);    // 4 per face * 6 faces
    ASSERT_EQ(cube.triangle_count(), 12);  // 2 per face * 6 faces
    ASSERT_EQ(static_cast<i32>(cube.indices.size()), 36);
    return true;
}

TEST(Scene3D_Mesh_Sphere) {
    auto sphere = MeshData::sphere(1.0f, 8, 8);
    ASSERT_TRUE(sphere.vertex_count() > 0);
    ASSERT_TRUE(sphere.triangle_count() > 0);
    // UV sphere: (rings+1)*(segments+1) vertices
    ASSERT_EQ(sphere.vertex_count(), 9 * 9);
    return true;
}

TEST(Scene3D_Mesh_Plane) {
    auto plane = MeshData::plane(1.0f, 1.0f, 1);
    // subdivisions=1 -> divs=2, (2+1)*(2+1)=9 vertices, 2*2*2=8 triangles
    ASSERT_EQ(plane.vertex_count(), 9);
    ASSERT_EQ(plane.triangle_count(), 8);
    return true;
}

TEST(Scene3D_Mesh_Cylinder) {
    auto cyl = MeshData::cylinder(0.5f, 1.0f, 8);
    ASSERT_TRUE(cyl.vertex_count() > 0);
    ASSERT_TRUE(cyl.triangle_count() > 0);
    return true;
}

TEST(Scene3D_Mesh_Cone) {
    auto cone = MeshData::cone(0.5f, 1.0f, 8);
    ASSERT_TRUE(cone.vertex_count() > 0);
    ASSERT_TRUE(cone.triangle_count() > 0);
    return true;
}

TEST(Scene3D_Mesh_BoundingBox) {
    auto cube = MeshData::cube(2.0f);
    auto bb = cube.bounding_box();
    ASSERT_NEAR(bb.min.x, -1.0f, 1e-5f);
    ASSERT_NEAR(bb.min.y, -1.0f, 1e-5f);
    ASSERT_NEAR(bb.min.z, -1.0f, 1e-5f);
    ASSERT_NEAR(bb.max.x, 1.0f, 1e-5f);
    ASSERT_NEAR(bb.max.y, 1.0f, 1e-5f);
    ASSERT_NEAR(bb.max.z, 1.0f, 1e-5f);

    auto center = bb.center();
    ASSERT_NEAR(center.x, 0.0f, 1e-5f);
    ASSERT_NEAR(center.y, 0.0f, 1e-5f);
    ASSERT_NEAR(center.z, 0.0f, 1e-5f);

    auto size = bb.size();
    ASSERT_NEAR(size.x, 2.0f, 1e-5f);
    ASSERT_NEAR(size.y, 2.0f, 1e-5f);
    ASSERT_NEAR(size.z, 2.0f, 1e-5f);

    return true;
}

TEST(Scene3D_Mesh_ComputeNormals) {
    auto plane = MeshData::plane(1.0f, 1.0f, 0);
    // After compute_normals, normals should still point up for a flat XZ plane
    plane.compute_normals();
    for (auto& v : plane.vertices) {
        ASSERT_NEAR(std::abs(v.normal.y), 1.0f, 1e-4f);
    }
    return true;
}

TEST(Scene3D_MeshNode_Type) {
    MeshNode mn("my_mesh");
    ASSERT_EQ(mn.type(), SceneNode::Type::Mesh);
    mn.mesh() = MeshData::cube(1.0f);
    ASSERT_EQ(mn.mesh().vertex_count(), 24);
    return true;
}

TEST(Scene3D_ParticleEmitterNode_Type) {
    EmitterParams params;
    params.emit_rate = 240.0f;
    params.max_particles = 256;

    ParticleEmitterNode emitter("fx", params);
    ASSERT_EQ(emitter.type(), SceneNode::Type::Particles);
    ASSERT_NEAR(emitter.particle_system().params().emit_rate, 240.0f, 1e-5f);
    ASSERT_EQ(emitter.particle_system().params().max_particles, 256);
    return true;
}

// ============================================================================
// Renderer3D tests
// ============================================================================

TEST(Scene3D_Renderer_EmptyScene) {
    Scene scene;
    Camera cam("cam");
    cam.transform().position = {0, 0, 5};

    RenderSettings settings;
    settings.width = 64;
    settings.height = 64;
    settings.background_color = {0.2f, 0.3f, 0.4f};

    Renderer3D renderer;
    auto result = renderer.render(scene, cam, settings);
    ASSERT_TRUE(result.ok());

    auto img = result.value();
    ASSERT_EQ(img->width(), 64);
    ASSERT_EQ(img->height(), 64);

    // Check that background color was applied (first pixel)
    const u8* px = img->row(0);
    u8 expected_r = static_cast<u8>(0.2f * 255.0f);
    u8 expected_g = static_cast<u8>(0.3f * 255.0f);
    u8 expected_b = static_cast<u8>(0.4f * 255.0f);
    // Allow some tolerance for float->u8 conversion
    ASSERT_TRUE(std::abs(static_cast<i32>(px[0]) - static_cast<i32>(expected_r)) <= 2);
    ASSERT_TRUE(std::abs(static_cast<i32>(px[1]) - static_cast<i32>(expected_g)) <= 2);
    ASSERT_TRUE(std::abs(static_cast<i32>(px[2]) - static_cast<i32>(expected_b)) <= 2);

    return true;
}

TEST(Scene3D_Renderer_SingleCube) {
    Scene scene;
    auto mesh_node = std::make_shared<MeshNode>("cube");
    mesh_node->mesh() = MeshData::cube(1.0f);
    scene.root().add_child(mesh_node);

    auto light = std::make_shared<Light>("light");
    light->set_light_type(Light::LightType::Directional);
    light->intensity = 1.0f;
    scene.root().add_child(light);

    Camera cam("cam");
    cam.transform().position = {0, 0, 5};

    RenderSettings settings;
    settings.width = 64;
    settings.height = 64;
    settings.backface_cull = false; // ensure we see something

    Renderer3D renderer;
    auto result = renderer.render(scene, cam, settings);
    ASSERT_TRUE(result.ok());

    auto img = result.value();
    ASSERT_EQ(img->width(), 64);
    ASSERT_EQ(img->height(), 64);

    // Verify the image is not entirely the background color
    // (the cube should have rendered some non-background pixels)
    i32 non_bg_pixels = 0;
    u8 bg_r = static_cast<u8>(settings.background_color.x * 255.0f);
    u8 bg_g = static_cast<u8>(settings.background_color.y * 255.0f);
    u8 bg_b = static_cast<u8>(settings.background_color.z * 255.0f);
    for (i32 y = 0; y < img->height(); ++y) {
        const u8* row = img->row(y);
        for (i32 x = 0; x < img->width(); ++x) {
            i32 off = x * 4;
            if (row[off] != bg_r || row[off+1] != bg_g || row[off+2] != bg_b) {
                ++non_bg_pixels;
            }
        }
    }
    ASSERT_TRUE(non_bg_pixels > 0);

    return true;
}

TEST(Scene3D_Renderer_TransparentMeshBlendsOverOpaqueMesh) {
    Scene scene;

    auto back_mesh = std::make_shared<MeshNode>("back_cube");
    back_mesh->mesh() = MeshData::cube(1.2f);
    back_mesh->mesh().material.diffuse = {0.0f, 0.0f, 0.0f};
    back_mesh->mesh().material.specular = {0.0f, 0.0f, 0.0f};
    back_mesh->mesh().material.emissive = {0.0f, 0.0f, 1.0f};
    back_mesh->mesh().material.shininess = 0.0f;
    back_mesh->transform().position = {0.0f, 0.0f, -0.75f};
    scene.root().add_child(back_mesh);

    auto front_mesh = std::make_shared<MeshNode>("front_cube");
    front_mesh->mesh() = MeshData::cube(1.2f);
    front_mesh->mesh().material.diffuse = {0.0f, 0.0f, 0.0f};
    front_mesh->mesh().material.specular = {0.0f, 0.0f, 0.0f};
    front_mesh->mesh().material.emissive = {1.0f, 0.0f, 0.0f};
    front_mesh->mesh().material.shininess = 0.0f;
    front_mesh->mesh().material.opacity = 0.5f;
    front_mesh->transform().position = {0.0f, 0.0f, 0.5f};
    scene.root().add_child(front_mesh);

    Camera cam("cam");
    cam.transform().position = {0.0f, 0.0f, 5.0f};

    RenderSettings settings;
    settings.width = 128;
    settings.height = 128;
    settings.background_color = {0.0f, 0.0f, 0.0f};

    Renderer3D renderer;
    auto result = renderer.render(scene, cam, settings);
    ASSERT_TRUE(result.ok());

    auto img = result.value();
    const i32 center_x = img->width() / 2;
    const i32 center_y = img->height() / 2;
    const u8* center = img->row(center_y) + center_x * 4;

    ASSERT_TRUE(center[0] > 80);
    ASSERT_TRUE(center[2] > 80);
    ASSERT_TRUE(center[1] < 40);
    ASSERT_TRUE(center[0] < 220);
    ASSERT_TRUE(center[2] < 220);

    return true;
}

TEST(Scene3D_Renderer_Wireframe) {
    Scene scene;
    auto mesh_node = std::make_shared<MeshNode>("cube");
    mesh_node->mesh() = MeshData::cube(1.0f);
    scene.root().add_child(mesh_node);

    Camera cam("cam");
    cam.transform().position = {0, 0, 5};

    RenderSettings settings;
    settings.width = 64;
    settings.height = 64;
    settings.wireframe = true;
    settings.backface_cull = false;

    Renderer3D renderer;
    auto result = renderer.render(scene, cam, settings);
    ASSERT_TRUE(result.ok());

    auto img = result.value();
    ASSERT_EQ(img->width(), 64);
    ASSERT_EQ(img->height(), 64);

    // Wireframe should also produce some non-background pixels
    i32 non_bg_pixels = 0;
    u8 bg_r = static_cast<u8>(settings.background_color.x * 255.0f);
    u8 bg_g = static_cast<u8>(settings.background_color.y * 255.0f);
    u8 bg_b = static_cast<u8>(settings.background_color.z * 255.0f);
    for (i32 y = 0; y < img->height(); ++y) {
        const u8* row = img->row(y);
        for (i32 x = 0; x < img->width(); ++x) {
            i32 off = x * 4;
            if (row[off] != bg_r || row[off+1] != bg_g || row[off+2] != bg_b) {
                ++non_bg_pixels;
            }
        }
    }
    ASSERT_TRUE(non_bg_pixels > 0);

    return true;
}

TEST(Scene3D_Renderer_ParticleEmitter) {
    Scene scene;

    EmitterParams params;
    params.emit_rate = 800.0f;
    params.speed_min = 0.0f;
    params.speed_max = 0.1f;
    params.life_min = 3.0f;
    params.life_max = 3.0f;
    params.size_min = 0.2f;
    params.size_max = 0.35f;
    params.max_particles = 512;
    params.color_start = {1.0f, 0.7f, 0.2f};
    params.color_end = {1.0f, 0.2f, 0.0f};

    auto emitter = std::make_shared<ParticleEmitterNode>("embers", params);
    emitter->particle_system().update(0.1f);
    emitter->particle_system().set_emitting(false);
    scene.root().add_child(emitter);

    Camera cam("cam");
    cam.transform().position = {0, 0, 5};

    RenderSettings settings;
    settings.width = 96;
    settings.height = 96;

    Renderer3D renderer;
    auto result = renderer.render(scene, cam, settings);
    ASSERT_TRUE(result.ok());

    auto img = result.value();
    i32 non_bg_pixels = 0;
    u8 bg_r = static_cast<u8>(settings.background_color.x * 255.0f);
    u8 bg_g = static_cast<u8>(settings.background_color.y * 255.0f);
    u8 bg_b = static_cast<u8>(settings.background_color.z * 255.0f);
    for (i32 y = 0; y < img->height(); ++y) {
        const u8* row = img->row(y);
        for (i32 x = 0; x < img->width(); ++x) {
            const i32 off = x * 4;
            if (row[off] != bg_r || row[off + 1] != bg_g || row[off + 2] != bg_b) {
                ++non_bg_pixels;
            }
        }
    }

    ASSERT_TRUE(non_bg_pixels > 0);
    return true;
}
