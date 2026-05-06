#pragma once

#include "hola/animation/production_runtime.h"
#include "hola/animation/object_model.h"
#include "hola/expr/runtime_report.h"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::animation {

struct AnimationObjectContract {
    StableId object_id;
    std::string name;
    std::string type_id;
    std::optional<LifecycleRoute> lifecycle;
    std::optional<BridgeTimeContext> time_context;
    std::optional<std::unordered_map<std::string, std::string>> metadata;
    bool bind_to_document_defaults = true;
    bool overwrite_existing_lifecycle = false;
};

struct BridgeManifestEntry {
    StableId object_id;
    std::string object_name;
    BridgeDescriptor bridge;
    Status status;
    bool lifecycle_bound = false;
    bool resolved = false;
};

struct BridgeManifest {
    std::vector<BridgeManifestEntry> entries;
    u32 total_entries = 0;
    u32 resolved_entries = 0;
    u32 unresolved_entries = 0;
    bool fully_resolved = false;
};

struct TimeBridgeApplicationEntry {
    TimePropertyBridgeEntry property;
    std::optional<BridgeDescriptor> bridge;
    Status bridge_status;
    Status status;
    bool ready = false;
};

struct TimeBridgeApplicationManifest {
    std::vector<TimeBridgeApplicationEntry> entries;
    u32 total_entries = 0;
    u32 ready_entries = 0;
    u32 blocked_entries = 0;
    bool fully_resolved = false;
};

struct MotionGraphicsGovernanceEntry {
    StableId root_object_id;
    std::string template_name;
    std::string category;
    f64 duration = 0.0;
    u32 object_count = 0;
    u32 parameter_count = 0;
    u32 parameter_channel_count = 0;
    u32 parameter_schema_channel_count = 0;
    u32 parameter_component_channel_count = 0;
};

struct MotionGraphicsGovernanceManifest {
    std::vector<MotionGraphicsGovernanceEntry> instances;
    u32 total_instances = 0;
    u32 total_objects = 0;
    u32 total_parameters = 0;
    u32 total_parameter_channels = 0;
    u32 total_parameter_schema_channels = 0;
    u32 total_parameter_component_channels = 0;
};

struct GovernanceReport {
    ValidationReport validation;
    expr::RuntimeHealthReport runtime_health;
    BridgeManifest bridge_manifest;
    MotionGraphicsGovernanceManifest motion_graphics_manifest;
    TimePropertyManifest time_property_manifest;
    TimeBridgeApplicationManifest time_bridge_application_manifest;
    u32 object_count = 0;
    u32 channel_count = 0;
    u32 version_count = 0;
    u32 recovery_point_count = 0;
    u32 last_recovered_binding_count = 0;
    u32 lifecycle_bound_objects = 0;
    u32 pending_background_tasks = 0;
    u32 completed_background_tasks = 0;
    u32 failed_background_tasks = 0;
    u32 cancelled_background_tasks = 0;
    bool non_destructive_ready = false;
    bool batch_ready = false;
    bool delivery_ready = false;
    bool has_blockers = false;
    Status status;
};

class AnimationDocument {
public:
    explicit AnimationDocument(std::string name = "Animation Document");

    static SemanticVersion document_schema_version();

    StableId document_id() const { return document_id_; }
    const std::string& name() const { return name_; }
    void set_name(std::string name) { name_ = std::move(name); }
    const SemanticVersion& schema_version() const { return schema_version_; }

    const LifecycleRoute& default_lifecycle_route() const { return default_lifecycle_route_; }
    void set_default_lifecycle_route(LifecycleRoute route);

    const GovernanceRules& governance_rules() const { return object_model_.governance_rules(); }
    void set_governance_rules(GovernanceRules rules) { object_model_.set_governance_rules(std::move(rules)); }

    ObjectModel& object_model() { return object_model_; }
    const ObjectModel& object_model() const { return object_model_; }
    BackgroundQueue& background_queue() { return background_queue_; }
    const BackgroundQueue& background_queue() const { return background_queue_; }

    Result<AnimationObject*> create_object(std::string name,
                                           std::string type_id,
                                           StableId object_id = {});
    Result<AnimationObject*> upsert_object_contract(AnimationObjectContract contract);
    Result<void> bind_object_to_document(const StableId& object_id, bool overwrite_existing = false);
    Result<void> bind_all_objects_to_document(bool overwrite_existing = false);

