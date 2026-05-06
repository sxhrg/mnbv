// tests/test_automation_deep.cpp - Deep tests for automation module
#include "test_framework.h"
#include "hola/automation/macro_player.h"
#include "hola/automation/batch_template.h"
#include "hola/automation/script_api.h"
#include <filesystem>
#include <thread>

using namespace hola;
using namespace hola::automation;

// ============================================================
// 1. MacroPlayer: play macro with resolver
// ============================================================

TEST(automation_deep_macro_player_play) {
    MacroPlayer player;
    int exec_count = 0;

    player.set_resolver([&](const MacroAction& action) -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            action.command_name,
            [&]() -> Result<void> { exec_count++; return {}; },
            [&]() -> Result<void> { exec_count--; return {}; }
        );
    });

    Macro m("test_play");
    MacroAction a1; a1.command_name = "cmd_a"; m.add_action(a1);
    MacroAction a2; a2.command_name = "cmd_b"; m.add_action(a2);
    MacroAction a3; a3.command_name = "cmd_c"; m.add_action(a3);

    auto r = player.play(m);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(exec_count, 3);
    ASSERT_EQ(player.actions_played(), 3);
    ASSERT_EQ(player.actions_failed(), 0);
    ASSERT_TRUE(player.total_time_ms() >= 0.0);

    return true;
}

// ============================================================
// 2. MacroPlayer: play_with_delay
// ============================================================

TEST(automation_deep_macro_player_play_with_delay) {
    MacroPlayer player;
    int exec_count = 0;

    player.set_resolver([&](const MacroAction& action) -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            action.command_name,
            [&]() -> Result<void> { exec_count++; return {}; },
            [&]() -> Result<void> { return {}; }
        );
    });

    Macro m("delay_test");
    MacroAction a1; a1.command_name = "d1"; m.add_action(a1);
    MacroAction a2; a2.command_name = "d2"; m.add_action(a2);

    auto r = player.play_with_delay(m, 10);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(exec_count, 2);
    // With a 10ms delay between 2 actions, total time should be >= 10ms
    ASSERT_TRUE(player.total_time_ms() >= 5.0);

    return true;
}

// ============================================================
// 3. MacroPlayer: repeat
// ============================================================

TEST(automation_deep_macro_player_repeat) {
    MacroPlayer player;
    int exec_count = 0;

    player.set_resolver([&](const MacroAction& action) -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            action.command_name,
            [&]() -> Result<void> { exec_count++; return {}; },
            [&]() -> Result<void> { return {}; }
        );
    });

    Macro m("repeat_test");
    MacroAction a1; a1.command_name = "r1"; m.add_action(a1);
    MacroAction a2; a2.command_name = "r2"; m.add_action(a2);

    auto r = player.repeat(m, 3);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(exec_count, 6); // 2 actions * 3 repeats
    ASSERT_EQ(player.actions_played(), 6);

    return true;
}

// ============================================================
// 4. MacroPlayer: stats and reset
// ============================================================

TEST(automation_deep_macro_player_stats_reset) {
    MacroPlayer player;

    player.set_resolver([](const MacroAction& action) -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            action.command_name,
            []() -> Result<void> { return {}; },
            []() -> Result<void> { return {}; }
        );
    });

    Macro m("stats_test");
    MacroAction a1; a1.command_name = "s1"; m.add_action(a1);
    player.play(m);

    ASSERT_EQ(player.actions_played(), 1);
    ASSERT_TRUE(player.total_time_ms() >= 0.0);

    player.reset_stats();
    ASSERT_EQ(player.actions_played(), 0);
    ASSERT_EQ(player.actions_failed(), 0);
    ASSERT_NEAR(player.total_time_ms(), 0.0, 0.001);

    return true;
}

// ============================================================
// 5. MacroPlayer: cancel mid-play
// ============================================================

