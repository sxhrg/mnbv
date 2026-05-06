#include "hola/media/ingest_workflow.h"
#include "hola/media/ingest_recovery.h"
#include "hola/media/ingest_queue_runner.h"

#include "hola/core/file_io.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace hola;
using namespace hola::media;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

bool has_workflow_issue_for_path(const std::vector<IngestWorkflowIssue>& issues,
                                 std::string_view path) {
    for (const auto& issue : issues) {
        if (issue.code == StatusCode::IoError &&
            issue.path == path &&
            !issue.fatal &&
            issue.detail.find("Failed to open file for writing") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool has_session_issue_for_path(const std::vector<IngestSessionIssue>& issues,
                                std::string_view path) {
    for (const auto& issue : issues) {
        if (issue.code == StatusCode::IoError &&
            issue.origin == "workflow" &&
            issue.stage == "workflow" &&
            issue.path == path &&
            !issue.fatal &&
            issue.detail.find("Failed to open file for writing") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool has_fatal_workflow_issue_for_path(const std::vector<IngestWorkflowIssue>& issues,
                                       std::string_view path) {
    for (const auto& issue : issues) {
        if (issue.code == StatusCode::IoError &&
            issue.path == path &&
            issue.fatal &&
            issue.detail.find("Failed to open file for writing") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool has_queue_update_failure_issue(const std::vector<IngestWorkflowIssue>& issues) {
    for (const auto& issue : issues) {
        if (issue.code == StatusCode::NotFound &&
            issue.path.empty() &&
            issue.fatal &&
            issue.detail.find("Ingest queue item was not found") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool has_queue_update_failure_issue(const std::vector<IngestSessionIssue>& issues) {
    for (const auto& issue : issues) {
        if (issue.code == StatusCode::NotFound &&
            issue.origin == "workflow" &&
            issue.stage == "workflow" &&
            issue.path.empty() &&
            issue.fatal &&
            issue.detail.find("Ingest queue item was not found") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool has_session_status_issue(const std::vector<IngestSessionIssue>& issues,
                              StatusCode code,
                              std::string_view stage) {
    for (const auto& issue : issues) {
        if (issue.code == code &&
            issue.origin == "workflow" &&
            issue.stage == stage &&
            issue.fatal) {
            return true;
        }
    }
    return false;
}

std::string read_text(const fs::path& path) {
    auto read_result = io::read_text_file(path.string());
    require(read_result.ok(), "failed to read text file: " + path.string());
    return read_result.value();
}

void write_binary(const fs::path& path, const std::vector<u8>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open output file: " + path.string());
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write output file: " + path.string());
}

void push_u16_le(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>(value & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
}

void push_u32_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFF));
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFF));
}

void push_str(std::vector<u8>& bytes, const char* value) {
    while (*value) {
        bytes.push_back(static_cast<u8>(*value++));
    }
}

std::vector<u8> build_wav() {
    const u16 channels = 2;
    const u32 sample_rate = 48000;
    const u16 bits_per_sample = 16;
    const u32 sample_count = 48000;
    const u16 block_align = static_cast<u16>(channels * (bits_per_sample / 8));
    const u32 byte_rate = sample_rate * block_align;
    const u32 data_size = sample_count * block_align;

    std::vector<u8> wav;
    push_str(wav, "RIFF");
    push_u32_le(wav, 36 + data_size);
    push_str(wav, "WAVE");
    push_str(wav, "fmt ");
    push_u32_le(wav, 16);
    push_u16_le(wav, 1);
    push_u16_le(wav, channels);
    push_u32_le(wav, sample_rate);
    push_u32_le(wav, byte_rate);
    push_u16_le(wav, block_align);
    push_u16_le(wav, bits_per_sample);
    push_str(wav, "data");
    push_u32_le(wav, data_size);
    wav.resize(wav.size() + data_size, 0);
    return wav;
}

void wait_until(const std::function<bool()>& predicate,
                std::string_view label,
                i32 timeout_ms = 5000) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    require(predicate(), "timed out waiting for " + std::string(label));
}

void assert_queue_to_clone_workflow() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        5,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("workflow scan failed: " + scan_result.error().to_string());
    }
    require(scan_result.value().volumes.size() == 1, "expected one discovered workflow volume");

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_INGEST";
    workflow_request.ingest_request.project_name = "Project WF";
    workflow_request.ingest_request.operator_name = "Operator WF";
    workflow_request.manifest_file_name = "ingest_manifest.json";
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_INGEST",
        "PRIMARY",
        true,
        true,
        false,
    });

    CardIngestRequest derived_request = IngestWorkflow::make_card_request(workflow_request);
    require(derived_request.source_root == claimed.value().root_path,
            "workflow should derive source root from queue item");

    AssetRegistry registry;
    IngestLedger ledger;
    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, &registry, &ledger, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    require(result.outcome == IngestWorkflowOutcome::Completed,
            "workflow outcome should be completed");
    require(result.queue_state == IngestQueueItemState::Completed,
            "queue should be marked completed");
    require(result.manifests.size() == 1, "expected one manifest to be written");
    require(result.session_paths.size() == 1, "expected one session json to be written");
    require(registry.size() == 1, "expected one registered asset");
    require(result.ingest.assets.size() == 1, "expected one ingest asset");
    require(!result.session.session_id.is_nil(), "workflow session id should be assigned");
    require(result.session.queue_id == claimed.value().queue_id, "workflow session queue id mismatch");
    require(result.session.discovery_id == claimed.value().discovery_id,
            "workflow session discovery id mismatch");
    require(result.session.state == IngestSessionState::Completed,
            "workflow session should be completed");
    require(result.session.manifests.size() == 1, "workflow session should track manifests");
    require(result.session.source_fingerprint == claimed.value().fingerprint,
            "workflow session fingerprint mismatch");
    require(ledger.size() == 1, "workflow ledger should contain one session");
    require(fs::exists(root / "clones" / "WF_INGEST" / "ingest_manifest.json"),
            "workflow manifest should exist");
    require(fs::exists(root / "clones" / "WF_INGEST" / "hola_ingest_session.json"),
            "workflow session json should exist");

    const IngestSessionRecord* ledger_session = ledger.find(result.session.session_id);
    require(ledger_session != nullptr, "workflow session should be recorded in ledger");
    require(ledger_session->queue_state == IngestQueueItemState::Completed,
            "ledger session queue state mismatch");
    const IngestSessionRecord* fingerprint_session =
        ledger.find_latest_by_source_fingerprint(claimed.value().fingerprint);
    require(fingerprint_session != nullptr, "ledger fingerprint lookup failed");
    require(fingerprint_session->session_id == result.session.session_id,
            "ledger fingerprint lookup returned wrong session");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Completed,
            "queue item should remain completed");

    fs::remove_all(root, ec);
}

void assert_queue_runner_consumes_discovery_queue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_queue_runner_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0001.WAV", build_wav());

    DiscoveryWatchRequest watch_request;
    watch_request.discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        5,
    });
    watch_request.poll_interval_ms = 25;
    watch_request.emit_initial_update = true;

    IngestQueue queue;
    IngestDiscoveryWatcher watcher;
    auto watcher_start = watcher.start(watch_request, &queue);
    if (!watcher_start.ok()) {
        fail("queue runner watcher start failed: " + watcher_start.error().to_string());
    }

    AssetRegistry registry;
    IngestLedger ledger;
    IngestQueueRunner runner;
    IngestQueueRunnerRequest runner_request;
    runner_request.poll_interval_ms = 25;
    runner_request.workflow_request.ingest_request.ingest_name = "WF_QUEUE_RUNNER";
    runner_request.workflow_request.ingest_request.project_name = "Project Runner";
    runner_request.workflow_request.ingest_request.operator_name = "Operator Runner";
    runner_request.workflow_request.manifest_file_name = "ingest_manifest.json";
    runner_request.workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_QUEUE_RUNNER",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto runner_start = runner.start(runner_request, &queue, &registry, &ledger);
    if (!runner_start.ok()) {
        watcher.stop();
        fail("queue runner start failed: " + runner_start.error().to_string());
    }

    wait_until([&]() {
        return runner.state().completed_workflows == 1;
    }, "queue runner workflow completion");

    runner.stop();
    watcher.stop();

    auto queue_item = queue.find_by_root((root / "watch" / "audio_card").string());
    if (!queue_item.ok()) {
        fail("queue runner queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Completed,
            "queue runner should mark the queue item completed");
    require(registry.size() == 1, "queue runner should register one asset");
    require(ledger.size() == 1, "queue runner should record one ingest session");

    const auto sessions = ledger.sessions();
    require(sessions.size() == 1, "queue runner ledger should contain one session");
    require(sessions[0] != nullptr, "queue runner ledger session should be non-null");
    require(sessions[0]->state == IngestSessionState::Completed,
            "queue runner session should be completed");
    require(sessions[0]->queue_state == IngestQueueItemState::Completed,
            "queue runner session queue state should be completed");

    require(fs::exists(root / "clones" / "WF_QUEUE_RUNNER" / "ingest_manifest.json"),
            "queue runner manifest should be written");
    require(fs::exists(root / "clones" / "WF_QUEUE_RUNNER" / "hola_ingest_session.json"),
            "queue runner session json should be written");
    require(fs::exists(root / "clones" / "WF_QUEUE_RUNNER" / "AUDIO" / "TAKE0001.WAV"),
            "queue runner cloned media should be written");

    fs::remove_all(root, ec);
}

void assert_queue_runner_resumes_recovered_claimed_item() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_queue_runner_recovery_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0002.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        5,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("queue runner recovery scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("queue runner recovery queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("queue runner recovery queue claim failed: " + claimed.error().to_string());
    }

    const fs::path queue_snapshot_path = root / "state" / "queue.snapshot";
    auto write_queue = queue.write_recovery_snapshot(queue_snapshot_path.string());
    if (!write_queue.ok()) {
        fail("queue runner recovery snapshot write failed: " + write_queue.error().to_string());
    }

    IngestQueue restored_queue;
    auto load_queue = restored_queue.load_recovery_snapshot(queue_snapshot_path.string());
    if (!load_queue.ok()) {
        fail("queue runner recovery snapshot load failed: " + load_queue.error().to_string());
    }

    require(restored_queue.pending_count() == 0,
            "recovered queue should not expose pending items before runner recovery");
    auto restored_claimed = restored_queue.find(claimed.value().queue_id);
    if (!restored_claimed.ok()) {
        fail("queue runner recovery restored claim lookup failed: " +
             restored_claimed.error().to_string());
    }
    require(restored_claimed.value().state == IngestQueueItemState::Claimed,
            "recovered queue item should stay claimed before runner restart");

    AssetRegistry registry;
    IngestLedger ledger;
    IngestQueueRunner runner;
    IngestQueueRunnerRequest runner_request;
    runner_request.poll_interval_ms = 25;
    runner_request.resume_recovered_claims = true;
    runner_request.workflow_request.ingest_request.ingest_name = "WF_QUEUE_RECOVERY";
    runner_request.workflow_request.ingest_request.project_name = "Project Recovery";
    runner_request.workflow_request.ingest_request.operator_name = "Operator Recovery";
    runner_request.workflow_request.manifest_file_name = "ingest_manifest.json";
    runner_request.workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_QUEUE_RECOVERY",
        "PRIMARY",
        true,
        true,
        false,
    });

    std::vector<IngestQueueRunnerProgress> runner_progress;
    runner.on_progress.connect([&](const IngestQueueRunnerProgress& progress) {
        runner_progress.push_back(progress);
    });

    auto runner_start = runner.start(runner_request, &restored_queue, &registry, &ledger);
    if (!runner_start.ok()) {
        fail("queue runner recovery start failed: " + runner_start.error().to_string());
    }

    wait_until([&]() {
        return runner.state().completed_workflows == 1;
    }, "queue runner recovery workflow completion");

    runner.stop();

    require(!runner_progress.empty(),
            "queue runner recovery should emit progress events");
    require(runner_progress.front().event == IngestQueueRunnerEventKind::RecoveredClaims,
            "queue runner recovery should report recovered claims before claiming work");
    require(ingest_queue_runner_event_kind_name(runner_progress.front().event) == "recovered_claims",
            "queue runner recovery event name mismatch");
    require(runner_progress.front().recovered_queue_items == 1,
            "queue runner recovery progress should report one recovered claim");
    require(runner_progress.front().pending_queue_items == 1,
            "queue runner recovery progress should expose recovered item as pending");
    require(runner_progress.front().message == "recovered_after_restart",
            "queue runner recovery progress should preserve the recovery note");

    const IngestQueueRunnerState runner_state = runner.state();
    require(runner_state.recovered_queue_items == 1,
            "queue runner recovery state should retain recovered claim count");

    auto recovered_item = restored_queue.find(claimed.value().queue_id);
    if (!recovered_item.ok()) {
        fail("queue runner recovery final queue lookup failed: " +
             recovered_item.error().to_string());
    }
    require(recovered_item.value().state == IngestQueueItemState::Completed,
            "queue runner recovery should complete the recovered queue item");
    require(recovered_item.value().attempt_count == 2,
            "queue runner recovery should preserve the prior claim attempt before reprocessing");
    require(ledger.size() == 1, "queue runner recovery should record one ingest session");
    require(registry.size() == 1, "queue runner recovery should register one asset");
    require(fs::exists(root / "clones" / "WF_QUEUE_RECOVERY" / "AUDIO" / "TAKE0002.WAV"),
            "queue runner recovery should clone media after restart");

    fs::remove_all(root, ec);
}

