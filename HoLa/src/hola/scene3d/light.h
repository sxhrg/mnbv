#pragma once
#include "hola/scene3d/scene_graph.h"

namespace hola::scene3d {

class Light : public SceneNode {
public:
    explicit Light(std::string name);
    Type type() const override { return Type::Light; }

    enum class LightType { Directional, Point, Spot, Ambient };

    LightType light_type() const { return light_type_; }
    void set_light_type(LightType t) { light_type_ = t; }

    algo::Vec3 color{1, 1, 1};
    f32 intensity = 1.0f;

    // Point/Spot light
    f32 range = 10.0f;
    f32 attenuation_constant = 1.0f;
    f32 attenuation_linear = 0.09f;
    f32 attenuation_quadratic = 0.032f;

    // Spot light
    f32 inner_cone_deg = 30.0f;
    f32 outer_cone_deg = 45.0f;

    bool cast_shadows = false;

private:
    LightType light_type_ = LightType::Point;
};

} // namespace hola::scene3d
