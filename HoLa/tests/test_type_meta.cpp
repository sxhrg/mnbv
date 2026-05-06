// tests/test_type_meta.cpp
#include "test_framework.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/type_meta.h"

#include <cstring>
#include <thread>
#include <vector>

using namespace hola;

// --- 测试用结构体 ---

namespace {

struct Vec3 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
};

struct Particle {
    i32 id = 0;
    f64 mass = 1.0;
    Vec3 position;
};

struct EmptyStruct {};

struct NoDefaultCtor {
    i32 val;
    explicit NoDefaultCtor(i32 v) : val(v) {}
};

} // namespace

// --- TypeId 测试 ---

TEST(type_id_deterministic) {
    auto a = type_id_of<i32>();
    auto b = type_id_of<i32>();
    ASSERT_EQ(a, b);
    ASSERT_TRUE(a.is_valid());
    return true;
}

TEST(type_id_unique_across_types) {
    auto a = type_id_of<i32>();
    auto b = type_id_of<f64>();
    auto c = type_id_of<Vec3>();
    ASSERT_TRUE(a != b);
    ASSERT_TRUE(b != c);
    ASSERT_TRUE(a != c);
    return true;
}

TEST(type_id_default_invalid) {
    TypeId id;
    ASSERT_TRUE(!id.is_valid());
    return true;
}

// --- TypeMeta 注册与查找 ---

TEST(type_meta_register_and_find_by_id) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    auto meta = make_type_meta<Vec3>("Vec3");
    auto id = meta.id;
    auto st = reg.register_type(std::move(meta));
    ASSERT_TRUE(st.ok());

    auto* found = reg.find_by_id(id);
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, std::string("Vec3"));
    ASSERT_EQ(found->size, static_cast<u32>(sizeof(Vec3)));
    ASSERT_EQ(found->alignment, static_cast<u32>(alignof(Vec3)));
    return true;
}

TEST(type_meta_find_by_name) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    auto meta = make_type_meta<Particle>("Particle");
    reg.register_type(std::move(meta));

    auto* found = reg.find_by_name("Particle");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->id, type_id_of<Particle>());
    return true;
}

TEST(type_meta_not_found) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    ASSERT_TRUE(reg.find_by_id(TypeId{999}) == nullptr);
    ASSERT_TRUE(reg.find_by_name("NonExistent") == nullptr);
    return true;
}

TEST(type_meta_duplicate_register_fails) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    auto meta1 = make_type_meta<Vec3>("Vec3");
    auto st1 = reg.register_type(std::move(meta1));
    ASSERT_TRUE(st1.ok());

    auto meta2 = make_type_meta<Vec3>("Vec3");
    auto st2 = reg.register_type(std::move(meta2));
    ASSERT_TRUE(!st2.ok());
    ASSERT_EQ(st2.code(), StatusCode::AlreadyExists);
    return true;
}

// --- 诊断性查找 ---

TEST(type_meta_find_or_error_success) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    reg.register_type(make_type_meta<Vec3>("Vec3"));

    auto r1 = reg.find_by_id_or_error(type_id_of<Vec3>());
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(r1.value()->name, std::string("Vec3"));

    auto r2 = reg.find_by_name_or_error("Vec3");
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(r2.value()->name, std::string("Vec3"));
    return true;
}

TEST(type_meta_find_or_error_not_found) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    auto r1 = reg.find_by_id_or_error(TypeId{12345});
    ASSERT_TRUE(!r1.ok());
    ASSERT_EQ(r1.error().code(), StatusCode::NotFound);

    auto r2 = reg.find_by_name_or_error("DoesNotExist");
    ASSERT_TRUE(!r2.ok());
    ASSERT_EQ(r2.error().code(), StatusCode::NotFound);
    return true;
}

// --- PropertyMeta 测试 ---

TEST(property_meta_offset_correct) {
    auto prop_x = make_property<Vec3>("x", &Vec3::x);
    auto prop_y = make_property<Vec3>("y", &Vec3::y);
    auto prop_z = make_property<Vec3>("z", &Vec3::z);

    ASSERT_EQ(prop_x.offset, static_cast<u32>(offsetof(Vec3, x)));
    ASSERT_EQ(prop_y.offset, static_cast<u32>(offsetof(Vec3, y)));
    ASSERT_EQ(prop_z.offset, static_cast<u32>(offsetof(Vec3, z)));
    return true;
}