void assert_multi_clone_artifacts_are_localized() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_multi_clone";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0099.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        5,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("multi-clone workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("multi-clone workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("multi-clone workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_MULTI_CLONE";
    workflow_request.manifest_file_name = "ingest_manifest.json";
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones_a").string(),
        "WF_MULTI_CLONE_A",
        "PRIMARY",
        true,
        true,
        false,
    });
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones_b").string(),
        "WF_MULTI_CLONE_B",
        "BACKUP",
        false,
        true,
        false,
    });

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, nullptr, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("multi-clone workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    require(result.outcome == IngestWorkflowOutcome::Completed,
            "multi-clone workflow outcome should be completed");
    require(result.manifests.size() == 2, "multi-clone workflow should write two manifests");
    require(result.session_paths.size() == 2, "multi-clone workflow should write two session json files");
    require(result.session.manifests.size() == 2, "multi-clone workflow session should track two manifests");

    const std::string clone_a_root =
        hola::path::normalize((root / "clones_a" / "WF_MULTI_CLONE_A").generic_string());
    const std::string clone_b_root =
        hola::path::normalize((root / "clones_b" / "WF_MULTI_CLONE_B").generic_string());
    const std::string clone_a_asset =
        hola::path::normalize((root / "clones_a" / "WF_MULTI_CLONE_A" / "AUDIO" / "TAKE0099.WAV").generic_string());
    const std::string clone_b_asset =
        hola::path::normalize((root / "clones_b" / "WF_MULTI_CLONE_B" / "AUDIO" / "TAKE0099.WAV").generic_string());

    const fs::path manifest_a_path = root / "clones_a" / "WF_MULTI_CLONE_A" / "ingest_manifest.json";
    const fs::path manifest_b_path = root / "clones_b" / "WF_MULTI_CLONE_B" / "ingest_manifest.json";
    const fs::path session_a_path = root / "clones_a" / "WF_MULTI_CLONE_A" / "hola_ingest_session.json";
    const fs::path session_b_path = root / "clones_b" / "WF_MULTI_CLONE_B" / "hola_ingest_session.json";

    const std::string manifest_a = read_text(manifest_a_path);
    const std::string manifest_b = read_text(manifest_b_path);
    const std::string session_a = read_text(session_a_path);
    const std::string session_b = read_text(session_b_path);

    require(manifest_a.find("\"asset_root\":\"" + clone_a_root + "\"") != std::string::npos,
            "primary clone manifest should use its own asset root");
    require(manifest_b.find("\"asset_root\":\"" + clone_b_root + "\"") != std::string::npos,
            "backup clone manifest should use its own asset root");
    require(manifest_a.find("\"asset_path\":\"" + clone_a_asset + "\"") != std::string::npos,
            "primary clone manifest should use its own asset path");
    require(manifest_b.find("\"asset_path\":\"" + clone_b_asset + "\"") != std::string::npos,
            "backup clone manifest should use its own asset path");

    require(session_a.find("\"asset_root\":\"" + clone_a_root + "\"") != std::string::npos,
            "primary clone session should use its own asset root");
    require(session_b.find("\"asset_root\":\"" + clone_b_root + "\"") != std::string::npos,
            "backup clone session should use its own asset root");
    require(session_a.find("\"source_path\":\"" + clone_a_asset + "\"") != std::string::npos,
            "primary clone session should use its own asset source path");
    require(session_b.find("\"source_path\":\"" + clone_b_asset + "\"") != std::string::npos,
            "backup clone session should use its own asset source path");
    require(manifest_a.find("\"destination_root\":\"" + clone_a_root + "\"") != std::string::npos,
            "primary clone manifest should keep its own clone destination");
    require(manifest_b.find("\"destination_root\":\"" + clone_b_root + "\"") != std::string::npos,
            "backup clone manifest should keep its own clone destination");
    require(manifest_a.find("\"destination_root\":\"" + clone_b_root + "\"") == std::string::npos,
            "primary clone manifest should not include backup clone destination");
    require(manifest_b.find("\"destination_root\":\"" + clone_a_root + "\"") == std::string::npos,
            "backup clone manifest should not include primary clone destination");
    require(manifest_a.find("\"destination_path\":\"" + clone_a_asset + "\"") != std::string::npos,
            "primary clone manifest should keep its own cloned file path");
    require(manifest_b.find("\"destination_path\":\"" + clone_b_asset + "\"") != std::string::npos,
            "backup clone manifest should keep its own cloned file path");
    require(manifest_a.find("\"destination_path\":\"" + clone_b_asset + "\"") == std::string::npos,
            "primary clone manifest should not include backup cloned file path");
    require(manifest_b.find("\"destination_path\":\"" + clone_a_asset + "\"") == std::string::npos,
            "backup clone manifest should not include primary cloned file path");
    require(session_a.find("\"destination_root\":\"" + clone_a_root + "\"") != std::string::npos,
            "primary clone session should keep its own clone destination");
    require(session_b.find("\"destination_root\":\"" + clone_b_root + "\"") != std::string::npos,
            "backup clone session should keep its own clone destination");
    require(session_a.find("\"destination_root\":\"" + clone_b_root + "\"") == std::string::npos,
            "primary clone session should not include backup clone destination");
    require(session_b.find("\"destination_root\":\"" + clone_a_root + "\"") == std::string::npos,
            "backup clone session should not include primary clone destination");

    const auto manifest_a_it = std::find_if(result.manifests.begin(), result.manifests.end(),
                                            [&](const IngestWorkflowManifest& manifest) {
                                                return manifest.root_path == clone_a_root;
                                            });
    const auto manifest_b_it = std::find_if(result.manifests.begin(), result.manifests.end(),
                                            [&](const IngestWorkflowManifest& manifest) {
                                                return manifest.root_path == clone_b_root;
                                            });
    require(manifest_a_it != result.manifests.end(), "missing primary clone manifest metadata");
    require(manifest_b_it != result.manifests.end(), "missing backup clone manifest metadata");
    require(!manifest_a_it->manifest_sha256.empty(), "primary clone manifest checksum should be populated");
    require(!manifest_b_it->manifest_sha256.empty(), "backup clone manifest checksum should be populated");

    const auto session_manifest_a_it =
        std::find_if(result.session.manifests.begin(), result.session.manifests.end(),
                     [&](const IngestSessionManifest& manifest) {
                         return manifest.root_path == clone_a_root;
                     });
    const auto session_manifest_b_it =
        std::find_if(result.session.manifests.begin(), result.session.manifests.end(),
                     [&](const IngestSessionManifest& manifest) {
                         return manifest.root_path == clone_b_root;
                     });
    require(session_manifest_a_it != result.session.manifests.end(),
            "missing primary clone session manifest metadata");
    require(session_manifest_b_it != result.session.manifests.end(),
            "missing backup clone session manifest metadata");
    require(session_manifest_a_it->manifest_sha256 == manifest_a_it->manifest_sha256,
            "primary clone session manifest checksum mismatch");
    require(session_manifest_b_it->manifest_sha256 == manifest_b_it->manifest_sha256,
            "backup clone session manifest checksum mismatch");
    require(session_a.find("\"manifest_path\":\"" + manifest_a_it->manifest_path + "\"") != std::string::npos,
            "primary clone session should keep its own manifest metadata");
    require(session_b.find("\"manifest_path\":\"" + manifest_b_it->manifest_path + "\"") != std::string::npos,
            "backup clone session should keep its own manifest metadata");
    require(session_a.find(manifest_b_it->manifest_path) == std::string::npos,
            "primary clone session should not include backup manifest metadata");
    require(session_b.find(manifest_a_it->manifest_path) == std::string::npos,
            "backup clone session should not include primary manifest metadata");

    fs::remove_all(root, ec);
}

void assert_partial_manifest_failure_localizes_session_manifests() {
    const fs::path root =
        fs::temp_directory_path() / "hola_ingest_workflow_smoke_partial_manifest_failure";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0123.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        5,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("partial-manifest workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("partial-manifest workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("partial-manifest workflow queue claim failed: " + claimed.error().to_string());
    }

    const fs::path blocked_manifest_path =
        root / "clones_b" / "WF_PARTIAL_MANIFEST_B" / "ingest_manifest.json";
    fs::create_directories(blocked_manifest_path);

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_PARTIAL_MANIFEST";
    workflow_request.manifest_file_name = "ingest_manifest.json";
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones_a").string(),
        "WF_PARTIAL_MANIFEST_A",
        "PRIMARY",
        true,
        true,
        false,
    });
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones_b").string(),
        "WF_PARTIAL_MANIFEST_B",
        "BACKUP",
        false,
        true,
        true,
    });

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, nullptr, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("partial-manifest workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    const std::string clone_a_root =
        hola::path::normalize((root / "clones_a" / "WF_PARTIAL_MANIFEST_A").generic_string());
    const std::string clone_b_root =
        hola::path::normalize((root / "clones_b" / "WF_PARTIAL_MANIFEST_B").generic_string());
    const std::string blocked_manifest_path_string =
        hola::path::normalize(blocked_manifest_path.generic_string());

    require(result.outcome == IngestWorkflowOutcome::Failed,
            "partial-manifest workflow should fail when one manifest write fails");
    require(result.queue_state == IngestQueueItemState::Failed,
            "partial-manifest workflow queue state should be failed");
    require(result.manifests.size() == 1,
            "partial-manifest workflow should keep only the successful manifest metadata");
    require(result.session_paths.size() == 2,
            "partial-manifest workflow should still write both session json files");
    require(has_fatal_workflow_issue_for_path(result.issues, blocked_manifest_path_string),
            "partial-manifest workflow should report the blocked manifest path");

    const auto manifest_a_it = std::find_if(result.manifests.begin(), result.manifests.end(),
                                            [&](const IngestWorkflowManifest& manifest) {
                                                return manifest.root_path == clone_a_root;
                                            });
    require(manifest_a_it != result.manifests.end(),
            "partial-manifest workflow should keep the successful primary manifest metadata");
    require(result.session.manifest_sha256 == manifest_a_it->manifest_sha256,
            "partial-manifest workflow result session should keep the successful manifest checksum");

    const std::string session_a = read_text(root / "clones_a" / "WF_PARTIAL_MANIFEST_A" / "hola_ingest_session.json");
    const std::string session_b = read_text(root / "clones_b" / "WF_PARTIAL_MANIFEST_B" / "hola_ingest_session.json");

    require(session_a.find("\"manifest_path\":\"" + manifest_a_it->manifest_path + "\"") != std::string::npos,
            "successful primary session should preserve its manifest path");
    require(session_a.find("\"manifest_sha256\":\"" + manifest_a_it->manifest_sha256 + "\"") != std::string::npos,
            "successful primary session should preserve its manifest checksum");
    require(session_a.find("\"destination_root\":\"" + clone_a_root + "\"") != std::string::npos,
            "successful primary session should keep its own clone destination");
    require(session_a.find("\"destination_root\":\"" + clone_b_root + "\"") == std::string::npos,
            "successful primary session should not include the blocked clone destination");
    require(session_b.find("\"manifest_sha256\":\"\"") != std::string::npos,
            "session without a local manifest should clear the top-level manifest checksum");
    require(session_b.find("\"manifests\":[]") != std::string::npos,
            "session without a local manifest should not report manifest entries");
    require(session_b.find("\"destination_root\":\"" + clone_b_root + "\"") != std::string::npos,
            "session without a local manifest should keep its own clone destination");
    require(session_b.find("\"destination_root\":\"" + clone_a_root + "\"") == std::string::npos,
            "session without a local manifest should not include another clone destination");
    require(session_b.find(manifest_a_it->manifest_path) == std::string::npos,
            "session without a local manifest should not include another root's manifest path");
    require(session_b.find(manifest_a_it->manifest_sha256) == std::string::npos,
            "session without a local manifest should not include another root's manifest checksum");

    fs::remove_all(root, ec);
}

