// tests/test_ofx_deep2.cpp - Tests for OFX preset manager and effect bridge
#include "test_framework.h"
#include "hola/ofx/preset_manager.h"
#include "hola/ofx/effect_bridge.h"
#include "hola/ofx/plugin_instance.h"
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

// ============================================================
// OfxPresetManager tests
// ============================================================

TEST(ofx_preset_save_and_load_roundtrip) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    std::map<std::string, std::string> params = {
        {"radius", "5"}, {"mix", "0.8"}, {"quality", "high"}
    };

    auto save_result = mgr.save_preset("com.test.blur", "My Blur", params);
    ASSERT_TRUE(save_result.ok());

    auto load_result = mgr.load_preset("com.test.blur", "My Blur");
    ASSERT_TRUE(load_result.ok());

    auto& loaded = load_result.value();
    ASSERT_EQ(loaded.size(), 3u);
    ASSERT_EQ(loaded.at("radius"), std::string("5"));
    ASSERT_EQ(loaded.at("mix"), std::string("0.8"));
    ASSERT_EQ(loaded.at("quality"), std::string("high"));
    return true;
}

TEST(ofx_preset_load_nonexistent) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    auto result = mgr.load_preset("com.test.nope", "Missing");
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(ofx_preset_delete) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    mgr.save_preset("com.test.blur", "ToDelete", {{"a", "1"}});
    ASSERT_EQ(mgr.preset_count(), 1);

    auto del = mgr.delete_preset("com.test.blur", "ToDelete");
    ASSERT_TRUE(del.ok());
    ASSERT_EQ(mgr.preset_count(), 0);

    // Deleting again should fail
    auto del2 = mgr.delete_preset("com.test.blur", "ToDelete");
    ASSERT_TRUE(!del2.ok());
    return true;
}

TEST(ofx_preset_list_by_plugin) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    mgr.save_preset("com.test.blur", "Preset1", {{"r", "1"}});
    mgr.save_preset("com.test.blur", "Preset2", {{"r", "2"}});
    mgr.save_preset("com.test.color", "Warm", {{"temp", "6500"}});

    auto blur_presets = mgr.list_presets("com.test.blur");
    ASSERT_EQ(static_cast<int>(blur_presets.size()), 2);

    auto color_presets = mgr.list_presets("com.test.color");
    ASSERT_EQ(static_cast<int>(color_presets.size()), 1);

    auto none = mgr.list_presets("com.test.nope");
    ASSERT_EQ(static_cast<int>(none.size()), 0);
    return true;
}

TEST(ofx_preset_list_all_grouped) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    mgr.save_preset("com.test.blur", "P1", {});
    mgr.save_preset("com.test.blur", "P2", {});
    mgr.save_preset("com.test.color", "P3", {});

    auto all = mgr.list_all_presets();
    ASSERT_EQ(static_cast<int>(all.size()), 2);
    ASSERT_EQ(static_cast<int>(all["com.test.blur"].size()), 2);
    ASSERT_EQ(static_cast<int>(all["com.test.color"].size()), 1);
    return true;
}

TEST(ofx_preset_overwrite) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    mgr.save_preset("com.test.blur", "Same", {{"r", "1"}});
    mgr.save_preset("com.test.blur", "Same", {{"r", "99"}});

    ASSERT_EQ(mgr.preset_count(), 1);

    auto loaded = mgr.load_preset("com.test.blur", "Same");
    ASSERT_TRUE(loaded.ok());
    ASSERT_EQ(loaded.value().at("r"), std::string("99"));
    return true;
}

TEST(ofx_preset_factory_presets) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    mgr.register_factory_presets();
    ASSERT_TRUE(mgr.preset_count() >= 8);

    auto blur_presets = mgr.list_presets("com.hola.blur");
    ASSERT_TRUE(static_cast<int>(blur_presets.size()) >= 3);

    // Verify a specific factory preset loads correctly
    auto soft = mgr.load_preset("com.hola.blur", "Soft Focus");
    ASSERT_TRUE(soft.ok());
    ASSERT_EQ(soft.value().at("radius"), std::string("5"));
    return true;
}