TEST(property_meta_getter_setter) {
    auto prop_x = make_property<Vec3>("x", &Vec3::x);

    Vec3 v{1.0f, 2.0f, 3.0f};
    f32 out = 0.0f;

    prop_x.getter(&v, &out);
    ASSERT_NEAR(out, 1.0f, 1e-6f);

    f32 new_val = 42.0f;
    prop_x.setter(&v, &new_val);
    ASSERT_NEAR(v.x, 42.0f, 1e-6f);
    return true;
}

TEST(property_meta_nested_struct_field) {
    auto prop_id = make_property<Particle>("id", &Particle::id);
    auto prop_mass = make_property<Particle>("mass", &Particle::mass);

    Particle p;
    p.id = 7;
    p.mass = 3.14;

    i32 id_out = 0;
    prop_id.getter(&p, &id_out);
    ASSERT_EQ(id_out, 7);

    f64 mass_out = 0.0;
    prop_mass.getter(&p, &mass_out);
    ASSERT_NEAR(mass_out, 3.14, 1e-9);

    i32 new_id = 99;
    prop_id.setter(&p, &new_id);
    ASSERT_EQ(p.id, 99);
    return true;
}

TEST(type_meta_find_property_by_name) {
    auto meta = make_type_meta<Vec3>("Vec3");
    HOLA_REGISTER_PROPERTY(Vec3, meta, x);
    HOLA_REGISTER_PROPERTY(Vec3, meta, y);
    HOLA_REGISTER_PROPERTY(Vec3, meta, z);

    auto* px = meta.find_property("x");
    ASSERT_TRUE(px != nullptr);
    ASSERT_EQ(px->name, std::string("x"));

    auto* py = meta.find_property("y");
    ASSERT_TRUE(py != nullptr);

    ASSERT_TRUE(meta.find_property("w") == nullptr);
    return true;
}

TEST(property_meta_serializable_flag) {
    auto prop_ser = make_property<Vec3>("x", &Vec3::x, true);
    auto prop_noser = make_property<Vec3>("y", &Vec3::y, false);

    ASSERT_TRUE(prop_ser.serializable);
    ASSERT_TRUE(!prop_noser.serializable);
    return true;
}

// --- construct / destruct ---

TEST(type_meta_construct_destruct) {
    auto meta = make_type_meta<Vec3>("Vec3");
    ASSERT_TRUE(meta.construct != nullptr);
    ASSERT_TRUE(meta.destruct != nullptr);

    alignas(Vec3) unsigned char buf[sizeof(Vec3)];
    std::memset(buf, 0xFF, sizeof(buf));

    meta.construct(buf);
    auto* v = reinterpret_cast<Vec3*>(buf);
    ASSERT_NEAR(v->x, 0.0f, 1e-6f);
    ASSERT_NEAR(v->y, 0.0f, 1e-6f);
    ASSERT_NEAR(v->z, 0.0f, 1e-6f);

    meta.destruct(buf);
    return true;
}

TEST(type_meta_no_default_ctor) {
    auto meta = make_type_meta<NoDefaultCtor>("NoDefaultCtor");
    // 不可默认构造的类型，construct 应为 nullptr
    ASSERT_TRUE(meta.construct == nullptr);
    // 但可析构
    ASSERT_TRUE(meta.destruct != nullptr);
    return true;
}

// --- enumerate ---

TEST(type_registry_enumerate) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    reg.register_type(make_type_meta<Vec3>("Vec3"));
    reg.register_type(make_type_meta<Particle>("Particle"));
    reg.register_type(make_type_meta<EmptyStruct>("EmptyStruct"));

    ASSERT_EQ(reg.size(), static_cast<size_t>(3));

    auto all = reg.enumerate();
    ASSERT_EQ(all.size(), static_cast<size_t>(3));

    bool found_vec3 = false, found_particle = false, found_empty = false;
    for (auto* m : all) {
        if (m->name == "Vec3") found_vec3 = true;
        if (m->name == "Particle") found_particle = true;
        if (m->name == "EmptyStruct") found_empty = true;
    }
    ASSERT_TRUE(found_vec3);
    ASSERT_TRUE(found_particle);
    ASSERT_TRUE(found_empty);
    return true;
}

// --- version ---