void assert_reingest_workflow_links_previous_session() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_reingest_link";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0007.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    IngestLedger ledger;

    auto first_scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!first_scan_result.ok()) {
        fail("reingest-link first workflow scan failed: " + first_scan_result.error().to_string());
    }

    IngestQueue first_queue;
    auto first_apply_result = first_queue.apply(first_scan_result.value());
    if (!first_apply_result.ok()) {
        fail("reingest-link first workflow queue apply failed: " +
             first_apply_result.error().to_string());
    }

    auto first_claimed = first_queue.claim_next();
    if (!first_claimed.ok()) {
        fail("reingest-link first workflow queue claim failed: " +
             first_claimed.error().to_string());
    }

    IngestWorkflowRequest first_request;
    first_request.queue_item = first_claimed.value();
    first_request.ingest_request.ingest_name = "WF_REINGEST_LINK_A";
    first_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_REINGEST_LINK_A",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto first_workflow_result =
        IngestWorkflow::run(first_request, &first_queue, nullptr, &ledger, nullptr, nullptr);
    if (!first_workflow_result.ok()) {
        fail("reingest-link first workflow run failed: " +
             first_workflow_result.error().to_string());
    }

    const IngestWorkflowResult& first = first_workflow_result.value();
    require(first.previous_session_id.is_nil(),
            "first reingest-link workflow should not have a previous session");
    require(first.previous_ingest_id.empty(),
            "first reingest-link workflow should not have a previous ingest id");
    require(first.session.previous_session_id.is_nil(),
            "first reingest-link session should not have a previous session");
    require(first.session.previous_ingest_id.empty(),
            "first reingest-link session should not have a previous ingest id");

    auto second_scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!second_scan_result.ok()) {
        fail("reingest-link second workflow scan failed: " + second_scan_result.error().to_string());
    }

    IngestQueue second_queue;
    auto second_apply_result = second_queue.apply(second_scan_result.value());
    if (!second_apply_result.ok()) {
        fail("reingest-link second workflow queue apply failed: " +
             second_apply_result.error().to_string());
    }

    auto second_claimed = second_queue.claim_next();
    if (!second_claimed.ok()) {
        fail("reingest-link second workflow queue claim failed: " +
             second_claimed.error().to_string());
    }

    IngestWorkflowRequest second_request;
    second_request.queue_item = second_claimed.value();
    second_request.ingest_request.ingest_name = "WF_REINGEST_LINK_B";
    second_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_REINGEST_LINK_B",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto second_workflow_result =
        IngestWorkflow::run(second_request, &second_queue, nullptr, &ledger, nullptr, nullptr);
    if (!second_workflow_result.ok()) {
        fail("reingest-link second workflow run failed: " +
             second_workflow_result.error().to_string());
    }

    const IngestWorkflowResult& second = second_workflow_result.value();
    require(second.previous_session_id == first.session.session_id,
            "second reingest-link workflow should link to the first session");
    require(second.previous_ingest_id == first.session.ingest_id,
            "second reingest-link workflow should link to the first ingest id");
    require(second.session.previous_session_id == first.session.session_id,
            "second reingest-link session should store the previous session id");
    require(second.session.previous_ingest_id == first.session.ingest_id,
            "second reingest-link session should store the previous ingest id");
    require(second.session.previous_session_id != second.session.session_id,
            "second reingest-link session should not self-link");
    require(second.session_paths.size() == 1,
            "second reingest-link workflow should write one session json");

    const IngestSessionRecord* latest =
        ledger.find_latest_by_source_fingerprint(second_claimed.value().fingerprint);
    require(latest != nullptr, "reingest-link ledger fingerprint lookup failed");
    require(latest->session_id == second.session.session_id,
            "reingest-link ledger should return the latest session");
    require(latest->previous_session_id == first.session.session_id,
            "reingest-link ledger latest session should store the previous session id");

    const std::string second_session_json = read_text(second.session_paths.front());
    require(second_session_json.find(first.session.session_id.to_string()) != std::string::npos,
            "reingest-link session json should encode the previous session id");
    require(second_session_json.find(first.session.ingest_id) != std::string::npos,
            "reingest-link session json should encode the previous ingest id");

    fs::remove_all(root, ec);
}

void assert_reingest_workflow_links_previous_session_after_queue_requeue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_reingest_queue_relink";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path media_path = root / "watch" / "audio_card" / "AUDIO" / "TAKE0008.WAV";
    std::vector<u8> original = build_wav();
    write_binary(media_path, original);

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    IngestQueue queue;
    IngestLedger ledger;

    auto first_scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!first_scan_result.ok()) {
        fail("reingest-queue first workflow scan failed: " + first_scan_result.error().to_string());
    }

    auto first_apply_result = queue.apply(first_scan_result.value());
    if (!first_apply_result.ok()) {
        fail("reingest-queue first workflow queue apply failed: " +
             first_apply_result.error().to_string());
    }

    auto first_claimed = queue.claim_next();
    if (!first_claimed.ok()) {
        fail("reingest-queue first workflow queue claim failed: " +
             first_claimed.error().to_string());
    }

    IngestWorkflowRequest first_request;
    first_request.queue_item = first_claimed.value();
    first_request.ingest_request.ingest_name = "WF_REINGEST_QUEUE_A";
    first_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_REINGEST_QUEUE_A",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto first_workflow_result =
        IngestWorkflow::run(first_request, &queue, nullptr, &ledger, nullptr, nullptr);
    if (!first_workflow_result.ok()) {
        fail("reingest-queue first workflow run failed: " +
             first_workflow_result.error().to_string());
    }

    const IngestWorkflowResult& first = first_workflow_result.value();
    require(first.previous_session_id.is_nil(),
            "first reingest-queue workflow should not have a previous session");
    require(first.session.previous_session_id.is_nil(),
            "first reingest-queue session should not have a previous session");

    std::vector<u8> rewritten = original;
    rewritten.back() = static_cast<u8>(rewritten.back() ^ 0x27u);
    write_binary(media_path, rewritten);

    auto refresh_result =
        IngestDiscovery::refresh(discovery_request, first_scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("reingest-queue refresh failed: " + refresh_result.error().to_string());
    }
    require(refresh_result.value().events.size() == 1,
            "reingest-queue refresh should report one event");
    require(refresh_result.value().events[0].kind == DiscoveryEventKind::Modified,
            "reingest-queue refresh should report modified volume");
    require(refresh_result.value().events[0].reason == "fingerprint_changed",
            "reingest-queue refresh should report fingerprint change");

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("reingest-queue refresh apply failed: " + refresh_apply.error().to_string());
    }

    auto refreshed_item = queue.find(first.session.queue_id);
    if (!refreshed_item.ok()) {
        fail("reingest-queue refreshed queue lookup failed: " +
             refreshed_item.error().to_string());
    }
    require(refreshed_item.value().state == IngestQueueItemState::Pending,
            "reingest-queue refreshed queue item should be pending");
    require(refreshed_item.value().note == "volume_updated",
            "reingest-queue refreshed queue item should note volume_updated");

    auto second_claimed = queue.claim_next();
    if (!second_claimed.ok()) {
        fail("reingest-queue second workflow queue claim failed: " +
             second_claimed.error().to_string());
    }
    require(second_claimed.value().queue_id == first_claimed.value().queue_id,
            "reingest-queue should preserve queue id across refresh");
    require(second_claimed.value().fingerprint != first_claimed.value().fingerprint,
            "reingest-queue second claim should carry the updated fingerprint");

    IngestWorkflowRequest second_request;
    second_request.queue_item = second_claimed.value();
    second_request.ingest_request.ingest_name = "WF_REINGEST_QUEUE_B";
    second_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_REINGEST_QUEUE_B",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto second_workflow_result =
        IngestWorkflow::run(second_request, &queue, nullptr, &ledger, nullptr, nullptr);
    if (!second_workflow_result.ok()) {
        fail("reingest-queue second workflow run failed: " +
             second_workflow_result.error().to_string());
    }

    const IngestWorkflowResult& second = second_workflow_result.value();
    require(second.previous_session_id == first.session.session_id,
            "reingest-queue workflow should link to the first session via queue id");
    require(second.previous_ingest_id == first.session.ingest_id,
            "reingest-queue workflow should link to the first ingest id via queue id");
    require(second.session.previous_session_id == first.session.session_id,
            "reingest-queue session should store the previous session id");
    require(second.session.previous_ingest_id == first.session.ingest_id,
            "reingest-queue session should store the previous ingest id");

    const IngestSessionRecord* latest_by_queue =
        ledger.find_latest_by_queue_id(second_claimed.value().queue_id);
    require(latest_by_queue != nullptr, "reingest-queue ledger queue lookup failed");
    require(latest_by_queue->session_id == second.session.session_id,
            "reingest-queue ledger queue lookup should return the latest session");
    require(latest_by_queue->previous_session_id == first.session.session_id,
            "reingest-queue ledger queue lookup should preserve the previous session link");

    const std::string second_session_json = read_text(second.session_paths.front());
    require(second_session_json.find(first.session.session_id.to_string()) != std::string::npos,
            "reingest-queue session json should encode the previous session id");
    require(second_session_json.find(first.session.ingest_id) != std::string::npos,
            "reingest-queue session json should encode the previous ingest id");

    fs::remove_all(root, ec);
}

