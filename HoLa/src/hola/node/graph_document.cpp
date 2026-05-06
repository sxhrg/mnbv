#include "hola/node/graph_document.h"

#include "hola/core/object_registry.h"
#include "hola/core/type_meta.h"

#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola::node {
namespace {

constexpr std::string_view kDomain = "node.graph_document";
constexpr std::string_view kTypeName = "hola.node.GraphDocument";
constexpr std::string_view kInterfaceName = "hola.node.graph_document";

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Graph document runtime metadata is best-effort.
    }
}

std::string normalize_display_name(std::string display_name) {
    if (display_name.empty()) {
        return "GraphDocument";
    }
    return display_name;
}

std::shared_ptr<::hola::NodeGraph> make_graph_if_missing(std::shared_ptr<::hola::NodeGraph> graph) {
    if (!graph) {
        graph = std::make_shared<::hola::NodeGraph>();
    }
    return graph;
}

StableId resolve_output_node_id(const ::hola::NodeGraph& graph, const StableId& preferred_output_id) {
    if (!preferred_output_id.is_nil() && graph.find_node(preferred_output_id) != nullptr) {
        return preferred_output_id;
    }
    if (graph.output() != nullptr) {
        return graph.output()->stable_id();
    }
    return {};
}

std::shared_ptr<::hola::NodeGraph> clone_graph(const std::shared_ptr<::hola::NodeGraph>& source) {
    auto clone = std::make_shared<::hola::NodeGraph>();
    if (!source) {
        return clone;
    }

    std::unordered_map<const ::hola::Node*, ::hola::Node*> node_map;
    node_map.reserve(source->nodes().size());

    for (const auto& original : source->nodes()) {
        if (!original) {
            continue;
        }

        auto copied = original->copy();
        if (!copied) {
            continue;
        }

        copied->restore_stable_id(original->stable_id());
        ::hola::Node* copied_raw = copied.get();
        node_map.emplace(original.get(), copied_raw);
        clone->add_node(std::move(copied));
    }

    for (const auto& original : source->nodes()) {
        if (!original) {
            continue;
        }

        auto dst_it = node_map.find(original.get());
        if (dst_it == node_map.end()) {
            continue;
        }

        for (const auto& input : original->inputs()) {
            ::hola::Node* upstream = original->input_connection(input.id);
            if (!upstream) {
                continue;
            }

            auto src_it = node_map.find(upstream);
            if (src_it == node_map.end()) {
                continue;
            }

            ::hola::Node::connect(src_it->second, dst_it->second, input.id);
        }
    }

    if (source->output() != nullptr) {
        auto output_it = node_map.find(source->output());
        if (output_it != node_map.end()) {
            clone->set_output(output_it->second);
        }
    }

    return clone;
}

Result<void> validate_output_binding(const ::hola::NodeGraph& graph, const StableId& output_node_id) {
    if (output_node_id.is_nil()) {
        if (graph.output() != nullptr) {
            return Status::failed_precondition(
                "graph output is set but document output_node_id is empty",
                std::string(kDomain));
        }
        return {};
    }

    ::hola::Node* output_node = graph.find_node(output_node_id);
    if (output_node == nullptr) {
        return Status::not_found("graph document output node is missing",
                                 std::string(kDomain));
    }

    if (graph.output() != output_node) {
        return Status::failed_precondition(
            "graph output does not match the document output node",
            std::string(kDomain));
    }

    return {};
}

} // namespace

Result<void> GraphDocumentVersionSnapshot::validate(const StableId& object_id) const {
    if (object_id.is_nil()) {
        return Status::invalid_argument("graph document snapshot requires a valid object id",
                                        std::string(kDomain));
    }
    if (!version.is_valid()) {
        return Status::failed_precondition("graph document snapshot version is invalid",
                                           std::string(kDomain));
    }
    if (!graph) {
        return Status::failed_precondition("graph document snapshot requires a graph",
                                           std::string(kDomain));
    }
    if (!graph->validate()) {
        return Status::failed_precondition("graph document snapshot graph contains a cycle",
                                           std::string(kDomain));
    }

    HOLA_TRY(validate_output_binding(*graph, output_node_id));

    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }

    auto ref = make_internal_ref(ObjectKind::NodeGraphDocument,
                                 object_id,
                                 version.version_id,
                                 kTypeName,
                                 kInterfaceName);
    HOLA_TRY(ref.validate());
    return {};
}

GraphDocument::GraphDocument()
    : GraphDocument("GraphDocument") {}

GraphDocument::GraphDocument(std::string display_name)
    : GraphDocument(std::make_shared<::hola::NodeGraph>(), std::move(display_name)) {}

