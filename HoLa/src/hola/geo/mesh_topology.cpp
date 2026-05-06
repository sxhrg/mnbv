// hola/geo/mesh_topology.cpp - Half-edge mesh topology implementation
#include "hola/geo/mesh_topology.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola::geo {

// 用于边的哈希：(min_vertex, max_vertex) -> half_edge index
struct EdgeKey {
    i32 v0, v1;
    bool operator==(const EdgeKey& o) const { return v0 == o.v0 && v1 == o.v1; }
};

struct EdgeKeyHash {
    std::size_t operator()(const EdgeKey& k) const {
        auto h1 = std::hash<i32>{}(k.v0);
        auto h2 = std::hash<i32>{}(k.v1);
        return h1 ^ (h2 * 2654435761u);
    }
};

// 有向边 key：(from, to)
struct DirEdgeKey {
    i32 from, to;
    bool operator==(const DirEdgeKey& o) const { return from == o.from && to == o.to; }
};

struct DirEdgeKeyHash {
    std::size_t operator()(const DirEdgeKey& k) const {
        auto h1 = std::hash<i32>{}(k.from);
        auto h2 = std::hash<i32>{}(k.to);
        return h1 ^ (h2 * 2654435761u);
    }
};

void MeshTopology::build_topology(i32 vert_count,
                                   const std::vector<std::vector<i32>>& faces) {
    vertex_count_ = vert_count;
    face_count_ = static_cast<i32>(faces.size());

    half_edges_.clear();
    vertex_to_half_edge_.assign(vert_count, -1);
    face_to_half_edge_.resize(face_count_, -1);

    // 有向边 -> 半边索引
    std::unordered_map<DirEdgeKey, i32, DirEdgeKeyHash> dir_edge_map;

    // 第一遍：为每个面创建半边环
    for (i32 fi = 0; fi < face_count_; ++fi) {
        const auto& fv = faces[fi];
        i32 n = static_cast<i32>(fv.size());
        if (n < 3) continue;

        i32 first_he = static_cast<i32>(half_edges_.size());
        face_to_half_edge_[fi] = first_he;

        for (i32 j = 0; j < n; ++j) {
            HalfEdge he;
            i32 he_idx = static_cast<i32>(half_edges_.size());

            i32 v_from = fv[j];
            i32 v_to = fv[(j + 1) % n];

            he.vertex = v_to;
            he.face = fi;
            he.next = first_he + (j + 1) % n;
            he.prev = first_he + (j + n - 1) % n;
            he.twin = -1;

            half_edges_.push_back(he);

            dir_edge_map[{v_from, v_to}] = he_idx;

            if (vertex_to_half_edge_[v_from] == -1) {
                vertex_to_half_edge_[v_from] = he_idx;
            }
        }
    }

    // 第二遍：配对 twin
    for (auto& [key, he_idx] : dir_edge_map) {
        DirEdgeKey reverse_key{key.to, key.from};
        auto it = dir_edge_map.find(reverse_key);
        if (it != dir_edge_map.end()) {
            half_edges_[he_idx].twin = it->second;
        }
    }

    // 对边界顶点，确保 vertex_to_half_edge_ 指向一条边界出发半边
    // 这样遍历时能正确处理边界
    for (i32 v = 0; v < vert_count; ++v) {
        i32 start = vertex_to_half_edge_[v];
        if (start == -1) continue;

        // 绕顶点旋转，检测是否存在边界
        i32 he = start;
        bool found_boundary = false;
        do {
            i32 prev_he = half_edges_[he].prev;
            if (half_edges_[prev_he].twin == -1) {
                found_boundary = true;
                break;
            }
            he = half_edges_[prev_he].twin;
        } while (he != start);

        if (found_boundary) {
            // 遍历 dir_edge_map 找从 v 出发且 twin==-1 的半边
            for (auto& [dk, idx] : dir_edge_map) {
                if (dk.from == v && half_edges_[idx].twin == -1) {
                    vertex_to_half_edge_[v] = idx;
                    break;
                }
            }
        }
    }
}

