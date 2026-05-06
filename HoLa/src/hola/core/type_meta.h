// hola/core/type_meta.h - lightweight runtime type metadata and reflection
#pragma once

#include "hola/core/semantic_version.h"
#include "hola/core/status.h"

#include <cstddef>
#include <cstring>
#include <functional>
#include <mutex>
#include <new>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola {

constexpr u64 fnv1a_hash(const char* str) {
    u64 hash = 14695981039346656037ULL;
    while (*str != '\0') {
        hash ^= static_cast<u64>(*str);
        hash *= 1099511628211ULL;
        ++str;
    }
    return hash;
}

template <typename T>
constexpr const char* type_name_raw() {
#if defined(_MSC_VER)
    return __FUNCSIG__;
#elif defined(__clang__) || defined(__GNUC__)
    return __PRETTY_FUNCTION__;
#else
    return "unknown";
#endif
}

struct TypeId {
    u64 hash = 0;

    constexpr TypeId() = default;
    constexpr explicit TypeId(u64 value) : hash(value) {}

    constexpr bool operator==(const TypeId& other) const { return hash == other.hash; }
    constexpr bool operator!=(const TypeId& other) const { return hash != other.hash; }
    constexpr bool is_valid() const { return hash != 0; }
};

struct TypeIdHash {
    size_t operator()(const TypeId& id) const noexcept {
        return static_cast<size_t>(id.hash);
    }
};

template <typename T>
constexpr TypeId type_id_of() {
    return TypeId{fnv1a_hash(type_name_raw<T>())};
}

using PropertyGetter = std::function<void(const void* obj, void* out)>;
using PropertySetter = std::function<void(void* obj, const void* value)>;

struct PropertyMeta {
    std::string name;
    TypeId type_id;
    u32 offset = 0;
    u32 size = 0;
    PropertyGetter getter;
    PropertySetter setter;
    bool serializable = true;
};

struct TypeMeta {
    std::string name;
    TypeId id;
    u32 size = 0;
    u32 alignment = 0;
    SemanticVersion version{1, 0, 0};
    bool serializable = false;

    std::function<void(void*)> construct;
    std::function<void(void*)> destruct;

    std::vector<PropertyMeta> properties;

    const PropertyMeta* find_property(std::string_view prop_name) const;
    Status serialize(class JsonWriter& writer) const;
    static Result<TypeMeta> deserialize(class JsonReader& reader);
};

class TypeRegistry {
public:
    static TypeRegistry& instance();

    Status register_type(TypeMeta meta);
    const TypeMeta* find_by_id(TypeId id) const;
    const TypeMeta* find_by_name(std::string_view name) const;
    Result<const TypeMeta*> find_by_id_or_error(TypeId id) const;
    Result<const TypeMeta*> find_by_name_or_error(std::string_view name) const;
    Status serialize(class JsonWriter& writer) const;
    Result<size_t> deserialize(class JsonReader& reader, bool clear_existing = true);
    std::vector<const TypeMeta*> enumerate() const;
    size_t size() const;
    void clear();

private:
    TypeRegistry() = default;

    struct StringHash {
        using is_transparent = void;

        size_t operator()(std::string_view value) const noexcept {
            return std::hash<std::string_view>{}(value);
        }

        size_t operator()(const std::string& value) const noexcept {
            return std::hash<std::string>{}(value);
        }
    };

    mutable std::shared_mutex mutex_;
    std::unordered_map<TypeId, TypeMeta, TypeIdHash> by_id_;
    std::unordered_map<std::string, TypeId, StringHash, std::equal_to<>> by_name_;
};

template <typename T>
TypeMeta make_type_meta(std::string name, SemanticVersion ver = {1, 0, 0}) {
    TypeMeta meta;
    meta.name = std::move(name);
    meta.id = type_id_of<T>();
    meta.size = static_cast<u32>(sizeof(T));
    meta.alignment = static_cast<u32>(alignof(T));
    meta.version = ver;
    meta.serializable = true;

    if constexpr (std::is_default_constructible_v<T>) {
        meta.construct = [](void* ptr) { new (ptr) T(); };
    }

    if constexpr (std::is_destructible_v<T>) {
        meta.destruct = [](void* ptr) { static_cast<T*>(ptr)->~T(); };
    }

    return meta;
}

template <typename Obj, typename Field>
PropertyMeta make_property(std::string name,
                           Field Obj::*member_ptr,
                           bool serializable = true) {
    static_assert(std::is_standard_layout_v<Obj>,
                  "make_property requires a standard-layout owner type");
    static_assert(std::is_trivially_copyable_v<Field>,
                  "make_property requires a trivially copyable field type");

    PropertyMeta prop;
    prop.name = std::move(name);
    prop.type_id = type_id_of<Field>();

    alignas(Obj) unsigned char storage[sizeof(Obj)]{};
    auto* fake = reinterpret_cast<Obj*>(storage);
    prop.offset = static_cast<u32>(
        reinterpret_cast<const char*>(&(fake->*member_ptr)) -
        reinterpret_cast<const char*>(fake));
    prop.size = static_cast<u32>(sizeof(Field));
    prop.serializable = serializable;
    prop.getter = [member_ptr](const void* obj, void* out) {
        std::memcpy(out, &(static_cast<const Obj*>(obj)->*member_ptr), sizeof(Field));
    };
    prop.setter = [member_ptr](void* obj, const void* value) {
        std::memcpy(&(static_cast<Obj*>(obj)->*member_ptr), value, sizeof(Field));
    };
    return prop;
}

#define HOLA_REGISTER_TYPE(Type, ...) \
    namespace { \
    struct HolaAutoReg_##Type { \
        HolaAutoReg_##Type() { \
            auto meta = ::hola::make_type_meta<Type>(#Type __VA_OPT__(,) __VA_ARGS__); \
            ::hola::TypeRegistry::instance().register_type(std::move(meta)); \
        } \
    }; \
    static HolaAutoReg_##Type s_hola_auto_reg_##Type; \
    }

#define HOLA_REGISTER_PROPERTY(Type, meta_var, field, ...) \
    (meta_var).properties.push_back( \
        ::hola::make_property<Type>(#field, &Type::field __VA_OPT__(,) __VA_ARGS__))

} // namespace hola
