#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/timeline/sequence.h"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola {
class ClipNode;
class NestedSequenceNode;
class Sequence;
}

namespace hola::timeline {

enum class CollectionKind : i32 {
    Bin = 0,
    BinGroup,
    CandidateSet,
    ShootingDay,
    CameraAngle,
    Character,
    VersionSet,
    TagSet,
    ReviewRound,
    Reflux,
};

enum class PlacementContentKind : i32 {
    VideoClip = 0,
    AudioClip,
    NestedSequence,
};

enum class TrackDomain : i32 {
    Auto = 0,
    Video,
    Audio,
};

enum class PlacementMode : i32 {
    DragDrop = 0,
    Insert,
    Overwrite,
    Append,
};

enum class TimelineLane : i32 {
    Adopted = 0,
    Candidate,
};

enum class CollectionLaneScope : i32 {
    All = 0,
    CandidateOnly,
    AdoptedOnly,
};

enum class NameConflictPolicy : i32 {
    KeepOriginal = 0,
    RenameIncoming,
    RejectIncoming,
};

enum class VersionConflictPolicy : i32 {
    AllowParallel = 0,
    PreferHighestOrder,
    RejectDuplicate,
};

enum class DuplicateAssetPolicy : i32 {
    AllowDuplicate = 0,
    SkipDuplicate,
    RejectDuplicate,
};

enum class LinkFailurePolicy : i32 {
    RejectItem = 0,
    UseProxy,
    CreateOfflinePlaceholder,
};

enum class ValidationSeverity : i32 {
    Info = 0,
    Warning,
    Error,
};

enum class ValidationCode : i32 {
    None = 0,
    MissingIdentity,
    MissingSourcePath,
    MissingSequenceSource,
    NestedSequenceCycle,
    BrokenSourceLink,
    BrokenProxyLink,
    InvalidDuration,
    InvalidSourceRange,
    IncompatibleTrackDomain,
    NotEditable,
    SpecMismatch,
    SequenceLocked,
    DuplicateVersion,
    DuplicateAsset,
    DuplicateName,
    CandidateFormalConflict,
};

enum class PlacementPreviewDisposition : i32 {
    Ready = 0,
    ReadyWithWarnings,
    UseProxyBranch,
    CreateOfflinePlaceholder,
    Rejected,
};

std::vector<std::string> canonicalize_collection_tags(std::vector<std::string> tags);
std::string canonical_tag_collection_key(const std::vector<std::string>& tags);

struct CollectionRef {
    StableId collection_id;
    CollectionKind kind = CollectionKind::Bin;
    std::string collection_key;
    std::string label;
    std::string source_bin_id;
};

struct MaterialIdentity {
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    std::string source_path;
    std::string proxy_path;
    std::string checksum;
};

struct MaterialGrouping {
    CollectionRef collection;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string version_id;
    i32 version_order = 0;
    std::string review_round_id;
    std::vector<std::string> tags;
    std::string candidate_set_id;
    std::string candidate_set_label;
};

struct EditabilitySpec {
    bool editable = true;
    bool locked = false;
    bool allow_timeline_edit = true;
    std::string spec_name;
    std::string spec_revision;
    i32 width = 0;
    i32 height = 0;
    Rational frame_rate;
};

struct PlacementItem {
    MaterialIdentity identity;
    MaterialGrouping grouping;
    EditabilitySpec spec;
    Rational source_in;
    Rational source_out;
    Rational preferred_duration;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    ::hola::Sequence* nested_sequence = nullptr;
    bool candidate_only = false;
    bool adopted = false;
    bool is_reflux = false;
};

struct ValidationIssue {
    ValidationSeverity severity = ValidationSeverity::Info;
    ValidationCode code = ValidationCode::None;
    std::string field;
    std::string message;
};

struct ValidationResult {
    bool accepted = true;
    bool editable = true;
    bool prefer_proxy = false;
    std::vector<ValidationIssue> issues;
};

struct AssetIngressValidationProfile {
    bool require_spec_for_reflux = true;
    bool require_matching_raster = false;
    bool require_matching_frame_rate = false;
    bool reject_locked_items = true;
    bool reject_candidate_adopted_mix = true;
    bool require_existing_media = false;
    bool prefer_proxy_when_source_missing = true;
};

class ReentryGate {
public:
    virtual ~ReentryGate() = default;
    virtual ValidationResult validate(const PlacementItem& item,
                                      const ::hola::Sequence& sequence) const = 0;
};

class AssetIngressValidator final : public ReentryGate {
public:
    explicit AssetIngressValidator(
        AssetIngressValidationProfile profile = {});

