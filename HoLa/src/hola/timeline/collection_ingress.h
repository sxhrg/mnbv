#pragma once

#include "hola/timeline/asset_ingest.h"

#include <cstddef>
#include <vector>

namespace hola::timeline {

struct CollectionPlacementBuildOptions {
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
};

struct CollectionPlacementReport {
    CollectionReferenceSummary collection;
    std::vector<CollectionAssetReferenceSummary> assets;
    std::vector<PlacementLogEntry> journal;
    i32 proxy_count = 0;
    i32 offline_placeholder_count = 0;
    i32 skipped_count = 0;
};

struct BinUsageReport {
    CollectionReferenceSummary bin;
    std::vector<CollectionReferenceSummary> collections;
    std::vector<CollectionAssetReferenceSummary> assets;
};

enum class CollectionReferenceSelectionPolicy : i32 {
    PreferAdoptedHighestVersion = 0,
    PreferCandidateHighestVersion,
    HighestVersion,
    FirstReferenced,
    StrictAdoptedHighestVersion,
    StrictCandidateHighestVersion,
};

struct CollectionReferenceImportOptions {
    CollectionReferenceSelectionPolicy selection_policy =
        CollectionReferenceSelectionPolicy::PreferAdoptedHighestVersion;
    bool preserve_lane_flags = true;
    bool preserve_review_round = true;
    bool preserve_version_binding = true;
};

struct CollectionAssetImportSelection {
    PlacementItem item;
    std::string resolved_media_path;
    std::string sequence_version_id;
    std::string ingress_route;
};

Result<CollectionAssetImportSelection> select_collection_asset_import(
    const CollectionAssetReferenceSummary& summary,
    CollectionReferenceImportOptions options = {});

CollectionReferenceQuery exact_collection_query(
    CollectionKind kind,
    std::string collection_key = {},
    std::string source_bin_id = {});
CollectionReferenceQuery exact_tag_collection_query(
    std::vector<std::string> tags,
    std::string source_bin_id = {});

CollectionReferenceQuery dimension_collection_query(
    CollectionKind kind,
    std::string source_bin_id = {},
    std::string origin_group_id = {},
    std::string shooting_day_id = {},
    std::string camera_angle_id = {},
    std::string character_id = {},
    std::string version_id = {},
    std::string review_round_id = {},
    std::string tag = {});
CollectionReferenceQuery tag_filter_query(
    std::vector<std::string> tags,
    std::string source_bin_id = {},
    CollectionLaneScope lane_scope = CollectionLaneScope::All);

class CollectionPlacementBuilder {
public:
    CollectionPlacementBuilder() = default;
    explicit CollectionPlacementBuilder(CollectionRef collection);

    void clear();
    size_t size() const { return items_.size(); }
    const std::vector<PlacementItem>& items() const { return items_; }

    const CollectionRef& collection() const { return defaults_.grouping.collection; }
    const MaterialGrouping& grouping_defaults() const { return defaults_.grouping; }
    const EditabilitySpec& spec_defaults() const { return defaults_.spec; }

