#pragma once

#include "hola/core/cancel_token.h"
#include "hola/node/node.h"

#include <string>
#include <unordered_map>

namespace hola {

class NodeTraverser {
public:
    virtual ~NodeTraverser() = default;

    NodeValueTable generate_table(const Node* node, const TimeRange& range);

    void set_cancel_token(CancelTokenPtr token) { cancel_ = std::move(token); }
    bool is_cancelled() const { return cancel_ && cancel_->is_cancelled(); }

    void set_globals(const NodeGlobals& globals) { globals_ = globals; }
    const NodeGlobals& globals() const { return globals_; }

protected:
    virtual void process_video_footage(const Node* node,
                                       const RenderJob& job,
                                       NodeValueTable& output) {}

    virtual void process_audio_footage(const Node* node,
                                       const RenderJob& job,
                                       NodeValueTable& output) {}

    virtual void process_shader(const Node* node,
                                const RenderJob& job,
                                NodeValueTable& output) {}

    virtual void process_samples(const Node* node,
                                 const RenderJob& job,
                                 NodeValueTable& output) {}

    virtual void process_color_transform(const Node* node,
                                         const RenderJob& job,
                                         NodeValueTable& output) {}

    virtual void process_generate(const Node* node,
                                  const RenderJob& job,
                                  NodeValueTable& output) {}

    virtual bool use_cache() const { return false; }

private:
    NodeValueTable process_input(const Node* node,
                                 const std::string& input_id,
                                 const TimeRange& range);

    void resolve_jobs(const Node* node, NodeValueTable& table);

    NodeGlobals globals_;
    CancelTokenPtr cancel_;

    struct CacheKey {
        const Node* node = nullptr;
        i64 time_num = 0;
        i64 time_den = 1;

        bool operator==(const CacheKey& other) const {
            return node == other.node &&
                   time_num == other.time_num &&
                   time_den == other.time_den;
        }
    };

    struct CacheKeyHash {
        size_t operator()(const CacheKey& key) const {
            size_t hash = std::hash<const void*>{}(key.node);
            hash ^= std::hash<i64>{}(key.time_num) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
            hash ^= std::hash<i64>{}(key.time_den) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
            return hash;
        }
    };

    std::unordered_map<CacheKey, NodeValueTable, CacheKeyHash> value_cache_;
};

} // namespace hola
