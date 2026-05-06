// hola/geo/mesh.h - Simple 2D triangle mesh
#pragma once

#include "hola/algo/vec.h"
#include "hola/algo/matrix.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/geo/path.h"
#include <vector>

namespace hola::geo {

struct Vertex2D {
    algo::Vec2 position;
    algo::Vec2 uv;
    u32 color = 0xFFFFFFFF; // RGBA packed
};

class Mesh2D {
public:
    void add_vertex(const Vertex2D& v);
    void add_triangle(u32 i0, u32 i1, u32 i2);

    const std::vector<Vertex2D>& vertices() const { return vertices_; }
    const std::vector<u32>& indices() const { return indices_; }

    i32 vertex_count() const { return static_cast<i32>(vertices_.size()); }
    i32 triangle_count() const { return static_cast<i32>(indices_.size()) / 3; }

    void clear();

    // Generate mesh from a flattened path (ear clipping triangulation)
    static Result<Mesh2D> from_path(const Path& flattened_path);

    // Generate a quad mesh (2 triangles)
    static Mesh2D quad(f32 x, f32 y, f32 w, f32 h);

    // Transform all vertices
    void transform(const algo::Mat3& matrix);

    // Compute bounding box
    Path::BBox bounding_box() const;

private:
    std::vector<Vertex2D> vertices_;
    std::vector<u32> indices_;
};

} // namespace hola::geo
