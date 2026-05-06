// test_scene3d_deep.cpp - Deep tests for scene3d module (serializer, material lib, particles)

#include "test_framework.h"
#include "hola/scene3d/scene.h"
#include "hola/scene3d/scene_serializer.h"
#include "hola/scene3d/material_lib.h"
#include "hola/scene3d/particles.h"

using namespace hola;
using namespace hola::scene3d;

// ============================================================================
// Scene Serializer tests
// ============================================================================

TEST(Scene3DDeep_Serializer_EmptyScene) {
    Scene scene;
    auto result = serialize_scene(scene);
    ASSERT_TRUE(result.ok());
    auto& json = result.value();
    ASSERT_TRUE(json.size() > 0);

    // Round-trip
    auto rt = deserialize_scene(json);
    ASSERT_TRUE(rt.ok());
    ASSERT_EQ(rt.value().node_count(), 1); // root only
    return true;
}

TEST(Scene3DDeep_Serializer_SceneWithCamera) {
    Scene scene;
    auto cam = std::make_shared<Camera>("main_cam");
    cam->set_fov(90.0f);
    cam->set_clip(0.5f, 500.0f);
    cam->set_projection(Camera::Projection::Orthographic);
    cam->set_ortho_size(20.0f);
    cam->transform().position = {1, 2, 3};
    cam->visible = false;
    scene.root().add_child(cam);

    auto result = serialize_scene(scene);
    ASSERT_TRUE(result.ok());

    auto rt = deserialize_scene(result.value());
    ASSERT_TRUE(rt.ok());
    auto& s2 = rt.value();
    ASSERT_EQ(s2.node_count(), 2);

    auto* cam2 = s2.find("main_cam");
    ASSERT_TRUE(cam2 != nullptr);
    ASSERT_EQ(cam2->type(), SceneNode::Type::Camera);
    auto& c = static_cast<Camera&>(*cam2);
    ASSERT_NEAR(c.fov_degrees(), 90.0f, 1e-3f);
    ASSERT_NEAR(c.near_clip(), 0.5f, 1e-3f);
    ASSERT_NEAR(c.far_clip(), 500.0f, 1e-3f);
    ASSERT_EQ(c.projection(), Camera::Projection::Orthographic);
    ASSERT_NEAR(c.ortho_size(), 20.0f, 1e-3f);
    ASSERT_NEAR(c.transform().position.x, 1.0f, 1e-3f);
    ASSERT_NEAR(c.transform().position.y, 2.0f, 1e-3f);
    ASSERT_NEAR(c.transform().position.z, 3.0f, 1e-3f);
    ASSERT_FALSE(c.visible);
    return true;
}

TEST(Scene3DDeep_Serializer_SceneWithLight) {
    Scene scene;
    auto light = std::make_shared<Light>("sun");
    light->set_light_type(Light::LightType::Spot);
    light->color = {1.0f, 0.8f, 0.6f};
    light->intensity = 2.5f;
    light->range = 50.0f;
    light->inner_cone_deg = 15.0f;
    light->outer_cone_deg = 30.0f;
    light->cast_shadows = true;
    scene.root().add_child(light);

    auto result = serialize_scene(scene);
    ASSERT_TRUE(result.ok());

    auto rt = deserialize_scene(result.value());
    ASSERT_TRUE(rt.ok());
    auto* l2 = rt.value().find("sun");
    ASSERT_TRUE(l2 != nullptr);
    ASSERT_EQ(l2->type(), SceneNode::Type::Light);
    auto& l = static_cast<Light&>(*l2);
    ASSERT_EQ(l.light_type(), Light::LightType::Spot);
    ASSERT_NEAR(l.color.x, 1.0f, 1e-3f);
    ASSERT_NEAR(l.color.y, 0.8f, 1e-3f);
    ASSERT_NEAR(l.color.z, 0.6f, 1e-3f);
    ASSERT_NEAR(l.intensity, 2.5f, 1e-3f);
    ASSERT_NEAR(l.range, 50.0f, 1e-3f);
    ASSERT_NEAR(l.inner_cone_deg, 15.0f, 1e-3f);
    ASSERT_NEAR(l.outer_cone_deg, 30.0f, 1e-3f);
    ASSERT_TRUE(l.cast_shadows);
    return true;
}