void assert_recovered_runner_links_previous_session_from_restored_ledger() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_recovered_runner_link";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path media_path = root / "watch" / "audio_card" / "AUDIO" / "TAKE0009.WAV";
    std::vector<u8> original = build_wav();
    write_binary(media_path, original);

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    IngestQueue queue;
    IngestLedger ledger;

    auto first_scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!first_scan_result.ok()) {
        fail("recovered-runner-link first workflow scan failed: " +
             first_scan_result.error().to_string());
    }

    auto first_apply_result = queue.apply(first_scan_result.value());
    if (!first_apply_result.ok()) {
        fail("recovered-runner-link first workflow queue apply failed: " +
             first_apply_result.error().to_string());
    }

    auto first_claimed = queue.claim_next();
    if (!first_claimed.ok()) {
        fail("recovered-runner-link first workflow queue claim failed: " +
             first_claimed.error().to_string());
    }

    IngestWorkflowRequest first_request;
    first_request.queue_item = first_claimed.value();
    first_request.ingest_request.ingest_name = "WF_RESTART_LINK_A";
    first_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_RESTART_LINK_A",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto first_workflow_result =
        IngestWorkflow::run(first_request, &queue, nullptr, &ledger, nullptr, nullptr);
    if (!first_workflow_result.ok()) {
        fail("recovered-runner-link first workflow run failed: " +
             first_workflow_result.error().to_string());
    }

    const IngestWorkflowResult& first = first_workflow_result.value();
    require(first.previous_session_id.is_nil(),
            "recovered-runner-link first workflow should not have a previous session");

    std::vector<u8> rewritten = original;
    rewritten.back() = static_cast<u8>(rewritten.back() ^ 0x39u);
    write_binary(media_path, rewritten);

    auto refresh_result =
        IngestDiscovery::refresh(discovery_request, first_scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("recovered-runner-link refresh failed: " + refresh_result.error().to_string());
    }

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("recovered-runner-link refresh apply failed: " +
             refresh_apply.error().to_string());
    }

    auto second_claimed = queue.claim_next();
    if (!second_claimed.ok()) {
        fail("recovered-runner-link second workflow queue claim failed: " +
             second_claimed.error().to_string());
    }
    require(second_claimed.value().queue_id == first_claimed.value().queue_id,
            "recovered-runner-link should preserve queue id before restart");
    require(second_claimed.value().fingerprint != first_claimed.value().fingerprint,
            "recovered-runner-link second claim should carry the refreshed fingerprint");

    const fs::path queue_snapshot_path = root / "state" / "queue.snapshot";
    auto write_queue = queue.write_recovery_snapshot(queue_snapshot_path.string());
    if (!write_queue.ok()) {
        fail("recovered-runner-link queue snapshot write failed: " +
             write_queue.error().to_string());
    }

    const fs::path ledger_snapshot_path = root / "state" / "ledger.snapshot";
    auto write_ledger = ledger.write_recovery_snapshot(ledger_snapshot_path.string());
    if (!write_ledger.ok()) {
        fail("recovered-runner-link ledger snapshot write failed: " +
             write_ledger.error().to_string());
    }

    IngestQueue restored_queue;
    auto load_queue = restored_queue.load_recovery_snapshot(queue_snapshot_path.string());
    if (!load_queue.ok()) {
        fail("recovered-runner-link queue snapshot load failed: " +
             load_queue.error().to_string());
    }
    require(restored_queue.pending_count() == 0,
            "recovered-runner-link restored queue should require claimed-item recovery");

    IngestLedger restored_ledger;
    auto load_ledger = restored_ledger.load_recovery_snapshot(ledger_snapshot_path.string());
    if (!load_ledger.ok()) {
        fail("recovered-runner-link ledger snapshot load failed: " +
             load_ledger.error().to_string());
    }
    require(restored_ledger.size() == 1,
            "recovered-runner-link restored ledger should contain the first session");

    IngestQueueRunner runner;
    IngestQueueRunnerRequest runner_request;
    runner_request.poll_interval_ms = 25;
    runner_request.resume_recovered_claims = true;
    runner_request.workflow_request.ingest_request.ingest_name = "WF_RESTART_LINK_B";
    runner_request.workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_RESTART_LINK_B",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto runner_start = runner.start(runner_request, &restored_queue, nullptr, &restored_ledger);
    if (!runner_start.ok()) {
        fail("recovered-runner-link runner start failed: " + runner_start.error().to_string());
    }

    wait_until([&]() {
        return runner.state().completed_workflows == 1;
    }, "recovered runner link workflow completion");

    runner.stop();

    require(restored_ledger.size() == 2,
            "recovered-runner-link ledger should contain the restored and resumed sessions");
    const IngestSessionRecord* latest_by_queue =
        restored_ledger.find_latest_by_queue_id(second_claimed.value().queue_id);
    require(latest_by_queue != nullptr,
            "recovered-runner-link latest-by-queue lookup should succeed");
    require(latest_by_queue->session_id != first.session.session_id,
            "recovered-runner-link latest session should be a new session");
    require(latest_by_queue->previous_session_id == first.session.session_id,
            "recovered-runner-link latest session should preserve the previous session id");
    require(latest_by_queue->previous_ingest_id == first.session.ingest_id,
            "recovered-runner-link latest session should preserve the previous ingest id");
    require(latest_by_queue->source_fingerprint == second_claimed.value().fingerprint,
            "recovered-runner-link latest session should keep the refreshed fingerprint");

    const std::string resumed_session_json =
        read_text(root / "clones" / "WF_RESTART_LINK_B" / "hola_ingest_session.json");
    require(resumed_session_json.find(first.session.session_id.to_string()) != std::string::npos,
            "recovered-runner-link resumed session json should encode the previous session id");
    require(resumed_session_json.find(first.session.ingest_id) != std::string::npos,
            "recovered-runner-link resumed session json should encode the previous ingest id");

    fs::remove_all(root, ec);
}

void assert_recovery_store_restores_registry_for_resumed_runner() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_recovery_store";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path media_path = root / "watch" / "audio_card" / "AUDIO" / "TAKE0010.WAV";
    std::vector<u8> original = build_wav();
    write_binary(media_path, original);

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    IngestQueue queue;
    IngestLedger ledger;
    AssetRegistry registry;

    auto first_scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!first_scan_result.ok()) {
        fail("recovery-store first workflow scan failed: " +
             first_scan_result.error().to_string());
    }

    auto first_apply_result = queue.apply(first_scan_result.value());
    if (!first_apply_result.ok()) {
        fail("recovery-store first workflow queue apply failed: " +
             first_apply_result.error().to_string());
    }

    auto first_claimed = queue.claim_next();
    if (!first_claimed.ok()) {
        fail("recovery-store first workflow queue claim failed: " +
             first_claimed.error().to_string());
    }

    IngestWorkflowRequest first_request;
    first_request.queue_item = first_claimed.value();
    first_request.ingest_request.ingest_name = "WF_RECOVERY_STORE_A";
    first_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_RECOVERY_STORE_A",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto first_workflow_result =
        IngestWorkflow::run(first_request, &queue, &registry, &ledger, nullptr, nullptr);
    if (!first_workflow_result.ok()) {
        fail("recovery-store first workflow run failed: " +
             first_workflow_result.error().to_string());
    }

    const IngestWorkflowResult& first = first_workflow_result.value();
    require(first.previous_session_id.is_nil(),
            "recovery-store first workflow should not have a previous session");
    require(first.ingest.assets.size() == 1,
            "recovery-store first workflow should register one asset");
    require(registry.size() == 1,
            "recovery-store registry should contain one asset before restart");

    const std::string first_asset_path = first.ingest.assets[0].asset_path;
    const AssetInfo* first_asset = registry.find_by_path(first_asset_path);
    require(first_asset != nullptr,
            "recovery-store registry should preserve the first asset path before restart");

    std::vector<u8> rewritten = original;
    rewritten.back() = static_cast<u8>(rewritten.back() ^ 0x51u);
    write_binary(media_path, rewritten);

    auto refresh_result =
        IngestDiscovery::refresh(discovery_request, first_scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("recovery-store refresh failed: " + refresh_result.error().to_string());
    }

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("recovery-store refresh apply failed: " +
             refresh_apply.error().to_string());
    }

    auto second_claimed = queue.claim_next();
    if (!second_claimed.ok()) {
        fail("recovery-store second workflow queue claim failed: " +
             second_claimed.error().to_string());
    }
    require(second_claimed.value().queue_id == first_claimed.value().queue_id,
            "recovery-store should preserve queue id before restart");
    require(second_claimed.value().fingerprint != first_claimed.value().fingerprint,
            "recovery-store second claim should carry the refreshed fingerprint");

    const fs::path recovery_root = root / "state";
    auto save_state = IngestRecoveryStore::save(recovery_root.string(),
                                                &queue,
                                                &ledger,
                                                &registry);
    if (!save_state.ok()) {
        fail("recovery-store save failed: " + save_state.error().to_string());
    }
    require(fs::exists(save_state.value().queue_snapshot_path),
            "recovery-store should write queue snapshot");
    require(fs::exists(save_state.value().ledger_snapshot_path),
            "recovery-store should write ledger snapshot");
    require(fs::exists(save_state.value().asset_registry_path),
            "recovery-store should write asset registry json");

    IngestQueue restored_queue;
    IngestLedger restored_ledger;
    AssetRegistry restored_registry;
    auto load_state = IngestRecoveryStore::load(recovery_root.string(),
                                                &restored_queue,
                                                &restored_ledger,
                                                &restored_registry);
    if (!load_state.ok()) {
        fail("recovery-store load failed: " + load_state.error().to_string());
    }

    require(restored_queue.pending_count() == 0,
            "recovery-store restored queue should require claimed-item recovery");
    require(restored_ledger.size() == 1,
            "recovery-store restored ledger should preserve the first session");
    require(restored_registry.size() == 1,
            "recovery-store restored registry should preserve the first asset");

    const AssetInfo* restored_first_asset = restored_registry.find_by_path(first_asset_path);
    require(restored_first_asset != nullptr,
            "recovery-store restored registry should retain the first asset path");
    require(restored_first_asset->checksum == first_asset->checksum,
            "recovery-store restored registry should retain the first asset checksum");

    IngestQueueRunner runner;
    IngestQueueRunnerRequest runner_request;
    runner_request.poll_interval_ms = 25;
    runner_request.resume_recovered_claims = true;
    runner_request.workflow_request.ingest_request.ingest_name = "WF_RECOVERY_STORE_B";
    runner_request.workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_RECOVERY_STORE_B",
        "PRIMARY",
        true,
        true,
        false,
    });

    IngestWorkflowResult resumed_result;
    bool received_resumed_result = false;
    runner.on_result.connect([&](IngestWorkflowResult result) {
        resumed_result = std::move(result);
        received_resumed_result = true;
    });

    auto runner_start =
        runner.start(runner_request, &restored_queue, &restored_registry, &restored_ledger);
    if (!runner_start.ok()) {
        fail("recovery-store runner start failed: " + runner_start.error().to_string());
    }

    wait_until([&]() {
        return runner.state().completed_workflows == 1;
    }, "recovery-store runner workflow completion");

    runner.stop();

    require(received_resumed_result,
            "recovery-store runner should emit a resumed workflow result");
    require(restored_ledger.size() == 2,
            "recovery-store ledger should contain the restored and resumed sessions");
    require(restored_registry.size() == 2,
            "recovery-store registry should preserve prior assets and add resumed assets");
    require(resumed_result.previous_session_id == first.session.session_id,
            "recovery-store resumed result should link to the first session");
    require(resumed_result.previous_ingest_id == first.session.ingest_id,
            "recovery-store resumed result should link to the first ingest id");
    require(resumed_result.ingest.assets.size() == 1,
            "recovery-store resumed workflow should register one asset");

    const AssetInfo* resumed_asset =
        restored_registry.find_by_path(resumed_result.ingest.assets[0].asset_path);
    require(resumed_asset != nullptr,
            "recovery-store restored registry should register the resumed asset");
    require(restored_registry.find_by_path(first_asset_path) != nullptr,
            "recovery-store restored registry should still retain the first asset after resume");

    const IngestSessionRecord* latest_by_queue =
        restored_ledger.find_latest_by_queue_id(second_claimed.value().queue_id);
    require(latest_by_queue != nullptr,
            "recovery-store latest-by-queue lookup should succeed");
    require(latest_by_queue->previous_session_id == first.session.session_id,
            "recovery-store latest session should preserve the previous session id");
    require(latest_by_queue->previous_ingest_id == first.session.ingest_id,
            "recovery-store latest session should preserve the previous ingest id");

    const std::string resumed_session_json =
        read_text(root / "clones" / "WF_RECOVERY_STORE_B" / "hola_ingest_session.json");
    require(resumed_session_json.find(first.session.session_id.to_string()) != std::string::npos,
            "recovery-store resumed session json should encode the previous session id");
    require(resumed_session_json.find(first.session.ingest_id) != std::string::npos,
            "recovery-store resumed session json should encode the previous ingest id");

    fs::remove_all(root, ec);
}