    void set_profile(AssetIngressValidationProfile profile);
    const AssetIngressValidationProfile& profile() const { return profile_; }

    ValidationResult validate(const PlacementItem& item,
                              const ::hola::Sequence& sequence) const override;

private:
    AssetIngressValidationProfile profile_;
};

struct PlacementTarget {
    i32 track_index = -1;
    Rational position;
    Rational gap_after;
    std::string track_name;
    TrackDomain track_domain = TrackDomain::Auto;
    TimelineLane preferred_lane = TimelineLane::Adopted;
    bool create_track_if_missing = true;
};

struct BatchPlacementRequest {
    ::hola::Sequence* sequence = nullptr;
    PlacementMode mode = PlacementMode::DragDrop;
    PlacementTarget target;
    NameConflictPolicy name_conflicts = NameConflictPolicy::RenameIncoming;
    VersionConflictPolicy version_conflicts = VersionConflictPolicy::PreferHighestOrder;
    DuplicateAssetPolicy duplicate_assets = DuplicateAssetPolicy::SkipDuplicate;
    LinkFailurePolicy broken_links = LinkFailurePolicy::CreateOfflinePlaceholder;
    bool prefer_proxy = true;
    bool keep_lane_separation = true;
    std::string sequence_version_id;
    std::string review_round_id;
    std::vector<PlacementItem> items;
};

struct PlacementLogEntry {
    StableId log_id;
    StableId batch_id;
    StableId clip_id;
    StableId asset_id;
    std::string asset_key;
    StableId collection_id;
    u64 sequence_uid = 0;
    std::string sequence_name;
    std::string sequence_version_id;
    std::string review_round_id;
    i64 timestamp_ms = 0;
    PlacementMode mode = PlacementMode::DragDrop;
    TimelineLane lane = TimelineLane::Adopted;
    TrackDomain track_domain = TrackDomain::Video;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    u64 source_sequence_uid = 0;
    std::string resolved_name;
    std::string resolved_media_path;
    std::string track_name;
    std::string ingress_route;
    std::string source_path;
    std::string proxy_path;
    std::string source_bin_id;
    std::string origin_group_id;
    std::string candidate_set_id;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    CollectionKind collection_kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    i32 version_order = 0;
    std::string origin_group_label;
    std::string candidate_set_label;
    std::string version_id;
    std::vector<std::string> tags;
    Rational timeline_in;
    Rational timeline_out;
    Rational preferred_duration;
    bool used_proxy = false;
    bool offline_placeholder = false;
    bool candidate = false;
    bool adopted = false;
    bool is_reflux = false;
    bool skipped = false;
    std::string action;
    std::string note;
    std::vector<ValidationIssue> issues;
};

struct PlacementIssue {
    size_t item_index = 0;
    StableId asset_id;
    std::string asset_key;
    ValidationSeverity severity = ValidationSeverity::Error;
    ValidationCode code = ValidationCode::None;
    std::string message;
};

struct PlacementRecord {
    size_t item_index = 0;
    StableId batch_id;
    StableId clip_id;
    StableId asset_id;
    std::string asset_key;
    StableId collection_id;
    CollectionKind collection_kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    std::string source_bin_id;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string candidate_set_id;
    std::string candidate_set_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string source_path;
    std::string proxy_path;
    std::string resolved_media_path;
    std::string sequence_version_id;
    std::string version_id;
    i32 version_order = 0;
    std::string review_round_id;
    std::vector<std::string> tags;
    i32 track_index = -1;
    TrackDomain track_domain = TrackDomain::Video;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    u64 source_sequence_uid = 0;
    Rational timeline_in;
    Rational timeline_out;
    std::string resolved_name;
    std::string track_name;
    std::string ingress_route;
    TimelineLane lane = TimelineLane::Adopted;
    bool candidate = false;
    bool used_proxy = false;
    bool offline_placeholder = false;
    bool adopted = false;
    bool is_reflux = false;
    std::vector<ValidationIssue> issues;
};

struct BatchPlacementResult {
    StableId batch_id;
    std::vector<PlacementRecord> placed;
    std::vector<PlacementIssue> skipped;
};

struct BatchPlacementPreflightItem {
    size_t item_index = 0;
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    StableId collection_id;
    CollectionKind collection_kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    std::string source_bin_id;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string candidate_set_id;
    std::string candidate_set_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string version_id;
    i32 version_order = 0;
    std::string review_round_id;
    std::vector<std::string> tags;
    TimelineLane lane = TimelineLane::Adopted;
    TrackDomain track_domain = TrackDomain::Video;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    i32 track_index = -1;
    std::string track_name;
    std::string resolved_name;
    std::string ingress_route;
    std::string source_path;
    std::string proxy_path;
    std::string resolved_media_path;
    Rational timeline_in;
    Rational timeline_out;
    bool candidate = false;
    bool adopted = false;
    bool is_reflux = false;
    bool used_proxy = false;
    bool offline_placeholder = false;
    PlacementPreviewDisposition disposition = PlacementPreviewDisposition::Ready;
    ValidationResult validation;
};

struct BatchPlacementPreflightSummary {
    i32 total_count = 0;
    i32 accepted_count = 0;
    i32 rejected_count = 0;
    i32 candidate_count = 0;
    i32 adopted_count = 0;
    i32 warning_count = 0;
    i32 proxy_count = 0;
    i32 offline_placeholder_count = 0;
    i32 duplicate_name_count = 0;
    i32 duplicate_version_count = 0;
    i32 duplicate_asset_count = 0;
    i32 broken_link_count = 0;
    i32 nested_sequence_cycle_count = 0;
    i32 spec_mismatch_count = 0;
    i32 not_editable_count = 0;
    i32 candidate_formal_conflict_count = 0;
    i32 reflux_count = 0;
};

struct BatchPlacementPreflightReport {
    bool accepted = true;
    i32 accepted_count = 0;
    i32 rejected_count = 0;
    BatchPlacementPreflightSummary summary;
    std::vector<BatchPlacementPreflightItem> items;
};

struct AssetReferenceQuery {
    StableId asset_id;
    std::string asset_key;
    std::string source_path;
};

struct AssetReferenceSite {
    u64 sequence_uid = 0;
    std::string sequence_name;
    std::string sequence_version_id;
    std::string review_round_id;
    StableId clip_id;
    StableId collection_id;
    CollectionKind collection_kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    std::string source_bin_id;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string candidate_set_id;
    std::string candidate_set_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string version_id;
    i32 version_order = 0;
    std::vector<std::string> tags;
    std::string source_path;
    std::string proxy_path;
    std::string resolved_media_path;
    Rational source_in;
    Rational source_out;
    Rational preferred_duration;
    std::string track_name;
    TrackDomain track_domain = TrackDomain::Video;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    EditabilitySpec editability_spec;
    std::string ingress_route;
    TimelineLane lane = TimelineLane::Adopted;
    bool used_proxy = false;
    bool offline_placeholder = false;
    bool candidate = false;
    bool adopted = false;
    bool is_reflux = false;
};

struct AssetReferenceSummary {
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    std::string source_path;
    std::string proxy_path;
    i32 clip_count = 0;
    i32 sequence_count = 0;
    i32 version_count = 0;
    i32 review_round_count = 0;
    i32 candidate_count = 0;
    i32 adopted_count = 0;
    i32 proxy_count = 0;
    i32 offline_placeholder_count = 0;
    std::vector<AssetReferenceSite> sites;
};

struct CollectionReferenceQuery {
    StableId collection_id;
    CollectionKind kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    std::string source_bin_id;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string candidate_set_id;
    std::string candidate_set_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string version_id;
    std::string review_round_id;
    std::string tag;
    std::vector<std::string> tags;
    CollectionLaneScope lane_scope = CollectionLaneScope::All;
    bool require_kind_match = false;
};

struct CollectionReferenceSite {
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    u64 sequence_uid = 0;
    std::string sequence_name;
    std::string sequence_version_id;
    std::string review_round_id;
    StableId clip_id;
    StableId collection_id;
    CollectionKind collection_kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    std::string source_bin_id;
    std::string origin_group_id;
    std::string origin_group_label;
    std::string candidate_set_id;
    std::string candidate_set_label;
    std::string shooting_day_id;
    std::string camera_angle_id;
    std::string character_id;
    std::string version_id;
    i32 version_order = 0;
    std::vector<std::string> tags;
    std::string source_path;
    std::string proxy_path;
    std::string resolved_media_path;
    Rational source_in;
    Rational source_out;
    Rational preferred_duration;
    std::string track_name;
    TrackDomain track_domain = TrackDomain::Video;
    PlacementContentKind content_kind = PlacementContentKind::VideoClip;
    EditabilitySpec editability_spec;
    std::string ingress_route;
    TimelineLane lane = TimelineLane::Adopted;
    bool used_proxy = false;
    bool offline_placeholder = false;
    bool candidate = false;
    bool adopted = false;
    bool is_reflux = false;
};

struct CollectionReferenceSummary {
    StableId collection_id;
    CollectionKind kind = CollectionKind::Bin;
    std::string collection_key;
    std::string collection_label;
    std::string source_bin_id;
    i32 version_order = 0;
    i32 asset_count = 0;
    i32 clip_count = 0;
    i32 sequence_count = 0;
    i32 version_count = 0;
    i32 review_round_count = 0;
    i32 candidate_count = 0;
    i32 adopted_count = 0;
    i32 proxy_count = 0;
    i32 offline_placeholder_count = 0;
    std::vector<CollectionReferenceSite> sites;
};

struct CollectionAssetReferenceSummary {
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    std::string source_path;
    std::string proxy_path;
    i32 clip_count = 0;
    i32 sequence_count = 0;
    i32 version_count = 0;
    i32 review_round_count = 0;
    i32 candidate_count = 0;
    i32 adopted_count = 0;
    i32 proxy_count = 0;
    i32 offline_placeholder_count = 0;
    std::vector<AssetReferenceSite> sites;
};

class AssetEntryClipNode : public ::hola::ClipNode {
public:
    AssetEntryClipNode();

