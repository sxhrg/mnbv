#include "hola/scene3d/scene_graph.h"
#include <cmath>
#include <algorithm>

namespace hola::scene3d {

// ============================================================================
// Transform3D
// ============================================================================

algo::Mat4 Transform3D::to_matrix() const {
    constexpr f32 deg2rad = 3.14159265358979323846f / 180.0f;
    auto t = algo::Mat4::translation(position.x, position.y, position.z);
    auto rx = algo::Mat4::rotation_x(rotation.x * deg2rad);
    auto ry = algo::Mat4::rotation_y(rotation.y * deg2rad);
    auto rz = algo::Mat4::rotation_z(rotation.z * deg2rad);
    auto s = algo::Mat4::scale(scale.x, scale.y, scale.z);
    return t * rz * ry * rx * s;
}

Transform3D Transform3D::identity() {
    return {};
}

// ============================================================================
// SceneNode
// ============================================================================

SceneNode::SceneNode(std::string name) : name_(std::move(name)) {}

algo::Mat4 SceneNode::world_matrix() const {
    algo::Mat4 local = transform_.to_matrix();
    if (parent_) {
        return parent_->world_matrix() * local;
    }
    return local;
}

void SceneNode::add_child(std::shared_ptr<SceneNode> child) {
    if (!child) return;
    child->parent_ = this;
    children_.push_back(std::move(child));
}

void SceneNode::remove_child(const std::string& name) {
    auto it = std::remove_if(children_.begin(), children_.end(),
        [&](const std::shared_ptr<SceneNode>& c) {
            if (c->name() == name) {
                c->parent_ = nullptr;
                return true;
            }
            return false;
        });
    children_.erase(it, children_.end());
}

SceneNode* SceneNode::find_child(const std::string& name) const {
    for (auto& c : children_) {
        if (c->name() == name) return c.get();
    }
    return nullptr;
}

// ============================================================================
// Scene
// ============================================================================

Scene::Scene() : root_(std::make_shared<SceneNode>("root")) {}

static SceneNode* find_in_subtree(const SceneNode& node, const std::string& name) {
    for (auto& c : node.children()) {
        if (c->name() == name) return c.get();
        auto* found = find_in_subtree(*c, name);
        if (found) return found;
    }
    return nullptr;
}

SceneNode* Scene::find(const std::string& name) const {
    if (root_->name() == name) return root_.get();
    return find_in_subtree(*root_, name);
}

i32 Scene::node_count() const {
    return count_nodes(*root_);
}

std::vector<SceneNode*> Scene::nodes_of_type(SceneNode::Type type) const {
    std::vector<SceneNode*> out;
    collect_nodes(*root_, type, out);
    return out;
}

void Scene::collect_nodes(const SceneNode& node, SceneNode::Type type, std::vector<SceneNode*>& out) const {
    if (node.type() == type) {
        out.push_back(const_cast<SceneNode*>(&node));
    }
    for (auto& c : node.children()) {
        collect_nodes(*c, type, out);
    }
}

i32 Scene::count_nodes(const SceneNode& node) const {
    i32 count = 1;
    for (auto& c : node.children()) {
        count += count_nodes(*c);
    }
    return count;
}

} // namespace hola::scene3d
