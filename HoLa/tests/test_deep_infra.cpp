// tests/test_deep_infra.cpp - Tests for deepened security, diag, and automation modules
#include "test_framework.h"

#include "hola/security/integrity.h"
#include "hola/security/hash.h"
#include "hola/security/permissions.h"

#include "hola/diag/crash_report.h"
#include "hola/diag/perf_baseline.h"

#include "hola/automation/edit_commands.h"
#include "hola/automation/command.h"

#include <fstream>
#include <filesystem>
#include <cstring>
#include <string>

using namespace hola;
using namespace hola::security;
using namespace hola::diag;
using namespace hola::automation;

// ============================================================================
// Security: IntegrityManifest
// ============================================================================

TEST(integrity_add_file_and_verify_ok) {
    // Create a temp file
    std::string tmp = "test_integrity_tmp.txt";
    {
        std::ofstream f(tmp);
        f << "integrity test content";
    }

    IntegrityManifest manifest;
    auto add_result = manifest.add_file(tmp);
    ASSERT_TRUE(add_result.ok());
    ASSERT_EQ(manifest.entry_count(), 1);

    // Verify should be Ok since file hasn't changed
    auto vr = manifest.verify_file(tmp);
    ASSERT_EQ(vr, IntegrityManifest::VerifyResult::Ok);

    std::filesystem::remove(tmp);
    return true;
}

TEST(integrity_verify_modified) {
    std::string tmp = "test_integrity_mod.txt";
    {
        std::ofstream f(tmp);
        f << "original content";
    }

    IntegrityManifest manifest;
    auto add_result = manifest.add_file(tmp);
    ASSERT_TRUE(add_result.ok());

    // Modify the file
    {
        std::ofstream f(tmp, std::ios::trunc);
        f << "modified content!!!";
    }

    auto vr = manifest.verify_file(tmp);
    ASSERT_EQ(vr, IntegrityManifest::VerifyResult::Modified);

    std::filesystem::remove(tmp);
    return true;
}

TEST(integrity_verify_missing) {
    std::string tmp = "test_integrity_miss.txt";
    {
        std::ofstream f(tmp);
        f << "will be deleted";
    }

    IntegrityManifest manifest;
    auto add_result = manifest.add_file(tmp);
    ASSERT_TRUE(add_result.ok());

    // Delete the file
    std::filesystem::remove(tmp);

    auto vr = manifest.verify_file(tmp);
    ASSERT_EQ(vr, IntegrityManifest::VerifyResult::Missing);

    return true;
}

TEST(integrity_verify_new_file) {
    IntegrityManifest manifest;
    // File not in manifest at all
    auto vr = manifest.verify_file("some_unknown_file.txt");
    ASSERT_EQ(vr, IntegrityManifest::VerifyResult::New);
    return true;
}

TEST(integrity_verify_all) {
    std::string f1 = "test_integ_all_1.txt";
    std::string f2 = "test_integ_all_2.txt";
    std::string f3 = "test_integ_all_3.txt";
    {
        std::ofstream(f1) << "file one";
        std::ofstream(f2) << "file two";
        std::ofstream(f3) << "file three";
    }

    IntegrityManifest manifest;
    ASSERT_TRUE(manifest.add_file(f1).ok());
    ASSERT_TRUE(manifest.add_file(f2).ok());
    ASSERT_TRUE(manifest.add_file(f3).ok());
    ASSERT_EQ(manifest.entry_count(), 3);

    // Modify f2, delete f3
    { std::ofstream(f2, std::ios::trunc) << "changed!"; }
    std::filesystem::remove(f3);

    auto report = manifest.verify_all();
    ASSERT_EQ(static_cast<i32>(report.ok_files.size()), 1);
    ASSERT_EQ(static_cast<i32>(report.modified_files.size()), 1);
    ASSERT_EQ(static_cast<i32>(report.missing_files.size()), 1);
    ASSERT_TRUE(!report.all_ok());

    std::filesystem::remove(f1);
    std::filesystem::remove(f2);
    return true;
}