GraphDocument::GraphDocument(std::shared_ptr<::hola::NodeGraph> graph, std::string display_name)
    : object_id_(StableId::generate())
    , version_(make_initial_version())
    , display_name_(normalize_display_name(std::move(display_name)))
    , graph_(make_graph_if_missing(std::move(graph))) {
    output_node_id_ = resolve_output_node_id(*graph_, {});
    if (!output_node_id_.is_nil()) {
        graph_->set_output(graph_->find_node(output_node_id_));
    }
}

const VersionBoundary* GraphDocument::find_version(const StableId& version_id) const {
    if (version_id.is_nil()) {
        return nullptr;
    }
    if (version_.version_id == version_id) {
        return &version_;
    }
    for (const auto& archived : archived_versions_) {
        if (archived.version_id == version_id) {
            return &archived;
        }
    }
    return nullptr;
}

Result<ObjectRef> GraphDocument::version_ref(const StableId& version_id) const {
    const VersionBoundary* boundary = find_version(version_id);
    if (boundary == nullptr) {
        return Status::not_found("graph document version was not found", std::string(kDomain));
    }

    auto ref = make_internal_ref(ObjectKind::NodeGraphDocument,
                                 object_id_,
                                 boundary->version_id,
                                 kTypeName,
                                 kInterfaceName);
    HOLA_TRY(ref.validate());
    return ref;
}

Result<GraphDocumentVersionSnapshot> GraphDocument::version_snapshot(const StableId& version_id) const {
    if (version_.version_id == version_id) {
        return current_version_snapshot();
    }

    if (const auto* snapshot = find_archived_version_snapshot(version_id)) {
        return *snapshot;
    }

    return Status::not_found("graph document version snapshot was not found",
                             std::string(kDomain));
}

GraphDocumentVersionSnapshot GraphDocument::current_version_snapshot() const {
    return capture_version_snapshot();
}

Result<void> GraphDocument::fork_version(std::string_view label) {
    HOLA_TRY(validate());

    GraphDocumentVersionSnapshot snapshot = capture_version_snapshot();
    HOLA_TRY(snapshot.validate(object_id_));

    archived_versions_.push_back(version_);
    archived_version_snapshots_.push_back(std::move(snapshot));
    version_ = make_next_version(version_, label);
    changed.emit();
    return {};
}

void GraphDocument::set_display_name(std::string display_name) {
    const std::string normalized = normalize_display_name(std::move(display_name));
    if (display_name_ == normalized) {
        return;
    }
    display_name_ = normalized;
    changed.emit();
}

void GraphDocument::set_graph(std::shared_ptr<::hola::NodeGraph> graph) {
    graph_ = make_graph_if_missing(std::move(graph));
    output_node_id_ = resolve_output_node_id(*graph_, output_node_id_);
    if (!output_node_id_.is_nil()) {
        graph_->set_output(graph_->find_node(output_node_id_));
    } else {
        graph_->set_output(nullptr);
    }
    changed.emit();
}

StableId GraphDocument::output_node_id() const {
    return resolve_output_node_id(*graph_, output_node_id_);
}

Result<void> GraphDocument::set_output_node(const StableId& node_id) {
    if (node_id.is_nil()) {
        return Status::invalid_argument("graph document output node id is empty",
                                        std::string(kDomain));
    }

    ::hola::Node* node = graph_->find_node(node_id);
    if (node == nullptr) {
        return Status::not_found("graph document output node was not found",
                                 std::string(kDomain));
    }

    output_node_id_ = node_id;
    graph_->set_output(node);
    changed.emit();
    return {};
}

void GraphDocument::clear_output_node() {
    if (output_node_id_.is_nil() && graph_->output() == nullptr) {
        return;
    }

    output_node_id_ = {};
    graph_->set_output(nullptr);
    changed.emit();
}

void GraphDocument::set_lifecycle_route(ObjectLifecycleRoute route) {
    route_ = std::move(route);
    changed.emit();
}

ObjectRef GraphDocument::to_ref() const {
    return make_internal_ref(ObjectKind::NodeGraphDocument,
                             object_id_,
                             version_.version_id,
                             kTypeName,
                             kInterfaceName);
}