MeshTopology MeshTopology::from_triangles(i32 vertex_count,
                                           std::span<const std::array<i32, 3>> faces) {
    std::vector<std::vector<i32>> poly_faces;
    poly_faces.reserve(faces.size());
    for (const auto& tri : faces) {
        poly_faces.push_back({tri[0], tri[1], tri[2]});
    }
    MeshTopology topo;
    topo.build_topology(vertex_count, poly_faces);
    return topo;
}

MeshTopology MeshTopology::from_polygons(i32 vertex_count,
                                          std::span<const std::vector<i32>> faces) {
    std::vector<std::vector<i32>> poly_faces(faces.begin(), faces.end());
    MeshTopology topo;
    topo.build_topology(vertex_count, poly_faces);
    return topo;
}

i32 MeshTopology::edge_count() const {
    i32 boundary = 0;
    i32 paired = 0;
    for (const auto& he : half_edges_) {
        if (he.twin == -1) {
            ++boundary;
        } else {
            ++paired;
        }
    }
    // paired 半边成对，每对是一条内部边；boundary 半边各自是一条边界边
    return paired / 2 + boundary;
}

std::vector<i32> MeshTopology::vertex_faces(i32 v) const {
    std::vector<i32> result;
    if (v < 0 || v >= vertex_count_) return result;

    i32 start = vertex_to_half_edge_[v];
    if (start == -1) return result;

    // 从 start 出发，绕顶点收集面
    i32 he = start;
    do {
        if (half_edges_[he].face >= 0) {
            result.push_back(half_edges_[he].face);
        }
        i32 prev_he = half_edges_[he].prev;
        if (half_edges_[prev_he].twin == -1) {
            break;
        }
        he = half_edges_[prev_he].twin;
    } while (he != start);

    return result;
}

std::vector<i32> MeshTopology::vertex_neighbors(i32 v) const {
    std::vector<i32> result;
    if (v < 0 || v >= vertex_count_) return result;

    i32 start = vertex_to_half_edge_[v];
    if (start == -1) return result;

    std::unordered_set<i32> visited;
    i32 he = start;
    do {
        i32 target = half_edges_[he].vertex;
        if (visited.insert(target).second) {
            result.push_back(target);
        }
        i32 prev_he = half_edges_[he].prev;
        if (half_edges_[prev_he].twin == -1) {
            // 边界：收集入射边界半边的起点
            i32 prev_prev = half_edges_[prev_he].prev;
            i32 boundary_neighbor = half_edges_[prev_prev].vertex;
            if (visited.insert(boundary_neighbor).second) {
                result.push_back(boundary_neighbor);
            }
            break;
        }
        he = half_edges_[prev_he].twin;
    } while (he != start);

    return result;
}

std::vector<i32> MeshTopology::face_vertices(i32 f) const {
    std::vector<i32> result;
    if (f < 0 || f >= face_count_) return result;

    i32 start = face_to_half_edge_[f];
    if (start == -1) return result;

    i32 he = start;
    do {
        result.push_back(half_edges_[he].vertex);
        he = half_edges_[he].next;
    } while (he != start);

    return result;
}

std::vector<i32> MeshTopology::face_neighbors(i32 f) const {
    std::vector<i32> result;
    if (f < 0 || f >= face_count_) return result;

    i32 start = face_to_half_edge_[f];
    if (start == -1) return result;

    std::unordered_set<i32> visited;
    i32 he = start;
    do {
        if (half_edges_[he].twin != -1) {
            i32 neighbor_face = half_edges_[half_edges_[he].twin].face;
            if (neighbor_face >= 0 && neighbor_face != f) {
                if (visited.insert(neighbor_face).second) {
                    result.push_back(neighbor_face);
                }
            }
        }
        he = half_edges_[he].next;
    } while (he != start);

    return result;
}

