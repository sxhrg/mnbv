#pragma once

#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/node/object_model.h"
#include "hola/ofx/effect_bridge.h"

#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ofx {

struct OfxChainEntry {
    StableId entry_id = StableId::generate();
    ::hola::PluginInfo plugin;
    std::string serialized_params;
    std::string preset_name;
    bool enabled = true;

    Result<void> validate() const;
};

struct OfxChainVersionSnapshot {
    node::VersionBoundary version;
    std::string display_name = "OfxChain";
    std::vector<OfxChainEntry> entries;
    node::ObjectLifecycleRoute lifecycle_route;

    Result<void> validate(const StableId& object_id) const;
};

class OfxChain {
public:
    OfxChain();
    explicit OfxChain(std::string display_name);

    const StableId& object_id() const { return object_id_; }
    const node::VersionBoundary& version() const { return version_; }
    const std::vector<node::VersionBoundary>& archived_versions() const {
        return archived_versions_;
    }
    const std::vector<OfxChainVersionSnapshot>& archived_version_snapshots() const {
        return archived_version_snapshots_;
    }

    const node::VersionBoundary* find_version(const StableId& version_id) const;
    Result<node::ObjectRef> version_ref(const StableId& version_id) const;
    Result<OfxChainVersionSnapshot> version_snapshot(const StableId& version_id) const;
    OfxChainVersionSnapshot current_version_snapshot() const;
    Result<void> fork_version(std::string_view label = {});

    const std::string& display_name() const { return display_name_; }
    void set_display_name(std::string display_name);

    const std::vector<OfxChainEntry>& entries() const { return entries_; }
    bool has_entry(const StableId& entry_id) const;
    const OfxChainEntry* find_entry(const StableId& entry_id) const;
    OfxChainEntry* find_entry(const StableId& entry_id);

    Result<StableId> append_plugin(const ::hola::PluginInfo& plugin);
    Result<StableId> append_plugin_instance(const ::hola::PluginInstance& instance,
                                            std::string preset_name = {});
    Result<void> replace_entry(OfxChainEntry entry);
    Result<void> update_entry_from_instance(const StableId& entry_id,
                                            const ::hola::PluginInstance& instance,
                                            std::string preset_name = {});
    Result<void> remove_entry(const StableId& entry_id);
    Result<void> move_entry(const StableId& entry_id, size_t new_index);
    Result<void> set_entry_enabled(const StableId& entry_id, bool enabled);
    Result<void> set_entry_preset(const StableId& entry_id, std::string preset_name);

    Result<std::shared_ptr<::hola::PluginInstance>> instantiate_plugin(
        const StableId& entry_id) const;
    Result<std::vector<std::shared_ptr<::hola::PluginInstance>>> instantiate_plugins() const;
    Result<std::shared_ptr<::hola::OfxEffectBridge>> instantiate_bridge(
        const StableId& entry_id) const;
    Result<std::vector<std::shared_ptr<::hola::OfxEffectBridge>>> instantiate_bridges() const;

    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }

    node::ObjectRef to_ref() const;
    Result<void> validate() const;

    Signal<> changed;

private:
    OfxChainVersionSnapshot capture_version_snapshot() const;
    const OfxChainVersionSnapshot* find_archived_version_snapshot(
        const StableId& version_id) const;

    StableId object_id_;
    node::VersionBoundary version_;
    std::vector<node::VersionBoundary> archived_versions_;
    std::vector<OfxChainVersionSnapshot> archived_version_snapshots_;
    std::string display_name_ = "OfxChain";
    std::vector<OfxChainEntry> entries_;
    node::ObjectLifecycleRoute route_;
};

class OfxChainRegistry {
public:
    OfxChainRegistry() = default;

    std::shared_ptr<OfxChain> create_chain(std::string display_name = "OfxChain");
    std::shared_ptr<OfxChain> find(const StableId& object_id) const;
    Result<void> remove(const StableId& object_id);
    std::vector<std::shared_ptr<OfxChain>> all_chains() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<StableId, std::shared_ptr<OfxChain>, StableIdHash> chains_;
};

void register_ofx_chain_types();

} // namespace hola::ofx