TEST(integrity_save_load_roundtrip) {
    std::string f1 = "test_integ_rt_1.txt";
    std::string f2 = "test_integ_rt_2.txt";
    std::string manifest_path = "test_manifest.json";
    {
        std::ofstream(f1) << "roundtrip one";
        std::ofstream(f2) << "roundtrip two";
    }

    // Build and save manifest
    IntegrityManifest original;
    ASSERT_TRUE(original.add_file(f1).ok());
    ASSERT_TRUE(original.add_file(f2).ok());
    ASSERT_TRUE(original.save(manifest_path).ok());

    // Load manifest
    auto load_result = IntegrityManifest::load(manifest_path);
    ASSERT_TRUE(load_result.ok());
    auto& loaded = load_result.value();

    ASSERT_EQ(loaded.entry_count(), 2);

    // Verify files still match through loaded manifest
    ASSERT_EQ(loaded.verify_file(f1), IntegrityManifest::VerifyResult::Ok);
    ASSERT_EQ(loaded.verify_file(f2), IntegrityManifest::VerifyResult::Ok);

    // Check that hashes match between original and loaded
    auto& orig_entries = original.entries();
    auto& load_entries = loaded.entries();
    auto it1 = orig_entries.find(f1);
    auto it2 = load_entries.find(f1);
    ASSERT_TRUE(it1 != orig_entries.end());
    ASSERT_TRUE(it2 != load_entries.end());
    ASSERT_EQ(it1->second.hash, it2->second.hash);

    std::filesystem::remove(f1);
    std::filesystem::remove(f2);
    std::filesystem::remove(manifest_path);
    return true;
}

TEST(integrity_clear) {
    std::string tmp = "test_integ_clear.txt";
    { std::ofstream(tmp) << "data"; }

    IntegrityManifest manifest;
    ASSERT_TRUE(manifest.add_file(tmp).ok());
    ASSERT_EQ(manifest.entry_count(), 1);

    manifest.clear();
    ASSERT_EQ(manifest.entry_count(), 0);

    std::filesystem::remove(tmp);
    return true;
}

// ============================================================================
// Security: validate_plugin
// ============================================================================

TEST(validate_plugin_with_permissions) {
    // Create a fake plugin file
    std::string plugin_path = "test_fake_plugin.dll";
    std::string signature_path = default_plugin_signature_path(plugin_path);
    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    { std::ofstream(plugin_path) << "fake plugin binary data"; }

    auto sidecar = sign_plugin(plugin_path, "unit_test_signing_key", "1.2.3");
    ASSERT_TRUE(sidecar.ok());
    ASSERT_TRUE(save_plugin_signature(signature_path, sidecar.value()).ok());

    SecurityContext ctx("test_loader", Permission::PluginLoad);
    ctx.add_allowed_path(plugin_path);

    PluginValidationOptions options;
    options.signature_key = "unit_test_signing_key";

    auto result = validate_plugin(plugin_path, ctx, options);
    ASSERT_TRUE(result.ok());

    auto& val = result.value();
    ASSERT_EQ(val.plugin_name, "test_fake_plugin");
    ASSERT_EQ(val.plugin_version, "1.2.3");
    ASSERT_TRUE(val.signature_valid);
    ASSERT_TRUE(val.signature_present);
    ASSERT_TRUE(val.hash_matches);
    ASSERT_TRUE(val.permissions_ok);
    ASSERT_TRUE(val.warnings.empty());

    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    return true;
}

TEST(validate_plugin_missing_permission) {
    std::string plugin_path = "test_noperm_plugin.dll";
    std::string signature_path = default_plugin_signature_path(plugin_path);
    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    { std::ofstream(plugin_path) << "plugin data"; }

    auto sidecar = sign_plugin(plugin_path, "permission_test_key", "9.9.9");
    ASSERT_TRUE(sidecar.ok());
    ASSERT_TRUE(save_plugin_signature(signature_path, sidecar.value()).ok());

    // No PluginLoad permission
    SecurityContext ctx("restricted", Permission::FileRead);
    ctx.add_allowed_path(plugin_path);

    PluginValidationOptions options;
    options.signature_key = "permission_test_key";

    auto result = validate_plugin(plugin_path, ctx, options);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().signature_present);
    ASSERT_TRUE(result.value().signature_valid);
    ASSERT_TRUE(result.value().hash_matches);
    ASSERT_TRUE(!result.value().permissions_ok);
    ASSERT_TRUE(!result.value().warnings.empty());

    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    return true;
}