    std::string id() const override { return "hola.timeline.asset_entry_clip"; }
    std::string name() const override;
    std::string category() const override { return "Timeline"; }
    ::hola::NodePtr copy() const override;

    void set_asset_identity(const MaterialIdentity& identity);
    const StableId& asset_id() const { return asset_id_; }
    const std::string& asset_key() const { return asset_key_; }
    const std::string& display_name() const { return display_name_; }
    const std::string& source_path() const { return source_path_; }
    const std::string& proxy_path() const { return proxy_path_; }
    const std::string& resolved_media_path() const { return resolved_media_path_; }
    const std::string& checksum() const { return checksum_; }

    void set_grouping(const MaterialGrouping& grouping);
    const CollectionRef& collection() const { return collection_; }
    const std::string& origin_group_id() const { return origin_group_id_; }
    const std::string& origin_group_label() const { return origin_group_label_; }
    const std::string& candidate_set_id() const { return candidate_set_id_; }
    const std::string& candidate_set_label() const { return candidate_set_label_; }
    const std::string& shooting_day_id() const { return shooting_day_id_; }
    const std::string& camera_angle_id() const { return camera_angle_id_; }
    const std::string& character_id() const { return character_id_; }
    void set_sequence_version_id(std::string value) { sequence_version_id_ = std::move(value); }
    const std::string& sequence_version_id() const { return sequence_version_id_; }
    const std::string& version_id() const { return version_id_; }
    i32 version_order() const { return version_order_; }
    const std::string& review_round_id() const { return review_round_id_; }
    const std::vector<std::string>& tags() const { return tags_; }