void assert_recovery_store_loads_available_components_when_some_snapshots_are_missing() {
    const fs::path root = fs::temp_directory_path() /
        "hola_ingest_workflow_smoke_recovery_store_partial";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0014.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("partial-recovery-store scan failed: " + scan_result.error().to_string());
    }
    require(scan_result.value().volumes.size() == 1,
            "partial-recovery-store should discover one volume");

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("partial-recovery-store queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("partial-recovery-store queue claim failed: " + claimed.error().to_string());
    }

    auto mark_completed = queue.mark_completed(claimed.value().queue_id, "ingest_completed");
    if (!mark_completed.ok()) {
        fail("partial-recovery-store queue complete failed: " + mark_completed.error().to_string());
    }

    IngestLedger ledger;
    IngestSessionRecord session;
    session.session_id = StableId::generate();
    session.queue_id = claimed.value().queue_id;
    session.discovery_id = claimed.value().discovery_id;
    session.ingest_id = "INGEST_PARTIAL_RECOVERY";
    session.source_root = claimed.value().root_path;
    session.source_fingerprint = claimed.value().fingerprint;
    session.watch_root_path = claimed.value().watch_root_path;
    session.asset_root = hola::path::normalize((root / "clones" / "partial").generic_string());
    session.project_name = "ProjectPartial";
    session.operator_name = "OperatorPartial";
    session.state = IngestSessionState::Completed;
    session.queue_state = IngestQueueItemState::Completed;
    session.queue_note = "ingest_completed";
    session.started_utc_seconds = 100;
    session.finished_utc_seconds = 110;
    ledger.record_session(session);

    const fs::path recovery_root = root / "state";
    const IngestRecoveryPaths initial_paths =
        IngestRecoveryStore::resolve_paths(recovery_root.string());
    require(!initial_paths.queue_snapshot_present,
            "partial-recovery-store should start without a queue snapshot");
    require(!initial_paths.ledger_snapshot_present,
            "partial-recovery-store should start without a ledger snapshot");
    require(!initial_paths.asset_registry_present,
            "partial-recovery-store should start without an asset registry snapshot");

    auto save_state = IngestRecoveryStore::save(recovery_root.string(), &queue, &ledger, nullptr);
    if (!save_state.ok()) {
        fail("partial-recovery-store save failed: " + save_state.error().to_string());
    }

    require(save_state.value().queue_snapshot_present,
            "partial-recovery-store save should report the queue snapshot");
    require(save_state.value().ledger_snapshot_present,
            "partial-recovery-store save should report the ledger snapshot");
    require(!save_state.value().asset_registry_present,
            "partial-recovery-store save should report the missing registry snapshot");

    IngestQueue restored_queue;
    IngestLedger restored_ledger;
    AssetRegistry restored_registry;
    auto load_state = IngestRecoveryStore::load(recovery_root.string(),
                                                &restored_queue,
                                                &restored_ledger,
                                                &restored_registry);
    if (!load_state.ok()) {
        fail("partial-recovery-store load failed: " + load_state.error().to_string());
    }

    require(load_state.value().queue_snapshot_present,
            "partial-recovery-store load should detect the queue snapshot");
    require(load_state.value().ledger_snapshot_present,
            "partial-recovery-store load should detect the ledger snapshot");
    require(!load_state.value().asset_registry_present,
            "partial-recovery-store load should report the missing registry snapshot");
    require(!fs::exists(load_state.value().asset_registry_path),
            "partial-recovery-store should keep the registry snapshot absent on disk");

    auto restored_item = restored_queue.find(claimed.value().queue_id);
    if (!restored_item.ok()) {
        fail("partial-recovery-store restored queue lookup failed: " +
             restored_item.error().to_string());
    }
    require(restored_item.value().state == IngestQueueItemState::Completed,
            "partial-recovery-store should restore the completed queue state");
    require(restored_item.value().note == "ingest_completed",
            "partial-recovery-store should restore the queue note");

    require(restored_ledger.size() == 1,
            "partial-recovery-store should restore the ledger session");
    const IngestSessionRecord* restored_session = restored_ledger.find(session.session_id);
    require(restored_session != nullptr,
            "partial-recovery-store should restore the specific session");
    require(restored_session->queue_id == session.queue_id,
            "partial-recovery-store restored session queue id mismatch");
    require(restored_session->queue_note == session.queue_note,
            "partial-recovery-store restored session queue note mismatch");
    require(restored_registry.size() == 0,
            "partial-recovery-store should leave the registry empty when no snapshot exists");

    fs::remove_all(root, ec);
}

void assert_clone_workflow_writes_session_without_manifest() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_clone_session_only";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0011.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        3,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("clone-session-only workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("clone-session-only workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("clone-session-only workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_SESSION_ONLY";
    workflow_request.manifest_file_name.clear();
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_SESSION_ONLY",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, nullptr, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("clone-session-only workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    require(result.outcome == IngestWorkflowOutcome::Completed,
            "clone-session-only workflow outcome should be completed");
    require(result.manifests.empty(),
            "clone-session-only workflow should not write a manifest");
    require(result.session.manifest_sha256.empty(),
            "clone-session-only workflow session should not report a manifest checksum");
    require(result.session_paths.size() == 1,
            "clone-session-only workflow should write one session json");
    require(fs::exists(result.session_paths.front()),
            "clone-session-only workflow session path should exist");
    require(fs::exists(root / "clones" / "WF_SESSION_ONLY" / "hola_ingest_session.json"),
            "clone-session-only workflow should write session json to the clone root");
    require(!fs::exists(root / "clones" / "WF_SESSION_ONLY" / "hola_ingest_manifest.json"),
            "clone-session-only workflow should not write the default manifest");
    const std::string session_json = read_text(root / "clones" / "WF_SESSION_ONLY" / "hola_ingest_session.json");
    require(session_json.find("\"manifest_sha256\":\"\"") != std::string::npos,
            "clone-session-only workflow session json should clear manifest checksum");
    require(session_json.find("\"manifests\":[]") != std::string::npos,
            "clone-session-only workflow session json should report no manifests");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("clone-session-only workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Completed,
            "clone-session-only workflow should complete the queue item");

    fs::remove_all(root, ec);
}

void assert_clone_free_workflow_writes_session_to_source() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_source_session";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0012.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        2,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("source-session workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("source-session workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("source-session workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_SOURCE_SESSION";
    workflow_request.manifest_file_name.clear();

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, nullptr, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("source-session workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    require(result.outcome == IngestWorkflowOutcome::Completed,
            "clone-free workflow outcome should be completed");
    require(result.manifests.empty(),
            "clone-free workflow should not write a manifest when manifest_file_name is empty");
    require(result.session.manifest_sha256.empty(),
            "clone-free workflow session should not report a manifest checksum");
    require(result.session_paths.size() == 1,
            "clone-free workflow should write one session json");
    require(fs::exists(root / "watch" / "audio_card" / "hola_ingest_session.json"),
            "clone-free workflow should write session json to the source root");
    const std::string session_json = read_text(root / "watch" / "audio_card" / "hola_ingest_session.json");
    require(session_json.find("\"manifest_sha256\":\"\"") != std::string::npos,
            "clone-free workflow session json should clear manifest checksum");
    require(session_json.find("\"manifests\":[]") != std::string::npos,
            "clone-free workflow session json should report no manifests");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("source-session workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Completed,
            "clone-free workflow should complete the queue item");

    fs::remove_all(root, ec);
}

void assert_clone_free_workflow_can_suppress_session_independently() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_session_suppressed";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0013.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        2,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("session-suppressed workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("session-suppressed workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("session-suppressed workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_NO_SESSION";
    workflow_request.manifest_file_name = "ingest_manifest.json";
    workflow_request.write_session_to_source_when_clone_free = false;

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, nullptr, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("session-suppressed workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    require(result.outcome == IngestWorkflowOutcome::Completed,
            "session-suppressed workflow outcome should be completed");
    require(result.manifests.size() == 1,
            "session-suppressed workflow should still write one manifest");
    require(result.session_paths.empty(),
            "session-suppressed workflow should not report session json paths");
    require(fs::exists(root / "watch" / "audio_card" / "ingest_manifest.json"),
            "session-suppressed workflow should still write the manifest");
    require(!fs::exists(root / "watch" / "audio_card" / "hola_ingest_session.json"),
            "session-suppressed workflow should not write a session json");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("session-suppressed workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Completed,
            "session-suppressed workflow should complete the queue item");

    fs::remove_all(root, ec);
}

void assert_reserved_manifest_name_sanitized() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_manifest_name";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0008.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        3,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("reserved manifest workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("reserved manifest queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("reserved manifest queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_RESERVED";
    workflow_request.manifest_file_name = "CON.json";
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_RESERVED",
        "PRIMARY",
        true,
        true,
        false,
    });

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, nullptr, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("reserved manifest workflow run failed: " + workflow_result.error().to_string());
    }

    require(fs::exists(root / "clones" / "WF_RESERVED" / "_CON.json"),
            "reserved manifest file name should be sanitized");

    fs::remove_all(root, ec);
}