TEST(ofx_preset_export_import_roundtrip) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    mgr.save_preset("com.test.blur", "Export1", {{"radius", "10"}, {"mix", "0.5"}});
    mgr.save_preset("com.test.color", "Export2", {{"temp", "5500"}});

    fs::path tmp = fs::temp_directory_path() / "hola_ofx_preset_test.json";

    auto exp = mgr.export_presets(tmp.string());
    ASSERT_TRUE(exp.ok());
    ASSERT_TRUE(fs::exists(tmp));

    // Clear and re-import
    mgr.clear();
    ASSERT_EQ(mgr.preset_count(), 0);

    auto imp = mgr.import_presets(tmp.string());
    ASSERT_TRUE(imp.ok());
    ASSERT_EQ(imp.value(), 2);
    ASSERT_EQ(mgr.preset_count(), 2);

    // Verify data survived the round-trip
    auto loaded = mgr.load_preset("com.test.blur", "Export1");
    ASSERT_TRUE(loaded.ok());
    ASSERT_EQ(loaded.value().at("radius"), std::string("10"));

    fs::remove(tmp);
    return true;
}

TEST(ofx_preset_save_empty_id_fails) {
    auto& mgr = hola::OfxPresetManager::instance();
    mgr.clear();

    auto r1 = mgr.save_preset("", "name", {});
    ASSERT_TRUE(!r1.ok());

    auto r2 = mgr.save_preset("id", "", {});
    ASSERT_TRUE(!r2.ok());
    return true;
}

// ============================================================
// OfxEffectBridge tests
// ============================================================

TEST(ofx_effect_bridge_create) {
    auto result = hola::OfxEffectBridge::create("com.test.blur");
    ASSERT_TRUE(result.ok());

    auto& bridge = result.value();
    ASSERT_TRUE(bridge != nullptr);
    ASSERT_EQ(bridge->type_id(), std::string("ofx.com.test.blur"));
    ASSERT_EQ(bridge->category(), std::string("OFX"));
    return true;
}

TEST(ofx_effect_bridge_params_mirror_plugin) {
    auto result = hola::OfxEffectBridge::create("com.test.blur");
    ASSERT_TRUE(result.ok());
    auto& bridge = result.value();

    // The bridge should have mirrored the plugin's parameters
    auto& bp = bridge->params();
    ASSERT_TRUE(bp.count() > 0);

    // "mix" is always present on PluginInstance
    auto* mix = bp.find("mix");
    ASSERT_TRUE(mix != nullptr);
    return true;
}

TEST(ofx_effect_bridge_sync_params_to_plugin) {
    auto result = hola::OfxEffectBridge::create("com.test.blur");
    ASSERT_TRUE(result.ok());
    auto& bridge = result.value();

    // Change a bridge parameter
    auto* mix = bridge->params().find("mix");
    ASSERT_TRUE(mix != nullptr);
    mix->set_value(0.42);

    // Sync to plugin
    bridge->sync_params_to_plugin();

    // Verify plugin got the value
    auto* plugin_mix = bridge->plugin_instance()->params().find("mix");
    ASSERT_TRUE(plugin_mix != nullptr);
    ASSERT_NEAR(plugin_mix->get_f64(1.0), 0.42, 0.001);
    return true;
}

TEST(ofx_effect_bridge_sync_params_from_plugin) {
    auto result = hola::OfxEffectBridge::create("com.test.blur");
    ASSERT_TRUE(result.ok());
    auto& bridge = result.value();

    // Change plugin parameter directly
    auto* plugin_mix = bridge->plugin_instance()->params().find("mix");
    ASSERT_TRUE(plugin_mix != nullptr);
    plugin_mix->set_value(0.77);

    // Sync from plugin to bridge
    bridge->sync_params_from_plugin();

    auto* bridge_mix = bridge->params().find("mix");
    ASSERT_TRUE(bridge_mix != nullptr);
    ASSERT_NEAR(bridge_mix->get_f64(1.0), 0.77, 0.001);
    return true;
}

TEST(ofx_effect_bridge_process_delegates_to_plugin) {
    auto result = hola::OfxEffectBridge::create("com.test.blur");
    ASSERT_TRUE(result.ok());
    auto& bridge = result.value();

    // Create a small test image
    auto img_result = hola::img::Image::create(4, 4, hola::PixelFormat::RGBA8);
    ASSERT_TRUE(img_result.ok());
    auto& test_img = img_result.value();

    // Fill with non-zero data
    auto* data = test_img->data();
    for (int i = 0; i < 4 * 4 * 4; ++i) {
        data[i] = 128;
    }

    auto proc_result = bridge->process(*test_img, 0.0);
    ASSERT_TRUE(proc_result.ok());
    ASSERT_TRUE(proc_result.value() != nullptr);
    ASSERT_EQ(proc_result.value()->width(), 4);
    ASSERT_EQ(proc_result.value()->height(), 4);
    return true;
}

TEST(ofx_effect_bridge_display_name) {
    auto result = hola::OfxEffectBridge::create("com.test.blur");
    ASSERT_TRUE(result.ok());
    // display_name comes from PluginInfo::name
    ASSERT_TRUE(!result.value()->display_name().empty());
    return true;
}
