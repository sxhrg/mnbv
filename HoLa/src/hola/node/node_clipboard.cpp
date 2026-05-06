// hola/node/node_clipboard.cpp - Node graph clipboard operations
#include "hola/node/node_clipboard.h"
#include "hola/node/node_registry.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include <cmath>
#include <unordered_set>
#include <unordered_map>

namespace hola {

NodeClipboard& NodeClipboard::instance() {
    static NodeClipboard cb;
    return cb;
}

Result<void> NodeClipboard::copy_nodes(const NodeGraph& graph,
                                        const std::vector<u64>& node_ids) {
    if (node_ids.empty()) {
        return Status::invalid_argument("No nodes selected for copy", "node_clipboard");
    }

    // Collect the selected nodes
    std::unordered_set<u64> selected_set(node_ids.begin(), node_ids.end());
    std::vector<Node*> selected_nodes;

    for (auto id : node_ids) {
        Node* n = graph.find_node(id);
        if (!n) {
            return Status::not_found(
                "Node not found: " + std::to_string(id), "node_clipboard");
        }
        selected_nodes.push_back(n);
    }

    // Build a temporary subgraph containing only the selected nodes
    // and connections between them
    JsonWriter w;
    w.begin_object();

    // Write nodes
    w.key("nodes");
    w.begin_array();
    for (auto* node : selected_nodes) {
        w.begin_object();
        w.write("type_id", std::string_view(node->id()));
        w.write("stable_id", std::string_view(node->stable_id().to_string()));
        w.write("name", std::string_view(node->name()));
        w.write("enabled", node->is_enabled());

        w.key("values");
        w.begin_object();
        for (auto& inp : node->inputs()) {
            NodeValue val = node->get_value(inp.id);
            if (val.is_null()) continue;
            w.key(inp.id);
            switch (val.type) {
                case ValueType::Bool:
                    w.value_bool(val.get<bool>());
                    break;
                case ValueType::Int:
                    w.value_i64(static_cast<i64>(val.get<i32>()));
                    break;
                case ValueType::Float:
                    w.value_f64(static_cast<f64>(val.get<f32>()));
                    break;
                case ValueType::String:
                    w.value_string(val.get<std::string>());
                    break;
                default:
                    w.value_null();
                    break;
            }
        }
        w.end_object(); // values
        w.end_object(); // node
    }
    w.end_array(); // nodes

    // Write connections (only those between selected nodes)
    w.key("connections");
    w.begin_array();
    for (auto* node : selected_nodes) {
        for (auto& inp : node->inputs()) {
            Node* src = node->input_connection(inp.id);
            if (!src) continue;
            // Only include if source is also selected
            if (selected_set.count(src->instance_id()) == 0) continue;

            w.begin_object();
            w.write("src_node", std::string_view(src->stable_id().to_string()));
            w.write("src_port", std::string_view("output"));
            w.write("dst_node", std::string_view(node->stable_id().to_string()));
            w.write("dst_port", std::string_view(inp.id));
            w.end_object();
        }
    }
    w.end_array(); // connections

    w.end_object();
    clipboard_json_ = w.to_string();

    return Result<void>{};
}

Result<std::vector<u64>> NodeClipboard::paste_nodes(NodeGraph& graph) {
    if (!has_content()) {
        return Status::failed_precondition("Clipboard is empty", "node_clipboard");
    }

    // Deserialize the clipboard JSON into a temporary graph structure,
    // then create new nodes with fresh IDs in the target graph.
    JsonReader r(clipboard_json_);
    auto& reg = NodeRegistry::instance();

    struct ParsedNode {
        std::string type_id;
        std::string old_stable_id;
        std::string name;
        bool enabled = true;
        struct ValEntry {
            std::string key;
            enum class Kind { Null, Bool, Int, Float, String } kind = Kind::Null;
            bool bool_val = false;
            i64 int_val = 0;
            f64 float_val = 0;
            std::string string_val;
        };
        std::vector<ValEntry> values;
    };

    struct ParsedConn {
        std::string src_node;
        std::string dst_node;
        std::string dst_port;
    };

    std::vector<ParsedNode> parsed_nodes;
    std::vector<ParsedConn> parsed_conns;

    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Invalid clipboard data", "node_clipboard");
    }

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;

        std::string top_key(r.string_value());

        if (top_key == "nodes") {
            tok = r.next(); // ArrayBegin
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("Expected nodes array", "node_clipboard");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin) break;