TEST(automation_deep_macro_player_cancel) {
    MacroPlayer player;
    int exec_count = 0;

    auto cancel = std::make_shared<CancelToken>();

    player.set_resolver([&](const MacroAction& action) -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            action.command_name,
            [&]() -> Result<void> {
                exec_count++;
                if (exec_count >= 2) cancel->cancel();
                return {};
            },
            [&]() -> Result<void> { return {}; }
        );
    });

    Macro m("cancel_test");
    for (int i = 0; i < 10; i++) {
        MacroAction a; a.command_name = "c" + std::to_string(i);
        m.add_action(a);
    }

    auto r = player.play(m, cancel);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::Cancelled);
    // Should have played 2 actions then cancelled before the 3rd
    ASSERT_TRUE(exec_count >= 2);
    ASSERT_TRUE(exec_count < 10);

    return true;
}

// ============================================================
// 6. MacroPlayer: on_progress signal
// ============================================================

TEST(automation_deep_macro_player_on_progress) {
    MacroPlayer player;
    std::vector<std::pair<i32, i32>> progress_log;
    std::vector<std::string> action_log;

    player.on_progress.connect([&](i32 cur, i32 total) {
        progress_log.push_back({cur, total});
    });
    player.on_action_start.connect([&](std::string name) {
        action_log.push_back(name);
    });

    player.set_resolver([](const MacroAction& action) -> CommandPtr {
        return std::make_unique<LambdaCommand>(
            action.command_name,
            []() -> Result<void> { return {}; },
            []() -> Result<void> { return {}; }
        );
    });

    Macro m("progress_test");
    MacroAction a1; a1.command_name = "p1"; m.add_action(a1);
    MacroAction a2; a2.command_name = "p2"; m.add_action(a2);

    player.play(m);

    // on_progress: (0,2), (1,2), (2,2)
    ASSERT_EQ(static_cast<i32>(progress_log.size()), 3);
    ASSERT_EQ(progress_log[0].first, 0);
    ASSERT_EQ(progress_log[0].second, 2);
    ASSERT_EQ(progress_log[1].first, 1);
    ASSERT_EQ(progress_log[2].first, 2);
    ASSERT_EQ(progress_log[2].second, 2);

    // on_action_start
    ASSERT_EQ(static_cast<i32>(action_log.size()), 2);
    ASSERT_EQ(action_log[0], "p1");
    ASSERT_EQ(action_log[1], "p2");

    return true;
}

// ============================================================
// 7. MacroPlayer: no resolver fails
// ============================================================

TEST(automation_deep_macro_player_no_resolver) {
    MacroPlayer player;
    Macro m("no_resolver");
    MacroAction a; a.command_name = "x"; m.add_action(a);

    auto r = player.play(m);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::FailedPrecondition);

    return true;
}

// ============================================================
// 8. MacroPlayer: resolver returns null (action not found)
// ============================================================

TEST(automation_deep_macro_player_resolve_fail) {
    MacroPlayer player;
    player.set_resolver([](const MacroAction&) -> CommandPtr {
        return nullptr;
    });

    std::vector<std::string> errors;
    player.on_error.connect([&](std::string msg) { errors.push_back(msg); });

    Macro m("resolve_fail");
    MacroAction a; a.command_name = "unknown"; m.add_action(a);

    auto r = player.play(m);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(player.actions_failed(), 1);
    ASSERT_EQ(static_cast<i32>(errors.size()), 1);

    return true;
}

// ============================================================
// 9. BatchTemplate: create, add variables/steps
// ============================================================

