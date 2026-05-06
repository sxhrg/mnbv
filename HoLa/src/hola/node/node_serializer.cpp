#include "hola/node/node_serializer.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/file_io.h"
#include "hola/core/logger.h"
#include <cmath>
#include <sstream>

namespace hola {

// ---- Serialization ----

Result<std::string> serialize_graph(const NodeGraph& graph) {
    JsonWriter w;
    w.begin_object();

    // Write nodes array
    w.key("nodes");
    w.begin_array();
    for (auto& node : graph.nodes()) {
        w.begin_object();
        w.write("type_id", std::string_view(node->id()));
        w.write("instance_id", static_cast<i64>(node->instance_id()));
        w.write("stable_id", std::string_view(node->stable_id().to_string()));
        w.write("name", std::string_view(node->name()));
        w.write("enabled", node->is_enabled());

        // Write parameter values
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

    // Write connections array
    w.key("connections");
    w.begin_array();
    for (auto& node : graph.nodes()) {
        for (auto& inp : node->inputs()) {
            Node* src = node->input_connection(inp.id);
            if (!src) continue;
            w.begin_object();
            w.write("src_node", std::string_view(src->stable_id().to_string()));
            w.write("src_port", std::string_view("output"));
            w.write("dst_node", std::string_view(node->stable_id().to_string()));
            w.write("dst_port", std::string_view(inp.id));
            w.end_object();
        }
    }
    w.end_array(); // connections

    // Write output node reference
    if (graph.output()) {
        w.write("output_node", std::string_view(graph.output()->stable_id().to_string()));
    } else {
        w.write_null("output_node");
    }

    w.end_object();
    return w.to_string();
}

// ---- Deserialization helpers ----

struct ParsedNode {
    std::string type_id;
    std::string stable_id_str;
    std::string name;
    bool enabled = true;
    struct ValueEntry {
        std::string key;
        enum class Kind { Null, Bool, Int, Float, String } kind = Kind::Null;
        bool bool_val = false;
        i64 int_val = 0;
        f64 float_val = 0;
        std::string string_val;
    };
    std::vector<ValueEntry> values;
};

struct ParsedConnection {
    std::string src_node;
    std::string src_port;
    std::string dst_node;
    std::string dst_port;
};

Result<std::shared_ptr<NodeGraph>> deserialize_graph(std::string_view json) {
    JsonReader r(json);
    auto& reg = NodeRegistry::instance();

    std::vector<ParsedNode> parsed_nodes;
    std::vector<ParsedConnection> parsed_conns;
    std::string output_node_id;

    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected top-level object", "node_serializer");
    }

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in top-level object", "node_serializer");
        }

        std::string top_key(r.string_value());

        if (top_key == "nodes") {
            tok = r.next();
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("Expected nodes array", "node_serializer");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("Expected node object", "node_serializer");
                }

