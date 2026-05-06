#pragma once

#include "hola/animation/curve_editor.h"
#include "hola/core/cancel_token.h"
#include "hola/core/rational.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/task_graph.h"
#include "hola/core/thread_pool.h"
#include "hola/node/object_model.h"
#include "hola/expr/runtime.h"

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola {

class TimelineNode;
class TrackNode;
class ClipNode;
class EffectNode;
class EffectProcessor;

} // namespace hola

namespace hola::animation {

struct BridgeTimeContext {
    Rational container_duration;
    Rational source_duration;

    bool is_bound() const {
        return container_duration > Rational() || source_duration > Rational();
    }

    Result<void> validate() const;
};

struct BridgeDescriptor {
    enum class Kind : u8 {
        Generic = 0,
        Project,
        TimelineNode,
        TimelineTrack,
        TimelineClip,
        EffectNode,
        EffectProcessor,
        HistoryRecord,
        DeliveryPackage,
    };

    Kind kind = Kind::Generic;
    StableId object_id;
    std::string core_route;
    std::string type_id;
    std::string display_name;
    std::string external_key;
    node::ObjectRef target;
    BridgeTimeContext time_context;
    std::unordered_map<std::string, std::string> metadata;

    node::ObjectRef target_ref() const;
    bool has_time_context() const { return time_context.is_bound(); }
    bool is_valid() const;
    Result<void> validate() const;
};

using LifecycleRoute = node::ObjectLifecycleRoute;

struct GovernanceRules {
    SemanticVersion schema_version{1, 2, 0};
    bool require_project_binding = false;
    bool require_valid_lifecycle_routes = true;
    bool require_valid_bridges = true;
    bool auto_checkpoint_destructive_edits = true;
    bool auto_checkpoint_restore = true;
    bool validate_before_batch = true;
};

struct AuditEntry {
    u64 revision = 0;
    StableId object_id;
    std::string property;
    std::string action;
    std::string actor;
    std::string before_value;
    std::string after_value;
    std::string detail;
    i64 timestamp_ms = 0;
};

struct Diagnostic {
    expr::DiagnosticSeverity severity = expr::DiagnosticSeverity::Info;
    Status status;
    expr::ParameterAddress address;
    std::string stage;
    std::string message;
    bool recoverable = false;
    bool recovered = false;
    u64 revision = 0;
    i64 timestamp_ms = 0;
};

struct ValidationIssue {
    expr::DiagnosticSeverity severity = expr::DiagnosticSeverity::Info;
    Status status;
    StableId object_id;
    expr::ParameterAddress address;
    std::string stage;
    std::string message;
};

struct ValidationReport {
    std::vector<ValidationIssue> issues;

    bool has_errors() const;
    u32 error_count() const;
    u32 warning_count() const;
};

enum class SourceKind : u8 {
    Static = 0,
    Curve,
    Expression,
};

enum class TimeWrapMode : u8 {
    Clamp = 0,
    Loop,
    PingPong,
};

struct ChannelTimeModel {
    bool enabled = false;
    f64 offset = 0.0;
    f64 scale = 1.0;
    f64 range_start = 0.0;
    f64 range_end = 0.0;
    TimeWrapMode wrap = TimeWrapMode::Clamp;

    bool has_range() const { return range_end > range_start; }
    Result<void> validate() const;
};

Result<node::NestedTimeMap> to_nested_time_map(const ChannelTimeModel& model,
                                               const Rational& container_duration,
                                               const Rational& source_duration = {});
ChannelTimeModel channel_time_model_from_nested_time_map(const node::NestedTimeMap& map);
Result<ChannelTimeModel> channel_time_model_from_nested_time_map_checked(
    const node::NestedTimeMap& map);

struct TimePropertyBridgeEntry {
    StableId object_id;
    StableId channel_id;
    std::string object_name;
    expr::ParameterAddress address;
    std::string alias;
    SourceKind source_kind = SourceKind::Static;
    expr::ParamType value_type = expr::ParamType::None;
    bool recoverable = true;
    u64 object_revision = 0;
    u64 channel_revision = 0;
    bool lifecycle_bound = false;
    bool bridge_time_context_bound = false;
    BridgeDescriptor::Kind bridge_kind = BridgeDescriptor::Kind::Generic;
    std::string bridge_display_name;
    Rational resolved_container_duration;
    Rational resolved_source_duration;
    ChannelTimeModel time_model;
    std::optional<node::NestedTimeMap> nested_time_map;
    Status status;
    bool timed = false;
    bool bridgeable = false;
};

struct TimePropertyManifest {
    std::vector<TimePropertyBridgeEntry> channels;
    u32 total_channels = 0;
    u32 timed_channels = 0;
    u32 bridgeable_channels = 0;
    u32 blocked_channels = 0;
    bool fully_bridgeable = true;

