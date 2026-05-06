#pragma once
#include "hola/scene3d/scene_graph.h"
#include "hola/scene3d/camera.h"
#include "hola/scene3d/light.h"
#include "hola/scene3d/mesh.h"
#include "hola/scene3d/particles.h"
#include "hola/core/status.h"
#include <string>

namespace hola::scene3d {

// Serialize scene to JSON
Result<std::string> serialize_scene(const Scene& scene);

// Deserialize scene from JSON
Result<Scene> deserialize_scene(std::string_view json);

// Save/load to file
Result<void> save_scene(const Scene& scene, std::string_view path);
Result<Scene> load_scene(std::string_view path);

} // namespace hola::scene3d
