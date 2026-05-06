#include "hola/media/ingest_recovery.h"

#include "hola/core/path_utils.h"

#include <filesystem>
#include <system_error>

namespace hola::media {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kDomain = "media.ingest_recovery";
constexpr std::string_view kQueueSnapshotFileName = "queue.snapshot";
constexpr std::string_view kLedgerSnapshotFileName = "ledger.snapshot";
constexpr std::string_view kAssetRegistryFileName = "asset_registry.json";

Result<void> validate_request(std::string_view root_directory,
                              const IngestQueue* queue,
                              const IngestLedger* ledger,
                              const AssetRegistry* registry) {
    if (root_directory.empty()) {
        return Status::invalid_argument(
            "Ingest recovery root directory is empty",
            std::string(kDomain));
    }
    if (queue == nullptr && ledger == nullptr && registry == nullptr) {
        return Status::invalid_argument(
            "Ingest recovery store requires at least one state component",
            std::string(kDomain));
    }
    return {};
}

std::string normalize_root_directory(std::string_view root_directory) {
    fs::path root(path::to_native(root_directory));
    std::error_code ec;
    root = fs::absolute(root, ec);
    if (ec) {
        root = fs::path(std::string(root_directory));
    }
    return path::normalize(root.lexically_normal().generic_string());
}

Result<void> ensure_directory(std::string_view root_directory) {
    std::error_code ec;
    fs::create_directories(path::to_native(root_directory), ec);
    if (ec) {
        return Status::io_error(
            "Failed to create ingest recovery directory: " + std::string(root_directory),
            std::string(kDomain));
    }
    return {};
}

bool path_exists(std::string_view file_path) {
    std::error_code ec;
    return fs::exists(path::to_native(file_path), ec) && !ec;
}

Result<bool> inspect_path_presence(std::string_view file_path,
                                   std::string_view label) {
    std::error_code ec;
    const bool exists = fs::exists(path::to_native(file_path), ec);
    if (ec) {
        return Status::io_error(
            "Failed to inspect ingest recovery " + std::string(label) + ": " +
                std::string(file_path),
            std::string(kDomain));
    }
    return exists;
}

} // namespace

IngestRecoveryPaths IngestRecoveryStore::resolve_paths(std::string_view root_directory) {
    IngestRecoveryPaths paths;
    paths.root_directory = normalize_root_directory(root_directory);

    const fs::path root(path::to_native(paths.root_directory));
    paths.queue_snapshot_path =
        path::normalize((root / std::string(kQueueSnapshotFileName)).generic_string());
    paths.ledger_snapshot_path =
        path::normalize((root / std::string(kLedgerSnapshotFileName)).generic_string());
    paths.asset_registry_path =
        path::normalize((root / std::string(kAssetRegistryFileName)).generic_string());
    paths.queue_snapshot_present = path_exists(paths.queue_snapshot_path);
    paths.ledger_snapshot_present = path_exists(paths.ledger_snapshot_path);
    paths.asset_registry_present = path_exists(paths.asset_registry_path);
    return paths;
}

Result<IngestRecoveryPaths> IngestRecoveryStore::save(std::string_view root_directory,
                                                      const IngestQueue* queue,
                                                      const IngestLedger* ledger,
                                                      const AssetRegistry* registry) {
    HOLA_TRY(validate_request(root_directory, queue, ledger, registry));

    IngestRecoveryPaths paths = resolve_paths(root_directory);
    HOLA_TRY(ensure_directory(paths.root_directory));

    if (queue != nullptr) {
        HOLA_TRY(queue->write_recovery_snapshot(paths.queue_snapshot_path));
    }
    if (ledger != nullptr) {
        HOLA_TRY(ledger->write_recovery_snapshot(paths.ledger_snapshot_path));
    }
    if (registry != nullptr) {
        HOLA_TRY(registry->save_to_json(paths.asset_registry_path));
    }

    return resolve_paths(paths.root_directory);
}

Result<IngestRecoveryPaths> IngestRecoveryStore::load(std::string_view root_directory,
                                                      IngestQueue* queue,
                                                      IngestLedger* ledger,
                                                      AssetRegistry* registry) {
    HOLA_TRY(validate_request(root_directory, queue, ledger, registry));

    IngestRecoveryPaths paths = resolve_paths(root_directory);
    if (queue != nullptr) {
        auto queue_present = inspect_path_presence(paths.queue_snapshot_path, "queue snapshot");
        if (!queue_present) {
            return queue_present.error();
        }
        paths.queue_snapshot_present = queue_present.value();
    }
    if (ledger != nullptr) {
        auto ledger_present = inspect_path_presence(paths.ledger_snapshot_path, "ledger snapshot");
        if (!ledger_present) {
            return ledger_present.error();
        }
        paths.ledger_snapshot_present = ledger_present.value();
    }
    if (registry != nullptr) {
        auto registry_present = inspect_path_presence(paths.asset_registry_path, "asset registry");
        if (!registry_present) {
            return registry_present.error();
        }
        paths.asset_registry_present = registry_present.value();
    }

    if (queue != nullptr && paths.queue_snapshot_present) {
        HOLA_TRY(queue->load_recovery_snapshot(paths.queue_snapshot_path));
    }
    if (ledger != nullptr && paths.ledger_snapshot_present) {
        HOLA_TRY(ledger->load_recovery_snapshot(paths.ledger_snapshot_path));
    }
    if (registry != nullptr && paths.asset_registry_present) {
        HOLA_TRY(registry->load_from_json(paths.asset_registry_path));
    }

    return paths;
}

} // namespace hola::media
