// hola/node/node_presets.cpp - Node preset library implementation
#include "hola/node/node_presets.h"
#include "hola/node/node_serializer.h"
#include "hola/node/node_clipboard.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include <unordered_set>
#include <cmath>

namespace hola {

NodePresetLibrary& NodePresetLibrary::instance() {
    static NodePresetLibrary lib;
    return lib;
}

Result<void> NodePresetLibrary::save_preset(
    const std::string& name,
    const std::string& category,
    const NodeGraph& graph,
    const std::vector<u64>& selected_nodes) {

    if (name.empty()) {
        return Status::invalid_argument("Preset name is empty", "node_presets");
    }
    if (selected_nodes.empty()) {
        return Status::invalid_argument("No nodes selected for preset", "node_presets");
    }

    // Collect selected nodes and their internal connections
    std::unordered_set<u64> selected_set(selected_nodes.begin(), selected_nodes.end());
    std::vector<Node*> nodes;

    for (auto id : selected_nodes) {
        Node* n = graph.find_node(id);
        if (!n) {
            return Status::not_found(
                "Node not found: " + std::to_string(id), "node_presets");
        }
        nodes.push_back(n);
    }

    // Serialize the subgraph
    JsonWriter w;
    w.begin_object();

    w.key("nodes");
    w.begin_array();
    for (auto* node : nodes) {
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
                case ValueType::Bool:   w.value_bool(val.get<bool>()); break;
                case ValueType::Int:    w.value_i64(static_cast<i64>(val.get<i32>())); break;
                case ValueType::Float:  w.value_f64(static_cast<f64>(val.get<f32>())); break;
                case ValueType::String: w.value_string(val.get<std::string>()); break;
                default: w.value_null(); break;
            }
        }
        w.end_object(); // values
        w.end_object(); // node
    }
    w.end_array(); // nodes

    w.key("connections");
    w.begin_array();
    for (auto* node : nodes) {
        for (auto& inp : node->inputs()) {
            Node* src = node->input_connection(inp.id);
            if (!src) continue;
            if (selected_set.count(src->instance_id()) == 0) continue;
            w.begin_object();
            w.write("src_node", std::string_view(src->stable_id().to_string()));
            w.write("dst_node", std::string_view(node->stable_id().to_string()));
            w.write("dst_port", std::string_view(inp.id));
            w.end_object();
        }
    }
    w.end_array(); // connections

    w.end_object();

    NodePreset preset;
    preset.name = name;
    preset.category = category;
    preset.serialized_graph = w.to_string();

    presets_[name] = std::move(preset);
    return Result<void>{};
}