    Result<void> attach_bridge(const StableId& object_id, BridgeDescriptor bridge);
    Result<void> attach_bridge_ref(const StableId& object_id,
                                   node::ObjectRef target,
                                   BridgeDescriptor::Kind kind = BridgeDescriptor::Kind::Generic,
                                   std::string display_name = {});
    Result<void> attach_timeline_bridge(const StableId& object_id, const ::hola::TimelineNode& timeline);
    Result<void> attach_track_bridge(const StableId& object_id, const ::hola::TrackNode& track);
    Result<void> attach_clip_bridge(const StableId& object_id, const ::hola::ClipNode& clip);
    Result<void> attach_effect_node_bridge(const StableId& object_id,
                                           const ::hola::EffectNode& effect);
    Result<void> attach_effect_processor_bridge(const StableId& object_id,
                                                const ::hola::EffectProcessor& processor);
    Result<void> set_time_model(const expr::ParameterAddress& address, ChannelTimeModel model);
    Result<void> set_nested_time_map(const expr::ParameterAddress& address,
                                     const node::NestedTimeMap& map);
    Result<ChannelTimeModel> time_model_of(const expr::ParameterAddress& address) const;
    Result<TimePropertyBridgeEntry> describe_time_property(
        const expr::ParameterAddress& address,
        const Rational& container_duration = {},
        const Rational& source_duration = {}) const;

    BridgeManifest bridge_manifest() const;
    MotionGraphicsGovernanceManifest motion_graphics_manifest() const;
    TimePropertyManifest time_property_manifest(const Rational& container_duration = {},
                                                const Rational& source_duration = {}) const;
    TimeBridgeApplicationManifest time_bridge_application_manifest(
        const Rational& container_duration = {},
        const Rational& source_duration = {}) const;
    GovernanceReport governance_report() const;

    ValidationReport validate() const { return object_model_.validate(); }
    const std::vector<Diagnostic>& diagnostics() const { return object_model_.diagnostics(); }
    const std::vector<AuditEntry>& audit_log() const { return object_model_.audit_log(); }
    const std::vector<VersionSnapshot>& versions() const { return object_model_.versions(); }
    const std::vector<RecoveryPoint>& recovery_points() const { return object_model_.recovery_points(); }
    u64 revision() const { return object_model_.revision(); }
    Result<StableId> create_version_snapshot(std::string label,
                                             std::string actor = {},
                                             std::string summary = {});
    Result<void> restore_version_snapshot(const StableId& version_id);
    Result<StableId> create_recovery_point(std::string reason,
                                           std::string actor = {},
                                           std::string summary = {},
                                           bool auto_generated = false);
    Result<void> restore_recovery_point(const StableId& recovery_id);

    Result<BatchReport> execute_batch(const BatchRequest& request,
                                      ThreadPool* pool = nullptr);
    StableId enqueue_batch(std::string name, BatchRequest request);
    Result<void> process_next_batch(ThreadPool* pool = nullptr,
                                    CancelTokenPtr cancel = nullptr);
    Result<void> process_all_batches(ThreadPool* pool = nullptr,
                                     CancelTokenPtr cancel = nullptr);

    Result<std::string> to_json() const;
    Result<void> from_json(std::string_view json);
    Result<void> save_to_json(std::string_view path) const;
    Result<void> load_from_json(std::string_view path);

    Signal<const expr::ParameterAddress&, const expr::ParamValue&> on_value_changed;
    Signal<const Diagnostic&> on_diagnostic;
    Signal<const AuditEntry&> on_audit;
    Signal<const VersionSnapshot&> on_version_created;
    Signal<const RecoveryPoint&> on_recovery_point_created;
    Signal<const BatchReport&> on_batch_executed;
    Signal<const BackgroundTask&> on_task_updated;

private:
    void forward_signals();

    StableId document_id_ = StableId::generate();
    std::string name_;
    SemanticVersion schema_version_{1, 2, 0};
    LifecycleRoute default_lifecycle_route_;
    ObjectModel object_model_;
    BackgroundQueue background_queue_;
};

} // namespace hola::animation