    void set_editability_spec(const EditabilitySpec& spec);
    const EditabilitySpec& editability_spec() const { return editability_spec_; }

    void set_content_kind(PlacementContentKind kind) { content_kind_ = kind; }
    PlacementContentKind content_kind() const { return content_kind_; }

    void set_track_domain(TrackDomain domain) { track_domain_ = domain; }
    TrackDomain track_domain() const { return track_domain_; }

    void set_lane(TimelineLane lane) { lane_ = lane; }
    TimelineLane lane() const { return lane_; }

    void set_candidate_only(bool value) { candidate_only_ = value; }
    bool candidate_only() const { return candidate_only_; }

    void set_adopted(bool value) { adopted_ = value; }
    bool adopted() const { return adopted_; }

    void set_reflux(bool value) { is_reflux_ = value; }
    bool is_reflux() const { return is_reflux_; }

    void set_used_proxy(bool value) { used_proxy_ = value; }
    bool used_proxy() const { return used_proxy_; }

    void set_offline_placeholder(bool value) { offline_placeholder_ = value; }
    bool offline_placeholder() const { return offline_placeholder_; }

    void set_resolved_media_path(std::string path);
    void set_ingress_route(std::string route) { ingress_route_ = std::move(route); }
    const std::string& ingress_route() const { return ingress_route_; }

private:
    StableId asset_id_;
    std::string asset_key_;
    std::string display_name_;
    std::string source_path_;
    std::string proxy_path_;
    std::string resolved_media_path_;
    std::string checksum_;

