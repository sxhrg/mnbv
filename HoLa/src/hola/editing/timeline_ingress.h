#pragma once

#include "hola/editing/edit_tools.h"
#include "hola/editing/ingress_validation.h"
#include "hola/timeline/collection_ingress.h"
#include "hola/timeline/sequence.h"

namespace hola::editing {

using TimelineCollectionPlacementBuilder = ::hola::timeline::CollectionPlacementBuilder;
using TimelineCollectionPlacementBuildOptions =
    ::hola::timeline::CollectionPlacementBuildOptions;
using TimelineCollectionPlacementReport = ::hola::timeline::CollectionPlacementReport;
using TimelineCollectionKind = ::hola::timeline::CollectionKind;
using TimelineCollectionLaneScope = ::hola::timeline::CollectionLaneScope;
using TimelineCollectionReferenceQuery =
    ::hola::timeline::CollectionReferenceQuery;
using TimelineCollectionReferenceSummary =
    ::hola::timeline::CollectionReferenceSummary;
using TimelineCollectionAssetReferenceSummary =
    ::hola::timeline::CollectionAssetReferenceSummary;
using TimelineCollectionReferenceSelectionPolicy =
    ::hola::timeline::CollectionReferenceSelectionPolicy;
using TimelineCollectionReferenceImportOptions =
    ::hola::timeline::CollectionReferenceImportOptions;
using TimelineAssetReferenceQuery = ::hola::timeline::AssetReferenceQuery;
using TimelineAssetReferenceSummary = ::hola::timeline::AssetReferenceSummary;
using TimelinePlacementLogEntry = ::hola::timeline::PlacementLogEntry;
using TimelineCollectionPlacementDisposition =
    ::hola::timeline::PlacementPreviewDisposition;
using TimelineIngressValidationCode = ::hola::timeline::ValidationCode;
using TimelineIngressValidationSeverity = ::hola::timeline::ValidationSeverity;
using TimelineCollectionPlacementPlanItem =
    ::hola::timeline::BatchPlacementPreflightItem;
using TimelineCollectionPlacementPlanSummary =
    ::hola::timeline::BatchPlacementPreflightSummary;
using TimelineCollectionPlacementPlan =
    ::hola::timeline::BatchPlacementPreflightReport;
using TimelineBinAssetUsageSummary =
    ::hola::timeline::CollectionAssetReferenceSummary;
using TimelineBinUsageReport = ::hola::timeline::BinUsageReport;
using TimelineSequenceManager = ::hola::SequenceManager;

inline TimelineCollectionReferenceQuery make_exact_collection_query(
    TimelineCollectionKind kind,
    std::string collection_key = {},
    std::string source_bin_id = {}) {
    return ::hola::timeline::exact_collection_query(kind,
                                                    std::move(collection_key),
                                                    std::move(source_bin_id));
}

inline TimelineCollectionReferenceQuery make_exact_tag_collection_query(
    std::vector<std::string> tags,
    std::string source_bin_id = {}) {
    return ::hola::timeline::exact_tag_collection_query(std::move(tags),
                                                        std::move(source_bin_id));
}

inline TimelineCollectionReferenceQuery make_dimension_collection_query(
    TimelineCollectionKind kind,
    std::string source_bin_id = {},
    std::string origin_group_id = {},
    std::string shooting_day_id = {},
    std::string camera_angle_id = {},
    std::string character_id = {},
    std::string version_id = {},
    std::string review_round_id = {},
    std::string tag = {}) {
    return ::hola::timeline::dimension_collection_query(kind,
                                                        std::move(source_bin_id),
                                                        std::move(origin_group_id),
                                                        std::move(shooting_day_id),
                                                        std::move(camera_angle_id),
                                                        std::move(character_id),
                                                        std::move(version_id),
                                                        std::move(review_round_id),
                                                        std::move(tag));
}

inline TimelineCollectionReferenceQuery make_tag_filter_query(
    std::vector<std::string> tags,
    std::string source_bin_id = {},
    TimelineCollectionLaneScope lane_scope = TimelineCollectionLaneScope::All) {
    return ::hola::timeline::tag_filter_query(std::move(tags),
                                              std::move(source_bin_id),
                                              lane_scope);
}

struct TimelineIngressDispositionBucket {
    TimelineCollectionPlacementDisposition disposition =
        TimelineCollectionPlacementDisposition::Ready;
    i32 count = 0;
    std::vector<size_t> item_indices;
};

struct TimelineIngressIssueBucket {
    TimelineIngressValidationCode code = TimelineIngressValidationCode::None;
    i32 count = 0;
    std::vector<size_t> item_indices;
};

struct TimelineIngressDecisionItem {
    size_t item_index = 0;
    StableId asset_id;
    std::string asset_key;
    std::string display_name;
    TimelineCollectionKind collection_kind = TimelineCollectionKind::Bin;
    std::string collection_key;
    std::string source_bin_id;
    std::string resolved_name;
    std::string resolved_media_path;
    std::string review_round_id;
    std::string version_id;
    TimelineCollectionPlacementDisposition disposition =
        TimelineCollectionPlacementDisposition::Ready;
    bool uses_proxy = false;
    bool creates_offline_placeholder = false;
    std::vector<TimelineIngressValidationCode> issue_codes;
};

struct TimelineIngressDecisionSummary {
    bool accepted = true;
    i32 total_count = 0;
    i32 accepted_count = 0;
    i32 ready_count = 0;
    i32 rejected_count = 0;
    TimelineCollectionPlacementPlanSummary summary;
    std::vector<TimelineIngressDispositionBucket> disposition_buckets;
    std::vector<TimelineIngressIssueBucket> issue_buckets;
    std::vector<TimelineIngressDecisionItem> warning_items;
    std::vector<TimelineIngressDecisionItem> blocked_items;
    std::vector<TimelineIngressDecisionItem> proxy_branch_items;
    std::vector<TimelineIngressDecisionItem> offline_placeholder_items;
};

TimelineIngressDecisionSummary summarize_timeline_ingress_preflight(
    const TimelineIngressPreflightReport& report);

class TimelineCollectionIngressSession {
public:
    explicit TimelineCollectionIngressSession(
        ::hola::timeline::AssetIngress& ingress,
        EditHistory* history = nullptr,
        TimelineIngressValidationProfile profile = {});

