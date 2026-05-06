#include "test_framework.h"

#include "hola/core/service_registry.h"

using namespace hola;

TEST(service_registry_register_and_resolve_highest_version) {
    ServiceRegistry registry;

    ServiceRegistration v1;
    v1.name = "render.compositor";
    v1.version = SemanticVersion{1, 0, 0};
    v1.contract = "hola.render";
    v1.endpoint = "ipc://render/v1";
    v1.capabilities = {"composite", "frame"};
    ASSERT_TRUE(registry.register_service(v1).ok());

    ServiceRegistration v2 = v1;
    v2.version = SemanticVersion{1, 2, 0};
    v2.endpoint = "ipc://render/v2";
    ASSERT_TRUE(registry.register_service(v2).ok());

    const auto resolved = registry.resolve("render.compositor");
    ASSERT_TRUE(resolved.has_value());
    ASSERT_EQ(resolved->version, (SemanticVersion{1, 2, 0}));
    ASSERT_EQ(resolved->endpoint, std::string("ipc://render/v2"));

    const auto exact = registry.find_exact("render.compositor", SemanticVersion{1, 0, 0});
    ASSERT_TRUE(exact.has_value());
    ASSERT_EQ(exact->endpoint, std::string("ipc://render/v1"));
    return true;
}

TEST(service_registry_rejects_invalid_and_duplicate_registration) {
    ServiceRegistry registry;

    ServiceRegistration invalid;
    invalid.name = "invalid";
    invalid.version = SemanticVersion{0, 0, 0};
    invalid.contract = "hola.invalid";
    invalid.endpoint = "ipc://invalid";
    ASSERT_TRUE(!registry.register_service(invalid).ok());
    ASSERT_EQ(registry.register_service(invalid).error().code(), StatusCode::InvalidArgument);

    ServiceRegistration valid;
    valid.name = "timeline.edit";
    valid.version = SemanticVersion{0, 1, 0};
    valid.contract = "hola.timeline";
    valid.endpoint = "ipc://timeline/edit";
    valid.capabilities = {"edit", "ripple"};
    ASSERT_TRUE(registry.register_service(valid).ok());

    const auto duplicate = registry.register_service(valid);
    ASSERT_TRUE(!duplicate.ok());
    ASSERT_EQ(duplicate.error().code(), StatusCode::AlreadyExists);

    ServiceRegistration bad_capability = valid;
    bad_capability.version = SemanticVersion{0, 2, 0};
    bad_capability.capabilities = {"edit", "edit"};
    const auto duplicate_caps = registry.register_service(bad_capability);
    ASSERT_TRUE(!duplicate_caps.ok());
    ASSERT_EQ(duplicate_caps.error().code(), StatusCode::InvalidArgument);
    return true;
}

TEST(service_registry_resolve_honors_minimum_version_and_availability) {
    ServiceRegistry registry;

    ServiceRegistration stable;
    stable.name = "decode.h264";
    stable.version = SemanticVersion{1, 0, 0};
    stable.contract = "hola.codec";
    stable.endpoint = "ipc://codec/h264/v1";
    stable.capabilities = {"decode", "h264"};
    ASSERT_TRUE(registry.register_service(stable).ok());

    ServiceRegistration newer = stable;
    newer.version = SemanticVersion{1, 3, 0};
    newer.endpoint = "ipc://codec/h264/v2";
    ASSERT_TRUE(registry.register_service(newer).ok());

    ASSERT_TRUE(registry.set_availability("decode.h264", SemanticVersion{1, 3, 0}, false).ok());

    const auto resolved = registry.resolve("decode.h264", SemanticVersion{1, 1, 0});
    ASSERT_TRUE(!resolved.has_value());

    const auto fallback = registry.resolve("decode.h264", SemanticVersion{1, 0, 0});
    ASSERT_TRUE(fallback.has_value());
    ASSERT_EQ(fallback->version, (SemanticVersion{1, 0, 0}));

    ASSERT_TRUE(registry.set_availability("decode.h264", SemanticVersion{1, 3, 0}, true).ok());
    const auto restored = registry.resolve("decode.h264", SemanticVersion{1, 1, 0});
    ASSERT_TRUE(restored.has_value());
    ASSERT_EQ(restored->version, (SemanticVersion{1, 3, 0}));
    return true;
}

TEST(service_registry_find_by_contract_and_capability_returns_stable_order) {
    ServiceRegistry registry;

    ServiceRegistration audio;
    audio.name = "audio.mix";
    audio.version = SemanticVersion{1, 4, 0};
    audio.contract = "hola.audio";
    audio.endpoint = "ipc://audio/mix";
    audio.capabilities = {"mix", "realtime"};
    ASSERT_TRUE(registry.register_service(audio).ok());

    ServiceRegistration color;
    color.name = "color.grade";
    color.version = SemanticVersion{2, 0, 0};
    color.contract = "hola.color";
    color.endpoint = "ipc://color/grade";
    color.capabilities = {"realtime", "tone-map"};
    ASSERT_TRUE(registry.register_service(color).ok());

    ServiceRegistration audio_old = audio;
    audio_old.version = SemanticVersion{1, 1, 0};
    audio_old.endpoint = "ipc://audio/mix/legacy";
    ASSERT_TRUE(registry.register_service(audio_old).ok());

    const auto audio_contract = registry.find_by_contract("hola.audio");
    ASSERT_EQ(audio_contract.size(), static_cast<size_t>(2));
    ASSERT_EQ(audio_contract[0].version, (SemanticVersion{1, 4, 0}));
    ASSERT_EQ(audio_contract[1].version, (SemanticVersion{1, 1, 0}));

    const auto realtime = registry.find_by_capability("realtime");
    ASSERT_EQ(realtime.size(), static_cast<size_t>(3));
    ASSERT_EQ(realtime[0].name, std::string("audio.mix"));
    ASSERT_EQ(realtime[0].version, (SemanticVersion{1, 4, 0}));
    ASSERT_EQ(realtime[1].name, std::string("audio.mix"));
    ASSERT_EQ(realtime[2].name, std::string("color.grade"));
    return true;
}