    CollectionRef collection_;
    std::string origin_group_id_;
    std::string origin_group_label_;
    std::string candidate_set_id_;
    std::string candidate_set_label_;
    std::string shooting_day_id_;
    std::string camera_angle_id_;
    std::string character_id_;
    std::string sequence_version_id_;
    std::string version_id_;
    i32 version_order_ = 0;
    std::string review_round_id_;
    std::vector<std::string> tags_;
    EditabilitySpec editability_spec_;
    PlacementContentKind content_kind_ = PlacementContentKind::VideoClip;
    TrackDomain track_domain_ = TrackDomain::Video;
    TimelineLane lane_ = TimelineLane::Adopted;
    bool candidate_only_ = false;
    bool adopted_ = false;
    bool is_reflux_ = false;
    bool used_proxy_ = false;
    bool offline_placeholder_ = false;
    std::string ingress_route_;
};

class SequenceEntryClipNode : public ::hola::NestedSequenceNode {
public:
    SequenceEntryClipNode();

    std::string id() const override { return "hola.timeline.sequence_entry_clip"; }
    std::string name() const override;
    std::string category() const override { return "Timeline"; }
    ::hola::NodePtr copy() const override;

    void set_asset_identity(const MaterialIdentity& identity);
    const StableId& asset_id() const { return identity_.asset_id; }
    const std::string& asset_key() const { return identity_.asset_key; }
    const std::string& display_name() const { return identity_.display_name; }

    void set_grouping(const MaterialGrouping& grouping);
    const CollectionRef& collection() const { return grouping_.collection; }
    const std::string& origin_group_id() const { return grouping_.origin_group_id; }
    const std::string& origin_group_label() const { return grouping_.origin_group_label; }
    const std::string& candidate_set_id() const { return grouping_.candidate_set_id; }
    const std::string& candidate_set_label() const { return grouping_.candidate_set_label; }
    const std::string& shooting_day_id() const { return grouping_.shooting_day_id; }
    const std::string& camera_angle_id() const { return grouping_.camera_angle_id; }
    const std::string& character_id() const { return grouping_.character_id; }
    void set_sequence_version_id(std::string value) { sequence_version_id_ = std::move(value); }
    const std::string& sequence_version_id() const { return sequence_version_id_; }
    const std::string& version_id() const { return grouping_.version_id; }
    i32 version_order() const { return grouping_.version_order; }
    const std::string& review_round_id() const { return grouping_.review_round_id; }
    const std::vector<std::string>& tags() const { return grouping_.tags; }

