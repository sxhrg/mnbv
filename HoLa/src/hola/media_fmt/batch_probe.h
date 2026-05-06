#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/media_fmt/metadata.h"

#include <string>
#include <vector>

namespace hola::media_fmt {

class MediaInfoCache;

struct BatchProbeEntry {
    std::string path;
    Status status;
    MediaMetadata metadata;
    bool cache_hit = false;

    bool ok() const { return status.ok(); }
};

struct BatchProbeProgress {
    i32 index = 0;
    i32 total = 0;
    i32 completed = 0;
    i32 success_count = 0;
    i32 failure_count = 0;
    std::string path;
    StatusCode code = StatusCode::Ok;
    bool cache_hit = false;
};

struct BatchProbeRequest {
    std::vector<std::string> paths;
    bool continue_on_error = true;
    bool use_cache = true;
};

struct BatchProbeResult {
    std::vector<BatchProbeEntry> entries;
    i32 requested_count = 0;
    i32 processed_count = 0;
    i32 success_count = 0;
    i32 failure_count = 0;
};

class BatchProbe {
public:
    static Result<BatchProbeResult> run(const BatchProbeRequest& request,
                                        MediaInfoCache* cache = nullptr,
                                        Signal<BatchProbeProgress>* progress = nullptr,
                                        CancelToken* cancel = nullptr);
};

} // namespace hola::media_fmt