TEST(automation_deep_batch_template_create) {
    BatchTemplate t("my_batch");
    t.set_description("Test batch template");

    ASSERT_EQ(t.name(), "my_batch");
    ASSERT_EQ(t.description(), "Test batch template");
    ASSERT_EQ(t.step_count(), 0);
    ASSERT_TRUE(t.variables().empty());

    TemplateVar v;
    v.name = "output_dir";
    v.description = "Output directory";
    v.default_value = "/tmp/out";
    v.type = TemplateVar::Type::FilePath;
    t.add_variable(v);

    TemplateStep s;
    s.action = "convert";
    s.params["input"] = "${input_file}";
    s.params["output"] = "${output_dir}/result.mov";
    t.add_step(s);

    ASSERT_EQ(static_cast<i32>(t.variables().size()), 1);
    ASSERT_EQ(t.variables()[0].name, "output_dir");
    ASSERT_EQ(t.step_count(), 1);
    ASSERT_EQ(t.steps()[0].action, "convert");

    return true;
}

// ============================================================
// 10. BatchTemplate: resolve variables
// ============================================================

TEST(automation_deep_batch_template_resolve) {
    BatchTemplate t("resolve_test");

    TemplateVar v1;
    v1.name = "codec";
    v1.default_value = "h264";
    t.add_variable(v1);

    TemplateVar v2;
    v2.name = "quality";
    v2.default_value = "high";
    t.add_variable(v2);

    // Resolve with provided values
    std::unordered_map<std::string, std::string> vals = {{"codec", "prores"}, {"input_file", "test.mov"}};
    auto r1 = t.resolve("transcode ${input_file} with ${codec}", vals);
    ASSERT_EQ(r1, "transcode test.mov with prores");

    // Resolve with default fallback
    auto r2 = t.resolve("quality=${quality}", vals);
    ASSERT_EQ(r2, "quality=high");

    // No variable match leaves empty
    auto r3 = t.resolve("no vars here", vals);
    ASSERT_EQ(r3, "no vars here");

    return true;
}

// ============================================================
// 11. BatchTemplate: save/load round-trip
// ============================================================

TEST(automation_deep_batch_template_save_load) {
    BatchTemplate t("roundtrip_test");
    t.set_description("A test template for save/load");

    TemplateVar v;
    v.name = "format";
    v.description = "Output format";
    v.default_value = "mp4";
    v.type = TemplateVar::Type::Choice;
    v.choices = {"mp4", "mov", "mkv"};
    t.add_variable(v);

    TemplateStep s1;
    s1.action = "transcode";
    s1.params["input"] = "${input_file}";
    s1.params["format"] = "${format}";
    s1.continue_on_error = false;
    t.add_step(s1);

    TemplateStep s2;
    s2.action = "verify";
    s2.params["file"] = "${input_file}";
    s2.continue_on_error = true;
    t.add_step(s2);

    auto tmp_path = std::filesystem::temp_directory_path() / "hola_test_batch.json";
    std::string path_str = tmp_path.string();

    auto save_r = t.save(path_str);
    ASSERT_TRUE(save_r.ok());

    auto load_r = BatchTemplate::load(path_str);
    ASSERT_TRUE(load_r.ok());

    auto& t2 = load_r.value();
    ASSERT_EQ(t2.name(), "roundtrip_test");
    ASSERT_EQ(t2.description(), "A test template for save/load");
    ASSERT_EQ(static_cast<i32>(t2.variables().size()), 1);
    ASSERT_EQ(t2.variables()[0].name, "format");
    ASSERT_EQ(t2.variables()[0].default_value, "mp4");
    ASSERT_EQ(t2.variables()[0].type, TemplateVar::Type::Choice);
    ASSERT_EQ(static_cast<i32>(t2.variables()[0].choices.size()), 3);
    ASSERT_EQ(t2.variables()[0].choices[0], "mp4");
    ASSERT_EQ(t2.variables()[0].choices[2], "mkv");

    ASSERT_EQ(t2.step_count(), 2);
    ASSERT_EQ(t2.steps()[0].action, "transcode");
    ASSERT_EQ(t2.steps()[0].continue_on_error, false);
    ASSERT_EQ(t2.steps()[1].action, "verify");
    ASSERT_EQ(t2.steps()[1].continue_on_error, true);

    std::filesystem::remove(tmp_path);

    return true;
}