TEST(type_meta_version) {
    auto meta = make_type_meta<Vec3>("Vec3", SemanticVersion{2, 1, 0});
    ASSERT_EQ(meta.version.major, static_cast<u32>(2));
    ASSERT_EQ(meta.version.minor, static_cast<u32>(1));
    ASSERT_EQ(meta.version.patch, static_cast<u32>(0));
    return true;
}

TEST(type_meta_default_version) {
    auto meta = make_type_meta<Vec3>("Vec3");
    ASSERT_EQ(meta.version.major, static_cast<u32>(1));
    ASSERT_EQ(meta.version.minor, static_cast<u32>(0));
    ASSERT_EQ(meta.version.patch, static_cast<u32>(0));
    return true;
}

TEST(type_meta_round_trip_serialization) {
    auto meta = make_type_meta<Vec3>("Vec3", SemanticVersion{2, 1, 3});
    meta.serializable = true;
    HOLA_REGISTER_PROPERTY(Vec3, meta, x);
    HOLA_REGISTER_PROPERTY(Vec3, meta, y, false);
    HOLA_REGISTER_PROPERTY(Vec3, meta, z);

    JsonWriter writer;
    auto serialize_status = meta.serialize(writer);
    ASSERT_TRUE(serialize_status.ok());

    const auto json = writer.to_string();
    JsonReader reader(json);
    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(parsed.ok());

    const auto& round_trip = parsed.value();
    ASSERT_EQ(round_trip.name, meta.name);
    ASSERT_EQ(round_trip.id, meta.id);
    ASSERT_EQ(round_trip.size, meta.size);
    ASSERT_EQ(round_trip.alignment, meta.alignment);
    ASSERT_EQ(round_trip.version, meta.version);
    ASSERT_TRUE(round_trip.serializable);
    ASSERT_EQ(round_trip.properties.size(), static_cast<size_t>(3));
    ASSERT_TRUE(round_trip.construct == nullptr);
    ASSERT_TRUE(round_trip.destruct == nullptr);

    const auto* prop_x = round_trip.find_property("x");
    ASSERT_TRUE(prop_x != nullptr);
    ASSERT_EQ(prop_x->type_id, type_id_of<f32>());
    ASSERT_EQ(prop_x->offset, static_cast<u32>(offsetof(Vec3, x)));
    ASSERT_EQ(prop_x->size, static_cast<u32>(sizeof(f32)));
    ASSERT_TRUE(prop_x->serializable);

    const auto* prop_y = round_trip.find_property("y");
    ASSERT_TRUE(prop_y != nullptr);
    ASSERT_TRUE(!prop_y->serializable);
    return true;
}

TEST(type_meta_deserialize_rejects_missing_fields) {
    JsonReader reader(R"({"name":"Vec3","id":"0123456789abcdef","size":12,"alignment":4,"serializable":true,"properties":[]})");
    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(parsed.error().message().find("version") != std::string::npos);
    return true;
}

TEST(type_meta_deserialize_rejects_invalid_type_id) {
    JsonReader reader(R"({"name":"Vec3","id":"not_hex","size":12,"alignment":4,"version":"1.0.0","serializable":true,"properties":[]})");
    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(parsed.error().message().find("type id") != std::string::npos);
    return true;
}

TEST(type_meta_deserialize_rejects_invalid_version) {
    JsonReader reader(R"({"name":"Vec3","id":"0123456789abcdef","size":12,"alignment":4,"version":"1.0","serializable":true,"properties":[]})");
    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(parsed.error().message().find("semantic version") != std::string::npos);
    return true;
}

TEST(type_meta_deserialize_rejects_zero_contract_values) {
    JsonReader reader(R"({"name":"Vec3","id":"0000000000000000","size":0,"alignment":0,"version":"1.0.0","serializable":true,"properties":[]})");
    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(parsed.error().message().find("non-zero") != std::string::npos);
    return true;
}

TEST(type_meta_deserialize_rejects_zero_property_contract_values) {
    JsonReader reader(R"({
        "name":"Vec3",
        "id":"0123456789abcdef",
        "size":12,
        "alignment":4,
        "version":"1.0.0",
        "serializable":true,
        "properties":[
            {
                "name":"x",
                "type_id":"0000000000000000",
                "offset":0,
                "size":0,
                "serializable":true
            }
        ]
    })");
    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(!parsed.ok());
    ASSERT_EQ(parsed.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(parsed.error().message().find("property metadata") != std::string::npos);
    return true;
}