Result<std::vector<u64>> NodePresetLibrary::load_preset(
    const std::string& name, NodeGraph& graph) {

    auto it = presets_.find(name);
    if (it == presets_.end()) {
        return Status::not_found("Preset not found: " + name, "node_presets");
    }

    // Use the clipboard mechanism to paste the serialized graph
    auto& clipboard = NodeClipboard::instance();
    std::string saved_clipboard = clipboard.serialized_data();

    // Temporarily set clipboard to our preset data
    // We do this by directly deserializing the preset JSON
    JsonReader r(it->second.serialized_graph);
    auto& reg = NodeRegistry::instance();

    struct ParsedNode {
        std::string type_id;
        std::string old_stable_id;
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
        return Status::parse_error("Invalid preset data", "node_presets");
    }

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        std::string top_key(r.string_value());

        if (top_key == "nodes") {
            tok = r.next();
            if (tok != JsonReader::Token::ArrayBegin) { r.skip_value(); continue; }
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
                    else if (nk == "enabled") { tok = r.next(); pn.enabled = r.bool_value(); }
                    else if (nk == "name") { tok = r.next(); /* skip display name */ }
                    else if (nk == "values") {
                        tok = r.next();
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
                                    ve.bool_val = r.bool_value(); break;
                                case JsonReader::Token::Number:
                                    ve.float_val = r.number_value();
                                    ve.int_val = r.integer_value();
                                    ve.kind = (ve.float_val == static_cast<f64>(ve.int_val) &&
                                               ve.float_val == std::floor(ve.float_val))
                                        ? ParsedNode::ValEntry::Kind::Int
                                        : ParsedNode::ValEntry::Kind::Float;
                                    break;
                                case JsonReader::Token::String:
                                    ve.kind = ParsedNode::ValEntry::Kind::String;
                                    ve.string_val = std::string(r.string_value()); break;
                                default:
                                    ve.kind = ParsedNode::ValEntry::Kind::Null; break;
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
            tok = r.next();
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

    // Create nodes with fresh IDs
    std::unordered_map<std::string, Node*> id_map;
    std::vector<u64> new_ids;

    for (auto& pn : parsed_nodes) {
        auto result = reg.create(pn.type_id);
        if (!result.ok()) continue;

        auto node = std::move(result.value());
        node->set_enabled(pn.enabled);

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

    for (auto& pc : parsed_conns) {
        auto src_it = id_map.find(pc.src_node);
        auto dst_it = id_map.find(pc.dst_node);
        if (src_it == id_map.end() || dst_it == id_map.end()) continue;
        Node::connect(src_it->second, dst_it->second, pc.dst_port);
    }

    return new_ids;
}

std::vector<const NodePreset*> NodePresetLibrary::list_presets() const {
    std::vector<const NodePreset*> result;
    result.reserve(presets_.size());
    for (auto& [name, preset] : presets_) {
        result.push_back(&preset);
    }
    return result;
}

std::vector<const NodePreset*> NodePresetLibrary::list_by_category(
    const std::string& category) const {
    std::vector<const NodePreset*> result;
    for (auto& [name, preset] : presets_) {
        if (preset.category == category) {
            result.push_back(&preset);
        }
    }
    return result;
}

const NodePreset* NodePresetLibrary::find_preset(const std::string& name) const {
    auto it = presets_.find(name);
    return it != presets_.end() ? &it->second : nullptr;
}

bool NodePresetLibrary::has_preset(const std::string& name) const {
    return presets_.count(name) > 0;
}

i32 NodePresetLibrary::preset_count() const {
    return static_cast<i32>(presets_.size());
}

Result<void> NodePresetLibrary::delete_preset(const std::string& name) {
    auto it = presets_.find(name);
    if (it == presets_.end()) {
        return Status::not_found("Preset not found: " + name, "node_presets");
    }
    presets_.erase(it);
    return Result<void>{};
}

void NodePresetLibrary::clear() {
    presets_.clear();
}

Result<void> NodePresetLibrary::register_chain_preset(
    const std::string& name,
    const std::string& category,
    const std::string& description,
    const std::vector<std::string>& node_type_ids,
    const std::vector<std::pair<i32, i32>>& connections) {

    auto& reg = NodeRegistry::instance();

    // Create a temporary graph with the chain
    NodeGraph temp_graph;
    std::vector<Node*> created_nodes;
    std::vector<u64> node_ids;

    for (auto& type_id : node_type_ids) {
        auto result = reg.create(type_id);
        if (!result.ok()) {
            return result.error().with_context(
                "Failed to create node for preset '" + name + "': " + type_id);
        }
        auto node = std::move(result.value());
        created_nodes.push_back(node.get());
        node_ids.push_back(node->instance_id());
        temp_graph.add_node(std::move(node));
    }

    // Establish connections
    for (auto& [src_idx, dst_idx] : connections) {
        if (src_idx < 0 || src_idx >= static_cast<i32>(created_nodes.size()) ||
            dst_idx < 0 || dst_idx >= static_cast<i32>(created_nodes.size())) {
            continue;
        }
        Node* src = created_nodes[src_idx];
        Node* dst = created_nodes[dst_idx];
        // Connect to the first connectable input of the destination
        for (auto& inp : dst->inputs()) {
            if (inp.is_connectable) {
                Node::connect(src, dst, inp.id);
                break;
            }
        }
    }

    // Save as preset
    auto save_result = save_preset(name, category, temp_graph, node_ids);
    if (!save_result.ok()) return save_result;

    // Set description
    auto it = presets_.find(name);
    if (it != presets_.end()) {
        it->second.description = description;
    }

    return Result<void>{};
}

void NodePresetLibrary::register_builtins() {
    // Color Correction: brightness_contrast -> hsl -> levels
    register_chain_preset(
        "Color Correction", "Color", "Basic color correction chain",
        {"color.brightness_contrast", "color.hsl", "color.levels"},
        {{0, 1}, {1, 2}});

    // Blur and Sharpen: gaussian_blur -> sharpen
    register_chain_preset(
        "Blur and Sharpen", "Filter", "Blur then sharpen for detail enhancement",
        {"filter.blur.gaussian", "filter.sharpen"},
        {{0, 1}});

    // Glow: duplicate path -> blur -> screen blend
    register_chain_preset(
        "Glow", "Effect", "Soft glow effect using blur and screen blend",
        {"filter.blur.gaussian", "blend.screen"},
        {{0, 1}});

    // Vignette: solid black -> blend (radial gradient mask concept)
    register_chain_preset(
        "Vignette", "Effect", "Vignette using solid black and blend",
        {"source.solid", "blend.multiply"},
        {{0, 1}});
}

} // namespace hola