// ============================================================
// 12. BatchTemplate: built-in templates
// ============================================================

TEST(automation_deep_batch_template_builtins) {
    auto t1 = batch_templates::transcode_to_proxy();
    ASSERT_EQ(t1.name(), "transcode_to_proxy");
    ASSERT_TRUE(!t1.variables().empty());
    ASSERT_TRUE(t1.step_count() > 0);

    auto t2 = batch_templates::export_stills();
    ASSERT_EQ(t2.name(), "export_stills");
    ASSERT_TRUE(!t2.variables().empty());

    auto t3 = batch_templates::apply_lut_batch();
    ASSERT_EQ(t3.name(), "apply_lut_batch");
    ASSERT_TRUE(!t3.variables().empty());

    auto t4 = batch_templates::rename_sequence();
    ASSERT_EQ(t4.name(), "rename_sequence");
    ASSERT_TRUE(!t4.variables().empty());

    return true;
}

// ============================================================
// 13. BatchTemplate: clear
// ============================================================

TEST(automation_deep_batch_template_clear) {
    BatchTemplate t("clear_test");
    TemplateVar v; v.name = "x"; t.add_variable(v);
    TemplateStep s; s.action = "y"; t.add_step(s);

    ASSERT_EQ(static_cast<i32>(t.variables().size()), 1);
    ASSERT_EQ(t.step_count(), 1);

    t.clear();
    ASSERT_TRUE(t.variables().empty());
    ASSERT_EQ(t.step_count(), 0);

    return true;
}

// ============================================================
// 14. BatchProcessor: run on file list with progress
// ============================================================

TEST(automation_deep_batch_processor_run) {
    BatchTemplate t("proc_test");
    TemplateStep s;
    s.action = "process";
    s.params["input"] = "${input_file}";
    t.add_step(s);

    std::vector<std::string> files = {"file1.mov", "file2.mov", "file3.mov"};
    std::unordered_map<std::string, std::string> vars;

    BatchProcessor proc;
    std::vector<BatchProgress> progress_log;
    bool completed = false;

    proc.on_progress.connect([&](BatchProgress p) { progress_log.push_back(p); });
    proc.on_complete.connect([&]() { completed = true; });

    auto r = proc.run(t, files, vars);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(completed);
    ASSERT_TRUE(!progress_log.empty());

    // Final progress should be 100%
    auto final_p = proc.progress();
    ASSERT_NEAR(final_p.percent, 100.0f, 0.01f);

    return true;
}

// ============================================================
// 15. BatchProcessor: cancel
// ============================================================

TEST(automation_deep_batch_processor_cancel) {
    BatchTemplate t("cancel_proc");
    TemplateStep s;
    s.action = "slow_process";
    s.params["input"] = "${input_file}";
    t.add_step(s);

    std::vector<std::string> files;
    for (int i = 0; i < 100; i++) {
        files.push_back("file_" + std::to_string(i) + ".mov");
    }

    auto cancel = std::make_shared<CancelToken>();
    // Cancel immediately
    cancel->cancel();

    BatchProcessor proc;
    auto r = proc.run(t, files, {}, cancel);
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::Cancelled);

    return true;
}

// ============================================================
// 16. BatchProcessor: error handling with continue_on_error
// ============================================================

TEST(automation_deep_batch_processor_errors) {
    BatchTemplate t("error_proc");

    TemplateStep s;
    s.action = "fail_action";
    s.params["input"] = "${input_file}";
    s.continue_on_error = false;
    t.add_step(s);

    std::vector<std::string> files = {"a.mov", "b.mov"};
    std::vector<std::string> error_log;

    BatchProcessor proc;
    proc.on_error.connect([&](std::string msg) { error_log.push_back(msg); });

    auto r = proc.run(t, files, {});
    ASSERT_TRUE(!r.ok());
    ASSERT_TRUE(!error_log.empty());

    return true;
}