    void set_editability_spec(const EditabilitySpec& spec);
    const EditabilitySpec& editability_spec() const { return editability_spec_; }

    PlacementContentKind content_kind() const { return PlacementContentKind::NestedSequence; }
    TrackDomain track_domain() const { return TrackDomain::Video; }

    void set_lane(TimelineLane lane) { lane_ = lane; }
    TimelineLane lane() const { return lane_; }

    void set_candidate_only(bool value) { candidate_only_ = value; }
    bool candidate_only() const { return candidate_only_; }

    void set_adopted(bool value) { adopted_ = value; }
    bool adopted() const { return adopted_; }

    void set_reflux(bool value) { is_reflux_ = value; }
    bool is_reflux() const { return is_reflux_; }

    void set_ingress_route(std::string route) { ingress_route_ = std::move(route); }
    const std::string& ingress_route() const { return ingress_route_; }

    void set_source_sequence(::hola::Sequence* sequence);
    ::hola::Sequence* source_sequence() const { return sequence(); }
    u64 source_sequence_uid() const { return source_sequence_uid_; }

private:
    MaterialIdentity identity_;
    MaterialGrouping grouping_;
    EditabilitySpec editability_spec_;
    TimelineLane lane_ = TimelineLane::Adopted;
    bool candidate_only_ = false;
    bool adopted_ = false;
    bool is_reflux_ = false;
    std::string sequence_version_id_;
    std::string ingress_route_;
    u64 source_sequence_uid_ = 0;
};

class AssetIngress {
public:
    void attach_sequence_manager(const ::hola::SequenceManager& manager);
    void detach_sequence_manager();
    bool has_attached_sequence_manager() const { return attached_sequence_manager_ != nullptr; }

    Result<void> register_sequence(::hola::Sequence& sequence,
                                   std::string sequence_version_id = {},
                                   std::string review_round_id = {});
    bool is_sequence_registered(u64 sequence_uid) const;
    void unregister_sequence(u64 sequence_uid);
    void clear_registrations();
    std::vector<u64> registered_sequence_uids() const;

    Result<BatchPlacementPreflightReport> preflight(
        const BatchPlacementRequest& request,
        const ReentryGate* gate = nullptr) const;

    Result<BatchPlacementResult> place(const BatchPlacementRequest& request,
                                       const ReentryGate* gate = nullptr);

    AssetReferenceSummary reference_summary(const AssetReferenceQuery& query) const;
    std::vector<AssetReferenceSummary> reference_summaries(
        const std::vector<AssetReferenceQuery>& queries) const;
    CollectionReferenceSummary collection_reference_summary(
        const CollectionReferenceQuery& query) const;
    std::vector<CollectionReferenceSummary> collection_reference_summaries(
        const std::vector<CollectionReferenceQuery>& queries) const;
    std::vector<CollectionAssetReferenceSummary> collection_asset_reference_summaries(
        const CollectionReferenceQuery& query) const;

    std::vector<PlacementLogEntry> clip_log(const StableId& clip_id) const;
    std::vector<PlacementLogEntry> batch_log(const StableId& batch_id) const;
    std::vector<PlacementLogEntry> asset_log(const AssetReferenceQuery& query) const;
    std::vector<PlacementLogEntry> collection_log(const CollectionReferenceQuery& query) const;
    const std::vector<PlacementLogEntry>& journal() const { return journal_; }

    Signal<const PlacementLogEntry&> log_recorded;
    Signal<const BatchPlacementResult&> batch_placed;

private:
    struct SequenceRegistration {
        ::hola::Sequence* sequence = nullptr;
        std::string sequence_version_id;
        std::string review_round_id;
    };

    size_t sync_attached_sequence_manager();

    const ::hola::SequenceManager* attached_sequence_manager_ = nullptr;
    std::unordered_map<u64, SequenceRegistration> sequence_registry_;
    std::vector<PlacementLogEntry> journal_;
};

} // namespace hola::timeline
