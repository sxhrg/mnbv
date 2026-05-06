// tests/test_ofx_deep.cpp - Deep tests for OFX plugin scanner and instance
#include "test_framework.h"
#include "hola/ofx/plugin_scanner.h"
#include "hola/ofx/plugin_instance.h"
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

// ---- PluginScanner tests ----

TEST(ofx_get_plugin_paths_non_empty) {
    auto paths = hola::get_ofx_plugin_paths();
    ASSERT_TRUE(!paths.empty());
    // On all platforms we should have at least one standard path
    return true;
}

TEST(ofx_scan_empty_directory) {
    // Create a temporary empty directory
    fs::path tmp = fs::temp_directory_path() / "hola_ofx_test_empty";
    fs::create_directories(tmp);

    auto result = hola::scan_ofx_directory(tmp.string());
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().size(), 0u);

    fs::remove_all(tmp);
    return true;
}

TEST(ofx_scan_nonexistent_directory) {
    auto result = hola::scan_ofx_directory("/nonexistent/path/that/does/not/exist");
    // Should succeed with empty list, not error
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().size(), 0u);
    return true;
}

TEST(ofx_validate_bundle_missing) {
    auto result = hola::validate_plugin_bundle("/nonexistent/bundle.ofx");
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(ofx_scan_with_json_sidecar) {
    // Create a mock OFX bundle with a JSON sidecar
    fs::path tmp = fs::temp_directory_path() / "hola_ofx_test_scan";
    fs::path bundle = tmp / "TestBlur.ofx";
    fs::path contents = bundle / "Contents" / "Win64";
    fs::create_directories(contents);

    // Create a dummy binary file
    {
        std::ofstream ofs(contents / "TestBlur.ofx");
        ofs << "dummy";
    }

    // Create JSON sidecar next to the bundle
    {
        std::ofstream ofs(tmp / "TestBlur.ofx.json");
        ofs << "{\n"
            << "  \"identifier\": \"com.test.blur\",\n"
            << "  \"name\": \"Test Blur\",\n"
            << "  \"group\": \"Filter\",\n"
            << "  \"version\": \"1.0\",\n"
            << "  \"vendor\": \"TestVendor\",\n"
            << "  \"description\": \"A test blur plugin\",\n"
            << "  \"supports_tiles\": true,\n"
            << "  \"supports_byte\": true,\n"
            << "  \"supports_float\": true,\n"
            << "  \"context_filter\": true\n"
            << "}\n";
    }

    auto result = hola::scan_ofx_directory(tmp.string());
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value().size(), 1u);

    auto& info = result.value()[0];
    ASSERT_EQ(info.identifier, "com.test.blur");
    ASSERT_EQ(info.name, "Test Blur");
    ASSERT_EQ(info.group, "Filter");
    ASSERT_EQ(info.vendor, "TestVendor");
    ASSERT_TRUE(info.supports_tiles);
    ASSERT_TRUE(info.supports_byte);
    ASSERT_TRUE(info.supports_float);
    ASSERT_TRUE(info.context_filter);

    fs::remove_all(tmp);
    return true;
}

TEST(ofx_validate_bundle_no_extension) {
    fs::path tmp = fs::temp_directory_path() / "hola_ofx_test_noext";
    fs::create_directories(tmp / "NotABundle");

    auto result = hola::validate_plugin_bundle((tmp / "NotABundle").string());
    ASSERT_TRUE(!result.ok());

    fs::remove_all(tmp);
    return true;
}

// ---- PluginInstance tests ----

TEST(ofx_instance_create) {
    hola::PluginInfo info;
    info.identifier = "com.test.blur";
    info.name = "Test Blur";
    info.context_filter = true;

    auto result = hola::PluginInstance::create(info);
    ASSERT_TRUE(result.ok());

    auto inst = result.value();
    ASSERT_TRUE(inst->is_loaded());
    ASSERT_EQ(inst->identifier(), "com.test.blur");
    return true;
}

