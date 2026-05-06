#include "plugin_extensions.h"
#include <cstring>

namespace hala {
namespace plugin {

// ExtensionFactory implementation
std::unique_ptr<AlgorithmExtension> ExtensionFactory::createAlgorithm(
    const char* name,
    const char* description,
    const char* category,
    AlgorithmExtension::AlgorithmFunc func)
{
    auto ext = std::make_unique<AlgorithmExtension>();
    ext->name = name;
    ext->description = description;
    ext->category = category;
    ext->execute = func;
    return ext;
}

std::unique_ptr<DataFormatExtension> ExtensionFactory::createDataFormat(
    const char* name,
    const char* description,
    const char* file_extension,
    const char* mime_type,
    DataFormatExtension::ReadFunc read_func,
    DataFormatExtension::WriteFunc write_func)
{
    auto ext = std::make_unique<DataFormatExtension>();
    ext->name = name;
    ext->description = description;
    ext->file_extension = file_extension;
    ext->mime_type = mime_type;
    ext->read = read_func;
    ext->write = write_func;
    return ext;
}

std::unique_ptr<VisualizationExtension> ExtensionFactory::createVisualization(
    const char* name,
    const char* description,
    const char* type,
    VisualizationExtension::RenderFunc render_func)
{
    auto ext = std::make_unique<VisualizationExtension>();
    ext->name = name;
    ext->description = description;
    ext->type = type;
    ext->render = render_func;
    return ext;
}

std::unique_ptr<UIExtension> ExtensionFactory::createUI(
    const char* name,
    const char* description,
    const char* location,
    UIExtension::CreateFunc create_func)
{
    auto ext = std::make_unique<UIExtension>();
    ext->name = name;
    ext->description = description;
    ext->location = location;
    ext->create = create_func;
    return ext;
}

} // namespace plugin
} // namespace hala
