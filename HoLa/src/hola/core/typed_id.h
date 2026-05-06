// hola/core/typed_id.h - compile-time type-safe ID wrapper
#pragma once

#include "hola/core/stable_id.h"
#include <functional>

namespace hola {

// TypedId<Tag> wraps StableId with compile-time type safety.
// Different tag types produce incompatible ID types.
template <typename Tag>
class TypedId {
public:
    TypedId() = default;
    explicit TypedId(StableId id) : id_(id) {}

    static TypedId generate() { return TypedId(StableId::generate()); }

    const StableId& raw() const { return id_; }
    bool is_nil() const { return id_.is_nil(); }
    std::string to_string() const { return id_.to_string(); }

    static Result<TypedId> parse(std::string_view s) {
        auto r = StableId::parse(s);
        if (!r) return r.error();
        return TypedId(r.value());
    }

    bool operator==(const TypedId& other) const { return id_ == other.id_; }
    auto operator<=>(const TypedId& other) const { return id_ <=> other.id_; }

private:
    StableId id_;
};

// Common tag types
struct NodeIdTag {};
struct ClipIdTag {};
struct TrackIdTag {};
struct SequenceIdTag {};
struct ProjectIdTag {};
struct MediaIdTag {};
struct EffectIdTag {};
struct LayerIdTag {};

// Common typed IDs
using NodeId = TypedId<NodeIdTag>;
using ClipId = TypedId<ClipIdTag>;
using TrackId = TypedId<TrackIdTag>;
using SequenceId = TypedId<SequenceIdTag>;
using ProjectId = TypedId<ProjectIdTag>;
using MediaId = TypedId<MediaIdTag>;
using EffectId = TypedId<EffectIdTag>;
using LayerId = TypedId<LayerIdTag>;

// Hash support for TypedId
template <typename Tag>
struct TypedIdHash {
    size_t operator()(const TypedId<Tag>& id) const noexcept {
        return StableIdHash{}(id.raw());
    }
};

} // namespace hola

// std::hash specialization for use in standard unordered containers
template <typename Tag>
struct std::hash<hola::TypedId<Tag>> {
    size_t operator()(const hola::TypedId<Tag>& id) const noexcept {
        return hola::StableIdHash{}(id.raw());
    }
};
