#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/status.h"
#include "hola/media/ingest_discovery.h"
#include "hola/media/ingest_session.h"

#include <string>
#include <string_view>

namespace hola::media {

struct IngestRecoveryPaths {
    std::string root_directory;
    std::string queue_snapshot_path;
    std::string ledger_snapshot_path;
    std::string asset_registry_path;
    bool queue_snapshot_present = false;
    bool ledger_snapshot_present = false;
    bool asset_registry_present = false;
};

class IngestRecoveryStore {
public:
    static IngestRecoveryPaths resolve_paths(std::string_view root_directory);

    static Result<IngestRecoveryPaths> save(std::string_view root_directory,
                                            const IngestQueue* queue = nullptr,
                                            const IngestLedger* ledger = nullptr,
                                            const AssetRegistry* registry = nullptr);

    static Result<IngestRecoveryPaths> load(std::string_view root_directory,
                                            IngestQueue* queue = nullptr,
                                            IngestLedger* ledger = nullptr,
                                            AssetRegistry* registry = nullptr);
};

} // namespace hola::media