TEST(validate_plugin_not_found) {
    SecurityContext ctx("loader", Permission::PluginLoad);
    auto result = validate_plugin("nonexistent_plugin_xyz.dll", ctx);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::NotFound);
    return true;
}

TEST(validate_plugin_unsigned_warns_when_sidecar_is_missing) {
    std::string plugin_path = "test_unsigned_plugin.dll";
    std::string signature_path = default_plugin_signature_path(plugin_path);
    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    { std::ofstream(plugin_path) << "unsigned plugin"; }

    SecurityContext ctx("unsigned_loader", Permission::PluginLoad);
    ctx.add_allowed_path(plugin_path);

    auto result = validate_plugin(plugin_path, ctx);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(!result.value().signature_present);
    ASSERT_TRUE(!result.value().signature_valid);
    ASSERT_TRUE(result.value().hash_matches);
    ASSERT_TRUE(result.value().permissions_ok);
    ASSERT_TRUE(!result.value().warnings.empty());

    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    return true;
}

TEST(validate_plugin_tampered_file_invalidates_signature) {
    std::string plugin_path = "test_tampered_plugin.dll";
    std::string signature_path = default_plugin_signature_path(plugin_path);
    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    { std::ofstream(plugin_path) << "signed plugin payload"; }

    auto sidecar = sign_plugin(plugin_path, "tamper_test_key", "2.0.0");
    ASSERT_TRUE(sidecar.ok());
    ASSERT_TRUE(save_plugin_signature(signature_path, sidecar.value()).ok());

    {
        std::ofstream file(plugin_path, std::ios::trunc);
        file << "tampered payload";
    }

    SecurityContext ctx("tamper_loader", Permission::PluginLoad);
    ctx.add_allowed_path(plugin_path);

    PluginValidationOptions options;
    options.signature_key = "tamper_test_key";

    auto result = validate_plugin(plugin_path, ctx, options);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().signature_present);
    ASSERT_TRUE(!result.value().signature_valid);
    ASSERT_TRUE(!result.value().hash_matches);
    ASSERT_TRUE(result.value().permissions_ok);
    ASSERT_TRUE(!result.value().warnings.empty());

    std::filesystem::remove(signature_path);
    std::filesystem::remove(plugin_path);
    return true;
}

// ============================================================================
// Diag: CrashReport
// ============================================================================

TEST(crash_report_generate) {
    auto report = generate_crash_report("Test crash", "test_file.cpp:42");
    ASSERT_EQ(report.crash_reason, "Test crash");
    ASSERT_EQ(report.crash_location, "test_file.cpp:42");
    ASSERT_TRUE(report.timestamp > 0);
    ASSERT_TRUE(!report.app_version.empty());
    ASSERT_TRUE(!report.cpu_info.empty());
    return true;
}

TEST(crash_report_to_json) {
    CrashReport report;
    report.app_version = "1.0.0";
    report.os_info = "TestOS";
    report.cpu_info = "4 cores";
    report.timestamp = 1234567890;
    report.crash_reason = "SIGSEGV";
    report.crash_location = "main.cpp:100";
    report.stack_trace = {"frame0", "frame1", "frame2"};
    report.last_action = "rendering";
    report.memory_usage = 1024000;
    report.uptime_seconds = 3600;
    report.project_name = "test_project";
    report.timeline_track_count = 5;
    report.effect_count = 12;
    report.recent_logs = {"log entry 1", "log entry 2"};

    auto json = report.to_json();
    ASSERT_TRUE(json.find("1.0.0") != std::string::npos);
    ASSERT_TRUE(json.find("SIGSEGV") != std::string::npos);
    ASSERT_TRUE(json.find("main.cpp:100") != std::string::npos);
    ASSERT_TRUE(json.find("frame0") != std::string::npos);
    ASSERT_TRUE(json.find("frame2") != std::string::npos);
    ASSERT_TRUE(json.find("rendering") != std::string::npos);
    ASSERT_TRUE(json.find("test_project") != std::string::npos);
    ASSERT_TRUE(json.find("log entry 1") != std::string::npos);
    return true;
}