    bool has_timed_channels() const { return timed_channels != 0; }
    bool has_blockers() const { return blocked_channels != 0; }
};

struct AnimationChannel {
    StableId channel_id = StableId::generate();
    expr::ParameterAddress address;
    std::string alias;
    expr::ParamType value_type = expr::ParamType::Double;
    expr::ParamValue base_value = f64(0.0);
    expr::ParamValue sampled_value = f64(0.0);
    expr::ParamValue evaluated_value = f64(0.0);
    expr::ParamValue fallback_value = f64(0.0);
    SourceKind source_kind = SourceKind::Static;
    AnimCurve curve;
    bool curve_enabled = false;
    ChannelTimeModel time_model;
    std::string expression_text;
    bool expression_enabled = false;
    bool enabled = true;
    bool recoverable = true;
    u64 revision = 0;
};

struct AnimationObject {
    StableId object_id;
    StableId lineage_id = StableId::generate();
    std::string name;
    std::string type_id;
    SemanticVersion schema_version{1, 2, 0};
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    u64 revision = 0;
    LifecycleRoute lifecycle;
    std::optional<BridgeTimeContext> time_context;
    std::unordered_map<std::string, AnimationChannel> channels;
    std::vector<BridgeDescriptor> bridges;
    std::unordered_map<std::string, std::string> metadata;
};

struct EvaluationOptions {
    f64 time = 0.0;
    f64 frame = 0.0;
    f64 fps = 24.0;
    f64 duration = 0.0;
    f64 speed = 1.0;
    bool recover_on_error = true;
};

struct BatchRequest {
    std::vector<expr::ParameterAddress> targets;
    EvaluationOptions options;
    bool include_all_if_empty = true;
    bool create_recovery_point = false;
    bool validate_before_execute = true;
    std::string actor;
    std::string label;
};

struct BatchReport {
    std::vector<expr::ParameterAddress> targets;
    std::unordered_map<std::string, expr::ParamValue> values;
    std::vector<Diagnostic> diagnostics;
    Status status;
    std::string label;
    u32 evaluated_count = 0;
    u32 recovered_count = 0;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;

    bool ok() const { return status.ok(); }
    bool has_blocking_errors() const;
};

struct VersionSnapshot {
    StableId version_id = StableId::generate();
    StableId parent_version_id;
    u64 source_revision = 0;
    SemanticVersion schema_version{1, 2, 0};
    std::string label;
    std::string actor;
    std::string summary;
    i64 created_at_ms = 0;
    u32 object_count = 0;
    u32 channel_count = 0;
};

struct RecoveryPoint {
    StableId recovery_id = StableId::generate();
    StableId source_version_id;
    u64 source_revision = 0;
    std::string reason;
    std::string actor;
    std::string summary;
    i64 created_at_ms = 0;
    u32 diagnostic_count = 0;
    u32 object_count = 0;
    u32 channel_count = 0;
    bool auto_generated = false;
};

enum class BackgroundTaskState : u8 {
    Pending = 0,
    Running,
    Completed,
    Failed,
    Cancelled,
};

struct BackgroundTask {
    StableId task_id = StableId::generate();
    std::string name;
    BackgroundTaskState state = BackgroundTaskState::Pending;
    BatchRequest request;
    std::optional<BatchReport> report;
    f32 progress = 0.0f;
    u32 processed_targets = 0;
    u32 total_targets = 0;
    i64 created_at_ms = 0;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    std::string last_error;
};

class ObjectModel {
public:
    ObjectModel();
    ~ObjectModel();

