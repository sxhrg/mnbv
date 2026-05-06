#pragma once

#include "hola/algo/matrix.h"
#include "hola/core/types.h"

#include <memory>
#include <string>
#include <vector>

namespace hola::scene3d {

struct Transform3D {
    algo::Vec3 position{0.0f, 0.0f, 0.0f};
    algo::Vec3 rotation{0.0f, 0.0f, 0.0f};
    algo::Vec3 scale{1.0f, 1.0f, 1.0f};

    algo::Mat4 to_matrix() const;
    static Transform3D identity();
};

class SceneNode {
public:
    enum class Type : i32 {
        Empty = 0,
        Camera = 1,
        Light = 2,
        Mesh = 3,
        Particles = 4,
    };

    explicit SceneNode(std::string name = {});
    virtual ~SceneNode() = default;

    virtual Type type() const { return Type::Empty; }

    const std::string& name() const { return name_; }
    void set_name(std::string name) { name_ = std::move(name); }

    Transform3D& transform() { return transform_; }
    const Transform3D& transform() const { return transform_; }

    SceneNode* parent() const { return parent_; }

    std::vector<std::shared_ptr<SceneNode>>& children() { return children_; }
    const std::vector<std::shared_ptr<SceneNode>>& children() const { return children_; }

    algo::Mat4 world_matrix() const;

    void add_child(std::shared_ptr<SceneNode> child);
    void remove_child(const std::string& name);
    SceneNode* find_child(const std::string& name) const;

    bool visible = true;

protected:
    std::string name_;
    Transform3D transform_;
    SceneNode* parent_ = nullptr;
    std::vector<std::shared_ptr<SceneNode>> children_;
};

class Scene {
public:
    Scene();

    SceneNode& root() { return *root_; }
    const SceneNode& root() const { return *root_; }
    std::shared_ptr<SceneNode> root_ptr() const { return root_; }

    SceneNode* find(const std::string& name) const;
    i32 node_count() const;
    std::vector<SceneNode*> nodes_of_type(SceneNode::Type type) const;

private:
    void collect_nodes(const SceneNode& node, SceneNode::Type type, std::vector<SceneNode*>& out) const;
    i32 count_nodes(const SceneNode& node) const;

    std::shared_ptr<SceneNode> root_;
};

} // namespace hola::scene3d