void assert_session_write_failure_downgrades_workflow(bool queue_fail_on_completed_with_issues) {
    const fs::path root = fs::temp_directory_path() /
        (queue_fail_on_completed_with_issues
             ? "hola_ingest_workflow_smoke_session_write_failed_queue_failed"
             : "hola_ingest_workflow_smoke_session_write_failed_queue_completed");
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0901.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        3,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("session-write-failed workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("session-write-failed workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("session-write-failed workflow queue claim failed: " + claimed.error().to_string());
    }

    const fs::path clone_root = root / "clones" / "WF_SESSION_WRITE_FAILED";
    const fs::path blocked_session_path = clone_root / "hola_ingest_session.json";
    fs::create_directories(blocked_session_path);

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_SESSION_WRITE_FAILED";
    workflow_request.queue_fail_on_completed_with_issues = queue_fail_on_completed_with_issues;
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_SESSION_WRITE_FAILED",
        "PRIMARY",
        true,
        true,
        true,
    });

    IngestLedger ledger;
    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, &ledger, nullptr, nullptr);
    if (!workflow_result.ok()) {
        fail("session-write-failed workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    const IngestQueueItemState expected_queue_state = queue_fail_on_completed_with_issues
        ? IngestQueueItemState::Failed
        : IngestQueueItemState::Completed;
    const std::string blocked_session_path_string = blocked_session_path.generic_string();

    require(result.outcome == IngestWorkflowOutcome::CompletedWithIssues,
            "session-write-failed workflow should downgrade to completed_with_issues");
    require(result.queue_state == expected_queue_state,
            "session-write-failed workflow queue state mismatch");
    require(result.queue_note.find("completed_with_issues") == 0,
            "session-write-failed workflow queue note should reflect completed_with_issues");
    require(result.session.state == IngestSessionState::CompletedWithIssues,
            "session-write-failed workflow session state mismatch");
    require(result.session.queue_state == expected_queue_state,
            "session-write-failed workflow session queue state mismatch");
    require(result.session.queue_note == result.queue_note,
            "session-write-failed workflow session queue note mismatch");
    require(result.session_paths.empty(),
            "session-write-failed workflow should not report session paths");
    require(has_workflow_issue_for_path(result.issues, blocked_session_path_string),
            "session-write-failed workflow should report the session write issue");
    require(has_session_issue_for_path(result.session.issues, blocked_session_path_string),
            "session-write-failed workflow session should include the session write issue");
    require(ledger.size() == 1,
            "session-write-failed workflow should record one ledger session");

    const IngestSessionRecord* ledger_session = ledger.find(result.session.session_id);
    require(ledger_session != nullptr,
            "session-write-failed workflow should record the final session in ledger");
    require(ledger_session->state == IngestSessionState::CompletedWithIssues,
            "session-write-failed ledger session state mismatch");
    require(ledger_session->queue_state == expected_queue_state,
            "session-write-failed ledger queue state mismatch");
    require(ledger_session->queue_note == result.queue_note,
            "session-write-failed ledger queue note mismatch");
    require(has_session_issue_for_path(ledger_session->issues, blocked_session_path_string),
            "session-write-failed ledger session should include the supplemental issue");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("session-write-failed workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == expected_queue_state,
            "session-write-failed workflow queue item state mismatch");
    require(queue_item.value().note == result.queue_note,
            "session-write-failed workflow queue item note mismatch");
    require(fs::is_directory(blocked_session_path),
            "session-write-failed workflow should keep the blocking directory in place");

    fs::remove_all(root, ec);
}

void assert_queue_update_failure_rewrites_session_json() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_queue_update_failed";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0951.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        3,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("queue-update-failed workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue discovery_queue;
    auto apply_result = discovery_queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("queue-update-failed workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = discovery_queue.claim_next();
    if (!claimed.ok()) {
        fail("queue-update-failed workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_QUEUE_UPDATE_FAILED";
    workflow_request.manifest_file_name.clear();
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_QUEUE_UPDATE_FAILED",
        "PRIMARY",
        true,
        true,
        false,
    });

    IngestQueue unrelated_queue;
    IngestLedger ledger;
    auto workflow_result = IngestWorkflow::run(
        workflow_request,
        &unrelated_queue,
        nullptr,
        &ledger,
        nullptr,
        nullptr);
    if (!workflow_result.ok()) {
        fail("queue-update-failed workflow run failed: " + workflow_result.error().to_string());
    }

    const IngestWorkflowResult& result = workflow_result.value();
    const fs::path session_path =
        root / "clones" / "WF_QUEUE_UPDATE_FAILED" / "hola_ingest_session.json";
    const std::string session_json = read_text(session_path);

    require(result.outcome == IngestWorkflowOutcome::Failed,
            "queue-update-failed workflow should end in failed");
    require(result.queue_state == IngestQueueItemState::Failed,
            "queue-update-failed workflow queue state mismatch");
    require(result.queue_note.find("failed") == 0,
            "queue-update-failed workflow queue note should reflect failure");
    require(result.session.state == IngestSessionState::Failed,
            "queue-update-failed workflow session state mismatch");
    require(result.session.queue_state == IngestQueueItemState::Failed,
            "queue-update-failed workflow session queue state mismatch");
    require(result.session.queue_note == result.queue_note,
            "queue-update-failed workflow session queue note mismatch");
    require(result.session_paths.size() == 1,
            "queue-update-failed workflow should keep one successfully rewritten session path");
    require(fs::exists(result.session_paths.front()),
            "queue-update-failed workflow reported session path should exist");
    require(fs::exists(session_path),
            "queue-update-failed workflow should write the session json");
    require(has_queue_update_failure_issue(result.issues),
            "queue-update-failed workflow should report the queue update failure");
    require(has_queue_update_failure_issue(result.session.issues),
            "queue-update-failed workflow session should include the queue update failure");
    require(ledger.size() == 1,
            "queue-update-failed workflow should record one ledger session");

    const IngestSessionRecord* ledger_session = ledger.find(result.session.session_id);
    require(ledger_session != nullptr,
            "queue-update-failed workflow should record the final session in ledger");
    require(ledger_session->state == IngestSessionState::Failed,
            "queue-update-failed ledger session state mismatch");
    require(ledger_session->queue_state == IngestQueueItemState::Failed,
            "queue-update-failed ledger session queue state mismatch");
    require(ledger_session->queue_note == result.queue_note,
            "queue-update-failed ledger session queue note mismatch");
    require(has_queue_update_failure_issue(ledger_session->issues),
            "queue-update-failed ledger session should include the queue update failure");

    require(session_json.find("\"state\":\"failed\"") != std::string::npos,
            "queue-update-failed session json should encode failed state");
    require(session_json.find("\"state\":\"completed\"") == std::string::npos,
            "queue-update-failed session json should not keep the provisional completed state");
    require(session_json.find("\"state\":\"completed_with_issues\"") == std::string::npos,
            "queue-update-failed session json should not keep the provisional completed_with_issues state");
    require(session_json.find("\"queue_state\":\"failed\"") != std::string::npos,
            "queue-update-failed session json should encode failed queue state");
    require(session_json.find("\"queue_note\":\"" + result.queue_note + "\"") != std::string::npos,
            "queue-update-failed session json should encode the final queue note");
    require(session_json.find(result.session.session_id.to_string()) != std::string::npos,
            "queue-update-failed session json should keep the final session id");
    require(session_json.find("Ingest queue item was not found") != std::string::npos,
            "queue-update-failed session json should include the queue update issue");

    fs::remove_all(root, ec);
}

void assert_empty_source_root_failure_updates_queue_and_ledger() {
    const fs::path root = fs::temp_directory_path() /
        "hola_ingest_workflow_smoke_empty_source_root_queue_failure";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE0991.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        3,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("empty-source-root workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("empty-source-root workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("empty-source-root workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.queue_item.root_path.clear();
    workflow_request.ingest_request.source_root.clear();
    workflow_request.ingest_request.ingest_name = "WF_EMPTY_SOURCE_ROOT";
    workflow_request.manifest_file_name = "ingest_manifest.json";
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_EMPTY_SOURCE_ROOT",
        "PRIMARY",
        true,
        true,
        false,
    });

    AssetRegistry registry;
    IngestLedger ledger;
    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, &registry, &ledger, nullptr, nullptr);
    require(!workflow_result.ok(),
            "expected empty-source-root workflow to fail with invalid argument");
    require(workflow_result.error().code() == StatusCode::InvalidArgument,
            "unexpected empty-source-root workflow status");

    const std::string expected_note = workflow_result.error().to_string();
    require(expected_note.find("Ingest workflow source_root is empty") != std::string::npos,
            "empty-source-root workflow note mismatch");
    require(registry.size() == 0,
            "empty-source-root workflow should not register ingest artifacts");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("empty-source-root workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Failed,
            "empty-source-root workflow should fail the claimed queue item");
    require(queue_item.value().note == expected_note,
            "empty-source-root workflow queue note mismatch");

    require(ledger.size() == 1,
            "empty-source-root workflow should record exactly one failed session");
    const auto sessions = ledger.sessions();
    require(sessions.size() == 1,
            "empty-source-root workflow should keep one ledger session");
    require(sessions[0]->state == IngestSessionState::Failed,
            "empty-source-root workflow ledger session state mismatch");
    require(sessions[0]->queue_state == IngestQueueItemState::Failed,
            "empty-source-root workflow ledger queue state mismatch");
    require(sessions[0]->queue_note == expected_note,
            "empty-source-root workflow ledger queue note mismatch");
    require(sessions[0]->issues.size() == 1,
            "empty-source-root workflow ledger session should only record the invalid argument issue");
    require(has_session_status_issue(sessions[0]->issues, StatusCode::InvalidArgument, "failed"),
            "empty-source-root workflow ledger session should record the invalid argument issue");

    const fs::path clone_root = root / "clones" / "WF_EMPTY_SOURCE_ROOT";
    require(!fs::exists(clone_root),
            "empty-source-root workflow should not create the clone root");
    require(!fs::exists(clone_root / "ingest_manifest.json"),
            "empty-source-root workflow should not write a manifest");
    require(!fs::exists(clone_root / "hola_ingest_session.json"),
            "empty-source-root workflow should not write a session json");

    fs::remove_all(root, ec);
}

void assert_stale_claim_requeues_changed_source_volume() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_stale_claim";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path media_path = root / "watch" / "audio_card" / "AUDIO" / "TAKE1101.WAV";
    const std::vector<u8> original = build_wav();
    write_binary(media_path, original);

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        3,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("stale-claim workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("stale-claim workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("stale-claim workflow queue claim failed: " + claimed.error().to_string());
    }

    std::vector<u8> rewritten = original;
    rewritten.back() = static_cast<u8>(rewritten.back() ^ 0x5Au);
    write_binary(media_path, rewritten);

    auto refresh_result =
        IngestDiscovery::refresh(discovery_request, scan_result.value(), nullptr, nullptr);
    if (!refresh_result.ok()) {
        fail("stale-claim workflow refresh failed: " + refresh_result.error().to_string());
    }
    require(refresh_result.value().events.size() == 1,
            "stale-claim workflow should report one refresh event");
    require(refresh_result.value().events[0].kind == DiscoveryEventKind::Modified,
            "stale-claim workflow should report a modified volume");
    require(refresh_result.value().events[0].reason == "fingerprint_changed",
            "stale-claim workflow should report fingerprint_changed");

    auto refresh_apply = queue.apply(refresh_result.value());
    if (!refresh_apply.ok()) {
        fail("stale-claim workflow refresh apply failed: " + refresh_apply.error().to_string());
    }

    auto refreshed_item = queue.find(claimed.value().queue_id);
    if (!refreshed_item.ok()) {
        fail("stale-claim workflow refreshed queue lookup failed: " +
             refreshed_item.error().to_string());
    }
    require(refreshed_item.value().state == IngestQueueItemState::Claimed,
            "stale-claim workflow should keep the item claimed until workflow validation runs");
    require(refreshed_item.value().fingerprint != claimed.value().fingerprint,
            "stale-claim workflow should update the live queue fingerprint");

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_STALE_CLAIM";
    workflow_request.manifest_file_name = "ingest_manifest.json";
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_STALE_CLAIM",
        "PRIMARY",
        true,
        true,
        false,
    });

    AssetRegistry registry;
    IngestLedger ledger;
    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, &registry, &ledger, nullptr, nullptr);
    require(!workflow_result.ok(),
            "expected stale-claim workflow to fail before cloning");
    require(workflow_result.error().code() == StatusCode::FailedPrecondition,
            "unexpected stale-claim workflow status");
    require(workflow_result.error().to_string().find("changed since it was claimed") != std::string::npos,
            "stale-claim workflow error should explain the stale claim");
    require(registry.size() == 0,
            "stale-claim workflow should not register ingest artifacts");

    auto requeued_item = queue.find(claimed.value().queue_id);
    if (!requeued_item.ok()) {
        fail("stale-claim workflow requeued item lookup failed: " +
             requeued_item.error().to_string());
    }
    require(requeued_item.value().state == IngestQueueItemState::Pending,
            "stale-claim workflow should requeue the item");
    require(requeued_item.value().note == "volume_changed_since_claim",
            "stale-claim workflow should tag the queue item as stale");
    require(requeued_item.value().fingerprint == refreshed_item.value().fingerprint,
            "stale-claim workflow should preserve the refreshed queue fingerprint");

    require(ledger.size() == 1,
            "stale-claim workflow should record one failed session");
    const auto sessions = ledger.sessions();
    require(sessions.size() == 1,
            "stale-claim workflow should keep one ledger session");
    require(sessions[0]->state == IngestSessionState::Failed,
            "stale-claim workflow session state mismatch");
    require(sessions[0]->queue_state == IngestQueueItemState::Pending,
            "stale-claim workflow session should reflect the requeue");
    require(sessions[0]->queue_note == "volume_changed_since_claim",
            "stale-claim workflow session queue note mismatch");
    require(sessions[0]->source_fingerprint == refreshed_item.value().fingerprint,
            "stale-claim workflow session should record the actual refreshed fingerprint");
    require(sessions[0]->source_fingerprint != claimed.value().fingerprint,
            "stale-claim workflow session should not keep the stale fingerprint");
    require(has_session_status_issue(sessions[0]->issues, StatusCode::FailedPrecondition, "failed"),
            "stale-claim workflow session should record the failed-precondition issue");

    const fs::path clone_root = root / "clones" / "WF_STALE_CLAIM";
    require(!fs::exists(clone_root),
            "stale-claim workflow should not create the clone root");
    require(!fs::exists(clone_root / "ingest_manifest.json"),
            "stale-claim workflow should not write a manifest");
    require(!fs::exists(clone_root / "hola_ingest_session.json"),
            "stale-claim workflow should not write a session json");

    fs::remove_all(root, ec);
}

