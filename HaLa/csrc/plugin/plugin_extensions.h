#ifndef HALA_PLUGIN_EXTENSIONS_H
#define HALA_PLUGIN_EXTENSIONS_H

#include "plugin_api.h"
#include <functional>
#include <vector>
#include <memory>

namespace hala {
namespace plugin {

// Algorithm extension point
struct AlgorithmExtension {
    const char* name;
    const char* description;
    const char* category;

    // Algorithm function signature
    using AlgorithmFunc = std::function<int(const void* input, size_t input_size,
                                           void* output, size_t* output_size)>;
    AlgorithmFunc execute;

    // Metadata
    struct Parameter {
        const char* name;
        const char* type;
        const char* description;
        bool required;
    };
    std::vector<Parameter> parameters;
};

// Data format extension point
struct DataFormatExtension {
    const char* name;
    const char* description;
    const char* file_extension;
    const char* mime_type;

    // Read/write functions
    using ReadFunc = std::function<int(const char* filename, void** data, size_t* size)>;
    using WriteFunc = std::function<int(const char* filename, const void* data, size_t size)>;

    ReadFunc read;
    WriteFunc write;

    // Format validation
    using ValidateFunc = std::function<bool(const void* data, size_t size)>;
    ValidateFunc validate;
};

// Visualization extension point
struct VisualizationExtension {
    const char* name;
    const char* description;
    const char* type;  // "2d", "3d", "chart", etc.

    // Rendering function
    using RenderFunc = std::function<int(const void* data, size_t size,
                                        void* render_target)>;
    RenderFunc render;

    // Configuration
    struct Config {
        int width;
        int height;
        const char* color_scheme;
        bool interactive;
    };

    using ConfigureFunc = std::function<void(const Config& config)>;
    ConfigureFunc configure;
};

// UI extension point
struct UIExtension {
    const char* name;
    const char* description;
    const char* location;  // "menu", "toolbar", "panel", etc.

    // UI creation
    using CreateFunc = std::function<void*(void* parent)>;
    CreateFunc create;

    // Event handlers
    using EventHandler = std::function<void(const char* event, void* data)>;
    EventHandler on_event;

    // Lifecycle
    using DestroyFunc = std::function<void(void* widget)>;
    DestroyFunc destroy;
};

// Custom extension base
struct CustomExtension {
    const char* name;
    const char* description;
    const char* type;
    void* data;

    // Generic function pointer
    using GenericFunc = void(*)(void*);
    GenericFunc function;
};

// Extension factory helpers
class ExtensionFactory {
public:
    // Create algorithm extension
    static std::unique_ptr<AlgorithmExtension> createAlgorithm(
        const char* name,
        const char* description,
        const char* category,
        AlgorithmExtension::AlgorithmFunc func
    );

    // Create data format extension
    static std::unique_ptr<DataFormatExtension> createDataFormat(
        const char* name,
        const char* description,
        const char* file_extension,
        const char* mime_type,
        DataFormatExtension::ReadFunc read_func,
        DataFormatExtension::WriteFunc write_func
    );

    // Create visualization extension
    static std::unique_ptr<VisualizationExtension> createVisualization(
        const char* name,
        const char* description,
        const char* type,
        VisualizationExtension::RenderFunc render_func
    );

    // Create UI extension
    static std::unique_ptr<UIExtension> createUI(
        const char* name,
        const char* description,
        const char* location,
        UIExtension::CreateFunc create_func
    );
};

// Extension registry for specific types
template<typename T>
class TypedExtensionRegistry {
public:
    bool registerExtension(const std::string& name, std::unique_ptr<T> extension) {
        if (extensions_.find(name) != extensions_.end()) {
            return false;
        }
        extensions_[name] = std::move(extension);
        return true;
    }

    bool unregisterExtension(const std::string& name) {
        return extensions_.erase(name) > 0;
    }

    T* getExtension(const std::string& name) {
        auto it = extensions_.find(name);
        return (it != extensions_.end()) ? it->second.get() : nullptr;
    }

    std::vector<std::string> getExtensionNames() const {
        std::vector<std::string> names;
        for (const auto& pair : extensions_) {
            names.push_back(pair.first);
        }
        return names;
    }

    size_t getExtensionCount() const {
        return extensions_.size();
    }

private:
    std::map<std::string, std::unique_ptr<T>> extensions_;
};

// Predefined extension point names
namespace ExtensionPoints {
    constexpr const char* ALGORITHM = "hala.extension.algorithm";
    constexpr const char* DATA_FORMAT = "hala.extension.data_format";
    constexpr const char* VISUALIZATION = "hala.extension.visualization";
    constexpr const char* UI = "hala.extension.ui";
    constexpr const char* CUSTOM = "hala.extension.custom";
}

// Algorithm categories
namespace AlgorithmCategories {
    constexpr const char* NUMERIC = "numeric";
    constexpr const char* LINEAR_ALGEBRA = "linalg";
    constexpr const char* OPTIMIZATION = "optimization";
    constexpr const char* SIGNAL_PROCESSING = "signal";
    constexpr const char* IMAGE_PROCESSING = "image";
    constexpr const char* MACHINE_LEARNING = "ml";
    constexpr const char* STATISTICS = "stats";
    constexpr const char* GRAPH = "graph";
    constexpr const char* CUSTOM = "custom";
}

} // namespace plugin
} // namespace hala

#endif // HALA_PLUGIN_EXTENSIONS_H