Result<void> GraphDocument::validate() const {
    if (object_id_.is_nil()) {
        return Status::failed_precondition("graph document object id is invalid",
                                           std::string(kDomain));
    }
    if (!version_.is_valid()) {
        return Status::failed_precondition("graph document version is invalid",
                                           std::string(kDomain));
    }
    if (archived_versions_.size() != archived_version_snapshots_.size()) {
        return Status::failed_precondition("graph document archive metadata is inconsistent",
                                           std::string(kDomain));
    }
    if (!graph_) {
        return Status::failed_precondition("graph document requires a graph",
                                           std::string(kDomain));
    }
    if (!graph_->validate()) {
        return Status::failed_precondition("graph document graph contains a cycle",
                                           std::string(kDomain));
    }

    HOLA_TRY(validate_output_binding(*graph_, output_node_id_));

    if (route_.is_bound()) {
        HOLA_TRY(route_.validate());
    }

    for (size_t i = 0; i < archived_versions_.size(); ++i) {
        const auto& archived = archived_versions_[i];
        if (!archived.is_valid()) {
            return Status::failed_precondition("archived graph document version is invalid",
                                               std::string(kDomain));
        }
        if (i > 0) {
            HOLA_TRY(archived.validate_successor(archived_versions_[i - 1]));
        }

        const auto& snapshot = archived_version_snapshots_[i];
        if (snapshot.version.version_id != archived.version_id) {
            return Status::failed_precondition(
                "archived graph document snapshot version does not match its boundary",
                std::string(kDomain));
        }
        HOLA_TRY(snapshot.validate(object_id_));
    }

    if (!archived_versions_.empty()) {
        HOLA_TRY(version_.validate_successor(archived_versions_.back()));
    }

    return {};
}

GraphDocumentVersionSnapshot GraphDocument::capture_version_snapshot() const {
    GraphDocumentVersionSnapshot snapshot;
    snapshot.version = version_;
    snapshot.display_name = display_name_;
    snapshot.graph = clone_graph(graph_);
    snapshot.lifecycle_route = route_;
    snapshot.output_node_id = output_node_id();

    if (snapshot.graph) {
        if (snapshot.output_node_id.is_nil()) {
            snapshot.graph->set_output(nullptr);
        } else {
            snapshot.graph->set_output(snapshot.graph->find_node(snapshot.output_node_id));
        }
    }

    return snapshot;
}

const GraphDocumentVersionSnapshot* GraphDocument::find_archived_version_snapshot(
    const StableId& version_id) const {
    for (const auto& snapshot : archived_version_snapshots_) {
        if (snapshot.version.version_id == version_id) {
            return &snapshot;
        }
    }
    return nullptr;
}

GraphDocumentVersionSnapshot* GraphDocument::find_archived_version_snapshot(
    const StableId& version_id) {
    for (auto& snapshot : archived_version_snapshots_) {
        if (snapshot.version.version_id == version_id) {
            return &snapshot;
        }
    }
    return nullptr;
}

std::shared_ptr<GraphDocument> GraphDocumentRegistry::create_document(std::string display_name) {
    return create_document(std::make_shared<::hola::NodeGraph>(), std::move(display_name));
}

std::shared_ptr<GraphDocument> GraphDocumentRegistry::create_document(
    std::shared_ptr<::hola::NodeGraph> graph,
    std::string display_name) {
    register_graph_document_types();

    auto document = std::make_shared<GraphDocument>(std::move(graph), std::move(display_name));
    std::unique_lock lock(mutex_);
    documents_[document->object_id()] = document;
    ObjectRegistry::instance().register_object(document->object_id(), document);
    return document;
}

std::shared_ptr<GraphDocument> GraphDocumentRegistry::find(const StableId& object_id) const {
    std::shared_lock lock(mutex_);
    auto it = documents_.find(object_id);
    return it != documents_.end() ? it->second : nullptr;
}

Result<void> GraphDocumentRegistry::remove(const StableId& object_id) {
    if (object_id.is_nil()) {
        return Status::invalid_argument("graph document registry remove requires an object id",
                                        std::string(kDomain));
    }

    std::unique_lock lock(mutex_);
    auto it = documents_.find(object_id);
    if (it == documents_.end()) {
        return Status::not_found("graph document registry entry was not found",
                                 std::string(kDomain));
    }

    ObjectRegistry::instance().unregister(object_id);
    documents_.erase(it);
    return {};
}

std::vector<std::shared_ptr<GraphDocument>> GraphDocumentRegistry::all_documents() const {
    std::shared_lock lock(mutex_);
    std::vector<std::shared_ptr<GraphDocument>> result;
    result.reserve(documents_.size());
    for (const auto& [object_id, document] : documents_) {
        (void)object_id;
        result.push_back(document);
    }
    return result;
}

void register_graph_document_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_object_model_types();
        register_named_type<GraphDocumentVersionSnapshot>(
            "hola.node.GraphDocumentVersionSnapshot");
        register_named_type<GraphDocument>("hola.node.GraphDocument");
    });
}

} // namespace hola::node
