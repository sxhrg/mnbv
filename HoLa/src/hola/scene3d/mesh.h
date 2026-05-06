#pragma once
#include "hola/scene3d/scene_graph.h"
#include "hola/algo/vec.h"
#include <vector>

namespace hola::scene3d {

struct Vertex3D {
    algo::Vec3 position;
    algo::Vec3 normal;
    algo::Vec2 uv;
    u32 color = 0xFFFFFFFF;
};

struct Material {
    std::string name;
    algo::Vec3 diffuse{0.8f, 0.8f, 0.8f};
    algo::Vec3 specular{1, 1, 1};
    algo::Vec3 emissive{0, 0, 0};
    f32 shininess = 32.0f;
    f32 opacity = 1.0f;
    std::string diffuse_texture;    // texture path (empty = no texture)
};

class MeshData {
public:
    std::vector<Vertex3D> vertices;
    std::vector<u32> indices;
    Material material;

    // Primitive generators
    static MeshData cube(f32 size = 1.0f);
    static MeshData sphere(f32 radius = 0.5f, i32 segments = 16, i32 rings = 16);
    static MeshData plane(f32 width = 1.0f, f32 height = 1.0f, i32 subdivisions = 1);
    static MeshData cylinder(f32 radius = 0.5f, f32 height = 1.0f, i32 segments = 16);
    static MeshData cone(f32 radius = 0.5f, f32 height = 1.0f, i32 segments = 16);

    // Compute normals from triangle faces
    void compute_normals();

    // Bounding box
    struct AABB { algo::Vec3 min, max; algo::Vec3 center() const; algo::Vec3 size() const; };
    AABB bounding_box() const;

    i32 vertex_count() const { return static_cast<i32>(vertices.size()); }
    i32 triangle_count() const { return static_cast<i32>(indices.size()) / 3; }
};

class MeshNode : public SceneNode {
public:
    explicit MeshNode(std::string name);
    Type type() const override { return Type::Mesh; }

    MeshData& mesh() { return mesh_; }
    const MeshData& mesh() const { return mesh_; }

private:
    MeshData mesh_;
};

} // namespace hola::scene3d
