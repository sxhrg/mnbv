// tests/test_gpu_deep.cpp - Deep GPU module tests
#include "test_framework.h"

#include "hola/gpu/device_caps.h"
#include "hola/gpu/texture.h"
#include "hola/gpu/shader.h"
#include "hola/img/image.h"

#include <cstring>
#include <cmath>
#include <string>
#include <vector>

using namespace hola;

// ============================================================
// DeviceCaps tests
// ============================================================

TEST(gpu_enumerate_devices_returns_at_least_cpu) {
    auto result = enumerate_devices();
    ASSERT_TRUE(result.ok());
    auto& devices = result.value();
    ASSERT_TRUE(!devices.empty());
    // At least one device should be present (CPU fallback)
    bool has_cpu = false;
    for (auto& d : devices) {
        if (d.api == "CPU") has_cpu = true;
    }
    ASSERT_TRUE(has_cpu);
    return true;
}

TEST(gpu_get_cpu_device_has_valid_info) {
    auto cpu = get_cpu_device();
    ASSERT_TRUE(!cpu.name.empty());
    ASSERT_TRUE(cpu.api == "CPU");
    ASSERT_TRUE(cpu.supports_compute);
    ASSERT_TRUE(cpu.supports_f64);
    ASSERT_TRUE(cpu.max_compute_work_groups >= 1);
    ASSERT_TRUE(cpu.compute_units >= 1);
    ASSERT_TRUE(cpu.estimated_tflops > 0.0);
    return true;
}

TEST(gpu_get_best_device_returns_ok) {
    auto result = get_best_device();
    ASSERT_TRUE(result.ok());
    auto& dev = result.value();
    ASSERT_TRUE(!dev.name.empty());
    ASSERT_TRUE(!dev.api.empty());
    return true;
}

TEST(gpu_format_vram_bytes) {
    ASSERT_TRUE(format_vram(0) == "0 B");
    ASSERT_TRUE(format_vram(512) == "512 B");
    return true;
}

TEST(gpu_format_vram_kb) {
    ASSERT_TRUE(format_vram(1024) == "1 KB");
    ASSERT_TRUE(format_vram(2048) == "2 KB");
    return true;
}

TEST(gpu_format_vram_mb) {
    ASSERT_TRUE(format_vram(512LL * 1024 * 1024) == "512 MB");
    return true;
}

TEST(gpu_format_vram_gb) {
    ASSERT_TRUE(format_vram(2LL * 1024 * 1024 * 1024) == "2.0 GB");
    ASSERT_TRUE(format_vram(8LL * 1024 * 1024 * 1024) == "8.0 GB");
    return true;
}

TEST(gpu_is_gpu_available_runs) {
    // Just ensure it doesn't crash; result depends on hardware
    bool avail = is_gpu_available();
    (void)avail;
    return true;
}

// ============================================================
// Texture tests
// ============================================================

TEST(gpu_texture_create_basic) {
    TextureDesc desc;
    desc.width = 64;
    desc.height = 64;
    desc.format = TextureFormat2::RGBA8;
    auto result = Texture::create(desc);
    ASSERT_TRUE(result.ok());
    auto tex = result.value();
    ASSERT_EQ(tex->width(), 64);
    ASSERT_EQ(tex->height(), 64);
    ASSERT_TRUE(tex->format() == TextureFormat2::RGBA8);
    ASSERT_TRUE(tex->id() > 0);
    return true;
}