TEST(ofx_instance_create_empty_id) {
    hola::PluginInfo info;
    // identifier is empty
    auto result = hola::PluginInstance::create(info);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(ofx_instance_param_defs_populated) {
    hola::PluginInfo info;
    info.identifier = "com.test.blur";
    info.name = "Test Blur";

    auto result = hola::PluginInstance::create(info);
    ASSERT_TRUE(result.ok());

    auto inst = result.value();
    auto& defs = inst->param_defs();
    // Should have at least "mix" and "radius" for a blur plugin
    ASSERT_TRUE(defs.size() >= 2);

    bool has_mix = false, has_radius = false;
    for (auto& d : defs) {
        if (d.name == "mix") has_mix = true;
        if (d.name == "radius") has_radius = true;
    }
    ASSERT_TRUE(has_mix);
    ASSERT_TRUE(has_radius);

    // Check that expr params are also created
    ASSERT_TRUE(inst->params().find("mix") != nullptr);
    ASSERT_TRUE(inst->params().find("radius") != nullptr);
    return true;
}

TEST(ofx_instance_render_blur) {
    hola::PluginInfo info;
    info.identifier = "com.test.blur";
    info.name = "Test Blur";

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());
    auto inst = inst_result.value();

    // Create a test input image
    auto img_result = hola::img::Image::create(64, 64, hola::PixelFormat::RGBA8);
    ASSERT_TRUE(img_result.ok());
    auto& input = img_result.value();
    input->fill(1.0f, 0.0f, 0.0f, 1.0f); // solid red

    // Set blur radius
    if (auto* p = inst->params().find("radius")) {
        p->set_value(hola::i32(2));
    }

    auto render_result = inst->render(*input);
    ASSERT_TRUE(render_result.ok());

    auto& output = render_result.value();
    ASSERT_EQ(output->width(), 64);
    ASSERT_EQ(output->height(), 64);
    // Output should exist and have data
    ASSERT_TRUE(output->data() != nullptr);
    return true;
}

TEST(ofx_instance_render_generator) {
    hola::PluginInfo info;
    info.identifier = "com.test.gradient_generator";
    info.name = "Gradient Generator";
    info.is_generator = true;

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());
    auto inst = inst_result.value();

    auto render_result = inst->render_generator(128, 64, 0.0);
    ASSERT_TRUE(render_result.ok());

    auto& output = render_result.value();
    ASSERT_EQ(output->width(), 128);
    ASSERT_EQ(output->height(), 64);
    ASSERT_TRUE(output->data() != nullptr);
    return true;
}

TEST(ofx_instance_render_generator_invalid_size) {
    hola::PluginInfo info;
    info.identifier = "com.test.gen";
    info.name = "Gen";

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());

    auto render_result = inst_result.value()->render_generator(0, 0, 0.0);
    ASSERT_TRUE(!render_result.ok());
    return true;
}

TEST(ofx_instance_render_transition) {
    hola::PluginInfo info;
    info.identifier = "com.test.dissolve";
    info.name = "Dissolve";
    info.is_transition = true;

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());
    auto inst = inst_result.value();

    auto img_a = hola::img::Image::create(32, 32, hola::PixelFormat::RGBA8);
    auto img_b = hola::img::Image::create(32, 32, hola::PixelFormat::RGBA8);
    ASSERT_TRUE(img_a.ok());
    ASSERT_TRUE(img_b.ok());

    img_a.value()->fill(1.0f, 0.0f, 0.0f, 1.0f); // red
    img_b.value()->fill(0.0f, 0.0f, 1.0f, 1.0f); // blue

    auto result = inst->render_transition(*img_a.value(), *img_b.value(), 0.5);
    ASSERT_TRUE(result.ok());

    auto& output = result.value();
    ASSERT_EQ(output->width(), 32);
    ASSERT_EQ(output->height(), 32);

    // At 50% mix, center pixel should be roughly (127, 0, 127, 255)
    const hola::u8* px = output->data();
    // Allow some tolerance
    ASSERT_TRUE(px[0] >= 120 && px[0] <= 135); // R
    ASSERT_TRUE(px[2] >= 120 && px[2] <= 135); // B
    return true;
}