TEST(crash_report_to_text) {
    CrashReport report;
    report.app_version = "2.0.0";
    report.crash_reason = "SIGABRT";
    report.crash_location = "decoder.cpp:55";
    report.stack_trace = {"decode_frame", "process_input"};
    report.project_name = "my_project";

    auto text = report.to_text();
    ASSERT_TRUE(text.find("HoLa Crash Report") != std::string::npos);
    ASSERT_TRUE(text.find("2.0.0") != std::string::npos);
    ASSERT_TRUE(text.find("SIGABRT") != std::string::npos);
    ASSERT_TRUE(text.find("decoder.cpp:55") != std::string::npos);
    ASSERT_TRUE(text.find("decode_frame") != std::string::npos);
    ASSERT_TRUE(text.find("my_project") != std::string::npos);
    return true;
}

TEST(crash_report_save_and_load) {
    std::string crash_dir = "test_crash_reports";

    CrashReport report;
    report.app_version = "1.0.0";
    report.os_info = "TestOS";
    report.cpu_info = "8 cores";
    report.timestamp = 9999999;
    report.crash_reason = "test_reason";
    report.crash_location = "file.cpp:10";
    report.stack_trace = {"a", "b"};
    report.last_action = "editing";
    report.memory_usage = 500000;
    report.uptime_seconds = 120;
    report.project_name = "proj";
    report.timeline_track_count = 3;
    report.effect_count = 7;
    report.recent_logs = {"log1"};

    auto save_result = save_crash_report(report, crash_dir);
    ASSERT_TRUE(save_result.ok());

    auto load_result = load_crash_reports(crash_dir);
    ASSERT_TRUE(load_result.ok());
    ASSERT_TRUE(!load_result.value().empty());

    auto& loaded = load_result.value()[0];
    ASSERT_EQ(loaded.app_version, "1.0.0");
    ASSERT_EQ(loaded.crash_reason, "test_reason");
    ASSERT_EQ(loaded.crash_location, "file.cpp:10");
    ASSERT_EQ(loaded.timestamp, static_cast<i64>(9999999));
    ASSERT_EQ(loaded.project_name, "proj");
    ASSERT_EQ(loaded.timeline_track_count, 3);
    ASSERT_EQ(loaded.effect_count, 7);
    ASSERT_EQ(static_cast<i32>(loaded.stack_trace.size()), 2);
    ASSERT_EQ(static_cast<i32>(loaded.recent_logs.size()), 1);

    // Cleanup
    std::filesystem::remove_all(crash_dir);
    return true;
}

// ============================================================================
// Diag: PerfBaseline
// ============================================================================

TEST(perf_baseline_record_and_results) {
    PerfBaseline baseline;
    baseline.record({"bench_a", 10.0, 100.0, 1024, "ms"});
    baseline.record({"bench_b", 20.0, 50.0, 2048, "ms"});

    ASSERT_EQ(static_cast<i32>(baseline.results().size()), 2);
    ASSERT_EQ(baseline.results()[0].name, "bench_a");
    ASSERT_NEAR(baseline.results()[0].duration_ms, 10.0, 0.001);
    ASSERT_EQ(baseline.results()[1].name, "bench_b");
    return true;
}

TEST(perf_baseline_compare_no_regression) {
    PerfBaseline old_baseline;
    old_baseline.record({"render", 100.0, 10.0, 0, "ms"});

    PerfBaseline current;
    current.record({"render", 102.0, 9.8, 0, "ms"}); // 2% slower, within threshold

    auto comparisons = current.compare_with(old_baseline, 10.0);
    ASSERT_EQ(static_cast<i32>(comparisons.size()), 1);
    ASSERT_EQ(comparisons[0].name, "render");
    ASSERT_TRUE(!comparisons[0].is_regression);
    ASSERT_TRUE(!comparisons[0].is_improvement);
    return true;
}

TEST(perf_baseline_compare_regression_detected) {
    PerfBaseline old_baseline;
    old_baseline.record({"decode", 50.0, 20.0, 0, "ms"});

    PerfBaseline current;
    current.record({"decode", 70.0, 14.3, 0, "ms"}); // 40% slower

    auto comparisons = current.compare_with(old_baseline, 10.0);
    ASSERT_EQ(static_cast<i32>(comparisons.size()), 1);
    ASSERT_TRUE(comparisons[0].is_regression);
    ASSERT_TRUE(!comparisons[0].is_improvement);
    ASSERT_TRUE(comparisons[0].change_percent > 30.0);
    return true;
}

