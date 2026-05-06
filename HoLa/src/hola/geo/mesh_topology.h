// hola/geo/mesh_topology.h - Half-edge mesh topology
// 半边数据结构，支持邻接查询、边界检测、流形判定
#pragma once

#include "hola/core/types.h"
#include <array>
#include <span>
#include <vector>

namespace hola::geo {

struct HalfEdge {
    i32 vertex = -1;   // 目标顶点索引
    i32 face   = -1;   // 所属面索引
    i32 next   = -1;   // 下一条半边
    i32 twin   = -1;   // 对偶半边（-1表示边界）
    i32 prev   = -1;   // 上一条半边
};

class MeshTopology {
public:
    // 从三角形面列表构建
    static MeshTopology from_triangles(i32 vertex_count,
                                       std::span<const std::array<i32, 3>> faces);

    // 从多边形面列表构建
    static MeshTopology from_polygons(i32 vertex_count,
                                      std::span<const std::vector<i32>> faces);

    i32 vertex_count() const { return vertex_count_; }
    i32 face_count() const { return face_count_; }
    i32 edge_count() const;

    // 邻接查询
    std::vector<i32> vertex_faces(i32 v) const;
    std::vector<i32> vertex_neighbors(i32 v) const;
    std::vector<i32> face_vertices(i32 f) const;
    std::vector<i32> face_neighbors(i32 f) const;

    // 边界检测
    bool is_boundary_vertex(i32 v) const;
    bool is_boundary_edge(i32 he) const;
    std::vector<std::vector<i32>> boundary_loops() const;

    // 拓扑性质
    i32 euler_characteristic() const;
    bool is_manifold() const;

    // 半边访问
    const HalfEdge& half_edge(i32 idx) const { return half_edges_[idx]; }
    i32 half_edge_count() const { return static_cast<i32>(half_edges_.size()); }

private:
    void build_topology(i32 vertex_count,
                        const std::vector<std::vector<i32>>& faces);

    std::vector<HalfEdge> half_edges_;
    std::vector<i32> vertex_to_half_edge_;  // 每个顶点的一条出发半边
    std::vector<i32> face_to_half_edge_;    // 每个面的一条半边
    i32 vertex_count_ = 0;
    i32 face_count_ = 0;
};

} // namespace hola::geo