TEST(Scene3DDeep_Serializer_SceneWithMesh) {
    Scene scene;
    auto mn = std::make_shared<MeshNode>("cube");
    mn->mesh() = MeshData::cube(1.0f);
    mn->mesh().material.name = "test_mat";
    mn->mesh().material.diffuse = {0.5f, 0.3f, 0.1f};
    mn->mesh().material.shininess = 64.0f;
    mn->transform().position = {10, 20, 30};
    mn->transform().scale = {2, 2, 2};
    scene.root().add_child(mn);

    auto result = serialize_scene(scene);
    ASSERT_TRUE(result.ok());

    auto rt = deserialize_scene(result.value());
    ASSERT_TRUE(rt.ok());
    auto* m2 = rt.value().find("cube");
    ASSERT_TRUE(m2 != nullptr);
    ASSERT_EQ(m2->type(), SceneNode::Type::Mesh);
    auto& mesh = static_cast<MeshNode&>(*m2);
    ASSERT_EQ(mesh.mesh().vertex_count(), 24);
    ASSERT_EQ(mesh.mesh().triangle_count(), 12);
    ASSERT_NEAR(mesh.mesh().material.diffuse.x, 0.5f, 1e-3f);
    ASSERT_NEAR(mesh.mesh().material.diffuse.y, 0.3f, 1e-3f);
    ASSERT_NEAR(mesh.mesh().material.shininess, 64.0f, 1e-3f);
    ASSERT_NEAR(mesh.transform().position.x, 10.0f, 1e-3f);
    ASSERT_NEAR(mesh.transform().scale.x, 2.0f, 1e-3f);
    return true;
}

TEST(Scene3DDeep_Serializer_SceneWithParticleEmitter) {
    Scene scene;

    EmitterParams params;
    params.position = {0.5f, 1.0f, -0.5f};
    params.direction = {0.0f, 1.0f, 0.0f};
    params.emit_rate = 300.0f;
    params.speed_min = 0.2f;
    params.speed_max = 0.4f;
    params.life_min = 2.0f;
    params.life_max = 2.0f;
    params.size_min = 0.1f;
    params.size_max = 0.25f;
    params.max_particles = 128;
    params.color_start = {0.2f, 0.6f, 1.0f};
    params.color_end = {0.0f, 0.1f, 0.8f};

    auto emitter = std::make_shared<ParticleEmitterNode>("mist", params);
    emitter->transform().position = {2.0f, 3.0f, 4.0f};
    emitter->particle_system().update(0.2f);
    emitter->particle_system().set_emitting(false);
    const auto before = emitter->particle_system().snapshot();
    scene.root().add_child(emitter);

    auto result = serialize_scene(scene);
    ASSERT_TRUE(result.ok());

    auto rt = deserialize_scene(result.value());
    ASSERT_TRUE(rt.ok());
    auto* node = rt.value().find("mist");
    ASSERT_TRUE(node != nullptr);
    ASSERT_EQ(node->type(), SceneNode::Type::Particles);

    auto& restored = static_cast<ParticleEmitterNode&>(*node);
    const auto after = restored.particle_system().snapshot();

    ASSERT_NEAR(restored.transform().position.x, 2.0f, 1e-3f);
    ASSERT_NEAR(restored.transform().position.y, 3.0f, 1e-3f);
    ASSERT_NEAR(restored.transform().position.z, 4.0f, 1e-3f);
    ASSERT_EQ(after.params.max_particles, 128);
    ASSERT_NEAR(after.params.emit_rate, 300.0f, 1e-3f);
    ASSERT_NEAR(after.params.position.x, 0.5f, 1e-3f);
    ASSERT_NEAR(after.params.color_end.z, 0.8f, 1e-3f);
    ASSERT_FALSE(after.emitting);
    ASSERT_EQ(static_cast<i32>(after.alive_particles.size()),
              static_cast<i32>(before.alive_particles.size()));

    if (!before.alive_particles.empty()) {
        ASSERT_NEAR(after.alive_particles[0].position.x, before.alive_particles[0].position.x, 1e-4f);
        ASSERT_NEAR(after.alive_particles[0].position.y, before.alive_particles[0].position.y, 1e-4f);
        ASSERT_NEAR(after.alive_particles[0].velocity.y, before.alive_particles[0].velocity.y, 1e-4f);
        ASSERT_NEAR(after.alive_particles[0].alpha, before.alive_particles[0].alpha, 1e-4f);
    }

    return true;
}