TEST(type_meta_deserialize_skips_unknown_fields) {
    JsonReader reader(R"({
        "name":"Vec3",
        "id":"0123456789abcdef",
        "size":12,
        "alignment":4,
        "version":"1.0.0",
        "serializable":true,
        "unknown":{"nested":[1,2,3]},
        "properties":[
            {
                "name":"x",
                "type_id":"000000000000002a",
                "offset":0,
                "size":4,
                "serializable":true,
                "extra":["ignored"]
            }
        ]
    })");

    auto parsed = TypeMeta::deserialize(reader);
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().properties.size(), static_cast<size_t>(1));
    ASSERT_EQ(parsed.value().properties.front().name, std::string("x"));
    ASSERT_EQ(parsed.value().properties.front().type_id, TypeId{0x2a});
    return true;
}

// --- 线程安全 ---

TEST(type_registry_thread_safety_concurrent_read) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    reg.register_type(make_type_meta<Vec3>("Vec3"));

    constexpr int kReaders = 4;
    constexpr int kReadsPerThread = 1000;
    std::vector<std::thread> threads;
    std::atomic<int> read_success{0};

    for (int i = 0; i < kReaders; ++i) {
        threads.emplace_back([&] {
            for (int j = 0; j < kReadsPerThread; ++j) {
                auto* m = reg.find_by_name("Vec3");
                if (m && m->name == "Vec3") read_success.fetch_add(1);
            }
        });
    }

    for (auto& t : threads) t.join();

    ASSERT_EQ(read_success.load(), kReaders * kReadsPerThread);
    return true;
}

TEST(type_registry_thread_safety_concurrent_read_write) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    // 预注册一个类型
    reg.register_type(make_type_meta<Vec3>("Vec3"));

    constexpr int kReaders = 3;
    constexpr int kReadsPerThread = 500;
    std::vector<std::thread> threads;
    std::atomic<int> read_success{0};
    std::atomic<bool> writer_done{false};

    // 读线程：持续查找 Vec3
    for (int i = 0; i < kReaders; ++i) {
        threads.emplace_back([&] {
            for (int j = 0; j < kReadsPerThread; ++j) {
                auto* m = reg.find_by_name("Vec3");
                if (m && m->name == "Vec3") read_success.fetch_add(1);
            }
        });
    }

    // 写线程：注册其他类型
    threads.emplace_back([&] {
        reg.register_type(make_type_meta<Particle>("Particle"));
        reg.register_type(make_type_meta<EmptyStruct>("EmptyStruct"));
        writer_done.store(true);
    });

    for (auto& t : threads) t.join();

    // 所有读都应成功（Vec3 始终存在）
    ASSERT_EQ(read_success.load(), kReaders * kReadsPerThread);
    // 写线程完成后应有3个类型
    ASSERT_EQ(reg.size(), static_cast<size_t>(3));
    return true;
}

// --- 异常输入测试 ---

TEST(type_meta_empty_name_register) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    // 空名称注册应该成功（不做名称验证，由调用方负责）
    auto meta = make_type_meta<Vec3>("");
    auto st = reg.register_type(std::move(meta));
    ASSERT_TRUE(st.ok());

    auto* found = reg.find_by_name("");
    ASSERT_TRUE(found != nullptr);
    return true;
}

TEST(type_meta_find_empty_name) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    // 查找空名称，未注册时返回 nullptr
    ASSERT_TRUE(reg.find_by_name("") == nullptr);
    return true;
}

// --- clear ---

TEST(type_registry_clear) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    reg.register_type(make_type_meta<Vec3>("Vec3"));
    reg.register_type(make_type_meta<Particle>("Particle"));
    ASSERT_EQ(reg.size(), static_cast<size_t>(2));

    reg.clear();
    ASSERT_EQ(reg.size(), static_cast<size_t>(0));
    ASSERT_TRUE(reg.find_by_name("Vec3") == nullptr);
    ASSERT_TRUE(reg.find_by_id(type_id_of<Particle>()) == nullptr);
    return true;
}

// --- 大批量注册压力测试 ---

