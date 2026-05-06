#include "hola/node/traverser.h"

#include "hola/core/logger.h"

#include <string_view>

namespace hola {
namespace {

const NodeValue* preferred_direct_value(const NodeValueTable& table) {
    static constexpr std::string_view kPreferredKeys[] = {
        "_output",
        "texture",
        "image",
        "composite",
        "_job",
        "_value",
    };

    for (const auto key : kPreferredKeys) {
        auto it = table.all().find(std::string(key));
        if (it != table.all().end() && !it->second.is_null()) {
            return &it->second;
        }
    }

    return nullptr;
}

} // namespace

NodeValueTable NodeTraverser::generate_table(const Node* node, const TimeRange& range) {
    if (!node || is_cancelled()) {
        return {};
    }

    const CacheKey cache_key{node, range.in().num(), range.in().den()};
    if (use_cache()) {
        auto it = value_cache_.find(cache_key);
        if (it != value_cache_.end()) {
            return it->second;
        }
    }

    NodeValueTable input_values;
    for (const auto& input : node->inputs()) {
        auto table = process_input(node, input.id, range);
        for (const auto& [key, value] : table.all()) {
            input_values.push(input.id + "." + key, value);
        }
        if (const auto* direct = preferred_direct_value(table)) {
            input_values.push(input.id, *direct);
        }
    }

    NodeValueTable output;
    if (node->is_enabled()) {
        node->value(input_values, globals_, output);
    }

    resolve_jobs(node, output);

    if (use_cache()) {
        value_cache_[cache_key] = output;
    }
    return output;
}

NodeValueTable NodeTraverser::process_input(const Node* node,
                                            const std::string& input_id,
                                            const TimeRange& range) {
    if (is_cancelled()) {
        return {};
    }

    Node* connected = node->input_connection(input_id);
    if (connected) {
        Rational adjusted_time = node->adjust_input_time(range.in());
        TimeRange adjusted_range(adjusted_time, range.duration());
        return generate_table(connected, adjusted_range);
    }

    NodeValueTable table;
    NodeValue value = node->get_value(input_id);
    if (!value.is_null()) {
        table.push("_value", value);
    }
    return table;
}

void NodeTraverser::resolve_jobs(const Node* node, NodeValueTable& table) {
    if (is_cancelled()) {
        return;
    }

    auto job_value = table.get("_job");
    if (job_value.is_null()) {
        return;
    }

    try {
        auto job = job_value.get<RenderJob>();
        switch (job.type) {
        case JobType::Footage:
            process_video_footage(node, job, table);
            break;
        case JobType::Shader:
            process_shader(node, job, table);
            break;
        case JobType::Sample:
            process_samples(node, job, table);
            break;
        case JobType::ColorTransform:
            process_color_transform(node, job, table);
            break;
        case JobType::Generate:
            process_generate(node, job, table);
            break;
        default:
            break;
        }
    } catch (const std::bad_any_cast&) {
        HOLA_WARN("Failed to resolve render job for node %s", node->name().c_str());
    }
}

} // namespace hola
