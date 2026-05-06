// tests/test_mesh_topology.cpp - MeshTopology 半边结构测试
#include "test_framework.h"
#include "hola/geo/mesh_topology.h"

#include <algorithm>
#include <array>
#include <vector>

using namespace hola;
using namespace hola::geo;

// ============================================================
// 单三角形
// ============================================================

TEST(mesh_topo_single_triangle) {
    //   0
    //  / \
    // 1---2
    std::array<i32, 3> tri = {0, 1, 2};
    std::span<const std::array<i32, 3>> faces(&tri, 1);

    auto topo = MeshTopology::from_triangles(3, faces);

    ASSERT_EQ(topo.vertex_count(), 3);
    ASSERT_EQ(topo.face_count(), 1);
    ASSERT_EQ(topo.edge_count(), 3);
    ASSERT_EQ(topo.half_edge_count(), 3);

    // 面的顶点
    auto fv = topo.face_vertices(0);
    ASSERT_EQ(static_cast<i32>(fv.size()), 3);

    // 所有顶点都是边界
    ASSERT_TRUE(topo.is_boundary_vertex(0));
    ASSERT_TRUE(topo.is_boundary_vertex(1));
    ASSERT_TRUE(topo.is_boundary_vertex(2));

    // 所有半边都是边界（无 twin）
    for (i32 i = 0; i < topo.half_edge_count(); ++i) {
        ASSERT_TRUE(topo.is_boundary_edge(i));
    }

    // euler: V - E + F = 3 - 3 + 1 = 1
    ASSERT_EQ(topo.euler_characteristic(), 1);

    // 单三角形是流形
    ASSERT_TRUE(topo.is_manifold());

    return true;
}

// ============================================================
// 两个共边三角形
// ============================================================

TEST(mesh_topo_two_triangles) {
    // 0---1
    // |\ |
    // | \|
    // 3---2
    // face0: 0,2,1  face1: 0,3,2
    std::array<std::array<i32, 3>, 2> tris = {{{0, 2, 1}, {0, 3, 2}}};
    std::span<const std::array<i32, 3>> faces(tris);

    auto topo = MeshTopology::from_triangles(4, faces);

    ASSERT_EQ(topo.vertex_count(), 4);
    ASSERT_EQ(topo.face_count(), 2);
    // 5 edges: 4 boundary + 1 shared
    ASSERT_EQ(topo.edge_count(), 5);

    // 面邻接：face0 和 face1 共享边 0-2
    auto n0 = topo.face_neighbors(0);
    ASSERT_EQ(static_cast<i32>(n0.size()), 1);
    ASSERT_EQ(n0[0], 1);

    auto n1 = topo.face_neighbors(1);
    ASSERT_EQ(static_cast<i32>(n1.size()), 1);
    ASSERT_EQ(n1[0], 0);

    // 所有顶点都是边界（开放网格）
    ASSERT_TRUE(topo.is_boundary_vertex(0));
    ASSERT_TRUE(topo.is_boundary_vertex(1));
    ASSERT_TRUE(topo.is_boundary_vertex(2));
    ASSERT_TRUE(topo.is_boundary_vertex(3));

    ASSERT_TRUE(topo.is_manifold());

    return true;
}

// ============================================================
// 四面体（封闭网格）
// ============================================================

TEST(mesh_topo_tetrahedron) {
    // 4个顶点，4个三角形面，封闭
    // 顶点: 0,1,2,3
    // 面（逆时针从外部看）:
    std::array<std::array<i32, 3>, 4> tris = {{
        {0, 1, 2},
        {0, 2, 3},
        {0, 3, 1},
        {1, 3, 2}
    }};
    std::span<const std::array<i32, 3>> faces(tris);

    auto topo = MeshTopology::from_triangles(4, faces);

    ASSERT_EQ(topo.vertex_count(), 4);
    ASSERT_EQ(topo.face_count(), 4);
    // 四面体: 6 edges
    ASSERT_EQ(topo.edge_count(), 6);
    // 12 half-edges (4 faces * 3)
    ASSERT_EQ(topo.half_edge_count(), 12);

    // 封闭网格：无边界顶点
    ASSERT_TRUE(!topo.is_boundary_vertex(0));
    ASSERT_TRUE(!topo.is_boundary_vertex(1));
    ASSERT_TRUE(!topo.is_boundary_vertex(2));
    ASSERT_TRUE(!topo.is_boundary_vertex(3));

    // 无边界半边
    for (i32 i = 0; i < topo.half_edge_count(); ++i) {
        ASSERT_TRUE(!topo.is_boundary_edge(i));
    }

    // 无边界环
    auto loops = topo.boundary_loops();
    ASSERT_EQ(static_cast<i32>(loops.size()), 0);

    // euler: V - E + F = 4 - 6 + 4 = 2 (球面)
    ASSERT_EQ(topo.euler_characteristic(), 2);

    ASSERT_TRUE(topo.is_manifold());

    return true;
}

// ============================================================
// 边界检测
// ============================================================

TEST(mesh_topo_boundary_detection) {
    // 单三角形应有一个边界环，包含3个顶点
    std::array<i32, 3> tri = {0, 1, 2};
    std::span<const std::array<i32, 3>> faces(&tri, 1);

    auto topo = MeshTopology::from_triangles(3, faces);

    auto loops = topo.boundary_loops();
    ASSERT_EQ(static_cast<i32>(loops.size()), 1);
    ASSERT_EQ(static_cast<i32>(loops[0].size()), 3);

    return true;
}