    ObjectModel(const ObjectModel&) = delete;
    ObjectModel& operator=(const ObjectModel&) = delete;

    static SemanticVersion schema_version();
    const GovernanceRules& governance_rules() const { return governance_rules_; }
    void set_governance_rules(GovernanceRules rules);

    AnimationObject& create_object(std::string name,
                                   std::string type_id,
                                   StableId object_id = {});
    Result<void> update_lifecycle(const StableId& object_id, LifecycleRoute route);
    Result<void> remove_object(const StableId& object_id);
    Result<void> clear_object(const StableId& object_id);
    void clear();

    bool contains(const StableId& object_id) const;
    AnimationObject* find_object(const StableId& object_id);
    const AnimationObject* find_object(const StableId& object_id) const;
    std::vector<StableId> object_ids() const;
    u32 object_count() const;
    u32 channel_count() const;

    Result<AnimationChannel*> ensure_channel(const expr::ParameterAddress& address,
                                             expr::ParamValue base_value,
                                             expr::ParamType value_type = expr::ParamType::None,
                                             std::string alias = {});
    Result<void> attach_bridge(const StableId& object_id, BridgeDescriptor bridge);
    Result<void> set_object_time_context(const StableId& object_id,
                                         BridgeTimeContext time_context);
    Result<void> clear_object_time_context(const StableId& object_id);
    Result<void> set_object_metadata(const StableId& object_id,
                                     std::unordered_map<std::string, std::string> metadata);
    Result<void> set_base_value(const expr::ParameterAddress& address, expr::ParamValue value);
    Result<void> set_static_value(const expr::ParameterAddress& address, expr::ParamValue value);
    Result<void> set_curve(const expr::ParameterAddress& address, AnimCurve curve);
    Result<void> clear_curve_layer(const expr::ParameterAddress& address);
    Result<void> set_curve_enabled(const expr::ParameterAddress& address, bool enabled);
    Result<void> set_expression(const expr::ParameterAddress& address, std::string_view expression_text);
    Result<void> clear_expression_layer(const expr::ParameterAddress& address);
    Result<void> set_expression_enabled(const expr::ParameterAddress& address, bool enabled);
    Result<void> set_channel_recoverable(const expr::ParameterAddress& address, bool recoverable);
    Result<void> set_time_model(const expr::ParameterAddress& address, ChannelTimeModel model);
    Result<void> set_nested_time_map(const expr::ParameterAddress& address,
                                     const node::NestedTimeMap& map);
    Result<ChannelTimeModel> time_model_of(const expr::ParameterAddress& address) const;
    Result<TimePropertyBridgeEntry> describe_time_property(
        const expr::ParameterAddress& address,
        const Rational& container_duration = {},
        const Rational& source_duration = {}) const;
    TimePropertyManifest time_property_manifest(const Rational& container_duration = {},
                                               const Rational& source_duration = {}) const;
    Result<bool> recoverable_of(const expr::ParameterAddress& address) const;
    Result<void> remove_channel(const expr::ParameterAddress& address);

    bool has_channel(const expr::ParameterAddress& address) const;
    Result<expr::ParamValue> value_of(const expr::ParameterAddress& address) const;
    std::vector<expr::ParameterAddress> all_addresses() const;

    Result<void> evaluate(const EvaluationOptions& options);
    Result<void> evaluate_targets(const std::vector<expr::ParameterAddress>& targets,
                                  const EvaluationOptions& options);
    Result<void> recover_all();
    Result<void> recover_with_checkpoint(std::string reason,
                                         std::string actor = {},
                                         std::string summary = {});

