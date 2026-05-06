#include "hola/media_fmt/batch_probe.h"

#include "hola/core/path_utils.h"
#include "hola/media_fmt/media_cache.h"

#include <string_view>

namespace hola::media_fmt {
namespace {

constexpr std::string_view kDomain = "media_fmt.batch_probe";

Result<void> check_cancelled(CancelToken* cancel) {
    if (cancel == nullptr || !cancel->is_cancelled()) {
        return {};
    }

    const std::string reason = cancel->cancel_reason();
    if (reason.empty()) {
        return Status::cancelled("batch probe cancelled", std::string(kDomain));
    }
    return Status::cancelled("batch probe cancelled: " + reason, std::string(kDomain));
}

void emit_progress(Signal<BatchProbeProgress>* progress,
                   const BatchProbeResult& result,
                   const BatchProbeEntry& entry,
                   i32 index) {
    if (progress == nullptr) {
        return;
    }

    BatchProbeProgress update;
    update.index = index;
    update.total = result.requested_count;
    update.completed = result.processed_count;
    update.success_count = result.success_count;
    update.failure_count = result.failure_count;
    update.path = entry.path;
    update.code = entry.status.code();
    update.cache_hit = entry.cache_hit;
    progress->emit(update);
}

Result<BatchProbeEntry> probe_entry(const std::string& normalized_path,
                                    bool use_cache,
                                    MediaInfoCache* cache) {
    BatchProbeEntry entry;
    entry.path = normalized_path;

    if (normalized_path.empty()) {
        entry.status = Status::invalid_argument("batch probe path is empty", std::string(kDomain));
        return entry;
    }

    if (use_cache && cache != nullptr) {
        if (const MediaMetadata* cached = cache->get_cached(normalized_path); cached != nullptr) {
            entry.metadata = *cached;
            entry.cache_hit = true;
            return entry;
        }

        auto cached_result = cache->cache_probe(normalized_path);
        if (!cached_result.ok()) {
            entry.status = cached_result.error();
            return entry;
        }

        entry.metadata = cached_result.value();
        return entry;
    }

    auto metadata_result = probe(normalized_path);
    if (!metadata_result.ok()) {
        entry.status = metadata_result.error();
        return entry;
    }

    entry.metadata = metadata_result.value();
    return entry;
}

} // namespace

Result<BatchProbeResult> BatchProbe::run(const BatchProbeRequest& request,
                                         MediaInfoCache* cache,
                                         Signal<BatchProbeProgress>* progress,
                                         CancelToken* cancel) {
    BatchProbeResult result;
    result.requested_count = static_cast<i32>(request.paths.size());
    result.entries.reserve(request.paths.size());

    if (request.paths.empty()) {
        if (cancel != nullptr) {
            cancel->report_progress(1.0f);
        }
        return result;
    }

    for (size_t i = 0; i < request.paths.size(); ++i) {
        HOLA_TRY(check_cancelled(cancel));

        BatchProbeEntry entry = probe_entry(path::normalize(request.paths[i]),
                                            request.use_cache,
                                            cache).value();

        ++result.processed_count;
        if (entry.ok()) {
            ++result.success_count;
        } else {
            ++result.failure_count;
        }

        if (cancel != nullptr) {
            cancel->report_progress(static_cast<float>(result.processed_count) /
                                    static_cast<float>(result.requested_count));
        }

        emit_progress(progress, result, entry, static_cast<i32>(i));

        if (!entry.ok() && !request.continue_on_error) {
            return entry.status.with_context("batch probe failed for path: " + entry.path);
        }

        result.entries.push_back(std::move(entry));
    }

    return result;
}

} // namespace hola::media_fmt