TEST(gpu_texture_create_invalid_dimensions) {
    TextureDesc desc;
    desc.width = 0;
    desc.height = 64;
    auto result = Texture::create(desc);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(gpu_texture_upload_download_roundtrip) {
    TextureDesc desc;
    desc.width = 4;
    desc.height = 4;
    desc.format = TextureFormat2::RGBA8;
    auto result = Texture::create(desc);
    ASSERT_TRUE(result.ok());
    auto tex = result.value();

    // Create test pattern
    std::vector<u8> pixels(4 * 4 * 4);
    for (i32 i = 0; i < static_cast<i32>(pixels.size()); ++i) {
        pixels[i] = static_cast<u8>(i % 256);
    }

    auto up = tex->upload(pixels.data());
    ASSERT_TRUE(up.ok());

    auto dl = tex->download();
    ASSERT_TRUE(dl.ok());
    auto img = dl.value();
    ASSERT_EQ(img->width(), 4);
    ASSERT_EQ(img->height(), 4);

    // Verify pixel data matches
    for (i32 y = 0; y < 4; ++y) {
        const u8* src_row = pixels.data() + y * 4 * 4;
        const u8* dst_row = img->row(y);
        for (i32 x = 0; x < 4 * 4; ++x) {
            ASSERT_EQ(src_row[x], dst_row[x]);
        }
    }
    return true;
}

TEST(gpu_texture_from_image) {
    auto img_result = img::Image::create(8, 8, PixelFormat::RGBA8);
    ASSERT_TRUE(img_result.ok());
    auto image = img_result.value();
    image->fill(1.0f, 0.0f, 0.0f, 1.0f);

    auto tex_result = Texture::from_image(*image);
    ASSERT_TRUE(tex_result.ok());
    auto tex = tex_result.value();
    ASSERT_EQ(tex->width(), 8);
    ASSERT_EQ(tex->height(), 8);
    ASSERT_TRUE(tex->format() == TextureFormat2::RGBA8);
    return true;
}

TEST(gpu_texture_estimated_memory) {
    TextureDesc desc;
    desc.width = 256;
    desc.height = 256;
    desc.format = TextureFormat2::RGBA8;
    desc.mip_levels = 1;
    auto result = Texture::create(desc);
    ASSERT_TRUE(result.ok());
    auto tex = result.value();
    ASSERT_EQ(tex->estimated_memory(), 256 * 256 * 4);
    return true;
}

TEST(gpu_texture_estimated_memory_with_mips) {
    TextureDesc desc;
    desc.width = 256;
    desc.height = 256;
    desc.format = TextureFormat2::RGBA8;
    desc.mip_levels = 3;
    auto result = Texture::create(desc);
    ASSERT_TRUE(result.ok());
    auto tex = result.value();
    // 256*256*4 + 128*128*4 + 64*64*4
    i64 expected = 256*256*4 + 128*128*4 + 64*64*4;
    ASSERT_EQ(tex->estimated_memory(), expected);
    return true;
}

TEST(gpu_texture_generate_mipmaps) {
    TextureDesc desc;
    desc.width = 4;
    desc.height = 4;
    desc.format = TextureFormat2::RGBA8;
    desc.mip_levels = 3; // 4x4, 2x2, 1x1

    auto result = Texture::create(desc);
    ASSERT_TRUE(result.ok());
    auto tex = result.value();

    // Fill mip 0 with solid white
    std::vector<u8> white(4 * 4 * 4, 255);
    auto up = tex->upload(white.data());
    ASSERT_TRUE(up.ok());

    auto mip_result = tex->generate_mipmaps();
    ASSERT_TRUE(mip_result.ok());

    // Download and verify mip 0 is still white
    auto dl = tex->download();
    ASSERT_TRUE(dl.ok());
    auto img = dl.value();
    // First pixel should be white
    const u8* p = img->row(0);
    ASSERT_EQ(p[0], 255);
    ASSERT_EQ(p[1], 255);
    ASSERT_EQ(p[2], 255);
    ASSERT_EQ(p[3], 255);
    return true;
}

TEST(gpu_texture_format_helpers) {
    ASSERT_EQ(texture_format_bytes_per_pixel(TextureFormat2::RGBA8), 4);
    ASSERT_EQ(texture_format_bytes_per_pixel(TextureFormat2::RGBA32F), 16);
    ASSERT_EQ(texture_format_bytes_per_pixel(TextureFormat2::R8), 1);
    ASSERT_EQ(texture_format_bytes_per_pixel(TextureFormat2::RG16F), 4);

    ASSERT_TRUE(std::string(texture_format_name(TextureFormat2::RGBA8)) == "RGBA8");
    ASSERT_TRUE(std::string(texture_format_name(TextureFormat2::Depth32F)) == "Depth32F");
    return true;
}

// ============================================================
// TextureCache tests
// ============================================================

TEST(gpu_texture_cache_get_or_create) {
    TextureCache cache(1024 * 1024); // 1MB budget
    TextureDesc desc;
    desc.width = 16;
    desc.height = 16;
    desc.format = TextureFormat2::RGBA8;

    auto t1 = cache.get_or_create(desc, "test_a");
    ASSERT_TRUE(t1 != nullptr);
    ASSERT_EQ(cache.texture_count(), 1);

    // Same key returns same texture
    auto t2 = cache.get_or_create(desc, "test_a");
    ASSERT_TRUE(t2 != nullptr);
    ASSERT_EQ(t1->id(), t2->id());
    ASSERT_EQ(cache.texture_count(), 1);

    // Different key creates new texture
    auto t3 = cache.get_or_create(desc, "test_b");
    ASSERT_TRUE(t3 != nullptr);
    ASSERT_TRUE(t3->id() != t1->id());
    ASSERT_EQ(cache.texture_count(), 2);
    return true;
}

TEST(gpu_texture_cache_used_memory) {
    TextureCache cache(1024 * 1024);
    TextureDesc desc;
    desc.width = 32;
    desc.height = 32;
    desc.format = TextureFormat2::RGBA8;

    ASSERT_EQ(cache.used_memory(), 0);
    cache.get_or_create(desc, "mem_test");
    ASSERT_EQ(cache.used_memory(), 32 * 32 * 4);
    return true;
}

TEST(gpu_texture_cache_evict_to_budget) {
    // Small budget: 4KB
    TextureCache cache(4096);
    TextureDesc desc;
    desc.width = 32;
    desc.height = 32;
    desc.format = TextureFormat2::RGBA8; // 32*32*4 = 4096 bytes each

    cache.get_or_create(desc, "evict_a");
    ASSERT_EQ(cache.texture_count(), 1);

    // Adding second should evict first since budget is exactly 1 texture
    cache.get_or_create(desc, "evict_b");
    ASSERT_EQ(cache.texture_count(), 1);
    ASSERT_TRUE(cache.used_memory() <= 4096);
    return true;
}

TEST(gpu_texture_cache_release) {
    TextureCache cache(1024 * 1024);
    TextureDesc desc;
    desc.width = 16;
    desc.height = 16;
    desc.format = TextureFormat2::RGBA8;

    cache.get_or_create(desc, "rel_a");
    cache.get_or_create(desc, "rel_b");
    ASSERT_EQ(cache.texture_count(), 2);

    cache.release("rel_a");
    ASSERT_EQ(cache.texture_count(), 1);

    cache.clear();
    ASSERT_EQ(cache.texture_count(), 0);
    return true;
}

// ============================================================
// Shader tests
// ============================================================

TEST(gpu_shader_compile_valid_vertex) {
    ShaderSource2 src;
    src.stage = ShaderStage2::Vertex;
    src.source_code =
        "#version 450\n"
        "uniform mat4 mvp;\n"
        "uniform float scale;\n"
        "void main() {\n"
        "    gl_Position = mvp * vec4(0.0, 0.0, 0.0, 1.0) * scale;\n"
        "}\n";
    src.label = "test.vert";

    auto result = Shader::compile(src);
    ASSERT_TRUE(result.ok());
    auto shader = result.value();
    ASSERT_TRUE(shader->is_valid());
    ASSERT_TRUE(shader->error_log().empty());
    ASSERT_TRUE(shader->stage() == ShaderStage2::Vertex);
    return true;
}

TEST(gpu_shader_compile_valid_fragment) {
    ShaderSource2 src;
    src.stage = ShaderStage2::Fragment;
    src.source_code =
        "#version 450\n"
        "uniform sampler2D tex;\n"
        "uniform float alpha;\n"
        "out vec4 frag_color;\n"
        "void main() {\n"
        "    frag_color = texture(tex, vec2(0.0)) * alpha;\n"
        "}\n";
    src.label = "test.frag";

    auto result = Shader::compile(src);
    ASSERT_TRUE(result.ok());
    auto shader = result.value();
    ASSERT_TRUE(shader->is_valid());
    return true;
}

TEST(gpu_shader_compile_empty_source_invalid) {
    ShaderSource2 src;
    src.stage = ShaderStage2::Vertex;
    src.source_code = "";

    auto result = Shader::compile(src);
    ASSERT_TRUE(result.ok()); // compile returns shader object, but it's invalid
    auto shader = result.value();
    ASSERT_TRUE(!shader->is_valid());
    ASSERT_TRUE(!shader->error_log().empty());
    return true;
}

TEST(gpu_shader_compile_missing_entry_point) {
    ShaderSource2 src;
    src.stage = ShaderStage2::Vertex;
    src.source_code = "// no main function here\ngl_Position = vec4(0);\n";
    src.entry_point = "main";

    auto result = Shader::compile(src);
    ASSERT_TRUE(result.ok());
    auto shader = result.value();
    ASSERT_TRUE(!shader->is_valid());
    return true;
}

TEST(gpu_shader_parse_uniforms) {
    ShaderSource2 src;
    src.stage = ShaderStage2::Fragment;
    src.source_code =
        "#version 450\n"
        "uniform float brightness;\n"
        "uniform vec4 tint_color;\n"
        "uniform sampler2D diffuse_map;\n"
        "uniform int mode;\n"
        "uniform mat4 projection;\n"
        "out vec4 frag_color;\n"
        "void main() {\n"
        "    frag_color = vec4(brightness);\n"
        "}\n";

    auto result = Shader::compile(src);
    ASSERT_TRUE(result.ok());
    auto shader = result.value();
    ASSERT_TRUE(shader->is_valid());

    auto& uniforms = shader->uniforms();
    ASSERT_EQ(static_cast<i32>(uniforms.size()), 5);

    // Verify names are found
    bool found_brightness = false, found_tint = false, found_diffuse = false;
    bool found_mode = false, found_proj = false;
    for (auto& u : uniforms) {
        if (u.name == "brightness") found_brightness = true;
        if (u.name == "tint_color") found_tint = true;
        if (u.name == "diffuse_map") found_diffuse = true;
        if (u.name == "mode") found_mode = true;
        if (u.name == "projection") found_proj = true;
    }
    ASSERT_TRUE(found_brightness);
    ASSERT_TRUE(found_tint);
    ASSERT_TRUE(found_diffuse);
    ASSERT_TRUE(found_mode);
    ASSERT_TRUE(found_proj);
    return true;
}

// ============================================================
// ShaderProgram tests
// ============================================================

TEST(gpu_shader_program_create_from_vertex_fragment) {
    ShaderSource2 vs;
    vs.stage = ShaderStage2::Vertex;
    vs.source_code =
        "#version 450\n"
        "uniform mat4 mvp;\n"
        "void main() {\n"
        "    gl_Position = mvp * vec4(0.0, 0.0, 0.0, 1.0);\n"
        "}\n";

    ShaderSource2 fs;
    fs.stage = ShaderStage2::Fragment;
    fs.source_code =
        "#version 450\n"
        "uniform float opacity;\n"
        "uniform sampler2D tex;\n"
        "out vec4 frag_color;\n"
        "void main() {\n"
        "    frag_color = texture(tex, vec2(0.0)) * opacity;\n"
        "}\n";

    auto vs_result = Shader::compile(vs);
    auto fs_result = Shader::compile(fs);
    ASSERT_TRUE(vs_result.ok() && fs_result.ok());

    auto prog_result = ShaderProgram::create(vs_result.value(), fs_result.value());
    ASSERT_TRUE(prog_result.ok());
    auto prog = prog_result.value();
    ASSERT_TRUE(prog->is_valid());

    // Should have merged uniforms: mvp, opacity, tex
    ASSERT_EQ(static_cast<i32>(prog->uniforms().size()), 3);
    return true;
}

TEST(gpu_shader_program_set_get_uniforms) {
    ShaderSource2 vs;
    vs.stage = ShaderStage2::Vertex;
    vs.source_code =
        "#version 450\n"
        "void main() {\n"
        "    gl_Position = vec4(0.0);\n"
        "}\n";

    ShaderSource2 fs;
    fs.stage = ShaderStage2::Fragment;
    fs.source_code =
        "#version 450\n"
        "uniform float brightness;\n"
        "out vec4 frag_color;\n"
        "void main() {\n"
        "    frag_color = vec4(brightness);\n"
        "}\n";

    auto vs_r = Shader::compile(vs);
    auto fs_r = Shader::compile(fs);
    ASSERT_TRUE(vs_r.ok() && fs_r.ok());

    auto prog_r = ShaderProgram::create(vs_r.value(), fs_r.value());
    ASSERT_TRUE(prog_r.ok());
    auto prog = prog_r.value();

    prog->set_float("brightness", 0.75f);
    ASSERT_NEAR(prog->get_float("brightness"), 0.75f, 1e-6f);

    prog->set_float("brightness", 1.5f);
    ASSERT_NEAR(prog->get_float("brightness"), 1.5f, 1e-6f);

    // Non-existent uniform returns 0
    ASSERT_NEAR(prog->get_float("nonexistent"), 0.0f, 1e-6f);
    return true;
}

TEST(gpu_shader_program_create_compute) {
    ShaderSource2 cs;
    cs.stage = ShaderStage2::Compute;
    cs.source_code =
        "#version 450\n"
        "layout(local_size_x=16, local_size_y=16) in;\n"
        "uniform float radius;\n"
        "uniform int iterations;\n"
        "void main() {\n"
        "}\n";

    auto cs_r = Shader::compile(cs);
    ASSERT_TRUE(cs_r.ok());
    ASSERT_TRUE(cs_r.value()->is_valid());

    auto prog_r = ShaderProgram::create_compute(cs_r.value());
    ASSERT_TRUE(prog_r.ok());
    auto prog = prog_r.value();
    ASSERT_TRUE(prog->is_valid());
    ASSERT_EQ(static_cast<i32>(prog->uniforms().size()), 2);
    return true;
}

TEST(gpu_shader_program_create_null_fails) {
    auto result = ShaderProgram::create(nullptr, nullptr);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ============================================================
// ShaderLibrary tests
// ============================================================

TEST(gpu_shader_library_register_builtins) {
    auto& lib = ShaderLibrary::instance();
    lib.clear();
    ASSERT_EQ(lib.count(), 0);

    lib.register_builtins();
    ASSERT_TRUE(lib.count() >= 5);

    ASSERT_TRUE(lib.has("passthrough"));
    ASSERT_TRUE(lib.has("solid_color"));
    ASSERT_TRUE(lib.has("blit"));
    ASSERT_TRUE(lib.has("blur"));
    ASSERT_TRUE(lib.has("blend"));
    return true;
}

TEST(gpu_shader_library_get_by_name) {
    auto& lib = ShaderLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto prog = lib.get("passthrough");
    ASSERT_TRUE(prog != nullptr);
    ASSERT_TRUE(prog->is_valid());

    auto missing = lib.get("nonexistent_shader");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

TEST(gpu_shader_library_get_or_compile) {
    auto& lib = ShaderLibrary::instance();
    lib.clear();

    ShaderSource2 vs;
    vs.stage = ShaderStage2::Vertex;
    vs.source_code =
        "#version 450\n"
        "void main() { gl_Position = vec4(0.0); }\n";

    ShaderSource2 fs;
    fs.stage = ShaderStage2::Fragment;
    fs.source_code =
        "#version 450\n"
        "out vec4 frag_color;\n"
        "void main() { frag_color = vec4(1.0); }\n";

    auto p1 = lib.get_or_compile("custom_test", vs, fs);
    ASSERT_TRUE(p1 != nullptr);
    ASSERT_TRUE(lib.has("custom_test"));

    // Second call returns cached
    auto p2 = lib.get_or_compile("custom_test", vs, fs);
    ASSERT_TRUE(p1 == p2);

    lib.clear();
    ASSERT_EQ(lib.count(), 0);
    return true;
}
