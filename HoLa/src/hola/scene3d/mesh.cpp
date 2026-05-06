#include "hola/scene3d/mesh.h"
#include <cmath>
#include <limits>

namespace hola::scene3d {

static constexpr f32 PI = 3.14159265358979323846f;

// ============================================================================
// AABB
// ============================================================================

algo::Vec3 MeshData::AABB::center() const {
    return (min + max) * 0.5f;
}

algo::Vec3 MeshData::AABB::size() const {
    return max - min;
}

// ============================================================================
// MeshNode
// ============================================================================

MeshNode::MeshNode(std::string name) : SceneNode(std::move(name)) {}

// ============================================================================
// Bounding box
// ============================================================================

MeshData::AABB MeshData::bounding_box() const {
    if (vertices.empty()) {
        return {{0,0,0},{0,0,0}};
    }
    algo::Vec3 lo{ std::numeric_limits<f32>::max(),  std::numeric_limits<f32>::max(),  std::numeric_limits<f32>::max()};
    algo::Vec3 hi{-std::numeric_limits<f32>::max(), -std::numeric_limits<f32>::max(), -std::numeric_limits<f32>::max()};
    for (auto& v : vertices) {
        if (v.position.x < lo.x) lo.x = v.position.x;
        if (v.position.y < lo.y) lo.y = v.position.y;
        if (v.position.z < lo.z) lo.z = v.position.z;
        if (v.position.x > hi.x) hi.x = v.position.x;
        if (v.position.y > hi.y) hi.y = v.position.y;
        if (v.position.z > hi.z) hi.z = v.position.z;
    }
    return {lo, hi};
}

// ============================================================================
// compute_normals
// ============================================================================

void MeshData::compute_normals() {
    for (auto& v : vertices) {
        v.normal = {0, 0, 0};
    }
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        auto& v0 = vertices[indices[i]];
        auto& v1 = vertices[indices[i + 1]];
        auto& v2 = vertices[indices[i + 2]];
        algo::Vec3 edge1 = v1.position - v0.position;
        algo::Vec3 edge2 = v2.position - v0.position;
        algo::Vec3 fn = edge1.cross(edge2);
        v0.normal += fn;
        v1.normal += fn;
        v2.normal += fn;
    }
    for (auto& v : vertices) {
        v.normal = v.normal.normalize();
    }
}

// ============================================================================
// Cube: 24 vertices (4 per face), 36 indices
// ============================================================================

MeshData MeshData::cube(f32 size) {
    MeshData m;
    f32 h = size * 0.5f;

    struct FaceData { algo::Vec3 normal; algo::Vec3 corners[4]; algo::Vec2 uvs[4]; };
    FaceData faces[6] = {
        // +Z front
        {{ 0, 0, 1}, {{ -h,-h, h},{ h,-h, h},{ h, h, h},{-h, h, h}}, {{0,0},{1,0},{1,1},{0,1}}},
        // -Z back
        {{ 0, 0,-1}, {{  h,-h,-h},{-h,-h,-h},{-h, h,-h},{ h, h,-h}}, {{0,0},{1,0},{1,1},{0,1}}},
        // +X right
        {{ 1, 0, 0}, {{  h,-h, h},{ h,-h,-h},{ h, h,-h},{ h, h, h}}, {{0,0},{1,0},{1,1},{0,1}}},
        // -X left
        {{-1, 0, 0}, {{ -h,-h,-h},{-h,-h, h},{-h, h, h},{-h, h,-h}}, {{0,0},{1,0},{1,1},{0,1}}},
        // +Y top
        {{ 0, 1, 0}, {{ -h, h, h},{ h, h, h},{ h, h,-h},{-h, h,-h}}, {{0,0},{1,0},{1,1},{0,1}}},
        // -Y bottom
        {{ 0,-1, 0}, {{ -h,-h,-h},{ h,-h,-h},{ h,-h, h},{-h,-h, h}}, {{0,0},{1,0},{1,1},{0,1}}},
    };

    for (auto& f : faces) {
        u32 base = static_cast<u32>(m.vertices.size());
        for (int i = 0; i < 4; ++i) {
            m.vertices.push_back({f.corners[i], f.normal, f.uvs[i]});
        }
        m.indices.push_back(base);
        m.indices.push_back(base + 1);
        m.indices.push_back(base + 2);
        m.indices.push_back(base);
        m.indices.push_back(base + 2);
        m.indices.push_back(base + 3);
    }
    return m;
}