    Result<StableId> create_version_snapshot(std::string label,
                                             std::string actor = {},
                                             std::string summary = {});
    Result<void> restore_version_snapshot(const StableId& version_id);
    Result<StableId> create_recovery_point(std::string reason,
                                           std::string actor = {},
                                           std::string summary = {},
                                           bool auto_generated = false);
    Result<void> restore_recovery_point(const StableId& recovery_id);
    Result<node::VersionBoundary> object_version(const StableId& object_id) const;
    Result<std::vector<node::VersionBoundary>> archived_versions_of(const StableId& object_id) const;
    Result<node::ObjectRef> object_ref(const StableId& object_id) const;
    Result<node::ObjectRef> object_version_ref(const StableId& object_id,
                                               const StableId& version_id) const;
    Result<std::vector<node::ObjectRef>> bridge_targets(const StableId& object_id) const;
    std::vector<StableId> find_bridged_objects(const node::ObjectRef& target) const;
    ValidationReport validate() const;
    Result<void> recover_channel(const expr::ParameterAddress& address,
                                 bool create_checkpoint = false,
                                 std::string actor = {},
                                 std::string summary = {});
    Result<void> recover_object(const StableId& object_id,
                                bool create_checkpoint = false,
                                std::string actor = {},
                                std::string summary = {});
    Result<std::string> to_json() const;
    Result<void> from_json(std::string_view json);
    Result<void> save_to_json(std::string_view path) const;
    Result<void> load_from_json(std::string_view path);

    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }
    const std::vector<AuditEntry>& audit_log() const { return audit_log_; }
    const std::vector<VersionSnapshot>& versions() const { return versions_; }
    const std::vector<RecoveryPoint>& recovery_points() const { return recovery_points_; }
    u64 revision() const { return revision_; }
    u32 last_recovery_count() const { return last_recovery_count_; }

    expr::RuntimeStore& runtime() { return runtime_; }
    const expr::RuntimeStore& runtime() const { return runtime_; }

    void record_system_event(std::string action,
                             StableId object_id = {},
                             std::string property = {},
                             std::string before_value = {},
                             std::string after_value = {},
                             std::string actor = {},
                             std::string detail = {});

    Signal<const expr::ParameterAddress&, const expr::ParamValue&> on_value_changed;
    Signal<const Diagnostic&> on_diagnostic;
    Signal<const AuditEntry&> on_audit;
    Signal<const VersionSnapshot&> on_version_created;
    Signal<const RecoveryPoint&> on_recovery_point_created;

private:
    struct CapturedState {
        std::vector<AnimationObject> objects;
    };

    using ObjectMap = std::unordered_map<StableId, std::shared_ptr<AnimationObject>, StableIdHash>;

    std::shared_ptr<AnimationObject> get_or_create_placeholder(const expr::ParameterAddress& address);
    Result<AnimationChannel*> require_channel_mut(const expr::ParameterAddress& address);
    AnimationChannel* find_channel_mut(const expr::ParameterAddress& address);
    const AnimationChannel* find_channel(const expr::ParameterAddress& address) const;

    std::string assign_alias(std::string requested, const expr::ParameterAddress& address) const;
    void index_alias(const expr::ParameterAddress& address, std::string alias);
    void unindex_alias(std::string_view alias);
    void record_audit(const expr::ParameterAddress& address,
                      std::string action,
                      std::string before_value,
                      std::string after_value,
                      std::string actor = {},
                      std::string detail = {});
    void append_audit(StableId object_id,
                      std::string property,
                      std::string action,
                      std::string before_value,
                      std::string after_value,
                      std::string actor = {},
                      std::string detail = {});
    void record_diagnostic(Diagnostic diagnostic);
    void ingest_runtime_diagnostics();
    void update_channel_value(AnimationChannel& channel, const expr::ParamValue& value);
    static expr::ParamValue current_source_value(const AnimationChannel& channel);
    void sync_runtime_binding_state(AnimationChannel& channel);
    void restore_non_expression_output(AnimationChannel& channel);
    Result<void> refresh_runtime_binding(AnimationChannel& channel);
    void drop_runtime_binding(const expr::ParameterAddress& address);
    void rebuild_runtime_from_objects();
    void rebuild_alias_index();
    static SourceKind compute_source_kind(const AnimationChannel& channel);
    static expr::ExpressionContext make_context(const EvaluationOptions& options);
    static expr::ExpressionContext make_context(const EvaluationOptions& options,
                                                const AnimationChannel& channel);
    static f64 remap_time(const ChannelTimeModel& model, f64 time);
    Result<void> maybe_create_destructive_checkpoint(std::string reason,
                                                     std::string actor = {},
                                                     std::string summary = {});
    void ensure_object_version(AnimationObject& object, std::string_view label = {});
    void advance_working_version(AnimationObject& object, std::string_view label = {});
    void advance_working_versions(std::string_view label = {});
    static i64 current_time_ms();
    static u32 count_channels(const std::vector<AnimationObject>& objects);
    CapturedState capture_state() const;
    void restore_state(const CapturedState& state);