// ============================================================
// 17. ScriptAPI: register_builtins and call
// ============================================================

TEST(automation_deep_script_api_builtins) {
    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();

    ASSERT_TRUE(api.has("app.version"));
    ASSERT_TRUE(api.has("app.quit"));
    ASSERT_TRUE(api.has("project.new"));
    ASSERT_TRUE(api.has("project.open"));
    ASSERT_TRUE(api.has("project.save"));
    ASSERT_TRUE(api.has("timeline.add_clip"));
    ASSERT_TRUE(api.has("timeline.remove_clip"));
    ASSERT_TRUE(api.has("timeline.set_playhead"));
    ASSERT_TRUE(api.has("media.import"));
    ASSERT_TRUE(api.has("media.export"));
    ASSERT_TRUE(api.has("effect.add"));
    ASSERT_TRUE(api.has("effect.remove"));
    ASSERT_TRUE(api.has("render.frame"));

    // Call app.version
    auto r = api.call("app.version", {});
    ASSERT_TRUE(r.ok());
    auto ver = script_to_string(r.value());
    ASSERT_EQ(ver, "1.0.0");

    // Call project.new with arg
    auto r2 = api.call("project.new", {ScriptValue{std::string("MyProject")}});
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(script_to_bool(r2.value()));

    return true;
}

// ============================================================
// 18. ScriptAPI: find function
// ============================================================

TEST(automation_deep_script_api_find) {
    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();

    auto* f = api.find("app.version");
    ASSERT_TRUE(f != nullptr);
    ASSERT_EQ(f->name, "app.version");
    ASSERT_EQ(f->category, "app");
    ASSERT_EQ(f->return_type, "string");

    auto* f2 = api.find("nonexistent.func");
    ASSERT_TRUE(f2 == nullptr);

    return true;
}

// ============================================================
// 19. ScriptAPI: categories
// ============================================================

TEST(automation_deep_script_api_categories) {
    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();

    auto cats = api.categories();
    ASSERT_TRUE(!cats.empty());

    // Should have app, project, timeline, media, effect, render
    bool has_app = false, has_project = false, has_timeline = false;
    bool has_media = false, has_effect = false, has_render = false;
    for (auto& c : cats) {
        if (c == "app") has_app = true;
        if (c == "project") has_project = true;
        if (c == "timeline") has_timeline = true;
        if (c == "media") has_media = true;
        if (c == "effect") has_effect = true;
        if (c == "render") has_render = true;
    }
    ASSERT_TRUE(has_app);
    ASSERT_TRUE(has_project);
    ASSERT_TRUE(has_timeline);
    ASSERT_TRUE(has_media);
    ASSERT_TRUE(has_effect);
    ASSERT_TRUE(has_render);

    // Functions in category
    auto timeline_funcs = api.functions_in_category("timeline");
    ASSERT_EQ(static_cast<i32>(timeline_funcs.size()), 3);

    return true;
}

// ============================================================
// 20. ScriptAPI: generate_docs
// ============================================================

TEST(automation_deep_script_api_docs) {
    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();

    auto docs = api.generate_docs();
    ASSERT_TRUE(!docs.empty());
    // Should contain section headers
    ASSERT_TRUE(docs.find("app") != std::string::npos);
    ASSERT_TRUE(docs.find("app.version") != std::string::npos);
    ASSERT_TRUE(docs.find("timeline.add_clip") != std::string::npos);

    return true;
}

// ============================================================
// 21. ScriptAPI: call nonexistent function
// ============================================================

TEST(automation_deep_script_api_call_not_found) {
    auto& api = ScriptAPI::instance();
    api.clear();

    auto r = api.call("does.not.exist", {});
    ASSERT_TRUE(!r.ok());
    ASSERT_EQ(r.error().code(), StatusCode::NotFound);

    return true;
}

