#pragma once

#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/time_range.h"
#include "hola/core/types.h"

#include <any>
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hola {

enum class ValueType : i32 {
    None = 0,
    Bool,
    Int,
    Float,
    Vec2,
    Vec3,
    Vec4,
    Color,
    String,
    Rational,
    Texture,
    Samples,
    Footage,
    Matrix4,
};

struct NodeValue {
    ValueType type = ValueType::None;
    std::any data;

    NodeValue() = default;
    NodeValue(ValueType t, std::any d)
        : type(t), data(std::move(d)) {}

    template <typename T>
    T get() const { return std::any_cast<T>(data); }

    bool is_null() const { return type == ValueType::None; }
};

struct NodeInput {
    Node* node = nullptr;
    std::string id;

    bool operator==(const NodeInput& other) const {
        return node == other.node && id == other.id;
    }

    bool operator<(const NodeInput& other) const {
        return node < other.node || (node == other.node && id < other.id);
    }
};

struct InputDef {
    std::string id;
    std::string name;
    ValueType type = ValueType::None;
    NodeValue default_value;
    bool is_array = false;
    bool is_keyframable = true;
    bool is_connectable = true;
};

class NodeValueTable {
public:
    void push(const std::string& id, NodeValue value) {
        values_[id] = std::move(value);
    }

    NodeValue get(const std::string& id) const {
        auto it = values_.find(id);
        return it != values_.end() ? it->second : NodeValue{};
    }

    BufferPtr get_buffer(const std::string& id) const {
        auto it = values_.find(id);
        if (it == values_.end()) {
            return nullptr;
        }

        try {
            return std::any_cast<BufferPtr>(it->second.data);
        } catch (...) {
            return nullptr;
        }
    }

    bool has(const std::string& id) const { return values_.count(id) > 0; }
    void clear() { values_.clear(); }

    const std::map<std::string, NodeValue>& all() const { return values_; }

private:
    std::map<std::string, NodeValue> values_;
};

struct NodeGlobals {
    VideoParams video_params;
    AudioParams audio_params;
    Rational time;
    TimeRange range;
};

enum class JobType : i32 {
    None = 0,
    Shader,
    Sample,
    Generate,
    Footage,
    ColorTransform,
    Cache,
};

struct RenderJob {
    JobType type = JobType::None;
    std::any data;
};

class Node : public std::enable_shared_from_this<Node> {
public:
    Node()
        : instance_id_(s_next_id_.fetch_add(1, std::memory_order_relaxed))
        , stable_id_(StableId::generate()) {}
    virtual ~Node() = default;

    virtual std::string id() const = 0;
    virtual std::string name() const = 0;
    virtual std::string category() const = 0;
    virtual NodePtr copy() const = 0;

    const std::vector<InputDef>& inputs() const { return inputs_; }
    const InputDef* find_input(const std::string& id) const;

    static Result<void> validate_connection(const Node* output,
                                            const Node* input,
                                            const std::string& input_id);
    static bool connect(Node* output, Node* input, const std::string& input_id);
    static bool disconnect(Node* input, const std::string& input_id);

    Node* input_connection(const std::string& input_id) const;
    const std::vector<NodeInput>& output_connections() const { return output_connections_; }

    NodeValue get_value(const std::string& input_id) const;
    void set_value(const std::string& input_id, NodeValue value);

    virtual void value(const NodeValueTable& input_values,
                       const NodeGlobals& globals,
                       NodeValueTable& output) const {}

    virtual std::string shader_code() const { return {}; }

    void invalidate_cache(const TimeRange& range);
    virtual Rational adjust_input_time(const Rational& time) const { return time; }

    Signal<const TimeRange&> cache_invalidated;
    Signal<> graph_changed;
    Signal<const std::string&> value_changed;

    bool is_enabled() const { return enabled_; }
    void set_enabled(bool v) { enabled_ = v; }

    u64 instance_id() const { return instance_id_; }
    const StableId& stable_id() const { return stable_id_; }
    void restore_stable_id(const StableId& stable_id) { stable_id_ = stable_id; }

protected:
    void add_input(InputDef def);
    void insert_input(i32 index, InputDef def);

private:
    std::vector<InputDef> inputs_;
    std::map<std::string, Node*> input_connections_;
    std::vector<NodeInput> output_connections_;
    std::map<std::string, NodeValue> values_;
    bool enabled_ = true;
    u64 instance_id_ = 0;
    StableId stable_id_;

    static std::atomic<u64> s_next_id_;
};

} // namespace hola