    void set_collection(CollectionRef collection);
    void set_bin_collection(std::string source_bin_id,
                            std::string label = {},
                            StableId collection_id = {});
    void set_bin_group_collection(std::string group_id,
                                  std::string label = {},
                                  std::string source_bin_id = {},
                                  StableId collection_id = {});
    void set_candidate_collection(std::string candidate_set_id,
                                  std::string label = {},
                                  std::string source_bin_id = {},
                                  StableId collection_id = {});
    void set_shooting_day_collection(std::string shooting_day_id,
                                     std::string label = {},
                                     std::string source_bin_id = {},
                                     StableId collection_id = {});
    void set_camera_angle_collection(std::string camera_angle_id,
                                     std::string label = {},
                                     std::string source_bin_id = {},
                                     StableId collection_id = {});
    void set_character_collection(std::string character_id,
                                  std::string label = {},
                                  std::string source_bin_id = {},
                                  StableId collection_id = {});
    void set_version_collection(std::string version_id,
                                i32 version_order = 0,
                                std::string label = {},
                                std::string source_bin_id = {},
                                StableId collection_id = {});
    void set_tag_collection(std::vector<std::string> tags,
                            std::string label = {},
                            std::string source_bin_id = {},
                            StableId collection_id = {});
    void set_review_round_collection(std::string review_round_id,
                                     std::string label = {},
                                     std::string source_bin_id = {},
                                     StableId collection_id = {});
    void set_reflux_collection(std::string collection_key = {},
                               std::string label = {},
                               std::string source_bin_id = {},
                               StableId collection_id = {});
    void set_grouping_defaults(MaterialGrouping grouping);
    void set_origin_group(std::string origin_group_id,
                          std::string origin_group_label = {});
    void set_shooting_day(std::string shooting_day_id);
    void set_camera_angle(std::string camera_angle_id);
    void set_character(std::string character_id);
    void set_version(std::string version_id, i32 version_order = 0);
    void set_review_round(std::string review_round_id);
    void set_tags(std::vector<std::string> tags);
    void set_spec_defaults(EditabilitySpec spec);
    void set_source_range(Rational source_in, Rational source_out);
    void set_preferred_duration(Rational preferred_duration);
    void set_content_kind(PlacementContentKind kind);
    void set_candidate_only(bool candidate_only);
    void set_adopted(bool adopted);
    void set_reflux(bool is_reflux);

    Result<size_t> append_item(PlacementItem item);
    Result<size_t> add_asset(const AssetInfo& asset);
    Result<size_t> add_assets(const std::vector<AssetInfo>& assets);
    Result<size_t> add_assets(const AssetRegistry& registry,
                              const std::vector<StableId>& asset_ids);
    Result<size_t> add_collection_asset_summary(
        const CollectionAssetReferenceSummary& summary,
        CollectionReferenceImportOptions options = {});
    Result<size_t> add_collection_asset_summaries(
        const std::vector<CollectionAssetReferenceSummary>& summaries,
        CollectionReferenceImportOptions options = {});
    Result<size_t> add_collection_report(
        const CollectionPlacementReport& report,
        CollectionReferenceImportOptions options = {});
    Result<size_t> add_nested_sequence(::hola::Sequence& sequence,
                                       MaterialIdentity identity = {});

    Result<BatchPlacementRequest> build(
        const CollectionPlacementBuildOptions& options) const;

private:
    struct Defaults {
        MaterialGrouping grouping;
        EditabilitySpec spec;
        Rational source_in;
        Rational source_out;
        Rational preferred_duration;
        PlacementContentKind content_kind = PlacementContentKind::VideoClip;
        bool candidate_only = false;
        bool adopted = false;
        bool is_reflux = false;
    };

    Result<PlacementItem> make_asset_item(const AssetInfo& asset) const;
    Result<PlacementItem> normalize_item(PlacementItem item) const;
    Result<PlacementItem> normalize_imported_item(PlacementItem item) const;

    Defaults defaults_;
    std::vector<PlacementItem> items_;
};

class CollectionReferenceView {
public:
    explicit CollectionReferenceView(const AssetIngress& ingress)
        : ingress_(&ingress) {}

