#include "hola/editing/timeline_ingress.h"

namespace hola::editing {
namespace {

constexpr const char* kDomain = "editing.timeline_ingress";

::hola::timeline::TrackDomain to_ingress_track_domain(SelectionTrackDomain domain) {
    return domain == SelectionTrackDomain::Audio
        ? ::hola::timeline::TrackDomain::Audio
        : ::hola::timeline::TrackDomain::Video;
}

::hola::timeline::TimelineLane preferred_replace_lane(
    const ::hola::timeline::PlacementItem& item) {
    return item.candidate_only && !item.adopted
        ? ::hola::timeline::TimelineLane::Candidate
        : ::hola::timeline::TimelineLane::Adopted;
}

Status replace_preflight_error(
    const ::hola::timeline::BatchPlacementPreflightItem& item) {
    for (const auto& issue : item.validation.issues) {
        if (issue.severity == ::hola::timeline::ValidationSeverity::Error) {
            return Status::failed_precondition(
                "Ingress replacement preflight rejected the imported item: "
                    + issue.message,
                kDomain);
        }
    }

    return Status::failed_precondition(
        "Ingress replacement preflight rejected the imported item",
        kDomain);
}

Result<EditToolReplaceIngressClipRequest> prepare_replace_request(
    const TimelineIngressSession& session,
    EditTools& tools,
    EditToolReplaceIngressClipRequest request) {
    ::hola::Sequence* sequence = tools.sequence();
    if (!sequence) {
        return Status::failed_precondition(
            "Edit tools require a live sequence",
            kDomain);
    }

    ::hola::timeline::BatchPlacementRequest preflight_request;
    preflight_request.sequence = sequence;
    preflight_request.mode = ::hola::timeline::PlacementMode::Append;
    preflight_request.name_conflicts =
        ::hola::timeline::NameConflictPolicy::RenameIncoming;
    preflight_request.version_conflicts =
        ::hola::timeline::VersionConflictPolicy::AllowParallel;
    preflight_request.duplicate_assets =
        ::hola::timeline::DuplicateAssetPolicy::AllowDuplicate;
    preflight_request.broken_links =
        ::hola::timeline::LinkFailurePolicy::CreateOfflinePlaceholder;
    preflight_request.prefer_proxy = true;
    preflight_request.keep_lane_separation = false;
    preflight_request.sequence_version_id = request.sequence_version_id;
    preflight_request.review_round_id = request.item.grouping.review_round_id;
    preflight_request.target.track_domain =
        to_ingress_track_domain(request.clip.track_domain);
    preflight_request.target.track_index = request.clip.track_index;
    preflight_request.target.create_track_if_missing = false;
    preflight_request.target.preferred_lane = preferred_replace_lane(request.item);
    preflight_request.items.push_back(request.item);

    auto preflight = session.preflight(preflight_request);
    if (!preflight.ok()) {
        return preflight.error();
    }
    if (preflight.value().items.empty()) {
        return Status::internal(
            "Ingress replacement preflight did not return an item preview",
            kDomain);
    }

    const auto& preview = preflight.value().items.front();
    if (!preview.validation.accepted
        || preview.disposition
            == ::hola::timeline::PlacementPreviewDisposition::Rejected) {
        return replace_preflight_error(preview);
    }

    if (request.item.content_kind != ::hola::timeline::PlacementContentKind::NestedSequence
        && preview.resolved_media_path.empty()) {
        return Status::failed_precondition(
            "Ingress replacement preflight did not resolve media for the imported item",
            kDomain);
    }

    request.resolved_media_path = preview.resolved_media_path;
    request.ingress_route = preview.ingress_route;
    return request;
}

bool imported_collection_refs_match(const ::hola::timeline::CollectionRef& lhs,
                                    const ::hola::timeline::CollectionRef& rhs) {
    return lhs.collection_id == rhs.collection_id
        && lhs.kind == rhs.kind
        && lhs.collection_key == rhs.collection_key
        && lhs.label == rhs.label
        && lhs.source_bin_id == rhs.source_bin_id;
}

bool imported_groupings_match(const ::hola::timeline::MaterialGrouping& lhs,
                              const ::hola::timeline::MaterialGrouping& rhs) {
    return imported_collection_refs_match(lhs.collection, rhs.collection)
        && lhs.origin_group_id == rhs.origin_group_id
        && lhs.origin_group_label == rhs.origin_group_label
        && lhs.shooting_day_id == rhs.shooting_day_id
        && lhs.camera_angle_id == rhs.camera_angle_id
        && lhs.character_id == rhs.character_id
        && lhs.version_id == rhs.version_id
        && lhs.version_order == rhs.version_order
        && lhs.review_round_id == rhs.review_round_id
        && lhs.tags == rhs.tags
        && lhs.candidate_set_id == rhs.candidate_set_id
        && lhs.candidate_set_label == rhs.candidate_set_label;
}

bool imported_specs_match(const ::hola::timeline::EditabilitySpec& lhs,
                          const ::hola::timeline::EditabilitySpec& rhs) {
    return lhs.editable == rhs.editable
        && lhs.locked == rhs.locked
        && lhs.allow_timeline_edit == rhs.allow_timeline_edit
        && lhs.spec_name == rhs.spec_name
        && lhs.spec_revision == rhs.spec_revision
        && lhs.width == rhs.width
        && lhs.height == rhs.height
        && lhs.frame_rate == rhs.frame_rate;
}

bool imported_identities_match(const ::hola::timeline::MaterialIdentity& lhs,
                               const ::hola::timeline::MaterialIdentity& rhs) {
    return lhs.asset_id == rhs.asset_id
        && lhs.asset_key == rhs.asset_key
        && lhs.display_name == rhs.display_name
        && lhs.source_path == rhs.source_path
        && lhs.proxy_path == rhs.proxy_path
        && lhs.checksum == rhs.checksum;
}

bool imported_items_match(const ::hola::timeline::PlacementItem& lhs,
                          const ::hola::timeline::PlacementItem& rhs) {
    return imported_identities_match(lhs.identity, rhs.identity)
        && imported_groupings_match(lhs.grouping, rhs.grouping)
        && imported_specs_match(lhs.spec, rhs.spec)
        && lhs.source_in == rhs.source_in
        && lhs.source_out == rhs.source_out
        && lhs.preferred_duration == rhs.preferred_duration
        && lhs.content_kind == rhs.content_kind
        && lhs.nested_sequence == rhs.nested_sequence
        && lhs.candidate_only == rhs.candidate_only
        && lhs.adopted == rhs.adopted
        && lhs.is_reflux == rhs.is_reflux;
}

Result<::hola::timeline::PlacementItem> preview_imported_item(
    const TimelineCollectionAssetReferenceSummary& summary,
    TimelineCollectionReferenceImportOptions import_options) {
    auto imported =
        ::hola::timeline::select_collection_asset_import(summary,
                                                         import_options);
    if (!imported.ok()) {
        return imported.error();
    }
    return std::move(imported.value().item);
}

Result<std::vector<TimelineCollectionAssetReferenceSummary>>
dedupe_import_summaries(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    TimelineCollectionReferenceImportOptions import_options) {
    std::vector<TimelineCollectionAssetReferenceSummary> unique_summaries;
    std::vector<::hola::timeline::PlacementItem> imported_items;
    unique_summaries.reserve(summaries.size());
    imported_items.reserve(summaries.size());

    for (const auto& summary : summaries) {
        auto preview = preview_imported_item(summary, import_options);
        if (!preview.ok()) {
            return preview.error();
        }

        bool duplicate = false;
        for (const auto& imported_item : imported_items) {
            if (imported_items_match(imported_item, preview.value())) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }

        imported_items.push_back(preview.value());
        unique_summaries.push_back(summary);
    }

    return unique_summaries;
}

Result<TimelineCollectionPlacementBuilder> make_collection_builder_from_report(
    const TimelineCollectionPlacementReport& report,
    TimelineCollectionReferenceImportOptions import_options) {
    TimelineCollectionPlacementBuilder builder;
    auto add_result = builder.add_collection_report(report, import_options);
    if (!add_result.ok()) {
        return add_result.error();
    }
    return builder;
}

Result<TimelineCollectionPlacementBuilder> make_collection_builder_from_summary(
    const TimelineCollectionAssetReferenceSummary& summary,
    TimelineCollectionReferenceImportOptions import_options) {
    TimelineCollectionPlacementBuilder builder;
    auto add_result = builder.add_collection_asset_summary(summary, import_options);
    if (!add_result.ok()) {
        return add_result.error();
    }
    return builder;
}

Result<TimelineCollectionPlacementBuilder> make_collection_builder_from_summaries(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    TimelineCollectionReferenceImportOptions import_options) {
    if (summaries.empty()) {
        return Status::invalid_argument(
            "At least one collection asset summary is required",
            kDomain);
    }

    auto unique_summaries = dedupe_import_summaries(summaries, import_options);
    if (!unique_summaries.ok()) {
        return unique_summaries.error();
    }

    TimelineCollectionPlacementBuilder builder;
    auto add_result =
        builder.add_collection_asset_summaries(unique_summaries.value(),
                                               import_options);
    if (!add_result.ok()) {
        return add_result.error();
    }
    return builder;
}

bool empty_report_collection_seeds_match(
    const TimelineCollectionPlacementReport& lhs,
    const TimelineCollectionPlacementReport& rhs) {
    return lhs.collection.collection_id == rhs.collection.collection_id
        && lhs.collection.kind == rhs.collection.kind
        && lhs.collection.collection_key == rhs.collection.collection_key
        && lhs.collection.collection_label == rhs.collection.collection_label
        && lhs.collection.source_bin_id == rhs.collection.source_bin_id
        && lhs.collection.version_order == rhs.collection.version_order;
}

Result<TimelineCollectionPlacementBuilder> make_collection_builder_from_reports(
    const std::vector<TimelineCollectionPlacementReport>& reports,
    TimelineCollectionReferenceImportOptions import_options) {
    if (reports.empty()) {
        return Status::invalid_argument(
            "At least one collection report is required",
            kDomain);
    }

    std::vector<TimelineCollectionAssetReferenceSummary> summaries;
    const TimelineCollectionPlacementReport* empty_seed = nullptr;
    for (const auto& report : reports) {
        if (report.assets.empty()) {
            if (!empty_seed) {
                empty_seed = &report;
            } else if (!empty_report_collection_seeds_match(*empty_seed, report)) {
                return Status::invalid_argument(
                    "Multiple empty collection queries cannot seed one timeline builder",
                    kDomain);
            }
            continue;
        }

        summaries.insert(summaries.end(), report.assets.begin(), report.assets.end());
    }

    if (!summaries.empty()) {
        return make_collection_builder_from_summaries(summaries, import_options);
    }

    return make_collection_builder_from_report(*empty_seed, import_options);
}

} // namespace

TimelineCollectionIngressSession::TimelineCollectionIngressSession(
    ::hola::timeline::AssetIngress& ingress,
    EditHistory* history,
    TimelineIngressValidationProfile profile)
    : ingress_(&ingress)
    , session_(ingress, history, profile)
    , reference_view_(ingress) {}

Result<TimelineCollectionPlacementBuilder>
TimelineCollectionIngressSession::make_builder(
    const TimelineCollectionPlacementReport& report,
    TimelineCollectionReferenceImportOptions import_options) const {
    return make_collection_builder_from_report(report, import_options);
}

Result<TimelineCollectionPlacementBuilder>
TimelineCollectionIngressSession::make_builder(
    const TimelineCollectionAssetReferenceSummary& summary,
    TimelineCollectionReferenceImportOptions import_options) const {
    return make_collection_builder_from_summary(summary, import_options);
}

Result<TimelineCollectionPlacementBuilder>
TimelineCollectionIngressSession::make_builder(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    TimelineCollectionReferenceImportOptions import_options) const {
    return make_collection_builder_from_summaries(summaries, import_options);
}

Result<TimelineCollectionPlacementBuilder>
TimelineCollectionIngressSession::make_builder(
    const TimelineCollectionReferenceQuery& query,
    TimelineCollectionReferenceImportOptions import_options) const {
    return make_builder(collection_report(query, false), import_options);
}

Result<TimelineCollectionPlacementBuilder>
TimelineCollectionIngressSession::make_builder(
    const std::vector<TimelineCollectionReferenceQuery>& queries,
    TimelineCollectionReferenceImportOptions import_options) const {
    if (queries.empty()) {
        return Status::invalid_argument(
            "At least one collection query is required",
            kDomain);
    }

    std::vector<TimelineCollectionPlacementReport> reports;
    reports.reserve(queries.size());
    for (const auto& query : queries) {
        reports.push_back(collection_report(query, false));
    }

    return make_collection_builder_from_reports(reports, import_options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    const TimelineCollectionPlacementBuilder& builder,
    const TimelineCollectionPlacementBuildOptions& options) const {
    return builder.build(options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    const TimelineCollectionPlacementReport& report,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto builder = make_builder(report, import_options);
    if (!builder.ok()) {
        return builder.error();
    }
    return build_request(builder.value(), options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    const TimelineCollectionAssetReferenceSummary& summary,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto builder = make_builder(summary, import_options);
    if (!builder.ok()) {
        return builder.error();
    }
    return build_request(builder.value(), options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto builder = make_builder(summaries, import_options);
    if (!builder.ok()) {
        return builder.error();
    }
    return build_request(builder.value(), options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    const TimelineCollectionReferenceQuery& query,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto builder = make_builder(query, import_options);
    if (!builder.ok()) {
        return builder.error();
    }
    return build_request(builder.value(), options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    const std::vector<TimelineCollectionReferenceQuery>& queries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto builder = make_builder(queries, import_options);
    if (!builder.ok()) {
        return builder.error();
    }
    return build_request(builder.value(), options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    TimelineCollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    return build_request(make_exact_collection_query(kind,
                                                     std::move(collection_key),
                                                     std::move(source_bin_id)),
                         options,
                         import_options);
}

Result<::hola::timeline::BatchPlacementRequest>
TimelineCollectionIngressSession::build_request(
    std::vector<std::string> exact_tags,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    return build_request(make_exact_tag_collection_query(std::move(exact_tags),
                                                         std::move(source_bin_id)),
                         options,
                         import_options);
}

Result<EditToolReplaceIngressClipRequest>
TimelineCollectionIngressSession::build_replace_request(
    const EditToolClipRef& clip,
    const TimelineCollectionAssetReferenceSummary& summary,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto imported =
        ::hola::timeline::select_collection_asset_import(summary,
                                                         import_options);
    if (!imported.ok()) {
        return imported.error();
    }

    auto selection = std::move(imported.value());
    EditToolReplaceIngressClipRequest request;
    request.clip = clip;
    request.item = std::move(selection.item);
    request.resolved_media_path = std::move(selection.resolved_media_path);
    request.sequence_version_id = std::move(selection.sequence_version_id);
    request.ingress_route = std::move(selection.ingress_route);
    return request;
}

Result<EditToolReplaceIngressClipRequest>
TimelineCollectionIngressSession::build_replace_request(
    const EditToolClipRef& clip,
    const TimelineCollectionReferenceQuery& collection_query,
    const TimelineAssetReferenceQuery& asset_query,
    TimelineCollectionReferenceImportOptions import_options) const {
    return build_replace_request(clip,
                                 collection_asset_report(collection_query,
                                                         asset_query),
                                 import_options);
}

Result<EditToolResult> TimelineCollectionIngressSession::replace_ingress_clip(
    EditTools& tools,
    const EditToolClipRef& clip,
    const TimelineCollectionAssetReferenceSummary& summary,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_replace_request(clip, summary, import_options);
    if (!request.ok()) {
        return request.error();
    }
    auto prepared = prepare_replace_request(session_, tools, request.value());
    if (!prepared.ok()) {
        return prepared.error();
    }
    return tools.replace_ingress_clip(prepared.value());
}

Result<EditToolResult> TimelineCollectionIngressSession::replace_ingress_clip(
    EditTools& tools,
    const EditToolClipRef& clip,
    const TimelineCollectionReferenceQuery& collection_query,
    const TimelineAssetReferenceQuery& asset_query,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_replace_request(clip,
                                         collection_query,
                                         asset_query,
                                         import_options);
    if (!request.ok()) {
        return request.error();
    }
    auto prepared = prepare_replace_request(session_, tools, request.value());
    if (!prepared.ok()) {
        return prepared.error();
    }
    return tools.replace_ingress_clip(prepared.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const TimelineCollectionPlacementBuilder& builder,
    const TimelineCollectionPlacementBuildOptions& options) const {
    auto request = builder.build(options);
    if (!request.ok()) {
        return request.error();
    }
    return plan(request.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const ::hola::timeline::BatchPlacementRequest& request) const {
    return session_.preflight(request);
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const TimelineCollectionPlacementReport& report,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(report, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return plan(request.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const TimelineCollectionAssetReferenceSummary& summary,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(summary, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return plan(request.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const TimelineCollectionReferenceQuery& query,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(query, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return plan(request.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(summaries, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return plan(request.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    const std::vector<TimelineCollectionReferenceQuery>& queries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(queries, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return plan(request.value());
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    TimelineCollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    return plan(make_exact_collection_query(kind,
                                            std::move(collection_key),
                                            std::move(source_bin_id)),
                options,
                import_options);
}

Result<TimelineCollectionPlacementPlan>
TimelineCollectionIngressSession::plan(
    std::vector<std::string> exact_tags,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    return plan(make_exact_tag_collection_query(std::move(exact_tags),
                                                std::move(source_bin_id)),
                options,
                import_options);
}

Result<void> TimelineCollectionIngressSession::register_sequence(
    ::hola::Sequence& sequence,
    std::string sequence_version_id,
    std::string review_round_id) {
    if (!ingress_) {
        return Status::failed_precondition(
            "Timeline collection ingress session is not attached",
            kDomain);
    }
    return ingress_->register_sequence(sequence,
                                       std::move(sequence_version_id),
                                       std::move(review_round_id));
}

bool TimelineCollectionIngressSession::is_sequence_registered(u64 sequence_uid) const {
    return ingress_ && ingress_->is_sequence_registered(sequence_uid);
}

void TimelineCollectionIngressSession::unregister_sequence(u64 sequence_uid) {
    if (!ingress_) {
        return;
    }
    ingress_->unregister_sequence(sequence_uid);
}

void TimelineCollectionIngressSession::clear_sequence_registry() {
    if (!ingress_) {
        return;
    }
    ingress_->clear_registrations();
}

Result<size_t> TimelineCollectionIngressSession::prime_sequence_registry(
    const TimelineSequenceManager& manager) {
    if (!ingress_) {
        return Status::failed_precondition(
            "Timeline collection ingress session is not attached",
            kDomain);
    }

    const auto live_sequences = manager.all();

    size_t registered_count = 0;
    for (auto* sequence : live_sequences) {
        if (!sequence || ingress_->is_sequence_registered(sequence->uid())) {
            continue;
        }

        auto register_result = register_sequence(*sequence);
        if (!register_result.ok()) {
            return register_result.error();
        }
        ++registered_count;
    }

    return registered_count;
}

Result<size_t> TimelineCollectionIngressSession::sync_sequence_registry(
    const TimelineSequenceManager& manager) {
    if (!ingress_) {
        return Status::failed_precondition(
            "Timeline collection ingress session is not attached",
            kDomain);
    }
    const auto live_sequences = manager.all();

    size_t synced_count = 0;
    for (u64 registered_uid : ingress_->registered_sequence_uids()) {
        if (manager.contains(registered_uid)) {
            continue;
        }

        ingress_->unregister_sequence(registered_uid);
        ++synced_count;
    }

    for (auto* sequence : live_sequences) {
        if (!sequence || ingress_->is_sequence_registered(sequence->uid())) {
            continue;
        }

        auto register_result = register_sequence(*sequence);
        if (!register_result.ok()) {
            return register_result.error();
        }
        ++synced_count;
    }

    return synced_count;
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const TimelineCollectionPlacementBuilder& builder,
    const TimelineCollectionPlacementBuildOptions& options) const {
    auto request = builder.build(options);
    if (!request.ok()) {
        return request.error();
    }
    return preflight(request.value());
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const TimelineCollectionPlacementReport& report,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(report, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return preflight(request.value());
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const TimelineCollectionAssetReferenceSummary& summary,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(summary, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return preflight(request.value());
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(summaries, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return preflight(request.value());
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const TimelineCollectionReferenceQuery& query,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(query, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return preflight(request.value());
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const std::vector<TimelineCollectionReferenceQuery>& queries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    auto request = build_request(queries, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return preflight(request.value());
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    TimelineCollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    return preflight(make_exact_collection_query(kind,
                                                 std::move(collection_key),
                                                 std::move(source_bin_id)),
                     options,
                     import_options);
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    std::vector<std::string> exact_tags,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) const {
    return preflight(make_exact_tag_collection_query(std::move(exact_tags),
                                                     std::move(source_bin_id)),
                     options,
                     import_options);
}

Result<TimelineIngressPreflightReport>
TimelineCollectionIngressSession::preflight(
    const ::hola::timeline::BatchPlacementRequest& request) const {
    return session_.preflight(request);
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const TimelineCollectionPlacementBuilder& builder,
    const TimelineCollectionPlacementBuildOptions& options) {
    auto request = builder.build(options);
    if (!request.ok()) {
        return request.error();
    }
    return place(request.value());
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const TimelineCollectionPlacementReport& report,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    auto request = build_request(report, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return place(request.value());
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const TimelineCollectionAssetReferenceSummary& summary,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    auto request = build_request(summary, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return place(request.value());
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const std::vector<TimelineCollectionAssetReferenceSummary>& summaries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    auto request = build_request(summaries, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return place(request.value());
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const TimelineCollectionReferenceQuery& query,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    auto request = build_request(query, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return place(request.value());
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const std::vector<TimelineCollectionReferenceQuery>& queries,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    auto request = build_request(queries, options, import_options);
    if (!request.ok()) {
        return request.error();
    }
    return place(request.value());
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    TimelineCollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    return place(make_exact_collection_query(kind,
                                             std::move(collection_key),
                                             std::move(source_bin_id)),
                 options,
                 import_options);
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    std::vector<std::string> exact_tags,
    std::string source_bin_id,
    const TimelineCollectionPlacementBuildOptions& options,
    TimelineCollectionReferenceImportOptions import_options) {
    return place(make_exact_tag_collection_query(std::move(exact_tags),
                                                 std::move(source_bin_id)),
                 options,
                 import_options);
}

Result<::hola::timeline::BatchPlacementResult>
TimelineCollectionIngressSession::place(
    const ::hola::timeline::BatchPlacementRequest& request) {
    return session_.place(request);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::collection_report(
    const TimelineCollectionReferenceQuery& query,
    bool include_journal) const {
    return reference_view_.inspect_collection(query, include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::exact_collection_report(
    ::hola::timeline::CollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.exact_collection_report(kind,
                                                   std::move(collection_key),
                                                   std::move(source_bin_id),
                                                   include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::collection_asset_report(
    const TimelineCollectionReferenceQuery& collection_query,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.collection_asset_report(collection_query, asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::bin_report(
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.bin_report(std::move(source_bin_id), include_journal);
}

TimelineBinUsageReport
TimelineCollectionIngressSession::bin_usage_report(std::string source_bin_id) const {
    return reference_view_.bin_usage_report(std::move(source_bin_id));
}

TimelineBinUsageReport TimelineCollectionIngressSession::bin_usage_report(
    std::string source_bin_id,
    TimelineCollectionLaneScope lane_scope) const {
    return reference_view_.bin_usage_report(std::move(source_bin_id), lane_scope);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::bin_asset_report(
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.bin_asset_report(std::move(source_bin_id), asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::exact_collection_asset_report(
    ::hola::timeline::CollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.exact_collection_asset_report(kind,
                                                         std::move(collection_key),
                                                         std::move(source_bin_id),
                                                         asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::bin_collection_asset_report(
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.bin_collection_asset_report(std::move(source_bin_id),
                                                       asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::bin_collection_report(
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.bin_collection_report(std::move(source_bin_id),
                                                 include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::bin_group_report(
    std::string origin_group_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.bin_group_report(std::move(origin_group_id),
                                            std::move(source_bin_id),
                                            include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::bin_group_collection_report(
    std::string origin_group_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.bin_group_collection_report(
        std::move(origin_group_id),
        std::move(source_bin_id),
        include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::bin_group_asset_report(
    std::string origin_group_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.bin_group_asset_report(std::move(origin_group_id),
                                                  std::move(source_bin_id),
                                                  asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::bin_group_collection_asset_report(
    std::string origin_group_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.bin_group_collection_asset_report(
        std::move(origin_group_id),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::candidate_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.candidate_report(std::move(candidate_set_id),
                                            std::move(source_bin_id),
                                            include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::candidate_asset_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.candidate_asset_report(std::move(candidate_set_id),
                                                  std::move(source_bin_id),
                                                  asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::candidate_collection_asset_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.candidate_collection_asset_report(
        std::move(candidate_set_id),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::candidate_collection_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.candidate_collection_report(std::move(candidate_set_id),
                                                       std::move(source_bin_id),
                                                       include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::shooting_day_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.shooting_day_report(std::move(shooting_day_id),
                                               std::move(source_bin_id),
                                               include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::shooting_day_asset_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.shooting_day_asset_report(std::move(shooting_day_id),
                                                     std::move(source_bin_id),
                                                     asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::shooting_day_collection_asset_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.shooting_day_collection_asset_report(
        std::move(shooting_day_id),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::shooting_day_collection_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.shooting_day_collection_report(
        std::move(shooting_day_id),
        std::move(source_bin_id),
        include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::camera_angle_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.camera_angle_report(std::move(camera_angle_id),
                                               std::move(source_bin_id),
                                               include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::camera_angle_asset_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.camera_angle_asset_report(std::move(camera_angle_id),
                                                     std::move(source_bin_id),
                                                     asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::camera_angle_collection_asset_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.camera_angle_collection_asset_report(
        std::move(camera_angle_id),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::camera_angle_collection_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.camera_angle_collection_report(
        std::move(camera_angle_id),
        std::move(source_bin_id),
        include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::character_report(
    std::string character_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.character_report(std::move(character_id),
                                            std::move(source_bin_id),
                                            include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::character_asset_report(
    std::string character_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.character_asset_report(std::move(character_id),
                                                  std::move(source_bin_id),
                                                  asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::character_collection_asset_report(
    std::string character_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.character_collection_asset_report(
        std::move(character_id),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::character_collection_report(
    std::string character_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.character_collection_report(std::move(character_id),
                                                       std::move(source_bin_id),
                                                       include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::version_report(
    std::string version_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.version_report(std::move(version_id),
                                          std::move(source_bin_id),
                                          include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::version_asset_report(
    std::string version_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.version_asset_report(std::move(version_id),
                                                std::move(source_bin_id),
                                                asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::version_collection_asset_report(
    std::string version_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.version_collection_asset_report(std::move(version_id),
                                                           std::move(source_bin_id),
                                                           asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::version_collection_report(
    std::string version_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.version_collection_report(std::move(version_id),
                                                     std::move(source_bin_id),
                                                     include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::tag_report(
    std::string tag,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.tag_report(std::move(tag),
                                      std::move(source_bin_id),
                                      include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::tag_asset_report(
    std::string tag,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.tag_asset_report(std::move(tag),
                                            std::move(source_bin_id),
                                            asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::tag_collection_asset_report(
    std::vector<std::string> tags,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.tag_collection_asset_report(std::move(tags),
                                                       std::move(source_bin_id),
                                                       asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::tag_collection_report(
    std::vector<std::string> tags,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.tag_collection_report(std::move(tags),
                                                 std::move(source_bin_id),
                                                 include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::review_round_report(
    std::string review_round_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.review_round_report(std::move(review_round_id),
                                               std::move(source_bin_id),
                                               include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::review_round_asset_report(
    std::string review_round_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.review_round_asset_report(std::move(review_round_id),
                                                     std::move(source_bin_id),
                                                     asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::review_round_collection_asset_report(
    std::string review_round_id,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.review_round_collection_asset_report(
        std::move(review_round_id),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::review_round_collection_report(
    std::string review_round_id,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.review_round_collection_report(
        std::move(review_round_id),
        std::move(source_bin_id),
        include_journal);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::reflux_report(
    std::string collection_key,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.reflux_report(std::move(collection_key),
                                         std::move(source_bin_id),
                                         include_journal);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::reflux_asset_report(
    std::string collection_key,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.reflux_asset_report(std::move(collection_key),
                                               std::move(source_bin_id),
                                               asset_query);
}

TimelineCollectionAssetReferenceSummary
TimelineCollectionIngressSession::reflux_collection_asset_report(
    std::string collection_key,
    std::string source_bin_id,
    const TimelineAssetReferenceQuery& asset_query) const {
    return reference_view_.reflux_collection_asset_report(
        std::move(collection_key),
        std::move(source_bin_id),
        asset_query);
}

TimelineCollectionPlacementReport
TimelineCollectionIngressSession::reflux_collection_report(
    std::string collection_key,
    std::string source_bin_id,
    bool include_journal) const {
    return reference_view_.reflux_collection_report(std::move(collection_key),
                                                    std::move(source_bin_id),
                                                    include_journal);
}

TimelineAssetReferenceSummary
TimelineCollectionIngressSession::asset_report(
    const TimelineAssetReferenceQuery& query) const {
    return reference_view_.inspect_asset(query);
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::clip_log(const StableId& clip_id) const {
    return reference_view_.clip_log(clip_id);
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::batch_log(const StableId& batch_id) const {
    return reference_view_.batch_log(batch_id);
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::asset_log(
    const TimelineAssetReferenceQuery& query) const {
    return reference_view_.asset_log(query);
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::collection_log(
    const TimelineCollectionReferenceQuery& query) const {
    return reference_view_.collection_log(query);
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::exact_collection_log(
    ::hola::timeline::CollectionKind kind,
    std::string collection_key,
    std::string source_bin_id) const {
    return reference_view_.exact_collection_log(kind,
                                                std::move(collection_key),
                                                std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::bin_collection_log(
    std::string source_bin_id) const {
    return reference_view_.bin_collection_log(std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::bin_group_collection_log(
    std::string origin_group_id,
    std::string source_bin_id) const {
    return reference_view_.bin_group_collection_log(std::move(origin_group_id),
                                                    std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::candidate_collection_log(
    std::string candidate_set_id,
    std::string source_bin_id) const {
    return reference_view_.candidate_collection_log(std::move(candidate_set_id),
                                                    std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::shooting_day_collection_log(
    std::string shooting_day_id,
    std::string source_bin_id) const {
    return reference_view_.shooting_day_collection_log(std::move(shooting_day_id),
                                                       std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::camera_angle_collection_log(
    std::string camera_angle_id,
    std::string source_bin_id) const {
    return reference_view_.camera_angle_collection_log(std::move(camera_angle_id),
                                                       std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::character_collection_log(
    std::string character_id,
    std::string source_bin_id) const {
    return reference_view_.character_collection_log(std::move(character_id),
                                                    std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::version_collection_log(
    std::string version_id,
    std::string source_bin_id) const {
    return reference_view_.version_collection_log(std::move(version_id),
                                                  std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::tag_collection_log(
    std::vector<std::string> tags,
    std::string source_bin_id) const {
    return reference_view_.tag_collection_log(std::move(tags),
                                              std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::review_round_collection_log(
    std::string review_round_id,
    std::string source_bin_id) const {
    return reference_view_.review_round_collection_log(std::move(review_round_id),
                                                       std::move(source_bin_id));
}

std::vector<TimelinePlacementLogEntry>
TimelineCollectionIngressSession::reflux_collection_log(
    std::string collection_key,
    std::string source_bin_id) const {
    return reference_view_.reflux_collection_log(std::move(collection_key),
                                                 std::move(source_bin_id));
}

const std::vector<TimelinePlacementLogEntry>&
TimelineCollectionIngressSession::journal() const {
    return reference_view_.journal();
}

} // namespace hola::editing