TEST(perf_baseline_compare_improvement_detected) {
    PerfBaseline old_baseline;
    old_baseline.record({"export", 200.0, 5.0, 0, "ms"});

    PerfBaseline current;
    current.record({"export", 100.0, 10.0, 0, "ms"}); // 50% faster

    auto comparisons = current.compare_with(old_baseline, 10.0);
    ASSERT_EQ(static_cast<i32>(comparisons.size()), 1);
    ASSERT_TRUE(!comparisons[0].is_regression);
    ASSERT_TRUE(comparisons[0].is_improvement);
    ASSERT_TRUE(comparisons[0].change_percent < -40.0);
    return true;
}

TEST(perf_baseline_save_load_roundtrip) {
    std::string path = "test_perf_baseline.json";

    PerfBaseline original;
    original.record({"bench_x", 15.5, 64.5, 4096, "ms"});
    original.record({"bench_y", 30.0, 33.3, 8192, "ms"});

    ASSERT_TRUE(original.save(path).ok());

    auto load_result = PerfBaseline::load(path);
    ASSERT_TRUE(load_result.ok());
    auto& loaded = load_result.value();

    ASSERT_EQ(static_cast<i32>(loaded.results().size()), 2);
    ASSERT_EQ(loaded.results()[0].name, "bench_x");
    ASSERT_NEAR(loaded.results()[0].duration_ms, 15.5, 0.01);
    ASSERT_EQ(loaded.results()[0].memory_bytes, static_cast<i64>(4096));
    ASSERT_EQ(loaded.results()[1].name, "bench_y");
    ASSERT_NEAR(loaded.results()[1].duration_ms, 30.0, 0.01);

    std::filesystem::remove(path);
    return true;
}

TEST(perf_baseline_clear) {
    PerfBaseline baseline;
    baseline.record({"a", 1.0, 1.0, 0, "ms"});
    baseline.record({"b", 2.0, 2.0, 0, "ms"});
    ASSERT_EQ(static_cast<i32>(baseline.results().size()), 2);

    baseline.clear();
    ASSERT_EQ(static_cast<i32>(baseline.results().size()), 0);
    return true;
}

TEST(run_benchmark_basic) {
    i32 counter = 0;
    auto result = run_benchmark("increment_test", [&]() {
        ++counter;
    }, 50, "ms");

    ASSERT_EQ(result.name, "increment_test");
    ASSERT_EQ(result.unit, "ms");
    ASSERT_TRUE(result.duration_ms >= 0.0);
    ASSERT_TRUE(result.throughput > 0.0);
    // 50 iterations + 1 warmup
    ASSERT_EQ(counter, 51);
    return true;
}

// ============================================================================
// Automation: Edit Commands
// ============================================================================

TEST(import_media_command_execute_undo) {
    ImportMediaCommand cmd("/media/clip.mov", "bin_01");
    ASSERT_EQ(cmd.name(), "import_media");
    ASSERT_TRUE(cmd.description().find("/media/clip.mov") != std::string::npos);

    auto exec_result = cmd.execute();
    ASSERT_TRUE(exec_result.ok());

    auto undo_result = cmd.undo();
    ASSERT_TRUE(undo_result.ok());
    return true;
}

TEST(add_clip_command_execute_undo) {
    AddClipCommand cmd("asset_001", 2, 100);
    ASSERT_EQ(cmd.name(), "add_clip");

    auto desc = cmd.description();
    ASSERT_TRUE(desc.find("asset_001") != std::string::npos);
    ASSERT_TRUE(desc.find("track 2") != std::string::npos);

    ASSERT_TRUE(cmd.execute().ok());
    ASSERT_TRUE(cmd.undo().ok());
    return true;
}

TEST(delete_clip_command_execute_undo) {
    DeleteClipCommand cmd("clip_42");
    ASSERT_EQ(cmd.name(), "delete_clip");
    ASSERT_TRUE(cmd.execute().ok());
    ASSERT_TRUE(cmd.undo().ok());
    return true;
}