// ============================================================
// 邻接查询
// ============================================================

TEST(mesh_topo_adjacency) {
    // 三角形扇形：中心顶点0，周围1,2,3,4
    //     1
    //    /|\
    //   / | \
    //  4--0--2
    //   \ | /
    //    \|/
    //     3
    std::array<std::array<i32, 3>, 4> tris = {{
        {0, 1, 2},
        {0, 2, 3},
        {0, 3, 4},
        {0, 4, 1}
    }};
    std::span<const std::array<i32, 3>> faces(tris);

    auto topo = MeshTopology::from_triangles(5, faces);

    // 顶点0的相邻面：应该是4个
    auto vf = topo.vertex_faces(0);
    ASSERT_EQ(static_cast<i32>(vf.size()), 4);

    // 顶点0的相邻顶点：1,2,3,4
    auto vn = topo.vertex_neighbors(0);
    ASSERT_EQ(static_cast<i32>(vn.size()), 4);

    // 每个面有3个顶点
    for (i32 f = 0; f < 4; ++f) {
        auto fv = topo.face_vertices(f);
        ASSERT_EQ(static_cast<i32>(fv.size()), 3);
    }

    // face0 的邻居应包含 face1 和 face3（共享边）
    auto fn = topo.face_neighbors(0);
    ASSERT_TRUE(static_cast<i32>(fn.size()) >= 2);

    return true;
}

// ============================================================
// euler 特征数
// ============================================================

TEST(mesh_topo_euler) {
    // 单三角形: V=3, E=3, F=1 -> chi=1
    {
        std::array<i32, 3> tri = {0, 1, 2};
        std::span<const std::array<i32, 3>> faces(&tri, 1);
        auto topo = MeshTopology::from_triangles(3, faces);
        ASSERT_EQ(topo.euler_characteristic(), 1);
    }

    // 四面体: V=4, E=6, F=4 -> chi=2
    {
        std::array<std::array<i32, 3>, 4> tris = {{
            {0, 1, 2}, {0, 2, 3}, {0, 3, 1}, {1, 3, 2}
        }};
        std::span<const std::array<i32, 3>> faces(tris);
        auto topo = MeshTopology::from_triangles(4, faces);
        ASSERT_EQ(topo.euler_characteristic(), 2);
    }

    return true;
}

// ============================================================
// manifold 检测
// ============================================================

TEST(mesh_topo_manifold) {
    // 正常四面体是流形
    std::array<std::array<i32, 3>, 4> tris = {{
        {0, 1, 2}, {0, 2, 3}, {0, 3, 1}, {1, 3, 2}
    }};
    std::span<const std::array<i32, 3>> faces(tris);
    auto topo = MeshTopology::from_triangles(4, faces);
    ASSERT_TRUE(topo.is_manifold());

    // 蝴蝶结（非流形）：两个三角形共享一个顶点但不共享边
    // tri0: 0,1,2  tri1: 0,3,4  — 顶点0被两个不相邻的面共享
    // 这在半边结构中仍然是流形的（顶点扇形连通），
    // 但如果两个三角形的面扇形不连通就不是
    // 实际上需要3个三角形共享一条边才能非流形
    // 用3个三角形共享同一条边来测试：
    // tri0: 0,1,2  tri1: 0,2,3  tri2: 0,2,4 — 边0-2被3个面共享
    std::array<std::array<i32, 3>, 3> non_manifold_tris = {{
        {0, 1, 2}, {0, 2, 3}, {0, 2, 4}
    }};
    std::span<const std::array<i32, 3>> nm_faces(non_manifold_tris);
    auto nm_topo = MeshTopology::from_triangles(5, nm_faces);
    // 边 0->2 出现在 tri0 和 tri2 中，边 2->0 出现在 tri1 中
    // 由于 dir_edge_map 只保留最后一个，部分 twin 会丢失
    // 但 edge_face_count 检查会发现边被超过2个面共享
    // 注意：在我们的构建中，有向边 0->2 只能映射到一个半边
    // 所以 tri0 的 0->2 和 tri2 的 0->2 会冲突，后者覆盖前者
    // 这导致 tri0 的那条半边找不到 twin，结构不完整
    // is_manifold 应该检测到扇形不连通
    ASSERT_TRUE(!nm_topo.is_manifold());

    return true;
}

// ============================================================
// from_polygons 测试
// ============================================================

TEST(mesh_topo_polygons) {
    // 一个四边形面
    std::vector<std::vector<i32>> faces = {{0, 1, 2, 3}};
    std::span<const std::vector<i32>> face_span(faces);

    auto topo = MeshTopology::from_polygons(4, face_span);

    ASSERT_EQ(topo.vertex_count(), 4);
    ASSERT_EQ(topo.face_count(), 1);
    ASSERT_EQ(topo.half_edge_count(), 4);
    ASSERT_EQ(topo.edge_count(), 4);

    auto fv = topo.face_vertices(0);
    ASSERT_EQ(static_cast<i32>(fv.size()), 4);

    // euler: 4 - 4 + 1 = 1
    ASSERT_EQ(topo.euler_characteristic(), 1);

    return true;
}