// ============================================================
// 22. ScriptAPI: function_names
// ============================================================

TEST(automation_deep_script_api_function_names) {
    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();

    auto names = api.function_names();
    ASSERT_EQ(static_cast<i32>(names.size()), 13);

    // Should be sorted
    for (size_t i = 1; i < names.size(); i++) {
        ASSERT_TRUE(names[i - 1] <= names[i]);
    }

    return true;
}

// ============================================================
// 23. Type conversion helpers
// ============================================================

TEST(automation_deep_script_value_conversions) {
    // bool
    ASSERT_TRUE(script_to_bool(ScriptValue{true}));
    ASSERT_TRUE(!script_to_bool(ScriptValue{false}));
    ASSERT_TRUE(script_to_bool(ScriptValue{i64(1)}));
    ASSERT_TRUE(!script_to_bool(ScriptValue{i64(0)}));
    ASSERT_TRUE(script_to_bool(ScriptValue{1.0}));
    ASSERT_TRUE(script_to_bool(ScriptValue{std::string("true")}));
    ASSERT_TRUE(!script_to_bool(ScriptValue{std::string("false")}));
    ASSERT_TRUE(!script_to_bool(ScriptValue{std::monostate{}}));

    // int
    ASSERT_EQ(script_to_int(ScriptValue{i64(42)}), 42);
    ASSERT_EQ(script_to_int(ScriptValue{3.7}), 3);
    ASSERT_EQ(script_to_int(ScriptValue{true}), 1);
    ASSERT_EQ(script_to_int(ScriptValue{false}), 0);
    ASSERT_EQ(script_to_int(ScriptValue{std::string("123")}), 123);
    ASSERT_EQ(script_to_int(ScriptValue{std::monostate{}}, 99), 99);

    // float
    ASSERT_NEAR(script_to_float(ScriptValue{3.14}), 3.14, 0.001);
    ASSERT_NEAR(script_to_float(ScriptValue{i64(5)}), 5.0, 0.001);
    ASSERT_NEAR(script_to_float(ScriptValue{true}), 1.0, 0.001);
    ASSERT_NEAR(script_to_float(ScriptValue{std::string("2.5")}), 2.5, 0.001);

    // string
    ASSERT_EQ(script_to_string(ScriptValue{std::string("hello")}), "hello");
    ASSERT_EQ(script_to_string(ScriptValue{i64(42)}), "42");
    ASSERT_EQ(script_to_string(ScriptValue{true}), "true");
    ASSERT_EQ(script_to_string(ScriptValue{false}), "false");
    ASSERT_EQ(script_to_string(ScriptValue{std::monostate{}}, "default"), "default");

    return true;
}

// ============================================================
// 24. ScriptAPI: register custom function and call
// ============================================================

TEST(automation_deep_script_api_custom_function) {
    auto& api = ScriptAPI::instance();
    api.clear();

    ScriptFunction func;
    func.name = "custom.add";
    func.description = "Add two integers";
    func.category = "custom";
    func.param_names = {"a", "b"};
    func.param_types = {"int", "int"};
    func.return_type = "int";
    func.implementation = [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
        i64 a = args.size() > 0 ? script_to_int(args[0]) : 0;
        i64 b = args.size() > 1 ? script_to_int(args[1]) : 0;
        return ScriptValue{a + b};
    };
    api.register_function(func);

    ASSERT_TRUE(api.has("custom.add"));

    auto r = api.call("custom.add", {ScriptValue{i64(10)}, ScriptValue{i64(32)}});
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(script_to_int(r.value()), 42);

    return true;
}

// ============================================================
// 25. ScriptAPI: clear
// ============================================================

TEST(automation_deep_script_api_clear) {
    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();
    ASSERT_TRUE(api.has("app.version"));

    api.clear();
    ASSERT_TRUE(!api.has("app.version"));
    ASSERT_TRUE(api.function_names().empty());

    return true;
}