// ============================================================================
// Sphere: UV sphere
// ============================================================================

MeshData MeshData::sphere(f32 radius, i32 segments, i32 rings) {
    MeshData m;
    for (i32 r = 0; r <= rings; ++r) {
        f32 phi = PI * static_cast<f32>(r) / static_cast<f32>(rings);
        f32 sp = std::sin(phi);
        f32 cp = std::cos(phi);
        for (i32 s = 0; s <= segments; ++s) {
            f32 theta = 2.0f * PI * static_cast<f32>(s) / static_cast<f32>(segments);
            f32 st = std::sin(theta);
            f32 ct = std::cos(theta);
            algo::Vec3 n{sp * ct, cp, sp * st};
            algo::Vec3 p = n * radius;
            algo::Vec2 uv{static_cast<f32>(s) / segments, static_cast<f32>(r) / rings};
            m.vertices.push_back({p, n, uv});
        }
    }
    i32 cols = segments + 1;
    for (i32 r = 0; r < rings; ++r) {
        for (i32 s = 0; s < segments; ++s) {
            u32 a = static_cast<u32>(r * cols + s);
            u32 b = a + 1;
            u32 c = static_cast<u32>((r + 1) * cols + s);
            u32 d = c + 1;
            m.indices.push_back(a);
            m.indices.push_back(c);
            m.indices.push_back(b);
            m.indices.push_back(b);
            m.indices.push_back(c);
            m.indices.push_back(d);
        }
    }
    return m;
}

// ============================================================================
// Plane: subdivided quad on XZ plane, normal +Y
// ============================================================================

MeshData MeshData::plane(f32 width, f32 height, i32 subdivisions) {
    MeshData m;
    i32 divs = subdivisions + 1;
    for (i32 z = 0; z <= divs; ++z) {
        for (i32 x = 0; x <= divs; ++x) {
            f32 u = static_cast<f32>(x) / divs;
            f32 v = static_cast<f32>(z) / divs;
            algo::Vec3 pos{(u - 0.5f) * width, 0.0f, (v - 0.5f) * height};
            m.vertices.push_back({pos, {0, 1, 0}, {u, v}});
        }
    }
    i32 cols = divs + 1;
    for (i32 z = 0; z < divs; ++z) {
        for (i32 x = 0; x < divs; ++x) {
            u32 a = static_cast<u32>(z * cols + x);
            u32 b = a + 1;
            u32 c = static_cast<u32>((z + 1) * cols + x);
            u32 d = c + 1;
            m.indices.push_back(a);
            m.indices.push_back(c);
            m.indices.push_back(b);
            m.indices.push_back(b);
            m.indices.push_back(c);
            m.indices.push_back(d);
        }
    }
    return m;
}

// ============================================================================
// Cylinder: top cap + bottom cap + side
// ============================================================================