TEST(service_registry_unregister_and_clear) {
    ServiceRegistry registry;

    ServiceRegistration service;
    service.name = "ui.inspector";
    service.version = SemanticVersion{0, 9, 0};
    service.contract = "hola.ui";
    service.endpoint = "ipc://ui/inspector";
    service.capabilities = {"inspect"};
    ASSERT_TRUE(registry.register_service(service).ok());
    ASSERT_EQ(registry.size(), static_cast<size_t>(1));

    ASSERT_TRUE(registry.unregister_service("ui.inspector", SemanticVersion{0, 9, 0}).ok());
    ASSERT_EQ(registry.size(), static_cast<size_t>(0));

    const auto missing = registry.unregister_service("ui.inspector", SemanticVersion{0, 9, 0});
    ASSERT_TRUE(!missing.ok());
    ASSERT_EQ(missing.error().code(), StatusCode::NotFound);

    ASSERT_TRUE(registry.register_service(service).ok());
    registry.clear();
    ASSERT_EQ(registry.size(), static_cast<size_t>(0));
    ASSERT_TRUE(registry.enumerate().empty());
    return true;
}

TEST(service_registry_snapshot_roundtrip) {
    ServiceRegistry registry;

    ServiceRegistration render;
    render.name = "render.compositor";
    render.version = SemanticVersion{2, 1, 0};
    render.contract = "hola.render";
    render.endpoint = "ipc://render/compositor";
    render.capabilities = {"compose", "frame"};
    ASSERT_TRUE(registry.register_service(render).ok());

    ServiceRegistration offline;
    offline.name = "render.offline";
    offline.version = SemanticVersion{1, 0, 0};
    offline.contract = "hola.render";
    offline.endpoint = "ipc://render/offline";
    offline.capabilities = {"batch"};
    offline.available = false;
    ASSERT_TRUE(registry.register_service(offline).ok());

    const auto snapshot = registry.save_snapshot();
    ASSERT_TRUE(snapshot.ok());
    ASSERT_TRUE(snapshot.value().find("\"schema_version\":1") != std::string::npos);
    ASSERT_TRUE(snapshot.value().find("\"version\":\"2.1.0\"") != std::string::npos);

    ServiceRegistry restored;
    ASSERT_TRUE(restored.load_snapshot(snapshot.value()).ok());
    ASSERT_EQ(restored.size(), static_cast<size_t>(2));

    const auto resolved = restored.resolve("render.compositor");
    ASSERT_TRUE(resolved.has_value());
    ASSERT_EQ(resolved->version, (SemanticVersion{2, 1, 0}));

    ASSERT_TRUE(!restored.resolve("render.offline").has_value());
    const auto exact = restored.find_exact("render.offline", SemanticVersion{1, 0, 0});
    ASSERT_TRUE(exact.has_value());
    ASSERT_TRUE(!exact->available);
    return true;
}

TEST(service_registry_snapshot_rejects_bad_inputs_and_preserves_state) {
    ServiceRegistry registry;

    ServiceRegistration existing;
    existing.name = "timeline.edit";
    existing.version = SemanticVersion{1, 0, 0};
    existing.contract = "hola.timeline";
    existing.endpoint = "ipc://timeline/edit";
    existing.capabilities = {"edit"};
    ASSERT_TRUE(registry.register_service(existing).ok());

    const auto future_schema = registry.load_snapshot(R"({
        "schema_version": 99,
        "registrations": []
    })");
    ASSERT_TRUE(!future_schema.ok());
    ASSERT_EQ(future_schema.error().code(), StatusCode::ParseError);
    ASSERT_EQ(registry.size(), static_cast<size_t>(1));

    const auto duplicate = registry.load_snapshot(R"({
        "schema_version": 1,
        "registrations": [
            {
                "name": "timeline.edit",
                "version": "1.0.0",
                "contract": "hola.timeline",
                "endpoint": "ipc://timeline/edit",
                "available": true,
                "capabilities": ["edit"]
            },
            {
                "name": "timeline.edit",
                "version": "1.0.0",
                "contract": "hola.timeline",
                "endpoint": "ipc://timeline/edit/duplicate",
                "available": true,
                "capabilities": ["edit"]
            }
        ]
    })");
    ASSERT_TRUE(!duplicate.ok());
    ASSERT_EQ(duplicate.error().code(), StatusCode::ParseError);
    ASSERT_EQ(registry.size(), static_cast<size_t>(1));

    const auto invalid_version = registry.load_snapshot(R"({
        "schema_version": 1,
        "registrations": [
            {
                "name": "timeline.edit",
                "version": "01.0.0",
                "contract": "hola.timeline",
                "endpoint": "ipc://timeline/edit",
                "available": true,
                "capabilities": ["edit"]
            }
        ]
    })");
    ASSERT_TRUE(!invalid_version.ok());
    ASSERT_EQ(invalid_version.error().code(), StatusCode::ParseError);
    ASSERT_EQ(registry.size(), static_cast<size_t>(1));
    ASSERT_TRUE(registry.resolve("timeline.edit").has_value());
    return true;
}
