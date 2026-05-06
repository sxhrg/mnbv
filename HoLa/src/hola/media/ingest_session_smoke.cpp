#include "hola/media/ingest_session.h"

#include "hola/core/file_io.h"
#include "hola/core/path_utils.h"
#include "hola/media/card_ingest.h"

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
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

std::string normalize_path(const fs::path& value) {
    std::error_code ec;
    const fs::path absolute = fs::absolute(value, ec);
    return hola::path::normalize((ec ? value : absolute).lexically_normal().generic_string());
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

std::vector<u8> build_wav(u16 channels, u32 sample_rate, u16 bits_per_sample, u32 sample_count) {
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

CardCloneTarget make_primary_target(const fs::path& root,
                                    std::string folder_name,
                                    std::string label) {
    CardCloneTarget target;
    target.root_path = root.string();
    target.folder_name = std::move(folder_name);
    target.label = std::move(label);
    target.primary = true;
    return target;
}

CardIngestResult run_basic_ingest(const fs::path& root) {
    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE1001.WAV", build_wav(2, 48000, 16, 24000));
    fs::create_directories(source_root / "REPORTS");

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "SESSION_LEDGER";
    request.project_name = "Project Session";
    request.operator_name = "Operator Session";
    request.note = "smoke session";
    request.clone_targets.push_back(
        make_primary_target(root / "clones", "SESSION_LEDGER", "PRIMARY"));

    auto ingest_result = CardIngest::run(request, nullptr, nullptr, nullptr);
    if (!ingest_result.ok()) {
        fail("basic ingest failed: " + ingest_result.error().to_string());
    }
    return ingest_result.value();
}

void assert_session_build_write_and_ledger_roundtrip() {
    const fs::path root = fs::temp_directory_path() / "hola_ingest_session_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    CardIngestResult ingest_result = run_basic_ingest(root);
    const fs::path clone_root = root / "clones" / "SESSION_LEDGER";
    const fs::path manifest_path = clone_root / "hola_ingest_manifest.json";
    const fs::path session_path = root / "ledger" / "session.json";

    IngestSessionContext context;
    context.queue_id = StableId::generate();
    context.discovery_id = StableId::generate();
    context.source_fingerprint = ingest_result.plan.volume.directory_fingerprint;
    context.watch_root_path = normalize_path(root / "watch");
    context.state = IngestSessionState::Completed;
    context.queue_state = IngestQueueItemState::Completed;
    context.queue_note = "completed issues=0 manifests=1";
    context.manifests.push_back({
        normalize_path(clone_root),
        normalize_path(manifest_path),
        {},
    });

    IngestSessionRecord session = IngestSession::build(ingest_result, context);
    require(!session.session_id.is_nil(), "session id should be assigned");
    require(session.state == IngestSessionState::Completed, "session state mismatch");
    require(session.queue_id == context.queue_id, "session queue id mismatch");
    require(session.discovery_id == context.discovery_id, "session discovery id mismatch");
    require(session.source_fingerprint == ingest_result.plan.volume.directory_fingerprint,
            "session fingerprint mismatch");
    require(session.manifests.size() == 1, "session should contain one manifest");
    require(session.manifests[0].manifest_path == normalize_path(manifest_path),
            "session manifest path mismatch");
    require(session.manifests[0].manifest_sha256 == session.manifest_sha256,
            "session manifest hash should default to record hash");
    require(session.planned_file_count == ingest_result.plan.total_files,
            "session planned file count mismatch");
    require(session.planned_total_bytes == ingest_result.plan.total_bytes,
            "session planned total bytes mismatch");
    require(session.planned_directories == ingest_result.plan.directories,
            "session planned directories mismatch");
    require(std::find(session.planned_directories.begin(),
                      session.planned_directories.end(),
                      "REPORTS") != session.planned_directories.end(),
            "session should preserve empty REPORTS directory in plan summary");
    require(session.assets.size() == 1, "session asset count mismatch");
    require(session.clones.size() == 1, "session clone count mismatch");
    require(session.clones[0].verification_requested, "session should record verification request");
    require(session.clones[0].verification_complete, "session verification should be complete");

    auto write_json = IngestSession::write_json(session, session_path.string());
    require(write_json.ok(), "failed to write ingest session json");
    auto json = io::read_text_file(session_path.string());
    require(json.ok(), "failed to read ingest session json");
    require(json.value().find("\"state\":\"completed\"") != std::string::npos,
            "session json should encode completed state");
    require(json.value().find(normalize_path(manifest_path)) != std::string::npos,
            "session json should contain manifest path");
    require(json.value().find("\"plan\":{\"directory_count\":2,\"file_count\":1") != std::string::npos,
            "session json should encode ingest plan summary");
    require(json.value().find("\"directories\":[\"AUDIO\",\"REPORTS\"]") != std::string::npos,
            "session json should encode preserved directory list");

    IngestLedger ledger;
    const StableId session_id = ledger.record_session(session);
    require(session_id == session.session_id, "ledger should preserve provided session id");
    require(ledger.size() == 1, "ledger size mismatch after record");

    const IngestSessionRecord* by_id = ledger.find(session_id);
    require(by_id != nullptr, "ledger find by id failed");
    require(by_id->ingest_id == ingest_result.plan.ingest_id, "ledger ingest id mismatch");

    const IngestSessionRecord* by_ingest = ledger.find_by_ingest_id(ingest_result.plan.ingest_id);
    require(by_ingest != nullptr, "ledger find_by_ingest_id failed");
    require(by_ingest->session_id == session_id, "ledger find_by_ingest_id returned wrong session");

    IngestSessionRecord updated = session;
    updated.queue_note = "updated_queue_note";
    updated.finished_utc_seconds += 1;
    auto update_result = ledger.update_session(session_id, updated);
    require(update_result.ok(), "ledger update_session failed");

    const IngestSessionRecord* after_update = ledger.find(session_id);
    require(after_update != nullptr, "ledger lookup after update failed");
    require(after_update->queue_note == "updated_queue_note", "ledger update did not persist queue note");

    IngestSessionRecord newer = updated;
    newer.session_id = StableId::generate();
    newer.started_utc_seconds += 10;
    newer.finished_utc_seconds += 10;
    newer.note = "newer_session";
    ledger.record_session(newer);

    const IngestSessionRecord* latest =
        ledger.find_latest_by_source_fingerprint(ingest_result.plan.volume.directory_fingerprint);
    require(latest != nullptr, "ledger latest-by-fingerprint lookup failed");
    require(latest->session_id == newer.session_id, "ledger latest-by-fingerprint returned wrong session");

    const auto sessions = ledger.sessions();
    require(sessions.size() == 2, "ledger sessions view size mismatch");
    require(sessions[0]->started_utc_seconds <= sessions[1]->started_utc_seconds,
            "ledger sessions should be sorted by start time");

    ledger.clear();
    require(ledger.size() == 0, "ledger clear should remove all sessions");

    fs::remove_all(root, ec);
}

void assert_build_failed_session_states() {
    IngestSessionContext cancelled_context;
    cancelled_context.queue_id = StableId::generate();
    cancelled_context.discovery_id = StableId::generate();
    cancelled_context.source_fingerprint = "fingerprint_cancelled";
    cancelled_context.watch_root_path = "/watch/cancelled";
    cancelled_context.queue_state = IngestQueueItemState::Pending;
    cancelled_context.queue_note = "ingest_cancelled";

    CardIngestRequest request;
    request.source_root = "F:/source/cancelled_card";
    request.project_name = "Project Failed";
    request.operator_name = "Operator Failed";
    request.note = "build_failed smoke";

    IngestSessionRecord cancelled = IngestSession::build_failed(
        request,
        Status::cancelled("Card ingest cancelled", "media.ingest_workflow"),
        cancelled_context);
    require(cancelled.state == IngestSessionState::Cancelled,
            "build_failed should classify cancelled status");
    require(cancelled.queue_state == IngestQueueItemState::Pending,
            "cancelled build_failed should preserve queue state");
    require(cancelled.issues.size() == 1, "cancelled build_failed should record one issue");
    require(cancelled.issues[0].origin == "workflow", "cancelled build_failed origin mismatch");

    IngestSessionContext failed_context;
    failed_context.queue_id = StableId::generate();
    failed_context.discovery_id = StableId::generate();
    failed_context.source_fingerprint = "fingerprint_failed";
    failed_context.watch_root_path = "/watch/failed";
    failed_context.queue_state = IngestQueueItemState::Failed;
    failed_context.queue_note = "failed";

    IngestSessionRecord failed = IngestSession::build_failed(
        request,
        Status::io_error("clone failed", "media.ingest_workflow"),
        failed_context);
    require(failed.state == IngestSessionState::Failed,
            "build_failed should classify non-cancelled status as failed");
    require(failed.source_root == hola::path::normalize("F:/source/cancelled_card"),
            "build_failed should normalize source root");
    require(failed.issues.size() == 1, "failed build_failed should record one issue");
}

} // namespace

int main() {
    try {
        assert_session_build_write_and_ledger_roundtrip();
        assert_build_failed_session_states();
        std::cout << "ingest_session_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    } catch (...) {
        fail("unexpected unknown exception");
    }
}