TEST(ofx_instance_serialize_deserialize_roundtrip) {
    hola::PluginInfo info;
    info.identifier = "com.test.brightness";
    info.name = "Brightness";

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());
    auto inst = inst_result.value();

    // Set some parameter values
    if (auto* p = inst->params().find("brightness")) {
        p->set_value(0.42);
    }
    if (auto* p = inst->params().find("contrast")) {
        p->set_value(-0.15);
    }
    if (auto* p = inst->params().find("mix")) {
        p->set_value(0.8);
    }

    // Serialize
    std::string json = inst->serialize_params();
    ASSERT_TRUE(!json.empty());
    ASSERT_TRUE(json.find("\"identifier\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"params\"") != std::string::npos);

    // Create a fresh instance and deserialize
    auto inst2_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst2_result.ok());
    auto inst2 = inst2_result.value();

    auto deser_result = inst2->deserialize_params(json);
    ASSERT_TRUE(deser_result.ok());

    // Verify values match
    auto* p_bright = inst2->params().find("brightness");
    auto* p_contrast = inst2->params().find("contrast");
    auto* p_mix = inst2->params().find("mix");
    ASSERT_TRUE(p_bright != nullptr);
    ASSERT_TRUE(p_contrast != nullptr);
    ASSERT_TRUE(p_mix != nullptr);

    ASSERT_NEAR(p_bright->get_f64(), 0.42, 0.001);
    ASSERT_NEAR(p_contrast->get_f64(), -0.15, 0.001);
    ASSERT_NEAR(p_mix->get_f64(), 0.8, 0.001);
    return true;
}

// ---- PluginCache tests ----

TEST(ofx_cache_get_or_create) {
    auto& cache = hola::PluginCache::instance();
    cache.clear();

    hola::PluginInfo info;
    info.identifier = "com.test.cache_plugin";
    info.name = "Cache Test";

    auto inst = cache.get_or_create(info);
    ASSERT_TRUE(inst != nullptr);
    ASSERT_EQ(inst->identifier(), "com.test.cache_plugin");
    ASSERT_EQ(cache.active_count(), 1);

    // Getting the same plugin should return the same instance
    auto inst2 = cache.get_or_create(info);
    ASSERT_TRUE(inst2 != nullptr);
    ASSERT_TRUE(inst.get() == inst2.get());
    ASSERT_EQ(cache.active_count(), 1);

    cache.clear();
    return true;
}

TEST(ofx_cache_release) {
    auto& cache = hola::PluginCache::instance();
    cache.clear();

    hola::PluginInfo info;
    info.identifier = "com.test.release_plugin";
    info.name = "Release Test";

    cache.get_or_create(info);
    ASSERT_EQ(cache.active_count(), 1);

    cache.release("com.test.release_plugin");
    ASSERT_EQ(cache.active_count(), 0);

    cache.clear();
    return true;
}

TEST(ofx_cache_clear) {
    auto& cache = hola::PluginCache::instance();
    cache.clear();

    hola::PluginInfo a;
    a.identifier = "com.test.a";
    a.name = "A";

    hola::PluginInfo b;
    b.identifier = "com.test.b";
    b.name = "B";

    cache.get_or_create(a);
    cache.get_or_create(b);
    ASSERT_EQ(cache.active_count(), 2);

    cache.clear();
    ASSERT_EQ(cache.active_count(), 0);
    return true;
}

TEST(ofx_instance_brightness_contrast_render) {
    hola::PluginInfo info;
    info.identifier = "com.test.brightness_contrast";
    info.name = "BrightnessContrast";

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());
    auto inst = inst_result.value();

    auto img_result = hola::img::Image::create(16, 16, hola::PixelFormat::RGBA8);
    ASSERT_TRUE(img_result.ok());
    auto& input = img_result.value();
    input->fill(0.5f, 0.5f, 0.5f, 1.0f); // mid-gray

    // Increase brightness
    if (auto* p = inst->params().find("brightness")) {
        p->set_value(0.2);
    }

    auto render_result = inst->render(*input);
    ASSERT_TRUE(render_result.ok());

    auto& output = render_result.value();
    // Brighter than input (input ~127, output should be higher)
    const hola::u8* px = output->data();
    ASSERT_TRUE(px[0] > 127);
    return true;
}

TEST(ofx_instance_color_generator) {
    hola::PluginInfo info;
    info.identifier = "com.test.solid_color";
    info.name = "Solid Color";
    info.is_generator = true;

    auto inst_result = hola::PluginInstance::create(info);
    ASSERT_TRUE(inst_result.ok());
    auto inst = inst_result.value();

    // Set color to green
    if (auto* p = inst->params().find("color")) {
        std::vector<hola::f64> green = {0.0, 1.0, 0.0, 1.0};
        p->set_value(green);
    }

    auto render_result = inst->render_generator(8, 8, 0.0);
    ASSERT_TRUE(render_result.ok());

    auto& output = render_result.value();
    const hola::u8* px = output->data();
    ASSERT_TRUE(px[0] == 0);    // R
    ASSERT_TRUE(px[1] == 255);  // G
    ASSERT_TRUE(px[2] == 0);    // B
    ASSERT_TRUE(px[3] == 255);  // A
    return true;
}