    Result<TimelineCollectionPlacementBuilder> make_builder(
        const TimelineCollectionPlacementReport& report,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementBuilder> make_builder(
        const TimelineCollectionAssetReferenceSummary& summary,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementBuilder> make_builder(
        const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementBuilder> make_builder(
        const TimelineCollectionReferenceQuery& query,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementBuilder> make_builder(
        const std::vector<TimelineCollectionReferenceQuery>& queries,
        TimelineCollectionReferenceImportOptions import_options = {}) const;

    Result<::hola::timeline::BatchPlacementRequest> build_request(
        const TimelineCollectionPlacementBuilder& builder,
        const TimelineCollectionPlacementBuildOptions& options) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        const TimelineCollectionPlacementReport& report,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        const TimelineCollectionAssetReferenceSummary& summary,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        const TimelineCollectionReferenceQuery& query,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        const std::vector<TimelineCollectionReferenceQuery>& queries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        TimelineCollectionKind kind,
        std::string collection_key,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<::hola::timeline::BatchPlacementRequest> build_request(
        std::vector<std::string> exact_tags,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;

    Result<EditToolReplaceIngressClipRequest> build_replace_request(
        const EditToolClipRef& clip,
        const TimelineCollectionAssetReferenceSummary& summary,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<EditToolReplaceIngressClipRequest> build_replace_request(
        const EditToolClipRef& clip,
        const TimelineCollectionReferenceQuery& collection_query,
        const TimelineAssetReferenceQuery& asset_query,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<EditToolResult> replace_ingress_clip(
        EditTools& tools,
        const EditToolClipRef& clip,
        const TimelineCollectionAssetReferenceSummary& summary,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<EditToolResult> replace_ingress_clip(
        EditTools& tools,
        const EditToolClipRef& clip,
        const TimelineCollectionReferenceQuery& collection_query,
        const TimelineAssetReferenceQuery& asset_query,
        TimelineCollectionReferenceImportOptions import_options = {}) const;

    Result<TimelineCollectionPlacementPlan> plan(
        const TimelineCollectionPlacementBuilder& builder,
        const TimelineCollectionPlacementBuildOptions& options) const;
    Result<TimelineCollectionPlacementPlan> plan(
        const ::hola::timeline::BatchPlacementRequest& request) const;
    Result<TimelineCollectionPlacementPlan> plan(
        const TimelineCollectionPlacementReport& report,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementPlan> plan(
        const TimelineCollectionAssetReferenceSummary& summary,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementPlan> plan(
        const TimelineCollectionReferenceQuery& query,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementPlan> plan(
        const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementPlan> plan(
        const std::vector<TimelineCollectionReferenceQuery>& queries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementPlan> plan(
        TimelineCollectionKind kind,
        std::string collection_key,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineCollectionPlacementPlan> plan(
        std::vector<std::string> exact_tags,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;

    Result<void> register_sequence(::hola::Sequence& sequence,
                                   std::string sequence_version_id = {},
                                   std::string review_round_id = {});
    bool is_sequence_registered(u64 sequence_uid) const;
    void unregister_sequence(u64 sequence_uid);
    void clear_sequence_registry();
    Result<size_t> prime_sequence_registry(
        const TimelineSequenceManager& manager);
    Result<size_t> sync_sequence_registry(
        const TimelineSequenceManager& manager);

    Result<TimelineIngressPreflightReport> preflight(
        const TimelineCollectionPlacementBuilder& builder,
        const TimelineCollectionPlacementBuildOptions& options) const;
    Result<TimelineIngressPreflightReport> preflight(
        const TimelineCollectionPlacementReport& report,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        const TimelineCollectionAssetReferenceSummary& summary,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        const TimelineCollectionReferenceQuery& query,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        const std::vector<TimelineCollectionReferenceQuery>& queries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        TimelineCollectionKind kind,
        std::string collection_key,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        std::vector<std::string> exact_tags,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {}) const;
    Result<TimelineIngressPreflightReport> preflight(
        const ::hola::timeline::BatchPlacementRequest& request) const;

    Result<::hola::timeline::BatchPlacementResult> place(
        const TimelineCollectionPlacementBuilder& builder,
        const TimelineCollectionPlacementBuildOptions& options);
    Result<::hola::timeline::BatchPlacementResult> place(
        const TimelineCollectionPlacementReport& report,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        const TimelineCollectionAssetReferenceSummary& summary,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        const TimelineCollectionReferenceQuery& query,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        const std::vector<TimelineCollectionReferenceQuery>& queries,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        TimelineCollectionKind kind,
        std::string collection_key,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        std::vector<std::string> exact_tags,
        std::string source_bin_id,
        const TimelineCollectionPlacementBuildOptions& options,
        TimelineCollectionReferenceImportOptions import_options = {});
    Result<::hola::timeline::BatchPlacementResult> place(
        const ::hola::timeline::BatchPlacementRequest& request);

    TimelineCollectionPlacementReport collection_report(
        const TimelineCollectionReferenceQuery& query,
        bool include_journal = true) const;
    TimelineCollectionPlacementReport exact_collection_report(
        ::hola::timeline::CollectionKind kind,
        std::string collection_key = {},
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary collection_asset_report(
        const TimelineCollectionReferenceQuery& collection_query,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport bin_report(
        std::string source_bin_id,
        bool include_journal = true) const;
    TimelineBinUsageReport bin_usage_report(std::string source_bin_id) const;
    TimelineBinUsageReport bin_usage_report(
        std::string source_bin_id,
        TimelineCollectionLaneScope lane_scope) const;
    TimelineCollectionAssetReferenceSummary bin_asset_report(
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary exact_collection_asset_report(
        ::hola::timeline::CollectionKind kind,
        std::string collection_key,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary bin_collection_asset_report(
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport bin_collection_report(
        std::string source_bin_id,
        bool include_journal = true) const;
    TimelineCollectionPlacementReport bin_group_report(
        std::string origin_group_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary bin_group_asset_report(
        std::string origin_group_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary bin_group_collection_asset_report(
        std::string origin_group_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport bin_group_collection_report(
        std::string origin_group_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport candidate_report(
        std::string candidate_set_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary candidate_asset_report(
        std::string candidate_set_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary candidate_collection_asset_report(
        std::string candidate_set_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport candidate_collection_report(
        std::string candidate_set_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport shooting_day_report(
        std::string shooting_day_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary shooting_day_asset_report(
        std::string shooting_day_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary shooting_day_collection_asset_report(
        std::string shooting_day_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport shooting_day_collection_report(
        std::string shooting_day_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport camera_angle_report(
        std::string camera_angle_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary camera_angle_asset_report(
        std::string camera_angle_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary camera_angle_collection_asset_report(
        std::string camera_angle_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport camera_angle_collection_report(
        std::string camera_angle_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport character_report(
        std::string character_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary character_asset_report(
        std::string character_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary character_collection_asset_report(
        std::string character_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport character_collection_report(
        std::string character_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport version_report(
        std::string version_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary version_asset_report(
        std::string version_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary version_collection_asset_report(
        std::string version_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport version_collection_report(
        std::string version_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport tag_report(
        std::string tag,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary tag_asset_report(
        std::string tag,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary tag_collection_asset_report(
        std::vector<std::string> tags,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport tag_collection_report(
        std::vector<std::string> tags,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    // Default review-round views resolve only formal ReviewRound collections.
    // Batch review_round_id stays as placement-binding metadata, not a collection fallback.
    TimelineCollectionPlacementReport review_round_report(
        std::string review_round_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary review_round_asset_report(
        std::string review_round_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary review_round_collection_asset_report(
        std::string review_round_id,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport review_round_collection_report(
        std::string review_round_id,
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionPlacementReport reflux_report(
        std::string collection_key = {},
        std::string source_bin_id = {},
        bool include_journal = true) const;
    TimelineCollectionAssetReferenceSummary reflux_asset_report(
        std::string collection_key,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionAssetReferenceSummary reflux_collection_asset_report(
        std::string collection_key,
        std::string source_bin_id,
        const TimelineAssetReferenceQuery& asset_query) const;
    TimelineCollectionPlacementReport reflux_collection_report(
        std::string collection_key = {},
        std::string source_bin_id = {},
        bool include_journal = true) const;

    TimelineAssetReferenceSummary asset_report(
        const TimelineAssetReferenceQuery& query) const;
    std::vector<TimelinePlacementLogEntry> clip_log(const StableId& clip_id) const;
    std::vector<TimelinePlacementLogEntry> batch_log(const StableId& batch_id) const;
    std::vector<TimelinePlacementLogEntry> asset_log(
        const TimelineAssetReferenceQuery& query) const;
    std::vector<TimelinePlacementLogEntry> collection_log(
        const TimelineCollectionReferenceQuery& query) const;
    std::vector<TimelinePlacementLogEntry> exact_collection_log(
        ::hola::timeline::CollectionKind kind,
        std::string collection_key = {},
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> bin_collection_log(
        std::string source_bin_id) const;
    std::vector<TimelinePlacementLogEntry> bin_group_collection_log(
        std::string origin_group_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> candidate_collection_log(
        std::string candidate_set_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> shooting_day_collection_log(
        std::string shooting_day_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> camera_angle_collection_log(
        std::string camera_angle_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> character_collection_log(
        std::string character_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> version_collection_log(
        std::string version_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> tag_collection_log(
        std::vector<std::string> tags,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> review_round_collection_log(
        std::string review_round_id,
        std::string source_bin_id = {}) const;
    std::vector<TimelinePlacementLogEntry> reflux_collection_log(
        std::string collection_key = {},
        std::string source_bin_id = {}) const;
    const std::vector<TimelinePlacementLogEntry>& journal() const;

    TimelineIngressSession& session() { return session_; }
    const TimelineIngressSession& session() const { return session_; }

private:
    ::hola::timeline::AssetIngress* ingress_ = nullptr;
    TimelineIngressSession session_;
    ::hola::timeline::CollectionReferenceView reference_view_;
};

} // namespace hola::editing
