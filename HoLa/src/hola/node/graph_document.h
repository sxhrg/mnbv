#pragma once

#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/node/graph.h"
#include "hola/node/object_model.h"

#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::node {

struct GraphDocumentVersionSnapshot {
    VersionBoundary version;
    std::string display_name = "GraphDocument";
    std::shared_ptr<::hola::NodeGraph> graph;
    StableId output_node_id;
    ObjectLifecycleRoute lifecycle_route;

    bool has_graph() const { return static_cast<bool>(graph); }
    Result<void> validate(const StableId& object_id) const;
};

class GraphDocument {
public:
    GraphDocument();
    explicit GraphDocument(std::string display_name);
    GraphDocument(std::shared_ptr<::hola::NodeGraph> graph, std::string display_name);

    const StableId& object_id() const { return object_id_; }
    const VersionBoundary& version() const { return version_; }
    const std::vector<VersionBoundary>& archived_versions() const { return archived_versions_; }
    const std::vector<GraphDocumentVersionSnapshot>& archived_version_snapshots() const {
        return archived_version_snapshots_;
    }

    const VersionBoundary* find_version(const StableId& version_id) const;
    Result<ObjectRef> version_ref(const StableId& version_id) const;
    Result<GraphDocumentVersionSnapshot> version_snapshot(const StableId& version_id) const;
    GraphDocumentVersionSnapshot current_version_snapshot() const;
    Result<void> fork_version(std::string_view label = {});

    const std::string& display_name() const { return display_name_; }
    void set_display_name(std::string display_name);

    const std::shared_ptr<::hola::NodeGraph>& graph() const { return graph_; }
    void set_graph(std::shared_ptr<::hola::NodeGraph> graph);

    StableId output_node_id() const;
    Result<void> set_output_node(const StableId& node_id);
    void clear_output_node();

    void set_lifecycle_route(ObjectLifecycleRoute route);
    const ObjectLifecycleRoute& lifecycle_route() const { return route_; }

    ObjectRef to_ref() const;
    Result<void> validate() const;

    Signal<> changed;

private:
    GraphDocumentVersionSnapshot capture_version_snapshot() const;
    const GraphDocumentVersionSnapshot* find_archived_version_snapshot(
        const StableId& version_id) const;
    GraphDocumentVersionSnapshot* find_archived_version_snapshot(
        const StableId& version_id);

    StableId object_id_;
    VersionBoundary version_;
    std::vector<VersionBoundary> archived_versions_;
    std::vector<GraphDocumentVersionSnapshot> archived_version_snapshots_;
    std::string display_name_ = "GraphDocument";
    std::shared_ptr<::hola::NodeGraph> graph_;
    StableId output_node_id_;
    ObjectLifecycleRoute route_;
};

class GraphDocumentRegistry {
public:
    GraphDocumentRegistry() = default;

    std::shared_ptr<GraphDocument> create_document(std::string display_name = "GraphDocument");
    std::shared_ptr<GraphDocument> create_document(std::shared_ptr<::hola::NodeGraph> graph,
                                                   std::string display_name = "GraphDocument");
    std::shared_ptr<GraphDocument> find(const StableId& object_id) const;
    Result<void> remove(const StableId& object_id);
    std::vector<std::shared_ptr<GraphDocument>> all_documents() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<StableId, std::shared_ptr<GraphDocument>, StableIdHash> documents_;
};

void register_graph_document_types();

} // namespace hola::node