TEST(move_clip_command_merge) {
    MoveClipCommand cmd1("clip_1", 1, 200);
    MoveClipCommand cmd2("clip_1", 3, 500);
    MoveClipCommand cmd3("clip_2", 1, 100); // different clip

    ASSERT_TRUE(cmd1.can_merge(cmd2));
    ASSERT_TRUE(!cmd1.can_merge(cmd3));

    cmd1.merge(cmd2);
    // After merge, cmd1 should target track 3, frame 500
    auto desc = cmd1.description();
    ASSERT_TRUE(desc.find("track 3") != std::string::npos);
    ASSERT_TRUE(desc.find("frame 500") != std::string::npos);
    return true;
}

TEST(move_clip_command_execute_undo) {
    MoveClipCommand cmd("clip_10", 2, 300);
    ASSERT_EQ(cmd.name(), "move_clip");
    ASSERT_TRUE(cmd.execute().ok());
    ASSERT_TRUE(cmd.undo().ok());
    return true;
}

TEST(trim_clip_command_execute_undo) {
    TrimClipCommand cmd("clip_5", TrimClipCommand::Edge::In, 50);
    ASSERT_EQ(cmd.name(), "trim_clip");
    ASSERT_TRUE(cmd.description().find("in") != std::string::npos);
    ASSERT_TRUE(cmd.execute().ok());
    ASSERT_TRUE(cmd.undo().ok());

    TrimClipCommand cmd_out("clip_5", TrimClipCommand::Edge::Out, 200);
    ASSERT_TRUE(cmd_out.description().find("out") != std::string::npos);
    ASSERT_TRUE(cmd_out.execute().ok());
    ASSERT_TRUE(cmd_out.undo().ok());
    return true;
}

TEST(split_clip_command_execute_undo) {
    SplitClipCommand cmd("clip_7", 150);
    ASSERT_EQ(cmd.name(), "split_clip");
    ASSERT_TRUE(cmd.description().find("frame 150") != std::string::npos);
    ASSERT_TRUE(cmd.execute().ok());
    ASSERT_TRUE(cmd.undo().ok());
    return true;
}

TEST(export_media_command_execute_undo) {
    ExportMediaCommand cmd("/output/video.mp4", "h264", 1920, 1080);
    ASSERT_EQ(cmd.name(), "export_media");
    auto desc = cmd.description();
    ASSERT_TRUE(desc.find("h264") != std::string::npos);
    ASSERT_TRUE(desc.find("1920x1080") != std::string::npos);
    ASSERT_TRUE(cmd.execute().ok());
    ASSERT_TRUE(cmd.undo().ok());
    return true;
}

TEST(edit_commands_with_command_history) {
    CommandHistory history;

    auto cmd1 = std::make_unique<ImportMediaCommand>("/clip.mov");
    auto cmd2 = std::make_unique<AddClipCommand>("asset_1", 0, 0);

    ASSERT_TRUE(history.execute(std::move(cmd1)).ok());
    ASSERT_TRUE(history.execute(std::move(cmd2)).ok());
    ASSERT_EQ(history.undo_count(), 2);

    ASSERT_TRUE(history.undo().ok());
    ASSERT_EQ(history.undo_count(), 1);
    ASSERT_EQ(history.redo_count(), 1);

    ASSERT_TRUE(history.redo().ok());
    ASSERT_EQ(history.undo_count(), 2);
    ASSERT_EQ(history.redo_count(), 0);

    return true;
}

TEST(register_edit_commands_populates_registry) {
    auto& reg = CommandRegistry::instance();
    // Clear any previous state
    // Note: CommandRegistry doesn't have clear(), so we just check after registration
    register_edit_commands();

    ASSERT_TRUE(reg.has("import_media"));
    ASSERT_TRUE(reg.has("add_clip"));
    ASSERT_TRUE(reg.has("delete_clip"));
    ASSERT_TRUE(reg.has("move_clip"));
    ASSERT_TRUE(reg.has("trim_clip"));
    ASSERT_TRUE(reg.has("split_clip"));
    ASSERT_TRUE(reg.has("export_media"));

    // Verify factory creates valid commands
    auto cmd = reg.create("import_media");
    ASSERT_TRUE(cmd != nullptr);
    ASSERT_EQ(cmd->name(), "import_media");

    auto cmd2 = reg.create("move_clip");
    ASSERT_TRUE(cmd2 != nullptr);
    ASSERT_EQ(cmd2->name(), "move_clip");

    return true;
}