    CollectionPlacementReport inspect_collection(
        const CollectionReferenceQuery& query,
        bool include_journal = true) const;
    CollectionPlacementReport exact_collection_report(
        CollectionKind kind,
        std::string collection_key = {},
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary collection_asset_report(
        const CollectionReferenceQuery& collection_query,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary exact_collection_asset_report(
        CollectionKind kind,
        std::string collection_key,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport bin_report(
        std::string source_bin_id,
        bool include_journal = true) const;
    BinUsageReport bin_usage_report(std::string source_bin_id) const;
    BinUsageReport bin_usage_report(std::string source_bin_id,
                                    CollectionLaneScope lane_scope) const;
    CollectionAssetReferenceSummary bin_asset_report(
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary bin_collection_asset_report(
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport bin_collection_report(
        std::string source_bin_id,
        bool include_journal = true) const;
    CollectionPlacementReport bin_group_report(
        std::string origin_group_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary bin_group_asset_report(
        std::string origin_group_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary bin_group_collection_asset_report(
        std::string origin_group_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport bin_group_collection_report(
        std::string origin_group_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport candidate_report(
        std::string candidate_set_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary candidate_asset_report(
        std::string candidate_set_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary candidate_collection_asset_report(
        std::string candidate_set_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport candidate_collection_report(
        std::string candidate_set_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport shooting_day_report(
        std::string shooting_day_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary shooting_day_asset_report(
        std::string shooting_day_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary shooting_day_collection_asset_report(
        std::string shooting_day_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport shooting_day_collection_report(
        std::string shooting_day_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport camera_angle_report(
        std::string camera_angle_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary camera_angle_asset_report(
        std::string camera_angle_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary camera_angle_collection_asset_report(
        std::string camera_angle_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport camera_angle_collection_report(
        std::string camera_angle_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport character_report(
        std::string character_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary character_asset_report(
        std::string character_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary character_collection_asset_report(
        std::string character_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport character_collection_report(
        std::string character_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport version_report(
        std::string version_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary version_asset_report(
        std::string version_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary version_collection_asset_report(
        std::string version_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport version_collection_report(
        std::string version_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport tag_report(
        std::string tag,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary tag_asset_report(
        std::string tag,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary tag_collection_asset_report(
        std::vector<std::string> tags,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport tag_collection_report(
        std::vector<std::string> tags,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport review_round_report(
        std::string review_round_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary review_round_asset_report(
        std::string review_round_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary review_round_collection_asset_report(
        std::string review_round_id,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport review_round_collection_report(
        std::string review_round_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionPlacementReport reflux_report(
        std::string collection_key = {},
        std::string source_bin_id = {},
        bool include_journal = true) const;
    CollectionAssetReferenceSummary reflux_asset_report(
        std::string collection_key,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionAssetReferenceSummary reflux_collection_asset_report(
        std::string collection_key,
        std::string source_bin_id,
        const AssetReferenceQuery& asset_query) const;
    CollectionPlacementReport reflux_collection_report(
        std::string collection_key = {},
        std::string source_bin_id = {},
        bool include_journal = true) const;
    std::vector<PlacementLogEntry> clip_log(const StableId& clip_id) const;
    std::vector<PlacementLogEntry> batch_log(const StableId& batch_id) const;
    std::vector<PlacementLogEntry> asset_log(
        const AssetReferenceQuery& query) const;
    std::vector<PlacementLogEntry> collection_log(
        const CollectionReferenceQuery& query) const;
    std::vector<PlacementLogEntry> exact_collection_log(
        CollectionKind kind,
        std::string collection_key = {},
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> bin_collection_log(
        std::string source_bin_id) const;
    std::vector<PlacementLogEntry> bin_group_collection_log(
        std::string origin_group_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> candidate_collection_log(
        std::string candidate_set_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> shooting_day_collection_log(
        std::string shooting_day_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> camera_angle_collection_log(
        std::string camera_angle_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> character_collection_log(
        std::string character_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> version_collection_log(
        std::string version_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> tag_collection_log(
        std::vector<std::string> tags,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> review_round_collection_log(
        std::string review_round_id,
        std::string source_bin_id = {}) const;
    std::vector<PlacementLogEntry> reflux_collection_log(
        std::string collection_key = {},
        std::string source_bin_id = {}) const;

    AssetReferenceSummary inspect_asset(const AssetReferenceQuery& query) const;
    const std::vector<PlacementLogEntry>& journal() const;
private:
    const AssetIngress* ingress_ = nullptr;
};

} // namespace hola::timeline