                ParsedNode pn;
                while (true) {
                    tok = r.next();
                    if (tok == JsonReader::Token::ObjectEnd) break;
                    if (tok != JsonReader::Token::Key) break;
                    std::string nk(r.string_value());

                    if (nk == "type_id") { tok = r.next(); pn.type_id = std::string(r.string_value()); }
                    else if (nk == "stable_id") { tok = r.next(); pn.old_stable_id = std::string(r.string_value()); }
                    else if (nk == "name") { tok = r.next(); pn.name = std::string(r.string_value()); }
                    else if (nk == "enabled") { tok = r.next(); pn.enabled = r.bool_value(); }
                    else if (nk == "values") {
                        tok = r.next(); // ObjectBegin
                        if (tok != JsonReader::Token::ObjectBegin) { r.skip_value(); continue; }
                        while (true) {
                            tok = r.next();
                            if (tok == JsonReader::Token::ObjectEnd) break;
                            if (tok != JsonReader::Token::Key) break;
                            ParsedNode::ValEntry ve;
                            ve.key = std::string(r.string_value());
                            tok = r.next();
                            switch (tok) {
                                case JsonReader::Token::Bool:
                                    ve.kind = ParsedNode::ValEntry::Kind::Bool;
                                    ve.bool_val = r.bool_value();
                                    break;
                                case JsonReader::Token::Number:
                                    ve.float_val = r.number_value();
                                    ve.int_val = r.integer_value();
                                    if (ve.float_val == static_cast<f64>(ve.int_val) &&
                                        ve.float_val == std::floor(ve.float_val)) {
                                        ve.kind = ParsedNode::ValEntry::Kind::Int;
                                    } else {
                                        ve.kind = ParsedNode::ValEntry::Kind::Float;
                                    }
                                    break;
                                case JsonReader::Token::String:
                                    ve.kind = ParsedNode::ValEntry::Kind::String;
                                    ve.string_val = std::string(r.string_value());
                                    break;
                                default:
                                    ve.kind = ParsedNode::ValEntry::Kind::Null;
                                    break;
                            }
                            pn.values.push_back(std::move(ve));
                        }
                    } else {
                        r.skip_value();
                    }
                }
                parsed_nodes.push_back(std::move(pn));
            }
        } else if (top_key == "connections") {
            tok = r.next(); // ArrayBegin
            if (tok != JsonReader::Token::ArrayBegin) { r.skip_value(); continue; }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin) break;
                ParsedConn pc;
                while (true) {
                    tok = r.next();
                    if (tok == JsonReader::Token::ObjectEnd) break;
                    if (tok != JsonReader::Token::Key) break;
                    std::string ck(r.string_value());
                    tok = r.next();
                    if (ck == "src_node") pc.src_node = std::string(r.string_value());
                    else if (ck == "dst_node") pc.dst_node = std::string(r.string_value());
                    else if (ck == "dst_port") pc.dst_port = std::string(r.string_value());
                }
                parsed_conns.push_back(std::move(pc));
            }
        } else {
            r.skip_value();
        }
    }

    // Create new nodes with fresh IDs
    // old_stable_id -> new Node*
    std::unordered_map<std::string, Node*> id_map;
    std::vector<u64> new_ids;

    for (auto& pn : parsed_nodes) {
        auto result = reg.create(pn.type_id);
        if (!result.ok()) continue; // skip unknown types

        auto node = std::move(result.value());
        // New node gets a fresh stable_id automatically from constructor
        node->set_enabled(pn.enabled);

        // Restore values
        for (auto& ve : pn.values) {
            NodeValue nv;
            switch (ve.kind) {
                case ParsedNode::ValEntry::Kind::Bool:
                    nv = NodeValue(ValueType::Bool, ve.bool_val); break;
                case ParsedNode::ValEntry::Kind::Int:
                    nv = NodeValue(ValueType::Int, static_cast<i32>(ve.int_val)); break;
                case ParsedNode::ValEntry::Kind::Float:
                    nv = NodeValue(ValueType::Float, static_cast<f32>(ve.float_val)); break;
                case ParsedNode::ValEntry::Kind::String:
                    nv = NodeValue(ValueType::String, ve.string_val); break;
                default: continue;
            }
            node->set_value(ve.key, nv);
        }

        id_map[pn.old_stable_id] = node.get();
        new_ids.push_back(node->instance_id());
        graph.add_node(std::move(node));
    }

    // Restore connections between pasted nodes
    for (auto& pc : parsed_conns) {
        auto src_it = id_map.find(pc.src_node);
        auto dst_it = id_map.find(pc.dst_node);
        if (src_it == id_map.end() || dst_it == id_map.end()) continue;
        Node::connect(src_it->second, dst_it->second, pc.dst_port);
    }

    return new_ids;
}

Result<void> NodeClipboard::cut_nodes(NodeGraph& graph,
                                       const std::vector<u64>& node_ids) {
    // Copy first
    auto copy_result = copy_nodes(graph, node_ids);
    if (!copy_result.ok()) return copy_result;

    // Then remove from graph
    for (auto id : node_ids) {
        Node* n = graph.find_node(id);
        if (n) {
            graph.remove_node(n);
        }
    }

    return Result<void>{};
}

bool NodeClipboard::has_content() const {
    return !clipboard_json_.empty();
}

void NodeClipboard::clear() {
    clipboard_json_.clear();
}

} // namespace hola