TEST(Scene3DDeep_Serializer_FullRoundTrip) {
    Scene scene;
    auto cam = std::make_shared<Camera>("cam1");
    cam->set_fov(75.0f);
    scene.root().add_child(cam);

    auto light = std::make_shared<Light>("light1");
    light->set_light_type(Light::LightType::Directional);
    light->intensity = 1.5f;
    scene.root().add_child(light);

    auto group = std::make_shared<SceneNode>("group");
    auto mesh = std::make_shared<MeshNode>("sphere");
    mesh->mesh() = MeshData::sphere(1.0f, 8, 8);
    group->add_child(mesh);
    scene.root().add_child(group);

    ASSERT_EQ(scene.node_count(), 5); // root + cam + light + group + sphere

    auto json_result = serialize_scene(scene);
    ASSERT_TRUE(json_result.ok());

    auto rt = deserialize_scene(json_result.value());
    ASSERT_TRUE(rt.ok());
    auto& s2 = rt.value();
    ASSERT_EQ(s2.node_count(), 5);

    ASSERT_TRUE(s2.find("cam1") != nullptr);
    ASSERT_TRUE(s2.find("light1") != nullptr);
    ASSERT_TRUE(s2.find("group") != nullptr);
    ASSERT_TRUE(s2.find("sphere") != nullptr);

    // Verify nested hierarchy
    auto* grp = s2.find("group");
    ASSERT_EQ(static_cast<i32>(grp->children().size()), 1);
    ASSERT_EQ(grp->children()[0]->name(), std::string("sphere"));
    return true;
}

TEST(Scene3DDeep_Serializer_SaveLoadFile) {
    Scene scene;
    auto cam = std::make_shared<Camera>("file_cam");
    cam->set_fov(45.0f);
    scene.root().add_child(cam);

    std::string path = "test_scene3d_save_load.json";
    auto save_result = save_scene(scene, path);
    ASSERT_TRUE(save_result.ok());

    auto load_result = load_scene(path);
    ASSERT_TRUE(load_result.ok());
    auto& s2 = load_result.value();
    ASSERT_EQ(s2.node_count(), 2);
    auto* c = s2.find("file_cam");
    ASSERT_TRUE(c != nullptr);
    ASSERT_EQ(c->type(), SceneNode::Type::Camera);
    ASSERT_NEAR(static_cast<Camera*>(c)->fov_degrees(), 45.0f, 1e-3f);

    // Cleanup
    io::remove_file(path);
    return true;
}

// ============================================================================
// MaterialLibrary tests
// ============================================================================

TEST(Scene3DDeep_MaterialLib_RegisterBuiltins) {
    MaterialLibrary lib;
    ASSERT_EQ(lib.count(), 0);
    lib.register_builtins();
    ASSERT_EQ(lib.count(), 8);
    return true;
}

TEST(Scene3DDeep_MaterialLib_AddFind) {
    MaterialLibrary lib;
    Material m;
    m.diffuse = {1, 0, 0};
    m.shininess = 100.0f;
    lib.add("red", m);

    ASSERT_EQ(lib.count(), 1);
    auto* found = lib.find("red");
    ASSERT_TRUE(found != nullptr);
    ASSERT_NEAR(found->diffuse.x, 1.0f, 1e-5f);
    ASSERT_NEAR(found->shininess, 100.0f, 1e-5f);
    ASSERT_EQ(found->name, std::string("red"));

    ASSERT_TRUE(lib.find("nonexistent") == nullptr);
    return true;
}