TEST(type_registry_bulk_register) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    // 注册100个不同"类型"（用不同名称模拟）
    constexpr int kCount = 100;
    for (int i = 0; i < kCount; ++i) {
        TypeMeta meta;
        meta.name = "BulkType_" + std::to_string(i);
        meta.id = TypeId{fnv1a_hash(meta.name.c_str())};
        meta.size = 4;
        meta.alignment = 4;
        auto st = reg.register_type(std::move(meta));
        ASSERT_TRUE(st.ok());
    }

    ASSERT_EQ(reg.size(), static_cast<size_t>(kCount));

    // 验证全部可查找
    for (int i = 0; i < kCount; ++i) {
        std::string name = "BulkType_" + std::to_string(i);
        auto* found = reg.find_by_name(name);
        ASSERT_TRUE(found != nullptr);
        ASSERT_EQ(found->name, name);
    }
    return true;
}

TEST(type_registry_round_trip_serialization) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    auto vec_meta = make_type_meta<Vec3>("Vec3", SemanticVersion{2, 0, 1});
    HOLA_REGISTER_PROPERTY(Vec3, vec_meta, x);
    HOLA_REGISTER_PROPERTY(Vec3, vec_meta, y, false);
    reg.register_type(std::move(vec_meta));

    auto particle_meta = make_type_meta<Particle>("Particle", SemanticVersion{3, 1, 4});
    HOLA_REGISTER_PROPERTY(Particle, particle_meta, id);
    HOLA_REGISTER_PROPERTY(Particle, particle_meta, mass);
    reg.register_type(std::move(particle_meta));

    JsonWriter writer;
    auto serialize_status = reg.serialize(writer);
    ASSERT_TRUE(serialize_status.ok());

    reg.clear();
    ASSERT_EQ(reg.size(), static_cast<size_t>(0));

    const std::string json = writer.to_string();
    JsonReader reader(json);
    auto loaded = reg.deserialize(reader);
    ASSERT_TRUE(loaded.ok());
    ASSERT_EQ(loaded.value(), static_cast<size_t>(2));
    ASSERT_EQ(reg.size(), static_cast<size_t>(2));

    auto* found_vec3 = reg.find_by_name("Vec3");
    ASSERT_TRUE(found_vec3 != nullptr);
    ASSERT_EQ(found_vec3->version, SemanticVersion(2, 0, 1));
    ASSERT_EQ(found_vec3->properties.size(), static_cast<size_t>(2));
    ASSERT_TRUE(found_vec3->construct == nullptr);
    ASSERT_TRUE(found_vec3->destruct == nullptr);

    auto* found_particle = reg.find_by_name("Particle");
    ASSERT_TRUE(found_particle != nullptr);
    ASSERT_EQ(found_particle->version, SemanticVersion(3, 1, 4));
    ASSERT_EQ(found_particle->properties.size(), static_cast<size_t>(2));
    return true;
}

TEST(type_registry_deserialize_rejects_bad_schema_version) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    JsonReader reader(R"({"schema_version":99,"types":[]})");
    auto loaded = reg.deserialize(reader);
    ASSERT_TRUE(!loaded.ok());
    ASSERT_EQ(loaded.error().code(), StatusCode::Unsupported);
    ASSERT_TRUE(loaded.error().message().find("schema version") != std::string::npos);
    return true;
}

TEST(type_registry_deserialize_rejects_missing_types) {
    auto& reg = TypeRegistry::instance();
    reg.clear();

    JsonReader reader(R"({"schema_version":1})");
    auto loaded = reg.deserialize(reader);
    ASSERT_TRUE(!loaded.ok());
    ASSERT_EQ(loaded.error().code(), StatusCode::ParseError);
    ASSERT_TRUE(loaded.error().message().find("types") != std::string::npos);
    return true;
}

TEST(type_registry_deserialize_without_clear_preserves_existing_on_duplicate) {
    auto& reg = TypeRegistry::instance();
    reg.clear();
    reg.register_type(make_type_meta<Vec3>("Vec3"));

    JsonReader reader(R"({
        "schema_version":1,
        "types":[
            {
                "name":"Vec3",
                "id":"0123456789abcdef",
                "size":12,
                "alignment":4,
                "version":"1.0.0",
                "serializable":true,
                "properties":[]
            }
        ]
    })");
    auto loaded = reg.deserialize(reader, false);
    ASSERT_TRUE(!loaded.ok());
    ASSERT_EQ(loaded.error().code(), StatusCode::AlreadyExists);
    ASSERT_EQ(reg.size(), static_cast<size_t>(1));
    auto* found = reg.find_by_name("Vec3");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->id, type_id_of<Vec3>());
    return true;
}