MeshData MeshData::cylinder(f32 radius, f32 height, i32 segments) {
    MeshData m;
    f32 half_h = height * 0.5f;

    // Side vertices
    for (i32 i = 0; i <= segments; ++i) {
        f32 theta = 2.0f * PI * static_cast<f32>(i) / static_cast<f32>(segments);
        f32 ct = std::cos(theta);
        f32 st = std::sin(theta);
        f32 u = static_cast<f32>(i) / segments;
        algo::Vec3 n{ct, 0, st};
        m.vertices.push_back({{ct * radius,  half_h, st * radius}, n, {u, 1.0f}});
        m.vertices.push_back({{ct * radius, -half_h, st * radius}, n, {u, 0.0f}});
    }
    // Side indices
    for (i32 i = 0; i < segments; ++i) {
        u32 a = static_cast<u32>(i * 2);
        u32 b = a + 1;
        u32 c = a + 2;
        u32 d = a + 3;
        m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(c);
        m.indices.push_back(c); m.indices.push_back(b); m.indices.push_back(d);
    }

    // Top cap
    u32 top_center = static_cast<u32>(m.vertices.size());
    m.vertices.push_back({{0, half_h, 0}, {0, 1, 0}, {0.5f, 0.5f}});
    for (i32 i = 0; i <= segments; ++i) {
        f32 theta = 2.0f * PI * static_cast<f32>(i) / static_cast<f32>(segments);
        f32 ct = std::cos(theta);
        f32 st = std::sin(theta);
        m.vertices.push_back({{ct * radius, half_h, st * radius}, {0, 1, 0}, {ct * 0.5f + 0.5f, st * 0.5f + 0.5f}});
    }
    for (i32 i = 0; i < segments; ++i) {
        m.indices.push_back(top_center);
        m.indices.push_back(top_center + 1 + static_cast<u32>(i));
        m.indices.push_back(top_center + 2 + static_cast<u32>(i));
    }

    // Bottom cap
    u32 bot_center = static_cast<u32>(m.vertices.size());
    m.vertices.push_back({{0, -half_h, 0}, {0, -1, 0}, {0.5f, 0.5f}});
    for (i32 i = 0; i <= segments; ++i) {
        f32 theta = 2.0f * PI * static_cast<f32>(i) / static_cast<f32>(segments);
        f32 ct = std::cos(theta);
        f32 st = std::sin(theta);
        m.vertices.push_back({{ct * radius, -half_h, st * radius}, {0, -1, 0}, {ct * 0.5f + 0.5f, st * 0.5f + 0.5f}});
    }
    for (i32 i = 0; i < segments; ++i) {
        m.indices.push_back(bot_center);
        m.indices.push_back(bot_center + 2 + static_cast<u32>(i));
        m.indices.push_back(bot_center + 1 + static_cast<u32>(i));
    }

    return m;
}

// ============================================================================
// Cone: bottom cap + side
// ============================================================================

MeshData MeshData::cone(f32 radius, f32 height, i32 segments) {
    MeshData m;
    f32 half_h = height * 0.5f;
    f32 slope = radius / height;

    // Apex
    u32 apex = 0;
    m.vertices.push_back({{0, half_h, 0}, {0, 1, 0}, {0.5f, 1.0f}});

    // Side ring
    for (i32 i = 0; i <= segments; ++i) {
        f32 theta = 2.0f * PI * static_cast<f32>(i) / static_cast<f32>(segments);
        f32 ct = std::cos(theta);
        f32 st = std::sin(theta);
        algo::Vec3 n = algo::Vec3{ct, slope, st}.normalize();
        f32 u = static_cast<f32>(i) / segments;
        m.vertices.push_back({{ct * radius, -half_h, st * radius}, n, {u, 0.0f}});
    }
    // Side triangles
    for (i32 i = 0; i < segments; ++i) {
        m.indices.push_back(apex);
        m.indices.push_back(static_cast<u32>(1 + i));
        m.indices.push_back(static_cast<u32>(2 + i));
    }

    // Bottom cap
    u32 bot_center = static_cast<u32>(m.vertices.size());
    m.vertices.push_back({{0, -half_h, 0}, {0, -1, 0}, {0.5f, 0.5f}});
    for (i32 i = 0; i <= segments; ++i) {
        f32 theta = 2.0f * PI * static_cast<f32>(i) / static_cast<f32>(segments);
        f32 ct = std::cos(theta);
        f32 st = std::sin(theta);
        m.vertices.push_back({{ct * radius, -half_h, st * radius}, {0, -1, 0}, {ct * 0.5f + 0.5f, st * 0.5f + 0.5f}});
    }
    for (i32 i = 0; i < segments; ++i) {
        m.indices.push_back(bot_center);
        m.indices.push_back(bot_center + 2 + static_cast<u32>(i));
        m.indices.push_back(bot_center + 1 + static_cast<u32>(i));
    }

    return m;
}

} // namespace hola::scene3d