TEST(Scene3DDeep_MaterialLib_Names) {
    MaterialLibrary lib;
    lib.register_builtins();
    auto n = lib.names();
    ASSERT_EQ(static_cast<i32>(n.size()), 8);

    // All builtin names should be findable
    for (auto& name : n) {
        ASSERT_TRUE(lib.find(name) != nullptr);
    }
    return true;
}

TEST(Scene3DDeep_MaterialLib_Clear) {
    MaterialLibrary lib;
    lib.register_builtins();
    ASSERT_EQ(lib.count(), 8);
    lib.clear();
    ASSERT_EQ(lib.count(), 0);
    return true;
}

TEST(Scene3DDeep_MaterialLib_BuiltinPresets) {
    auto gray = materials::default_gray();
    ASSERT_NEAR(gray.diffuse.x, 0.6f, 1e-5f);
    ASSERT_NEAR(gray.opacity, 1.0f, 1e-5f);

    auto red = materials::red_plastic();
    ASSERT_NEAR(red.diffuse.x, 0.8f, 1e-5f);
    ASSERT_TRUE(red.shininess > 0.0f);

    auto blue = materials::blue_metal();
    ASSERT_NEAR(blue.specular.x, 1.0f, 1e-5f);
    ASSERT_TRUE(blue.shininess >= 128.0f);

    auto g = materials::gold();
    ASSERT_TRUE(g.diffuse.x > 0.5f);
    ASSERT_TRUE(g.specular.y > 0.5f);

    auto gl = materials::glass();
    ASSERT_TRUE(gl.opacity < 1.0f);
    ASSERT_TRUE(gl.shininess > 100.0f);

    auto ew = materials::emissive_white();
    ASSERT_NEAR(ew.emissive.x, 1.0f, 1e-5f);
    ASSERT_NEAR(ew.emissive.y, 1.0f, 1e-5f);
    ASSERT_NEAR(ew.emissive.z, 1.0f, 1e-5f);
    ASSERT_NEAR(ew.diffuse.x, 0.0f, 1e-5f);

    auto ch = materials::checker();
    ASSERT_TRUE(!ch.diffuse_texture.empty());

    auto wf = materials::wireframe();
    ASSERT_NEAR(wf.diffuse.y, 1.0f, 1e-5f); // green
    return true;
}

// ============================================================================
// ParticleSystem tests
// ============================================================================

TEST(Scene3DDeep_Particles_Create) {
    ParticleSystem ps;
    ASSERT_EQ(ps.alive_count(), 0);
    ASSERT_TRUE(ps.is_emitting());
    ASSERT_NEAR(ps.params().emit_rate, 100.0f, 1e-5f);
    ASSERT_NEAR(ps.params().gravity.y, -9.8f, 1e-3f);
    return true;
}

TEST(Scene3DDeep_Particles_UpdateProducesParticles) {
    EmitterParams ep;
    ep.emit_rate = 1000.0f;
    ep.max_particles = 5000;
    ParticleSystem ps(ep);

    ps.update(0.1f); // should emit ~100 particles
    ASSERT_TRUE(ps.alive_count() > 0);
    ASSERT_TRUE(ps.alive_count() <= 5000);
    return true;
}

TEST(Scene3DDeep_Particles_EmittingControl) {
    EmitterParams ep;
    ep.emit_rate = 1000.0f;
    ep.max_particles = 5000;
    ParticleSystem ps(ep);

    ps.set_emitting(false);
    ASSERT_FALSE(ps.is_emitting());
    ps.update(0.1f);
    ASSERT_EQ(ps.alive_count(), 0); // no emission

    ps.set_emitting(true);
    ps.update(0.1f);
    ASSERT_TRUE(ps.alive_count() > 0);
    return true;
}