void assert_cancelled_workflow_requeues_and_rolls_back() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_cancel";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE2001.WAV", build_wav());
    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE2002.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("cancel workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("cancel workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("cancel workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_CANCEL";
    workflow_request.ingest_request.copy_block_bytes = 4096;
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_CANCEL",
        "PRIMARY",
        true,
        true,
        false,
    });

    CancelToken cancel;
    IngestLedger ledger;
    Signal<CardIngestProgress> progress;
    progress.connect([&](const CardIngestProgress& state) {
        if (!cancel.is_cancelled() &&
            state.stage == CardIngestStage::Copying &&
            state.file_index >= 2 &&
            state.bytes_done > 0) {
            cancel.cancel_with_reason("workflow_smoke_cancel");
        }
    });

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, &ledger, &progress, &cancel);
    require(!workflow_result.ok(), "expected cancelled workflow to fail with cancellation");
    require(workflow_result.error().code() == StatusCode::Cancelled,
            "unexpected cancelled workflow status");
    require(ledger.size() == 1, "cancelled workflow should still record a session");

    const auto sessions = ledger.sessions();
    require(sessions.size() == 1, "expected one cancelled workflow session");
    require(sessions[0]->state == IngestSessionState::Cancelled,
            "cancelled workflow session should be marked cancelled");
    require(sessions[0]->queue_state == IngestQueueItemState::Pending,
            "cancelled workflow session should reflect queue requeue");
    require(sessions[0]->source_fingerprint == claimed.value().fingerprint,
            "cancelled workflow session fingerprint mismatch");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("cancel workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Pending,
            "cancelled workflow should requeue ingest item");
    require(queue_item.value().note == "ingest_cancelled",
            "cancelled workflow should tag queue item as cancelled");
    require(!fs::exists(root / "clones" / "WF_CANCEL"),
            "cancelled workflow should roll back clone destination");

    fs::remove_all(root, ec);
}

void assert_cancelled_workflow_marks_failed_without_requeue() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_workflow_smoke_cancel_no_requeue";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE2051.WAV", build_wav());
    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE2052.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("cancel-no-requeue workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("cancel-no-requeue workflow queue apply failed: " + apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("cancel-no-requeue workflow queue claim failed: " + claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_CANCEL_NO_REQUEUE";
    workflow_request.ingest_request.copy_block_bytes = 4096;
    workflow_request.requeue_on_cancel = false;
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_CANCEL_NO_REQUEUE",
        "PRIMARY",
        true,
        true,
        false,
    });

    CancelToken cancel;
    IngestLedger ledger;
    Signal<CardIngestProgress> progress;
    progress.connect([&](const CardIngestProgress& state) {
        if (!cancel.is_cancelled() &&
            state.stage == CardIngestStage::Copying &&
            state.file_index >= 2 &&
            state.bytes_done > 0) {
            cancel.cancel_with_reason("workflow_smoke_cancel_no_requeue");
        }
    });

    auto workflow_result = IngestWorkflow::run(workflow_request, &queue, nullptr, &ledger, &progress, &cancel);
    require(!workflow_result.ok(),
            "expected cancelled no-requeue workflow to fail with cancellation");
    require(workflow_result.error().code() == StatusCode::Cancelled,
            "unexpected cancelled no-requeue workflow status");
    const std::string cancel_status = workflow_result.error().to_string();

    require(ledger.size() == 1,
            "cancelled no-requeue workflow should still record one session");
    const auto sessions = ledger.sessions();
    require(sessions.size() == 1,
            "expected one cancelled no-requeue workflow session");
    require(sessions[0]->state == IngestSessionState::Cancelled,
            "cancelled no-requeue workflow session should be marked cancelled");
    require(sessions[0]->queue_state == IngestQueueItemState::Failed,
            "cancelled no-requeue workflow session should mark the queue failed");
    require(sessions[0]->queue_note == cancel_status,
            "cancelled no-requeue workflow session note mismatch");
    require(sessions[0]->queue_note != "ingest_cancelled",
            "cancelled no-requeue workflow session should keep the cancel status note");
    require(sessions[0]->source_fingerprint == claimed.value().fingerprint,
            "cancelled no-requeue workflow session fingerprint mismatch");
    require(sessions[0]->issues.size() == 1,
            "cancelled no-requeue workflow session should only record the cancel issue");
    require(has_session_status_issue(sessions[0]->issues, StatusCode::Cancelled, "cancelled"),
            "cancelled no-requeue workflow session should include the cancel issue");

    auto queue_item = queue.find(claimed.value().queue_id);
    if (!queue_item.ok()) {
        fail("cancel-no-requeue workflow queue lookup failed: " + queue_item.error().to_string());
    }
    require(queue_item.value().state == IngestQueueItemState::Failed,
            "cancelled no-requeue workflow should fail the queue item");
    require(queue_item.value().note == cancel_status,
            "cancelled no-requeue workflow queue note mismatch");
    require(queue_item.value().note != "ingest_cancelled",
            "cancelled no-requeue workflow queue note should keep the cancel status");

    const fs::path clone_root = root / "clones" / "WF_CANCEL_NO_REQUEUE";
    require(!fs::exists(clone_root),
            "cancelled no-requeue workflow should roll back clone destination");
    require(!fs::exists(clone_root / "hola_ingest_manifest.json"),
            "cancelled no-requeue workflow should not write a manifest");
    require(!fs::exists(clone_root / "hola_ingest_session.json"),
            "cancelled no-requeue workflow should not write a session json");

    fs::remove_all(root, ec);
}

void assert_cancelled_workflow_records_queue_update_failure_issue() {
    const fs::path root =
        fs::temp_directory_path() / "hola_ingest_workflow_smoke_cancel_queue_update_failed";
    std::error_code ec;
    fs::remove_all(root, ec);

    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE2101.WAV", build_wav());
    write_binary(root / "watch" / "audio_card" / "AUDIO" / "TAKE2102.WAV", build_wav());

    DiscoveryRequest discovery_request;
    discovery_request.roots.push_back({
        (root / "watch").string(),
        false,
        true,
        false,
        true,
        true,
        2,
        4,
    });

    auto scan_result = IngestDiscovery::scan(discovery_request, nullptr, nullptr);
    if (!scan_result.ok()) {
        fail("cancel-queue-update-failed workflow scan failed: " + scan_result.error().to_string());
    }

    IngestQueue queue;
    auto apply_result = queue.apply(scan_result.value());
    if (!apply_result.ok()) {
        fail("cancel-queue-update-failed workflow queue apply failed: " +
             apply_result.error().to_string());
    }

    auto claimed = queue.claim_next();
    if (!claimed.ok()) {
        fail("cancel-queue-update-failed workflow queue claim failed: " +
             claimed.error().to_string());
    }

    IngestWorkflowRequest workflow_request;
    workflow_request.queue_item = claimed.value();
    workflow_request.ingest_request.ingest_name = "WF_CANCEL_QUEUE_UPDATE_FAILED";
    workflow_request.ingest_request.copy_block_bytes = 4096;
    workflow_request.ingest_request.clone_targets.push_back({
        (root / "clones").string(),
        "WF_CANCEL_QUEUE_UPDATE_FAILED",
        "PRIMARY",
        true,
        true,
        false,
    });

    IngestQueue missing_queue;
    CancelToken cancel;
    IngestLedger ledger;
    Signal<CardIngestProgress> progress;
    progress.connect([&](const CardIngestProgress& state) {
        if (!cancel.is_cancelled() &&
            state.stage == CardIngestStage::Copying &&
            state.file_index >= 2 &&
            state.bytes_done > 0) {
            cancel.cancel_with_reason("workflow_smoke_cancel_queue_update_failed");
        }
    });

    auto workflow_result =
        IngestWorkflow::run(workflow_request, &missing_queue, nullptr, &ledger, &progress, &cancel);
    require(!workflow_result.ok(),
            "expected cancelled queue-update-failed workflow to fail with cancellation");
    require(workflow_result.error().code() == StatusCode::Cancelled,
            "unexpected cancelled queue-update-failed workflow status");
    require(ledger.size() == 1,
            "cancelled queue-update-failed workflow should still record one session");

    const auto sessions = ledger.sessions();
    require(sessions.size() == 1, "expected one cancelled queue-update-failed workflow session");
    require(sessions[0]->state == IngestSessionState::Cancelled,
            "cancelled queue-update-failed workflow session should be marked cancelled");
    require(sessions[0]->queue_state == IngestQueueItemState::Pending,
            "cancelled queue-update-failed workflow session should keep the requeue state");
    require(sessions[0]->queue_note == "ingest_cancelled",
            "cancelled queue-update-failed workflow session note mismatch");
    require(sessions[0]->source_fingerprint == claimed.value().fingerprint,
            "cancelled queue-update-failed workflow session fingerprint mismatch");
    require(sessions[0]->issues.size() == 2,
            "cancelled queue-update-failed workflow session should record two issues");
    require(has_session_status_issue(sessions[0]->issues, StatusCode::Cancelled, "cancelled"),
            "cancelled queue-update-failed workflow session should include the cancel issue");
    require(has_queue_update_failure_issue(sessions[0]->issues),
            "cancelled queue-update-failed workflow session should include the queue update failure");
    require(!fs::exists(root / "clones" / "WF_CANCEL_QUEUE_UPDATE_FAILED"),
            "cancelled queue-update-failed workflow should roll back clone destination");

    fs::remove_all(root, ec);
}

