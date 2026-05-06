// hola/ofx/ofx_host.h - OpenFX 宿主实现
// 借鉴 Natron 的 OFX 宿主 + OpenFX HostSupport 库
// 实现 Suite 机制（函数指针表）以支持第三方 OFX 插件
#pragma once

#include "hola/core/types.h"
#include "hola/core/signal.h"
#include "hola/gpu/gpu_device.h"
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>

namespace hola {

// ---- OFX 属性系统 ----
// 借鉴 OpenFX OfxPropertySuiteV1: 字符串键值对的通用属性访问
class OfxPropertySet {
public:
    void set_string(const std::string& key, const std::string& value, i32 index = 0);
    void set_int(const std::string& key, i32 value, i32 index = 0);
    void set_double(const std::string& key, f64 value, i32 index = 0);
    void set_pointer(const std::string& key, void* value, i32 index = 0);

    std::string get_string(const std::string& key, i32 index = 0) const;
    i32         get_int(const std::string& key, i32 index = 0) const;
    f64         get_double(const std::string& key, i32 index = 0) const;
    void*       get_pointer(const std::string& key, i32 index = 0) const;

    i32 dimension(const std::string& key) const;
    bool has(const std::string& key) const;

private:
    struct Value {
        enum Type { String, Int, Double, Pointer } type;
        std::string str_val;
        i32         int_val = 0;
        f64         dbl_val = 0.0;
        void*       ptr_val = nullptr;
    };
    std::map<std::string, std::vector<Value>> props_;
};

// ---- OFX 参数定义 ----
struct OfxParamDef {
    enum class Type {
        Boolean, Integer, Double, Double2D, Double3D,
        String, Choice, RGBA, RGB, Group, Page, Custom,
    };

    std::string name;
    std::string label;
    std::string hint;
    Type        type = Type::Double;
    OfxPropertySet properties;
};

// ---- OFX 插件描述 ----
struct OfxPluginDesc {
    std::string identifier;     // 如 "uk.co.company.myPlugin"
    std::string label;
    std::string group;
    i32         version_major = 0;
    i32         version_minor = 0;

    // 支持的上下文
    std::vector<std::string> contexts; // "OfxImageEffectContextFilter" 等

    // 输入/输出 clip 定义
    struct ClipDef {
        std::string name;       // "Source", "Mask", "Output"
        bool        optional = false;
        bool        supports_alpha = true;
    };
    std::vector<ClipDef> clips;

    // 参数定义
    std::vector<OfxParamDef> params;

    // GPU 支持
    bool supports_opengl = false;
    bool supports_cuda = false;
    bool supports_metal = false;
    bool supports_opencl = false;
};

// ---- OFX 插件实例 ----
class OfxPluginInstance {
public:
    virtual ~OfxPluginInstance() = default;

    virtual const OfxPluginDesc& desc() const = 0;

    // 参数访问
    virtual void set_param_double(const std::string& name, f64 value) = 0;
    virtual void set_param_int(const std::string& name, i32 value) = 0;
    virtual void set_param_bool(const std::string& name, bool value) = 0;
    virtual void set_param_string(const std::string& name, const std::string& value) = 0;

    virtual f64         get_param_double(const std::string& name) const = 0;
    virtual i32         get_param_int(const std::string& name) const = 0;
    virtual bool        get_param_bool(const std::string& name) const = 0;
    virtual std::string get_param_string(const std::string& name) const = 0;

    // 渲染
    struct RenderArgs {
        f64         time = 0.0;
        i32         render_x1 = 0, render_y1 = 0;
        i32         render_x2 = 0, render_y2 = 0;
        f64         render_scale_x = 1.0;
        f64         render_scale_y = 1.0;
        bool        is_sequential = false;
        bool        use_gpu = false;
    };

    virtual bool render(const RenderArgs& args) = 0;

    // 区域查询
    struct RegionOfDefinition {
        f64 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    };
    virtual RegionOfDefinition get_region_of_definition(f64 time) = 0;

    // 生命周期
    virtual bool create_instance() = 0;
    virtual void destroy_instance() = 0;
};

using OfxPluginInstancePtr = std::shared_ptr<OfxPluginInstance>;

// ---- OFX 宿主 ----
class OfxHost {
public:
    OfxHost();
    ~OfxHost();

    // 扫描插件目录
    void scan_plugins(const std::string& directory);
    void scan_default_paths();

    // 已发现的插件
    const std::vector<OfxPluginDesc>& available_plugins() const { return plugins_; }

    // 按标识符查找
    const OfxPluginDesc* find_plugin(const std::string& identifier) const;

    // 创建插件实例
    OfxPluginInstancePtr create_instance(const std::string& identifier,
                                          const std::string& context = "OfxImageEffectContextFilter");

    // 宿主属性
    void set_gpu_device(GpuDevice* gpu) { gpu_ = gpu; }

    // 信号
    Signal<const std::string&> plugin_loaded;
    Signal<const std::string&> plugin_error;

private:
    struct LoadedPlugin {
        std::string     path;       // .ofx 文件路径
        void*           handle = nullptr;  // dlopen/LoadLibrary 句柄
        OfxPluginDesc   desc;
    };

    bool load_plugin_binary(const std::string& path);
    void setup_host_properties();

    std::vector<OfxPluginDesc>  plugins_;
    std::vector<LoadedPlugin>   loaded_;
    OfxPropertySet              host_props_;
    GpuDevice*                  gpu_ = nullptr;
};

} // namespace hola