bool MeshTopology::is_boundary_vertex(i32 v) const {
    if (v < 0 || v >= vertex_count_) return false;

    i32 start = vertex_to_half_edge_[v];
    if (start == -1) return true; // 孤立顶点视为边界

    i32 he = start;
    do {
        if (half_edges_[he].twin == -1) return true;
        i32 prev_he = half_edges_[he].prev;
        if (half_edges_[prev_he].twin == -1) return true;
        he = half_edges_[prev_he].twin;
    } while (he != start);

    return false;
}

bool MeshTopology::is_boundary_edge(i32 he) const {
    if (he < 0 || he >= static_cast<i32>(half_edges_.size())) return false;
    return half_edges_[he].twin == -1;
}

std::vector<std::vector<i32>> MeshTopology::boundary_loops() const {
    std::vector<std::vector<i32>> loops;
    std::unordered_set<i32> visited;

    for (i32 i = 0; i < static_cast<i32>(half_edges_.size()); ++i) {
        if (half_edges_[i].twin != -1) continue;
        if (visited.count(i)) continue;

        // 找到一条边界半边，沿边界走一圈
        std::vector<i32> loop;
        i32 he = i;
        do {
            visited.insert(he);
            loop.push_back(half_edges_[he].vertex);

            // 下一条边界半边：从 vertex(he) 出发，找一条 twin==-1 的半边
            // 沿 next 走到面的下一条半边，检查其 twin
            i32 next_he = half_edges_[he].next;
            while (half_edges_[next_he].twin != -1) {
                // 跳到 twin 面的下一条半边
                next_he = half_edges_[half_edges_[next_he].twin].next;
            }
            he = next_he;
        } while (he != i);

        loops.push_back(std::move(loop));
    }

    return loops;
}

i32 MeshTopology::euler_characteristic() const {
    return vertex_count_ - edge_count() + face_count_;
}

bool MeshTopology::is_manifold() const {
    // 检查每条有向边最多出现一次（已由构建保证）
    // 检查每个顶点的面扇形是否连通
    for (i32 v = 0; v < vertex_count_; ++v) {
        i32 start = vertex_to_half_edge_[v];
        if (start == -1) continue;

        // 统计从 v 出发的半边数
        i32 outgoing_count = 0;
        for (i32 i = 0; i < static_cast<i32>(half_edges_.size()); ++i) {
            // 半边 i 从某顶点出发到 vertex(i)
            // 半边 i 的起点 = vertex(prev(i))
            i32 prev_idx = half_edges_[i].prev;
            if (prev_idx >= 0 && half_edges_[prev_idx].vertex == v) {
                ++outgoing_count;
            }
        }

        // 通过扇形遍历能到达的半边数
        i32 fan_count = 0;
        i32 he = start;
        bool hit_boundary = false;
        do {
            ++fan_count;
            i32 prev_he = half_edges_[he].prev;
            if (half_edges_[prev_he].twin == -1) {
                hit_boundary = true;
                break;
            }
            he = half_edges_[prev_he].twin;
        } while (he != start);

        if (hit_boundary) {
            // 也从另一个方向遍历
            he = start;
            while (half_edges_[he].twin != -1) {
                he = half_edges_[half_edges_[he].twin].next;
                if (he == start) break;
                ++fan_count;
            }
        }

        if (fan_count != outgoing_count) return false;
    }

    // 检查每条边最多被两个面共享
    std::unordered_map<i64, i32> edge_face_count;
    for (const auto& he : half_edges_) {
        i32 v_to = he.vertex;
        i32 prev_idx = he.prev;
        if (prev_idx < 0) continue;
        i32 v_from = half_edges_[prev_idx].vertex;
        i64 key = (static_cast<i64>(std::min(v_from, v_to)) << 32) |
                  static_cast<i64>(std::max(v_from, v_to));
        edge_face_count[key]++;
    }
    for (auto& [key, count] : edge_face_count) {
        if (count > 2) return false;
    }

    return true;
}

} // namespace hola::geo