void assert_queue_and_ledger_recovery_snapshots_roundtrip() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_recovery_snapshot_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    try {
        const auto normalize = [](const fs::path& value) {
            return hola::path::normalize(value.lexically_normal().generic_string());
        };

        IngestQueue queue;
        DiscoverySnapshot snapshot;
        snapshot.scanned_utc_seconds = 200;

        DiscoveredVolume completed_volume;
        completed_volume.discovery_id = StableId::generate();
        completed_volume.watch_root_path = normalize(root / "watch");
        completed_volume.root_path = normalize(root / "watch" / "CARD_A");
        completed_volume.fingerprint = "fingerprint_a";
        completed_volume.inventory.volume_name = "CARD_A";
        completed_volume.inventory.kind = media_fmt::VolumeKind::CameraCard;
        completed_volume.inventory.layout = media_fmt::VolumeLayoutKind::SonyXdcam;
        completed_volume.inventory.total_bytes = 4096;
        completed_volume.inventory.media_bytes = 3072;
        completed_volume.inventory.clip_count = 4;
        completed_volume.priority = 20;
        completed_volume.auto_queue = true;
        completed_volume.first_seen_utc_seconds = 190;
        completed_volume.last_seen_utc_seconds = 200;

        DiscoveredVolume claimed_volume;
        claimed_volume.discovery_id = StableId::generate();
        claimed_volume.watch_root_path = normalize(root / "watch");
        claimed_volume.root_path = normalize(root / "watch" / "CARD_B");
        claimed_volume.fingerprint = "fingerprint_b";
        claimed_volume.inventory.volume_name = "CARD_B";
        claimed_volume.inventory.kind = media_fmt::VolumeKind::CameraCard;
        claimed_volume.inventory.layout = media_fmt::VolumeLayoutKind::Avchd;
        claimed_volume.inventory.total_bytes = 2048;
        claimed_volume.inventory.media_bytes = 1536;
        claimed_volume.inventory.clip_count = 2;
        claimed_volume.priority = 10;
        claimed_volume.auto_queue = true;
        claimed_volume.first_seen_utc_seconds = 191;
        claimed_volume.last_seen_utc_seconds = 200;

        DiscoveredVolume ignored_volume;
        ignored_volume.discovery_id = StableId::generate();
        ignored_volume.watch_root_path = normalize(root / "watch");
        ignored_volume.root_path = normalize(root / "watch" / "CARD_C");
        ignored_volume.fingerprint = "fingerprint_c";
        ignored_volume.inventory.volume_name = "CARD_C";
        ignored_volume.inventory.kind = media_fmt::VolumeKind::AudioCard;
        ignored_volume.inventory.layout = media_fmt::VolumeLayoutKind::AudioRecorder;
        ignored_volume.inventory.total_bytes = 1024;
        ignored_volume.inventory.media_bytes = 768;
        ignored_volume.inventory.clip_count = 1;
        ignored_volume.priority = 5;
        ignored_volume.auto_queue = false;
        ignored_volume.first_seen_utc_seconds = 192;
        ignored_volume.last_seen_utc_seconds = 200;

        snapshot.volumes = {completed_volume, claimed_volume, ignored_volume};

        auto apply_result = queue.apply(snapshot);
        require(apply_result.ok(), "queue recovery snapshot apply failed: " +
                                       apply_result.error().to_string());

        auto claimed_completed = queue.claim_next();
        require(claimed_completed.ok(), "queue recovery snapshot first claim failed: " +
                                            claimed_completed.error().to_string());
        require(claimed_completed.value().root_path == completed_volume.root_path,
                "highest-priority volume should claim first");
        auto complete_result = queue.mark_completed(claimed_completed.value().queue_id,
                                                    "ingest_completed");
        require(complete_result.ok(), "queue recovery snapshot completion failed: " +
                                          complete_result.error().to_string());

        auto claimed_active = queue.claim_next();
        require(claimed_active.ok(), "queue recovery snapshot second claim failed: " +
                                         claimed_active.error().to_string());
        require(claimed_active.value().root_path == claimed_volume.root_path,
                "second volume should stay claimed");

        const fs::path queue_snapshot_path = root / "state" / "queue.snapshot";
        auto write_queue = queue.write_recovery_snapshot(queue_snapshot_path.string());
        require(write_queue.ok(), "queue recovery snapshot write failed: " +
                                      write_queue.error().to_string());

        IngestQueue restored_queue;
        auto load_queue = restored_queue.load_recovery_snapshot(queue_snapshot_path.string());
        require(load_queue.ok(), "queue recovery snapshot load failed: " +
                                     load_queue.error().to_string());
        require(restored_queue.size() == 3, "restored queue size mismatch");

        auto restored_completed = restored_queue.find_by_root(completed_volume.root_path);
        require(restored_completed.ok(), "restored completed queue item missing");
        require(restored_completed.value().state == IngestQueueItemState::Completed,
                "completed queue item state mismatch after recovery");
        require(restored_completed.value().note == "ingest_completed",
                "completed queue item note mismatch after recovery");
        require(restored_completed.value().attempt_count == 1,
                "completed queue item attempt count mismatch after recovery");

        auto restored_claimed = restored_queue.find_by_root(claimed_volume.root_path);
        require(restored_claimed.ok(), "restored claimed queue item missing");
        require(restored_claimed.value().state == IngestQueueItemState::Claimed,
                "claimed queue item state mismatch after recovery");
        require(restored_claimed.value().attempt_count == 1,
                "claimed queue item attempt count mismatch after recovery");
        require(restored_queue.pending_count() == 0,
                "claimed recovery snapshot should not expose pending items before explicit recovery");

        const size_t recovered_claims = restored_queue.recover_claimed_items("recovered_after_restart");
        require(recovered_claims == 1,
                "claimed recovery snapshot should requeue one recovered item");
        require(restored_queue.pending_count() == 1,
                "claimed recovery snapshot should expose one pending item after recovery");

        auto recovered_pending = restored_queue.find_by_root(claimed_volume.root_path);
        require(recovered_pending.ok(), "recovered pending queue item missing");
        require(recovered_pending.value().state == IngestQueueItemState::Pending,
                "recovered claimed queue item should become pending");
        require(recovered_pending.value().attempt_count == 1,
                "recovered claimed queue item should preserve prior attempt count");
        require(recovered_pending.value().note == "recovered_after_restart",
                "recovered claimed queue item note mismatch");

        auto reclaimed_after_recovery = restored_queue.claim_next();
        require(reclaimed_after_recovery.ok(), "recovered queue should allow reclaim after restart");
        require(reclaimed_after_recovery.value().queue_id == claimed_active.value().queue_id,
                "recovered queue should preserve queue identity when reclaimed");
        require(reclaimed_after_recovery.value().attempt_count == 2,
                "recovered queue reclaim should increment attempt count");

        auto restored_ignored = restored_queue.find_by_root(ignored_volume.root_path);
        require(restored_ignored.ok(), "restored ignored queue item missing");
        require(restored_ignored.value().state == IngestQueueItemState::Ignored,
                "ignored queue item state mismatch after recovery");
        require(restored_ignored.value().note == "auto_queue_disabled",
                "ignored queue item note mismatch after recovery");

        IngestLedger ledger;

        IngestSessionRecord session_a;
        session_a.session_id = StableId::generate();
        session_a.queue_id = claimed_completed.value().queue_id;
        session_a.discovery_id = completed_volume.discovery_id;
        session_a.ingest_id = "INGEST_A";
        session_a.source_root = completed_volume.root_path;
        session_a.source_fingerprint = completed_volume.fingerprint;
        session_a.watch_root_path = completed_volume.watch_root_path;
        session_a.asset_root = normalize(root / "clone_a");
        session_a.project_name = "ProjectA";
        session_a.operator_name = "OperatorA";
        session_a.note = "first_pass";
        session_a.manifest_sha256 = "manifest_a";
        session_a.state = IngestSessionState::Completed;
        session_a.queue_state = IngestQueueItemState::Completed;
        session_a.queue_note = "ingest_completed";
        session_a.assets_registered = true;
        session_a.started_utc_seconds = 210;
        session_a.finished_utc_seconds = 220;

        IngestSessionRecord session_b;
        session_b.session_id = StableId::generate();
        session_b.queue_id = session_a.queue_id;
        session_b.discovery_id = claimed_volume.discovery_id;
        session_b.previous_session_id = session_a.session_id;
        session_b.ingest_id = "INGEST_B";
        session_b.previous_ingest_id = session_a.ingest_id;
        session_b.source_root = claimed_volume.root_path;
        session_b.source_fingerprint = session_a.source_fingerprint;
        session_b.watch_root_path = claimed_volume.watch_root_path;
        session_b.asset_root = normalize(root / "clone_b");
        session_b.project_name = "ProjectB";
        session_b.operator_name = "OperatorB";
        session_b.note = "reingest";
        session_b.manifest_sha256 = "manifest_b";
        session_b.state = IngestSessionState::CompletedWithIssues;
        session_b.queue_state = IngestQueueItemState::Failed;
        session_b.queue_note = "verification_warning";
        session_b.assets_registered = false;
        session_b.started_utc_seconds = 230;
        session_b.finished_utc_seconds = 240;

        ledger.record_session(session_a);
        ledger.record_session(session_b);

        const fs::path ledger_snapshot_path = root / "state" / "ledger.snapshot";
        auto write_ledger = ledger.write_recovery_snapshot(ledger_snapshot_path.string());
        require(write_ledger.ok(), "ledger recovery snapshot write failed: " +
                                       write_ledger.error().to_string());

        IngestLedger restored_ledger;
        auto load_ledger = restored_ledger.load_recovery_snapshot(ledger_snapshot_path.string());
        require(load_ledger.ok(), "ledger recovery snapshot load failed: " +
                                      load_ledger.error().to_string());
        require(restored_ledger.size() == 2, "restored ledger size mismatch");

        const IngestSessionRecord* restored_first = restored_ledger.find(session_a.session_id);
        require(restored_first != nullptr, "restored first session missing");
        require(restored_first->project_name == session_a.project_name,
                "restored first session project mismatch");
        require(restored_first->manifest_sha256 == session_a.manifest_sha256,
                "restored first session manifest mismatch");

        const IngestSessionRecord* restored_latest_by_queue =
            restored_ledger.find_latest_by_queue_id(session_a.queue_id);
        require(restored_latest_by_queue != nullptr,
                "restored latest-by-queue session missing");
        require(restored_latest_by_queue->session_id == session_b.session_id,
                "latest-by-queue recovery should prefer newest session");

        const IngestSessionRecord* restored_latest_by_fingerprint =
            restored_ledger.find_latest_by_source_fingerprint(session_a.source_fingerprint);
        require(restored_latest_by_fingerprint != nullptr,
                "restored latest-by-fingerprint session missing");
        require(restored_latest_by_fingerprint->session_id == session_b.session_id,
                "latest-by-fingerprint recovery should prefer newest session");
        require(restored_latest_by_fingerprint->previous_session_id == session_a.session_id,
                "restored previous session link mismatch");
        require(restored_latest_by_fingerprint->queue_state == IngestQueueItemState::Failed,
                "restored queue state mismatch");
        require(restored_latest_by_fingerprint->queue_note == "verification_warning",
                "restored queue note mismatch");
    } catch (...) {
        fs::remove_all(root, ec);
        throw;
    }

    fs::remove_all(root, ec);
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1) {
            const std::string_view focus = argv[1];
            if (focus == "stale_claim") {
                assert_stale_claim_requeues_changed_source_volume();
                std::cout << "ingest_workflow_smoke_ok" << std::endl;
                return 0;
            }
            if (focus == "recovery_store") {
                assert_recovery_store_restores_registry_for_resumed_runner();
                std::cout << "ingest_workflow_smoke_ok" << std::endl;
                return 0;
            }
            if (focus == "recovery_store_partial") {
                assert_recovery_store_loads_available_components_when_some_snapshots_are_missing();
                std::cout << "ingest_workflow_smoke_ok" << std::endl;
                return 0;
            }
            fail("unknown ingest_workflow_smoke focus: " + std::string(focus));
        }

        assert_queue_to_clone_workflow();
        assert_queue_runner_consumes_discovery_queue();
        assert_queue_runner_resumes_recovered_claimed_item();
        assert_multi_clone_artifacts_are_localized();
        assert_partial_manifest_failure_localizes_session_manifests();
        assert_reingest_workflow_links_previous_session();
        assert_reingest_workflow_links_previous_session_after_queue_requeue();
        assert_recovered_runner_links_previous_session_from_restored_ledger();
        assert_recovery_store_restores_registry_for_resumed_runner();
        assert_recovery_store_loads_available_components_when_some_snapshots_are_missing();
        assert_clone_workflow_writes_session_without_manifest();
        assert_clone_free_workflow_writes_session_to_source();
        assert_clone_free_workflow_can_suppress_session_independently();
        assert_reserved_manifest_name_sanitized();
        assert_session_write_failure_downgrades_workflow(true);
        assert_session_write_failure_downgrades_workflow(false);
        assert_queue_update_failure_rewrites_session_json();
        assert_empty_source_root_failure_updates_queue_and_ledger();
        assert_stale_claim_requeues_changed_source_volume();
        assert_cancelled_workflow_requeues_and_rolls_back();
        assert_cancelled_workflow_marks_failed_without_requeue();
        assert_cancelled_workflow_records_queue_update_failure_issue();
        assert_queue_and_ledger_recovery_snapshots_roundtrip();
        std::cout << "ingest_workflow_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    }
}