TEST(Scene3DDeep_Particles_ResetKillsAll) {
    EmitterParams ep;
    ep.emit_rate = 1000.0f;
    ep.max_particles = 5000;
    ParticleSystem ps(ep);

    ps.update(0.1f);
    ASSERT_TRUE(ps.alive_count() > 0);

    ps.reset();
    ASSERT_EQ(ps.alive_count(), 0);
    return true;
}

TEST(Scene3DDeep_Particles_AliveCount) {
    EmitterParams ep;
    ep.emit_rate = 10.0f;
    ep.life_min = 0.5f;
    ep.life_max = 0.5f;
    ep.max_particles = 1000;
    ParticleSystem ps(ep);

    // Emit for a short time
    ps.update(0.1f); // ~1 particle
    i32 count1 = ps.alive_count();
    ASSERT_TRUE(count1 >= 1);

    // Update more, should get more particles
    ps.update(0.1f);
    i32 count2 = ps.alive_count();
    ASSERT_TRUE(count2 >= count1);

    // After a long time, old particles should die
    ps.set_emitting(false);
    ps.update(10.0f); // way past max life
    ASSERT_EQ(ps.alive_count(), 0);
    return true;
}

TEST(Scene3DDeep_Particles_GravityAffectsVelocity) {
    EmitterParams ep;
    ep.emit_rate = 10000.0f; // emit many quickly
    ep.gravity = {0, -10.0f, 0};
    ep.speed_min = 0.0f;
    ep.speed_max = 0.01f; // near-zero initial speed
    ep.life_min = 5.0f;
    ep.life_max = 5.0f;
    ep.damping = 1.0f; // no damping
    ep.max_particles = 100;
    ParticleSystem ps(ep);

    ps.update(0.01f); // emit some particles
    ASSERT_TRUE(ps.alive_count() > 0);

    // After more updates, particles should have negative y velocity from gravity
    ps.set_emitting(false);
    ps.update(1.0f);

    bool found_negative_vy = false;
    for (i32 i = 0; i < ps.alive_count(); ++i) {
        if (ps.particles()[static_cast<size_t>(i)].velocity.y < -1.0f) {
            found_negative_vy = true;
            break;
        }
    }
    ASSERT_TRUE(found_negative_vy);
    return true;
}

TEST(Scene3DDeep_Particles_Render2D) {
    EmitterParams ep;
    ep.emit_rate = 1000.0f;
    ep.position = {0, 0, 0};
    ep.max_particles = 500;
    ParticleSystem ps(ep);

    ps.update(0.1f);
    ASSERT_TRUE(ps.alive_count() > 0);

    // Simple orthographic-like projection
    auto vp = algo::Mat4::ortho(-10.0f, 10.0f, -10.0f, 10.0f, 0.1f, 100.0f)
            * algo::Mat4::translation(0, 0, -50.0f);

    auto result = ps.render_2d(64, 64, vp);
    ASSERT_TRUE(result.ok());

    auto img = result.value();
    ASSERT_EQ(img->width(), 64);
    ASSERT_EQ(img->height(), 64);

    // Check that at least some pixels are non-zero (particles were drawn)
    i32 non_zero = 0;
    for (i32 y = 0; y < img->height(); ++y) {
        const u8* row = img->row(y);
        for (i32 x = 0; x < img->width(); ++x) {
            i32 off = x * 4;
            if (row[off] > 0 || row[off+1] > 0 || row[off+2] > 0 || row[off+3] > 0) {
                ++non_zero;
            }
        }
    }
    ASSERT_TRUE(non_zero > 0);
    return true;
}

TEST(Scene3DDeep_Particles_MaxParticlesRespected) {
    EmitterParams ep;
    ep.emit_rate = 100000.0f;
    ep.life_min = 100.0f;
    ep.life_max = 100.0f;
    ep.max_particles = 50;
    ParticleSystem ps(ep);

    ps.update(1.0f); // would emit 100000 but capped at 50
    ASSERT_TRUE(ps.alive_count() <= 50);
    return true;
}