                ParsedNode pn;
                while (true) {
                    tok = r.next();
                    if (tok == JsonReader::Token::ObjectEnd) break;
                    if (tok != JsonReader::Token::Key) {
                        return Status::parse_error("Expected key in node object", "node_serializer");
                    }
                    std::string nk(r.string_value());

                    if (nk == "type_id") {
                        tok = r.next();
                        pn.type_id = std::string(r.string_value());
                    } else if (nk == "stable_id") {
                        tok = r.next();
                        pn.stable_id_str = std::string(r.string_value());
                    } else if (nk == "name") {
                        tok = r.next();
                        pn.name = std::string(r.string_value());
                    } else if (nk == "enabled") {
                        tok = r.next();
                        pn.enabled = r.bool_value();
                    } else if (nk == "instance_id") {
                        tok = r.next(); // skip, we don't restore instance_id
                    } else if (nk == "values") {
                        tok = r.next();
                        if (tok != JsonReader::Token::ObjectBegin) {
                            return Status::parse_error("Expected values object", "node_serializer");
                        }
                        while (true) {
                            tok = r.next();
                            if (tok == JsonReader::Token::ObjectEnd) break;
                            if (tok != JsonReader::Token::Key) {
                                return Status::parse_error("Expected key in values", "node_serializer");
                            }
                            ParsedNode::ValueEntry ve;
                            ve.key = std::string(r.string_value());
                            tok = r.next();
                            switch (tok) {
                                case JsonReader::Token::Bool:
                                    ve.kind = ParsedNode::ValueEntry::Kind::Bool;
                                    ve.bool_val = r.bool_value();
                                    break;
                                case JsonReader::Token::Number:
                                    // Try integer first
                                    ve.float_val = r.number_value();
                                    ve.int_val = r.integer_value();
                                    if (ve.float_val == static_cast<f64>(ve.int_val) &&
                                        ve.float_val == std::floor(ve.float_val)) {
                                        ve.kind = ParsedNode::ValueEntry::Kind::Int;
                                    } else {
                                        ve.kind = ParsedNode::ValueEntry::Kind::Float;
                                    }
                                    break;
                                case JsonReader::Token::String:
                                    ve.kind = ParsedNode::ValueEntry::Kind::String;
                                    ve.string_val = std::string(r.string_value());
                                    break;
                                case JsonReader::Token::Null:
                                    ve.kind = ParsedNode::ValueEntry::Kind::Null;
                                    break;
                                default:
                                    r.skip_value();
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
            tok = r.next();
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("Expected connections array", "node_serializer");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("Expected connection object", "node_serializer");
                }
                ParsedConnection pc;
                while (true) {
                    tok = r.next();
                    if (tok == JsonReader::Token::ObjectEnd) break;
                    if (tok != JsonReader::Token::Key) {
                        return Status::parse_error("Expected key in connection", "node_serializer");
                    }
                    std::string ck(r.string_value());
                    tok = r.next();
                    if (ck == "src_node") pc.src_node = std::string(r.string_value());
                    else if (ck == "src_port") pc.src_port = std::string(r.string_value());
                    else if (ck == "dst_node") pc.dst_node = std::string(r.string_value());
                    else if (ck == "dst_port") pc.dst_port = std::string(r.string_value());
                }
                parsed_conns.push_back(std::move(pc));
            }
        } else if (top_key == "output_node") {
            tok = r.next();
            if (tok == JsonReader::Token::String) {
                output_node_id = std::string(r.string_value());
            }
            // Null is fine, means no output
        } else {
            r.skip_value();
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "node_serializer");
    }

    // Build the graph
    auto graph = std::make_shared<NodeGraph>();

    // stable_id string -> Node*
    std::unordered_map<std::string, Node*> id_map;

    for (auto& pn : parsed_nodes) {
        auto result = reg.create(pn.type_id);
        if (!result.ok()) {
            return result.error().with_context("Failed to create node: " + pn.type_id);
        }
        auto node = std::move(result.value());

        // Restore stable id
        if (!pn.stable_id_str.empty()) {
            auto sid = StableId::parse(pn.stable_id_str);
            if (sid.ok()) {
                node->restore_stable_id(sid.value());
            }
        }

        node->set_enabled(pn.enabled);

        // Restore values
        for (auto& ve : pn.values) {
            NodeValue nv;
            switch (ve.kind) {
                case ParsedNode::ValueEntry::Kind::Bool:
                    nv = NodeValue(ValueType::Bool, ve.bool_val);
                    break;
                case ParsedNode::ValueEntry::Kind::Int:
                    nv = NodeValue(ValueType::Int, static_cast<i32>(ve.int_val));
                    break;
                case ParsedNode::ValueEntry::Kind::Float:
                    nv = NodeValue(ValueType::Float, static_cast<f32>(ve.float_val));
                    break;
                case ParsedNode::ValueEntry::Kind::String:
                    nv = NodeValue(ValueType::String, ve.string_val);
                    break;
                default:
                    continue;
            }
            node->set_value(ve.key, nv);
        }

        id_map[pn.stable_id_str] = node.get();
        graph->add_node(std::move(node));
    }

    // Restore connections
    for (auto& pc : parsed_conns) {
        auto src_it = id_map.find(pc.src_node);
        auto dst_it = id_map.find(pc.dst_node);
        if (src_it == id_map.end() || dst_it == id_map.end()) continue;
        Node::connect(src_it->second, dst_it->second, pc.dst_port);
    }

    // Restore output
    if (!output_node_id.empty()) {
        auto it = id_map.find(output_node_id);
        if (it != id_map.end()) {
            graph->set_output(it->second);
        }
    }

    return graph;
}

// ---- File I/O ----

Result<void> save_graph(const NodeGraph& graph, std::string_view path) {
    auto json_result = serialize_graph(graph);
    if (!json_result.ok()) return json_result.error();
    return io::write_text_file(path, json_result.value());
}

Result<std::shared_ptr<NodeGraph>> load_graph(std::string_view path) {
    auto text_result = io::read_text_file(path);
    if (!text_result.ok()) return text_result.error();
    return deserialize_graph(text_result.value());
}

} // namespace hola