    ObjectMap objects_;
    std::unordered_map<std::string, expr::ParameterAddress> alias_index_;
    expr::RuntimeStore runtime_;
    std::vector<Diagnostic> diagnostics_;
    std::vector<AuditEntry> audit_log_;
    std::vector<VersionSnapshot> versions_;
    std::vector<RecoveryPoint> recovery_points_;
    std::unordered_map<StableId, CapturedState, StableIdHash> version_payloads_;
    std::unordered_map<StableId, CapturedState, StableIdHash> recovery_payloads_;
    GovernanceRules governance_rules_;
    u64 revision_ = 0;
    u32 last_recovery_count_ = 0;
};

class BatchProcessor {
public:
    Result<BatchReport> execute(ObjectModel& model,
                                const BatchRequest& request,
                                ThreadPool* pool = nullptr) const;
};

class BackgroundQueue {
public:
    StableId enqueue_batch(ObjectModel& model,
                           std::string name,
                           BatchRequest request);
    void fail_next(ObjectModel& model, Status error, std::string detail = {});

    Result<void> process_next(ObjectModel& model,
                              ThreadPool* pool = nullptr,
                              CancelTokenPtr cancel = nullptr);
    Result<void> process_all(ObjectModel& model,
                             ThreadPool* pool = nullptr,
                             CancelTokenPtr cancel = nullptr);

    i32 pending_count() const { return static_cast<i32>(pending_.size()); }
    std::vector<BackgroundTask> pending_tasks() const {
        return std::vector<BackgroundTask>(pending_.begin(), pending_.end());
    }
    BackgroundTask* find_task(const StableId& task_id);
    const BackgroundTask* find_task(const StableId& task_id) const;
    void clear();
    Result<std::string> to_json() const;
    Result<void> from_json(std::string_view json);
    Result<void> save_to_json(std::string_view path) const;
    Result<void> load_from_json(std::string_view path);
    const std::vector<BackgroundTask>& completed_tasks() const { return completed_; }
    const std::vector<BackgroundTask>& failed_tasks() const { return failed_; }
    const std::vector<BackgroundTask>& cancelled_tasks() const { return cancelled_; }

    Signal<const BackgroundTask&> on_task_updated;

private:
    std::deque<BackgroundTask> pending_;
    std::vector<BackgroundTask> completed_;
    std::vector<BackgroundTask> failed_;
    std::vector<BackgroundTask> cancelled_;
    BatchProcessor batch_processor_;
};

BridgeDescriptor bridge_from_object_ref(node::ObjectRef target,
                                        BridgeDescriptor::Kind kind = BridgeDescriptor::Kind::Generic,
                                        std::string display_name = {});
BridgeDescriptor bridge_from_timeline(const ::hola::TimelineNode& timeline);
BridgeDescriptor bridge_from_track(const ::hola::TrackNode& track);
BridgeDescriptor bridge_from_clip(const ::hola::ClipNode& clip);
BridgeDescriptor bridge_from_effect_node(const ::hola::EffectNode& effect,
                                         const StableId& object_id);
BridgeDescriptor bridge_from_effect_processor(const ::hola::EffectProcessor& processor,
                                              const StableId& object_id);

void register_animation_object_model_types();

} // namespace hola::animation
