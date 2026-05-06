#include "hola/editing/timeline_ingress.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

using namespace hola;
using namespace hola::editing;
using namespace hola::timeline;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

template <typename T>
T require_value(Result<T> result, const std::string& context) {
    if (!result.ok()) {
        fail(context + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open file: " + path.string());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    require(out.good(), "failed to write file: " + path.string());
}

CollectionRef make_collection(CollectionKind kind,
                              std::string key,
                              std::string label,
                              std::string source_bin_id) {
    CollectionRef collection;
    collection.collection_id = StableId::generate();
    collection.kind = kind;
    collection.collection_key = std::move(key);
    collection.label = std::move(label);
    collection.source_bin_id = std::move(source_bin_id);
    return collection;
}

PlacementItem make_video_item(StableId asset_id,
                              std::string display_name,
                              const fs::path& source_path,
                              CollectionRef collection) {
    PlacementItem item;
    item.identity.asset_id = asset_id;
    item.identity.asset_key = asset_id.to_string();
    item.identity.display_name = std::move(display_name);
    item.identity.source_path = source_path.string();
    item.grouping.collection = std::move(collection);
    if (item.grouping.collection.kind == CollectionKind::CandidateSet) {
        item.grouping.candidate_set_id = item.grouping.collection.collection_key;
        item.grouping.candidate_set_label = item.grouping.collection.label;
    }
    item.spec.editable = true;
    item.spec.locked = false;
    item.spec.allow_timeline_edit = true;
    item.spec.spec_name = "video";
    item.spec.spec_revision = "r1";
    item.spec.width = 1920;
    item.spec.height = 1080;
    item.spec.frame_rate = Rational(24, 1);
    item.source_in = Rational(0);
    item.source_out = Rational(4, 1);
    item.preferred_duration = Rational(0);
    item.content_kind = PlacementContentKind::VideoClip;
    item.adopted = true;
    return item;
}

AssetInfo make_video_asset(const fs::path& source_path, std::string name) {
    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = std::move(name);
    asset.source_path = source_path.string();
    asset.media_type = "video";
    asset.width = 1920;
    asset.height = 1080;
    asset.frame_rate = 24.0;
    asset.duration_seconds = 4.0;
    return asset;
}

bool has_issue_code(const ValidationResult& result, ValidationCode code) {
    return std::any_of(result.issues.begin(), result.issues.end(),
                       [code](const ValidationIssue& issue) {
                           return issue.code == code;
                       });
}

SequenceSettings make_sequence_settings(std::string name) {
    SequenceSettings settings;
    settings.name = std::move(name);
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    return settings;
}

TrackNode* ensure_video_track(Sequence& sequence, std::string_view name) {
    const auto& tracks = sequence.timeline()->video_tracks();
    if (!tracks.empty() && tracks.front()) {
        return tracks.front().get();
    }
    return sequence.timeline()->add_video_track(std::string(name));
}

void add_nested_reference(Sequence& parent,
                          Sequence& child,
                          const Rational& in_point = Rational(0),
                          const Rational& out_point = Rational(5, 1)) {
    TrackNode* track = ensure_video_track(parent, parent.name() + " Track");
    auto nested = std::make_shared<NestedSequenceNode>();
    nested->set_sequence(&child);
    nested->set_in_point(in_point);
    nested->set_out_point(out_point);
    nested->set_media_in(Rational(0));
    nested->set_label(child.name());
    track->add_clip(nested);
}

void set_clip_editability(Sequence& sequence,
                          const StableId& clip_id,
                          const EditabilitySpec& spec) {
    auto apply_to_tracks = [&](auto& tracks) {
        for (const auto& track : tracks) {
            if (!track) {
                continue;
            }
            for (const auto& clip : track->clips()) {
                if (!clip || clip->stable_id() != clip_id) {
                    continue;
                }
                if (auto* asset_clip = dynamic_cast<AssetEntryClipNode*>(clip.get())) {
                    asset_clip->set_editability_spec(spec);
                    return true;
                }
                if (auto* sequence_clip = dynamic_cast<SequenceEntryClipNode*>(clip.get())) {
                    sequence_clip->set_editability_spec(spec);
                    return true;
                }
            }
        }
        return false;
    };

    if (apply_to_tracks(sequence.timeline()->video_tracks())
        || apply_to_tracks(sequence.timeline()->audio_tracks())) {
        return;
    }

    fail("failed to update clip editability");
}

void set_clip_registry_bindings(Sequence& sequence,
                                const StableId& clip_id,
                                const std::string& sequence_version_id,
                                const std::string& review_round_id) {
    auto apply_bindings = [&](auto* clip) {
        MaterialGrouping grouping;
        grouping.collection = clip->collection();
        grouping.origin_group_id = clip->origin_group_id();
        grouping.origin_group_label = clip->origin_group_label();
        grouping.shooting_day_id = clip->shooting_day_id();
        grouping.camera_angle_id = clip->camera_angle_id();
        grouping.character_id = clip->character_id();
        grouping.version_id = clip->version_id();
        grouping.version_order = clip->version_order();
        grouping.review_round_id = review_round_id;
        grouping.tags = clip->tags();
        grouping.candidate_set_id = clip->candidate_set_id();
        grouping.candidate_set_label = clip->candidate_set_label();
        clip->set_grouping(grouping);
        clip->set_sequence_version_id(sequence_version_id);
        return true;
    };

    auto apply_to_tracks = [&](auto& tracks) {
        for (const auto& track : tracks) {
            if (!track) {
                continue;
            }
            for (const auto& clip : track->clips()) {
                if (!clip || clip->stable_id() != clip_id) {
                    continue;
                }
                if (auto* asset_clip = dynamic_cast<AssetEntryClipNode*>(clip.get())) {
                    return apply_bindings(asset_clip);
                }
                if (auto* sequence_clip = dynamic_cast<SequenceEntryClipNode*>(clip.get())) {
                    return apply_bindings(sequence_clip);
                }
            }
        }
        return false;
    };

    if (apply_to_tracks(sequence.timeline()->video_tracks())
        || apply_to_tracks(sequence.timeline()->audio_tracks())) {
        return;
    }

    fail("failed to update clip registry bindings");
}

void require_matching_collection_asset_report(
    const TimelineCollectionAssetReferenceSummary& actual,
    const TimelineCollectionAssetReferenceSummary& expected,
    const std::string& context) {
    require(actual.asset_id == expected.asset_id,
            context + " asset id mismatch");
    require(actual.asset_key == expected.asset_key,
            context + " asset key mismatch");
    require(actual.source_path == expected.source_path,
            context + " source path mismatch");
    require(actual.proxy_path == expected.proxy_path,
            context + " proxy path mismatch");
    require(actual.clip_count == expected.clip_count,
            context + " clip count mismatch");
    require(actual.sequence_count == expected.sequence_count,
            context + " sequence count mismatch");
    require(actual.version_count == expected.version_count,
            context + " version count mismatch");
    require(actual.review_round_count == expected.review_round_count,
            context + " review-round count mismatch");
    require(actual.candidate_count == expected.candidate_count,
            context + " candidate count mismatch");
    require(actual.adopted_count == expected.adopted_count,
            context + " adopted count mismatch");
    require(actual.proxy_count == expected.proxy_count,
            context + " proxy count mismatch");
    require(actual.offline_placeholder_count == expected.offline_placeholder_count,
            context + " offline placeholder count mismatch");
    require(actual.sites.size() == expected.sites.size(),
            context + " site count mismatch");

    for (size_t index = 0; index < actual.sites.size(); ++index) {
        const auto& actual_site = actual.sites[index];
        const auto& expected_site = expected.sites[index];
        const std::string site_context =
            context + " site[" + std::to_string(index) + "]";
        require(actual_site.collection_kind == expected_site.collection_kind,
                site_context + " collection kind mismatch");
        require(actual_site.source_bin_id == expected_site.source_bin_id,
                site_context + " source bin mismatch");
        require(actual_site.origin_group_id == expected_site.origin_group_id,
                site_context + " group id mismatch");
        require(actual_site.candidate_set_id == expected_site.candidate_set_id,
                site_context + " candidate-set id mismatch");
        require(actual_site.shooting_day_id == expected_site.shooting_day_id,
                site_context + " shooting-day id mismatch");
        require(actual_site.camera_angle_id == expected_site.camera_angle_id,
                site_context + " camera-angle id mismatch");
        require(actual_site.character_id == expected_site.character_id,
                site_context + " character id mismatch");
        require(actual_site.version_id == expected_site.version_id,
                site_context + " version id mismatch");
        require(actual_site.version_order == expected_site.version_order,
                site_context + " version order mismatch");
        require(actual_site.sequence_version_id == expected_site.sequence_version_id,
                site_context + " sequence version mismatch");
        require(actual_site.review_round_id == expected_site.review_round_id,
                site_context + " review-round id mismatch");
        require(actual_site.source_path == expected_site.source_path,
                site_context + " source path mismatch");
        require(actual_site.source_in == expected_site.source_in,
                site_context + " source in mismatch");
        require(actual_site.source_out == expected_site.source_out,
                site_context + " source out mismatch");
        require(actual_site.preferred_duration == expected_site.preferred_duration,
                site_context + " preferred duration mismatch");
        require(actual_site.candidate == expected_site.candidate,
                site_context + " candidate flag mismatch");
        require(actual_site.adopted == expected_site.adopted,
                site_context + " adopted flag mismatch");
    }
}

void require_matching_collection_report(
    const TimelineCollectionPlacementReport& actual,
    const TimelineCollectionPlacementReport& expected,
    const std::string& context) {
    require(actual.collection.kind == expected.collection.kind,
            context + " collection kind mismatch");
    require(actual.collection.collection_key == expected.collection.collection_key,
            context + " collection key mismatch");
    require(actual.collection.source_bin_id == expected.collection.source_bin_id,
            context + " source bin mismatch");
    require(actual.collection.asset_count == expected.collection.asset_count,
            context + " asset count mismatch");
    require(actual.collection.clip_count == expected.collection.clip_count,
            context + " clip count mismatch");
    require(actual.collection.sequence_count == expected.collection.sequence_count,
            context + " sequence count mismatch");
    require(actual.collection.version_count == expected.collection.version_count,
            context + " version count mismatch");
    require(actual.collection.review_round_count == expected.collection.review_round_count,
            context + " review-round count mismatch");
    require(actual.collection.candidate_count == expected.collection.candidate_count,
            context + " candidate count mismatch");
    require(actual.collection.adopted_count == expected.collection.adopted_count,
            context + " adopted count mismatch");
    require(actual.collection.proxy_count == expected.collection.proxy_count,
            context + " proxy count mismatch");
    require(actual.collection.offline_placeholder_count
                == expected.collection.offline_placeholder_count,
            context + " offline placeholder count mismatch");
    require(actual.assets.size() == expected.assets.size(),
            context + " asset summary count mismatch");
    require(actual.journal.size() == expected.journal.size(),
            context + " journal count mismatch");
    require(actual.collection.sites.size() == expected.collection.sites.size(),
            context + " site count mismatch");

    for (size_t index = 0; index < actual.collection.sites.size(); ++index) {
        const auto& actual_site = actual.collection.sites[index];
        const auto& expected_site = expected.collection.sites[index];
        const std::string site_context =
            context + " site[" + std::to_string(index) + "]";
        require(actual_site.collection_kind == expected_site.collection_kind,
                site_context + " collection kind mismatch");
        require(actual_site.source_bin_id == expected_site.source_bin_id,
                site_context + " source bin mismatch");
        require(actual_site.origin_group_id == expected_site.origin_group_id,
                site_context + " group id mismatch");
        require(actual_site.candidate_set_id == expected_site.candidate_set_id,
                site_context + " candidate-set id mismatch");
        require(actual_site.shooting_day_id == expected_site.shooting_day_id,
                site_context + " shooting-day id mismatch");
        require(actual_site.camera_angle_id == expected_site.camera_angle_id,
                site_context + " camera-angle id mismatch");
        require(actual_site.character_id == expected_site.character_id,
                site_context + " character id mismatch");
        require(actual_site.version_id == expected_site.version_id,
                site_context + " version id mismatch");
        require(actual_site.review_round_id == expected_site.review_round_id,
                site_context + " review-round id mismatch");
        require(actual_site.source_in == expected_site.source_in,
                site_context + " source in mismatch");
        require(actual_site.source_out == expected_site.source_out,
                site_context + " source out mismatch");
        require(actual_site.preferred_duration == expected_site.preferred_duration,
                site_context + " preferred duration mismatch");
        require(actual_site.candidate == expected_site.candidate,
                site_context + " candidate flag mismatch");
        require(actual_site.adopted == expected_site.adopted,
                site_context + " adopted flag mismatch");
    }
}

void require_matching_log_entries(
    const std::vector<TimelinePlacementLogEntry>& actual,
    const std::vector<TimelinePlacementLogEntry>& expected,
    const std::string& context) {
    require(actual.size() == expected.size(),
            context + " log count mismatch");
    for (size_t index = 0; index < actual.size(); ++index) {
        const auto& actual_entry = actual[index];
        const auto& expected_entry = expected[index];
        const std::string entry_context =
            context + " log[" + std::to_string(index) + "]";
        require(actual_entry.log_id == expected_entry.log_id,
                entry_context + " log id mismatch");
        require(actual_entry.clip_id == expected_entry.clip_id,
                entry_context + " clip id mismatch");
        require(actual_entry.asset_id == expected_entry.asset_id,
                entry_context + " asset id mismatch");
        require(actual_entry.collection_kind == expected_entry.collection_kind,
                entry_context + " collection kind mismatch");
        require(actual_entry.collection_key == expected_entry.collection_key,
                entry_context + " collection key mismatch");
        require(actual_entry.source_bin_id == expected_entry.source_bin_id,
                entry_context + " source bin mismatch");
        require(actual_entry.preferred_duration == expected_entry.preferred_duration,
                entry_context + " preferred duration mismatch");
        require(actual_entry.action == expected_entry.action,
                entry_context + " action mismatch");
    }
}

void assert_timeline_ingress_session_flow(const fs::path& root) {
    const fs::path source_path = root / "media" / "timeline_ingress.mov";
    write_text(source_path, "timeline-ingress");

    Sequence sequence(make_sequence_settings("Ingress Session"));
    AssetIngress ingress;
    EditHistory history;

    TimelineIngressValidationProfile strict_profile;
    strict_profile.require_existing_media = true;
    strict_profile.prefer_proxy_when_source_missing = false;
    TimelineIngressSession strict_session(ingress, &history, strict_profile);

    BatchPlacementRequest invalid_request;
    invalid_request.sequence = &sequence;
    invalid_request.mode = PlacementMode::Append;
    invalid_request.target.position = Rational(0);
    invalid_request.sequence_version_id = "cut-strict";
    invalid_request.review_round_id = "review-strict";
    invalid_request.items.push_back(
        make_video_item(StableId::generate(),
                        "Missing Hero",
                        root / "missing" / "missing.mov",
                        make_collection(CollectionKind::Bin,
                                        "bin-main",
                                        "Main Bin",
                                        "bin-main")));

    const auto invalid_preflight =
        require_value(strict_session.preflight(invalid_request),
                      "strict ingress preflight");
    require(!invalid_preflight.accepted,
            "strict profile should reject missing media without a proxy");
    require(invalid_preflight.rejected_count == 1,
            "strict preflight rejected count mismatch");
    require(invalid_preflight.items.size() == 1,
            "strict preflight should expose one item");
    require(invalid_preflight.items[0].disposition
                == PlacementPreviewDisposition::Rejected,
            "strict preflight should reject the missing-media item");
    require(has_issue_code(invalid_preflight.items[0].validation,
                           ValidationCode::BrokenSourceLink),
            "strict profile should report a broken source link");

    const auto invalid_place =
        require_value(strict_session.place(invalid_request),
                      "strict ingress placement");
    require(invalid_place.placed.empty(),
            "strict placement should not place rejected items");
    require(invalid_place.skipped.size() == 1,
            "strict placement should skip the invalid item");
    require(history.count() == 0,
            "skipped-only placements should not record history annotations");

    TimelineIngressSession session(ingress, &history);

    BatchPlacementRequest request;
    request.sequence = &sequence;
    request.mode = PlacementMode::Append;
    request.target.position = Rational(0);
    request.sequence_version_id = "cut-main";
    request.review_round_id = "review-main";
    request.items.push_back(
        make_video_item(StableId::generate(),
                        "Hero Take",
                        source_path,
                        make_collection(CollectionKind::Bin,
                                        "bin-main",
                                        "Main Bin",
                                        "bin-main")));

    const auto preflight =
        require_value(session.preflight(request), "timeline ingress preflight");
    require(preflight.accepted, "timeline ingress preflight should succeed");
    require(preflight.accepted_count == 1,
            "timeline ingress accepted count mismatch");
    require(preflight.items.size() == 1,
            "timeline ingress preflight should expose one item");
    require(preflight.items[0].track_name == "Adopted Main Bin",
            "timeline ingress should resolve the adopted track name");

    const auto placed =
        require_value(session.place(request), "timeline ingress placement");
    require(placed.placed.size() == 1,
            "timeline ingress placement should place one item");
    require(placed.skipped.empty(),
            "timeline ingress placement should not skip the valid item");
    require(history.count() == 1,
            "successful placement should record one history annotation");

    const auto snapshots = history.snapshots();
    require(snapshots.size() == 1, "history snapshot count mismatch");
    require(snapshots[0].action_name == "timeline_ingest",
            "history action name mismatch");
    require(snapshots[0].description == "Placed 1 item(s) into Ingress Session",
            "history description mismatch");
}

void assert_collection_ingress_mixed_reference_reports(const fs::path& root) {
    const fs::path source_path =
        root / "media" / "collection_ingress_mixed_reference.mov";
    write_text(source_path, "collection-ingress-mixed-reference");

    Sequence adopted_sequence(make_sequence_settings("Mixed Adopted Sequence"));
    Sequence candidate_sequence(make_sequence_settings("Mixed Candidate Sequence"));
    Sequence import_sequence(make_sequence_settings("Mixed Import Sequence"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession session(ingress, &history);

    AssetInfo mixed_asset = make_video_asset(source_path, "Mixed Hero");

    CollectionPlacementBuilder adopted_builder;
    adopted_builder.set_bin_collection("bin-review", "Review Bin");
    adopted_builder.set_version("v-adopted", 2);
    auto adopted_add = adopted_builder.add_asset(mixed_asset);
    require(adopted_add.ok(),
            "mixed-reference adopted builder should accept the shared asset");

    TimelineCollectionPlacementBuildOptions adopted_options;
    adopted_options.sequence = &adopted_sequence;
    adopted_options.mode = PlacementMode::Append;
    adopted_options.sequence_version_id = "cut-adopted";
    adopted_options.review_round_id = "review-adopted";

    const auto adopted_place =
        require_value(session.place(adopted_builder, adopted_options),
                      "mixed-reference adopted placement");
    require(adopted_place.placed.size() == 1,
            "mixed-reference adopted placement should place one item");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-hero",
                                               "Hero Candidates",
                                               "bin-review");
    candidate_builder.set_version("v-candidate", 7);
    auto candidate_add = candidate_builder.add_asset(mixed_asset);
    require(candidate_add.ok(),
            "mixed-reference candidate builder should accept the shared asset");

    TimelineCollectionPlacementBuildOptions candidate_options;
    candidate_options.sequence = &candidate_sequence;
    candidate_options.mode = PlacementMode::Append;
    candidate_options.sequence_version_id = "cut-candidate";
    candidate_options.review_round_id = "review-candidate";

    const auto candidate_place =
        require_value(session.place(candidate_builder, candidate_options),
                      "mixed-reference candidate placement");
    require(candidate_place.placed.size() == 1,
            "mixed-reference candidate placement should place one item");

    TimelineAssetReferenceQuery asset_query;
    asset_query.asset_id = mixed_asset.id;
    const auto asset_report = session.asset_report(asset_query);
    require(asset_report.clip_count == 2,
            "mixed-reference asset report should expose two clips");
    require(asset_report.sequence_count == 2,
            "mixed-reference asset report should expose two sequences");
    require(asset_report.version_count == 2,
            "mixed-reference asset report should expose two clip versions");
    require(asset_report.review_round_count == 2,
            "mixed-reference asset report should expose two review rounds");
    require(asset_report.candidate_count == 1,
            "mixed-reference asset report should expose one candidate reference");
    require(asset_report.adopted_count == 1,
            "mixed-reference asset report should expose one adopted reference");
    require(asset_report.sites.size() == 2,
            "mixed-reference asset report should expose two reference sites");

    const auto adopted_site = std::find_if(
        asset_report.sites.begin(), asset_report.sites.end(),
        [](const AssetReferenceSite& site) {
            return site.collection_kind == CollectionKind::Bin
                && site.adopted
                && !site.candidate;
        });
    require(adopted_site != asset_report.sites.end(),
            "mixed-reference asset report should expose the adopted site");
    require(adopted_site->source_bin_id == "bin-review",
            "mixed-reference adopted site should preserve the source bin");
    require(adopted_site->version_id == "v-adopted",
            "mixed-reference adopted site should preserve the clip version id");
    require(adopted_site->sequence_version_id == "cut-adopted",
            "mixed-reference adopted site should preserve the batch sequence version id");
    require(adopted_site->review_round_id == "review-adopted",
            "mixed-reference adopted site should preserve the batch review round id");

    const auto candidate_site = std::find_if(
        asset_report.sites.begin(), asset_report.sites.end(),
        [](const AssetReferenceSite& site) {
            return site.collection_kind == CollectionKind::CandidateSet
                && site.candidate
                && !site.adopted;
        });
    require(candidate_site != asset_report.sites.end(),
            "mixed-reference asset report should expose the candidate site");
    require(candidate_site->source_bin_id == "bin-review",
            "mixed-reference candidate site should preserve the source bin");
    require(candidate_site->version_id == "v-candidate",
            "mixed-reference candidate site should preserve the clip version id");
    require(candidate_site->sequence_version_id == "cut-candidate",
            "mixed-reference candidate site should preserve the batch sequence version id");
    require(candidate_site->review_round_id == "review-candidate",
            "mixed-reference candidate site should preserve the batch review round id");
    require(adopted_site->sequence_uid != candidate_site->sequence_uid,
            "mixed-reference sites should remain attached to distinct sequences");

    const auto bin_report = session.bin_report("bin-review");
    require(bin_report.collection.asset_count == 1,
            "aggregated bin report should expose one asset across mixed references");
    require(bin_report.collection.clip_count == 2,
            "aggregated bin report should expose two clips across mixed references");
    require(bin_report.collection.sequence_count == 2,
            "aggregated bin report should expose two sequences across mixed references");
    require(bin_report.collection.version_count == 2,
            "aggregated bin report should expose two versions across mixed references");
    require(bin_report.collection.review_round_count == 2,
            "aggregated bin report should expose two review rounds across mixed references");
    require(bin_report.collection.candidate_count == 1,
            "aggregated bin report should expose one candidate reference");
    require(bin_report.collection.adopted_count == 1,
            "aggregated bin report should expose one adopted reference");

    const auto bin_usage_report = session.bin_usage_report("bin-review");
    require(bin_usage_report.bin.kind == CollectionKind::Bin,
            "bin usage report should stay scoped to the bin collection");
    require(bin_usage_report.bin.collection_key == "bin-review",
            "bin usage report should preserve the bin identity");
    require(bin_usage_report.bin.asset_count == bin_report.collection.asset_count,
            "bin usage report should preserve aggregated asset count");
    require(bin_usage_report.bin.clip_count == bin_report.collection.clip_count,
            "bin usage report should preserve aggregated clip count");
    require(bin_usage_report.bin.sequence_count == bin_report.collection.sequence_count,
            "bin usage report should preserve aggregated sequence count");
    require(bin_usage_report.bin.version_count == bin_report.collection.version_count,
            "bin usage report should preserve aggregated version count");
    require(bin_usage_report.bin.review_round_count
                == bin_report.collection.review_round_count,
            "bin usage report should preserve aggregated review-round count");
    require(bin_usage_report.assets.size() == 1,
            "bin usage report should expose one asset summary");
    require(bin_usage_report.assets[0].asset_id == mixed_asset.id,
            "bin usage report should preserve the asset identity");
    require(bin_usage_report.assets[0].sequence_count == 2,
            "bin usage report should expose the sequence usage count");
    require(bin_usage_report.assets[0].version_count == 2,
            "bin usage report should expose the version usage count");
    require(bin_usage_report.assets[0].review_round_count == 2,
            "bin usage report should expose the review-round usage count");
    require(bin_usage_report.assets[0].candidate_count == 1,
            "bin usage report should preserve candidate usage");
    require(bin_usage_report.assets[0].adopted_count == 1,
            "bin usage report should preserve adopted usage");

    const auto candidate_bin_usage =
        session.bin_usage_report("bin-review", CollectionLaneScope::CandidateOnly);
    require(candidate_bin_usage.bin.kind == CollectionKind::Bin,
            "candidate lane bin usage should remain bin-scoped");
    require(candidate_bin_usage.bin.asset_count == 1,
            "candidate lane bin usage should keep the shared asset");
    require(candidate_bin_usage.bin.clip_count == 1,
            "candidate lane bin usage should isolate the candidate clip");
    require(candidate_bin_usage.bin.sequence_count == 1,
            "candidate lane bin usage should isolate one sequence");
    require(candidate_bin_usage.bin.version_count == 1,
            "candidate lane bin usage should isolate one version");
    require(candidate_bin_usage.bin.review_round_count == 1,
            "candidate lane bin usage should isolate one review round");
    require(candidate_bin_usage.bin.candidate_count == 1,
            "candidate lane bin usage should keep candidate usage");
    require(candidate_bin_usage.bin.adopted_count == 0,
            "candidate lane bin usage should exclude adopted usage");
    require(candidate_bin_usage.collections.size() == 1,
            "candidate lane bin usage should expose one filtered collection");
    require(candidate_bin_usage.collections[0].kind == CollectionKind::CandidateSet,
            "candidate lane bin usage should keep the candidate collection");
    require(candidate_bin_usage.assets.size() == 1,
            "candidate lane bin usage should expose one filtered asset summary");
    require(candidate_bin_usage.assets[0].candidate_count == 1,
            "candidate lane bin usage asset summary should keep candidate usage");
    require(candidate_bin_usage.assets[0].adopted_count == 0,
            "candidate lane bin usage asset summary should exclude adopted usage");
    require(candidate_bin_usage.assets[0].sites.size() == 1,
            "candidate lane bin usage asset summary should expose one site");
    require(candidate_bin_usage.assets[0].sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate lane bin usage asset site should stay attached to the candidate collection");

    const auto bin_asset_report =
        session.bin_asset_report("bin-review", asset_query);
    require(bin_asset_report.asset_id == mixed_asset.id,
            "bin-scoped asset report should resolve the requested asset");
    require(bin_asset_report.clip_count == 2,
            "bin-scoped asset report should expose two clips");
    require(bin_asset_report.sequence_count == 2,
            "bin-scoped asset report should expose two sequences");
    require(bin_asset_report.version_count == 2,
            "bin-scoped asset report should expose two versions");
    require(bin_asset_report.review_round_count == 2,
            "bin-scoped asset report should expose two review rounds");
    require(bin_asset_report.candidate_count == 1,
            "bin-scoped asset report should expose one candidate reference");
    require(bin_asset_report.adopted_count == 1,
            "bin-scoped asset report should expose one adopted reference");
    require(bin_asset_report.sites.size() == 2,
            "bin-scoped asset report should expose two scoped sites");

    auto candidate_bin_query = dimension_collection_query(CollectionKind::Bin,
                                                          "bin-review");
    candidate_bin_query.lane_scope = CollectionLaneScope::CandidateOnly;
    const auto candidate_bin_report =
        session.collection_report(candidate_bin_query, false);
    require(candidate_bin_report.collection.kind == CollectionKind::Bin,
            "candidate lane collection report should remain bin-scoped");
    require(candidate_bin_report.collection.asset_count == 1,
            "candidate lane collection report should keep the shared asset");
    require(candidate_bin_report.collection.clip_count == 1,
            "candidate lane collection report should isolate the candidate clip");
    require(candidate_bin_report.collection.sequence_count == 1,
            "candidate lane collection report should isolate one sequence");
    require(candidate_bin_report.collection.version_count == 1,
            "candidate lane collection report should isolate one version");
    require(candidate_bin_report.collection.review_round_count == 1,
            "candidate lane collection report should isolate one review round");
    require(candidate_bin_report.collection.candidate_count == 1,
            "candidate lane collection report should keep candidate usage");
    require(candidate_bin_report.collection.adopted_count == 0,
            "candidate lane collection report should exclude adopted usage");
    require(candidate_bin_report.collection.sites.size() == 1,
            "candidate lane collection report should expose one site");
    require(candidate_bin_report.collection.sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate lane collection report should point at the candidate collection");
    require(candidate_bin_report.collection.sites[0].candidate,
            "candidate lane collection report should keep candidate state");
    require(!candidate_bin_report.collection.sites[0].adopted,
            "candidate lane collection report should clear adopted state");
    require(candidate_bin_report.assets.size() == 1,
            "candidate lane collection report should expose one asset summary");
    const auto candidate_bin_asset_report =
        session.collection_asset_report(candidate_bin_query, asset_query);
    require_matching_collection_asset_report(candidate_bin_asset_report,
                                             candidate_bin_report.assets[0],
                                             "candidate lane asset report parity");
    const auto candidate_bin_logs = session.collection_log(candidate_bin_query);
    require(candidate_bin_logs.size() == 1,
            "candidate lane collection log should isolate one placement record");
    require(candidate_bin_logs[0].candidate,
            "candidate lane collection log should keep candidate state");
    require(!candidate_bin_logs[0].adopted,
            "candidate lane collection log should clear adopted state");
    require(candidate_bin_logs[0].collection_kind == CollectionKind::CandidateSet,
            "candidate lane collection log should stay attached to the candidate collection");

    auto adopted_bin_query = dimension_collection_query(CollectionKind::Bin,
                                                        "bin-review");
    adopted_bin_query.lane_scope = CollectionLaneScope::AdoptedOnly;
    const auto adopted_bin_report =
        session.collection_report(adopted_bin_query, false);
    require(adopted_bin_report.collection.kind == CollectionKind::Bin,
            "adopted lane collection report should remain bin-scoped");
    require(adopted_bin_report.collection.asset_count == 1,
            "adopted lane collection report should keep the shared asset");
    require(adopted_bin_report.collection.clip_count == 1,
            "adopted lane collection report should isolate the adopted clip");
    require(adopted_bin_report.collection.sequence_count == 1,
            "adopted lane collection report should isolate one sequence");
    require(adopted_bin_report.collection.version_count == 1,
            "adopted lane collection report should isolate one version");
    require(adopted_bin_report.collection.review_round_count == 1,
            "adopted lane collection report should isolate one review round");
    require(adopted_bin_report.collection.candidate_count == 0,
            "adopted lane collection report should exclude candidate usage");
    require(adopted_bin_report.collection.adopted_count == 1,
            "adopted lane collection report should keep adopted usage");
    require(adopted_bin_report.collection.sites.size() == 1,
            "adopted lane collection report should expose one site");
    require(adopted_bin_report.collection.sites[0].collection_kind
                == CollectionKind::Bin,
            "adopted lane collection report should stay attached to the formal bin");
    require(!adopted_bin_report.collection.sites[0].candidate,
            "adopted lane collection report should clear candidate state");
    require(adopted_bin_report.collection.sites[0].adopted,
            "adopted lane collection report should keep adopted state");
    require(adopted_bin_report.assets.size() == 1,
            "adopted lane collection report should expose one asset summary");
    const auto adopted_bin_asset_report =
        session.collection_asset_report(adopted_bin_query, asset_query);
    require_matching_collection_asset_report(adopted_bin_asset_report,
                                             adopted_bin_report.assets[0],
                                             "adopted lane asset report parity");
    const auto adopted_bin_logs = session.collection_log(adopted_bin_query);
    require(adopted_bin_logs.size() == 1,
            "adopted lane collection log should isolate one placement record");
    require(!adopted_bin_logs[0].candidate,
            "adopted lane collection log should clear candidate state");
    require(adopted_bin_logs[0].adopted,
            "adopted lane collection log should keep adopted state");
    require(adopted_bin_logs[0].collection_kind == CollectionKind::Bin,
            "adopted lane collection log should stay attached to the formal bin");

    const auto adopted_bin_usage =
        session.bin_usage_report("bin-review", CollectionLaneScope::AdoptedOnly);
    require(adopted_bin_usage.bin.kind == CollectionKind::Bin,
            "adopted lane bin usage should remain bin-scoped");
    require(adopted_bin_usage.bin.asset_count == 1,
            "adopted lane bin usage should keep the shared asset");
    require(adopted_bin_usage.bin.clip_count == 1,
            "adopted lane bin usage should isolate the adopted clip");
    require(adopted_bin_usage.bin.sequence_count == 1,
            "adopted lane bin usage should isolate one sequence");
    require(adopted_bin_usage.bin.version_count == 1,
            "adopted lane bin usage should isolate one version");
    require(adopted_bin_usage.bin.review_round_count == 1,
            "adopted lane bin usage should isolate one review round");
    require(adopted_bin_usage.bin.candidate_count == 0,
            "adopted lane bin usage should exclude candidate usage");
    require(adopted_bin_usage.bin.adopted_count == 1,
            "adopted lane bin usage should keep adopted usage");
    require(adopted_bin_usage.collections.size() == 1,
            "adopted lane bin usage should expose one filtered collection");
    require(adopted_bin_usage.collections[0].kind == CollectionKind::Bin,
            "adopted lane bin usage should keep the formal bin collection");
    require(adopted_bin_usage.assets.size() == 1,
            "adopted lane bin usage should expose one filtered asset summary");
    require(adopted_bin_usage.assets[0].candidate_count == 0,
            "adopted lane bin usage asset summary should exclude candidate usage");
    require(adopted_bin_usage.assets[0].adopted_count == 1,
            "adopted lane bin usage asset summary should keep adopted usage");
    require(adopted_bin_usage.assets[0].sites.size() == 1,
            "adopted lane bin usage asset summary should expose one site");
    require(adopted_bin_usage.assets[0].sites[0].collection_kind == CollectionKind::Bin,
            "adopted lane bin usage asset site should stay attached to the formal bin");

    CollectionPlacementBuilder default_import_builder;
    auto default_import_add =
        default_import_builder.add_collection_asset_summary(bin_asset_report);
    require(default_import_add.ok(),
            "default mixed-reference import should accept the asset summary");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &import_sequence;
    import_options.mode = PlacementMode::Append;

    const auto default_import_request =
        require_value(session.build_request(default_import_builder, import_options),
                      "default mixed-reference import build_request");
    require(default_import_request.items.size() == 1,
            "default mixed-reference import should build one item");
    require(default_import_request.items[0].grouping.collection.kind
                == CollectionKind::Bin,
            "default mixed-reference import should prefer the adopted bin site");
    require(default_import_request.items[0].grouping.version_id == "v-adopted",
            "default mixed-reference import should preserve the adopted version binding");
    require(default_import_request.items[0].grouping.review_round_id
                == "review-adopted",
            "default mixed-reference import should preserve the adopted review-round binding");
    require(!default_import_request.items[0].candidate_only,
            "default mixed-reference import should not mark the adopted site as candidate-only");
    require(default_import_request.items[0].adopted,
            "default mixed-reference import should preserve the adopted lane flag");

    CollectionPlacementBuilder stripped_lane_import_builder;
    CollectionReferenceImportOptions stripped_lane_import;
    stripped_lane_import.preserve_lane_flags = false;
    auto stripped_lane_import_add = stripped_lane_import_builder.add_collection_asset_summary(
        bin_asset_report,
        stripped_lane_import);
    require(stripped_lane_import_add.ok(),
            "lane-stripped mixed-reference import should accept the asset summary");

    const auto stripped_lane_import_request =
        require_value(session.build_request(stripped_lane_import_builder, import_options),
                      "lane-stripped mixed-reference import build_request");
    require(stripped_lane_import_request.items.size() == 1,
            "lane-stripped mixed-reference import should build one item");
    require(stripped_lane_import_request.items[0].grouping.collection.kind
                == CollectionKind::Bin,
            "lane-stripped mixed-reference import should keep the adopted site selection");
    require(stripped_lane_import_request.items[0].grouping.version_id == "v-adopted",
            "lane-stripped mixed-reference import should preserve the adopted version binding");
    require(!stripped_lane_import_request.items[0].candidate_only,
            "lane-stripped mixed-reference import should keep the adopted site out of the candidate lane");
    require(!stripped_lane_import_request.items[0].adopted,
            "lane-stripped mixed-reference import should clear the adopted lane flag");

    CollectionPlacementBuilder candidate_import_builder;
    CollectionReferenceImportOptions prefer_candidate_import;
    prefer_candidate_import.selection_policy =
        CollectionReferenceSelectionPolicy::PreferCandidateHighestVersion;
    prefer_candidate_import.preserve_lane_flags = false;
    auto candidate_import_add = candidate_import_builder.add_collection_asset_summary(
        bin_asset_report,
        prefer_candidate_import);
    require(candidate_import_add.ok(),
            "candidate-preferred mixed-reference import should accept the asset summary");

    const auto candidate_import_request =
        require_value(session.build_request(candidate_import_builder, import_options),
                      "candidate-preferred mixed-reference import build_request");
    require(candidate_import_request.items.size() == 1,
            "candidate-preferred mixed-reference import should build one item");
    require(candidate_import_request.items[0].grouping.collection.kind
                == CollectionKind::CandidateSet,
            "candidate-preferred mixed-reference import should choose the candidate site");
    require(candidate_import_request.items[0].grouping.version_id == "v-candidate",
            "candidate-preferred mixed-reference import should preserve the candidate version binding");
    require(candidate_import_request.items[0].grouping.review_round_id
                == "review-candidate",
            "candidate-preferred mixed-reference import should preserve the candidate review-round binding");
    require(candidate_import_request.items[0].candidate_only,
            "candidate-preferred mixed-reference import should still normalize candidate collections onto the candidate lane");
    require(!candidate_import_request.items[0].adopted,
            "candidate-preferred mixed-reference import should clear adopted when lane flags are disabled");

    CollectionPlacementBuilder highest_version_import_builder;
    CollectionReferenceImportOptions highest_version_import;
    highest_version_import.selection_policy =
        CollectionReferenceSelectionPolicy::HighestVersion;
    highest_version_import.preserve_lane_flags = false;
    auto highest_version_import_add =
        highest_version_import_builder.add_collection_asset_summary(
            bin_asset_report,
            highest_version_import);
    require(highest_version_import_add.ok(),
            "highest-version mixed-reference import should accept the asset summary");

    const auto highest_version_import_request =
        require_value(session.build_request(highest_version_import_builder, import_options),
                      "highest-version mixed-reference import build_request");
    require(highest_version_import_request.items.size() == 1,
            "highest-version mixed-reference import should build one item");
    require(highest_version_import_request.items[0].grouping.collection.kind
                == CollectionKind::CandidateSet,
            "highest-version mixed-reference import should choose the highest-version site");
    require(highest_version_import_request.items[0].grouping.version_id == "v-candidate",
            "highest-version mixed-reference import should preserve the highest version binding");
    require(highest_version_import_request.items[0].grouping.review_round_id
                == "review-candidate",
            "highest-version mixed-reference import should preserve the highest-version review round binding");
    require(highest_version_import_request.items[0].candidate_only,
            "highest-version mixed-reference import should normalize the candidate site onto the candidate lane");
    require(!highest_version_import_request.items[0].adopted,
            "highest-version mixed-reference import should clear adopted when lane flags are disabled");

    CollectionPlacementBuilder first_referenced_import_builder;
    CollectionReferenceImportOptions first_referenced_import;
    first_referenced_import.selection_policy =
        CollectionReferenceSelectionPolicy::FirstReferenced;
    first_referenced_import.preserve_lane_flags = false;
    auto first_referenced_import_add =
        first_referenced_import_builder.add_collection_asset_summary(
            bin_asset_report,
            first_referenced_import);
    require(first_referenced_import_add.ok(),
            "first-referenced mixed-reference import should accept the asset summary");

    const auto first_referenced_import_request =
        require_value(session.build_request(first_referenced_import_builder, import_options),
                      "first-referenced mixed-reference import build_request");
    require(first_referenced_import_request.items.size() == 1,
            "first-referenced mixed-reference import should build one item");
    require(first_referenced_import_request.items[0].grouping.collection.kind
                == CollectionKind::Bin,
            "first-referenced mixed-reference import should keep the first site selection");
    require(first_referenced_import_request.items[0].grouping.version_id == "v-adopted",
            "first-referenced mixed-reference import should preserve the first-site version binding");
    require(first_referenced_import_request.items[0].grouping.review_round_id
                == "review-adopted",
            "first-referenced mixed-reference import should preserve the first-site review-round binding");
    require(!first_referenced_import_request.items[0].candidate_only,
            "first-referenced mixed-reference import should keep the first site out of the candidate lane");
    require(!first_referenced_import_request.items[0].adopted,
            "first-referenced mixed-reference import should clear adopted when lane flags are disabled");

    const auto exact_bin_asset_report =
        session.bin_collection_asset_report("bin-review", asset_query);
    require(exact_bin_asset_report.asset_id == mixed_asset.id,
            "exact bin asset report should resolve the requested asset");
    require(exact_bin_asset_report.clip_count == 1,
            "exact bin asset report should isolate the formal bin clip");
    require(exact_bin_asset_report.sequence_count == 1,
            "exact bin asset report should isolate the formal bin sequence");
    require(exact_bin_asset_report.candidate_count == 0,
            "exact bin asset report should exclude candidate-only references");
    require(exact_bin_asset_report.adopted_count == 1,
            "exact bin asset report should preserve the adopted reference");

    const auto generic_exact_bin_asset_report =
        session.exact_collection_asset_report(CollectionKind::Bin,
                                              {},
                                              "bin-review",
                                              asset_query);
    require_matching_collection_asset_report(generic_exact_bin_asset_report,
                                             exact_bin_asset_report,
                                             "generic exact bin asset helper parity");

    const auto reverse_alias_exact_bin_asset_report =
        session.exact_collection_asset_report(CollectionKind::Bin,
                                              "bin-review",
                                              {},
                                              asset_query);
    require_matching_collection_asset_report(reverse_alias_exact_bin_asset_report,
                                             exact_bin_asset_report,
                                             "reverse alias exact bin asset helper parity");

    const auto bin_query = dimension_collection_query(CollectionKind::Bin,
                                                      "bin-review");
    const auto scoped_asset_report =
        session.collection_asset_report(bin_query, asset_query);
    require(scoped_asset_report.asset_id == mixed_asset.id,
            "collection-scoped asset report should resolve the requested asset");
    require(scoped_asset_report.clip_count == 2,
            "collection-scoped asset report should preserve the scoped clip count");
    require(scoped_asset_report.sequence_count == 2,
            "collection-scoped asset report should preserve the scoped sequence count");

    const auto candidate_report =
        session.candidate_report("cand-hero", "bin-review");
    require(candidate_report.collection.asset_count == 1,
            "candidate report should expose the shared asset");
    require(candidate_report.collection.clip_count == 1,
            "candidate report should isolate the candidate clip");
    require(candidate_report.collection.sequence_count == 1,
            "candidate report should isolate one sequence");
    require(candidate_report.collection.version_count == 1,
            "candidate report should isolate one version");
    require(candidate_report.collection.review_round_count == 1,
            "candidate report should isolate one review round");
    require(candidate_report.collection.candidate_count == 1,
            "candidate report should keep the candidate reference");
    require(candidate_report.collection.adopted_count == 0,
            "candidate report should not leak the adopted reference");
    require(candidate_report.collection.sites.size() == 1,
            "candidate report should expose one reference site");
    require(candidate_report.collection.sites[0].source_bin_id == "bin-review",
            "candidate report should preserve the source bin");
    require(candidate_report.collection.sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate report should resolve the candidate collection kind");
    require(candidate_report.collection.sites[0].candidate,
            "candidate report should keep the candidate state");
    require(!candidate_report.collection.sites[0].adopted,
            "candidate report should exclude the adopted state");
    require(candidate_report.collection.sites[0].version_id == "v-candidate",
            "candidate report should preserve the candidate clip version id");
    require(candidate_report.collection.sites[0].sequence_version_id == "cut-candidate",
            "candidate report should preserve the candidate batch sequence version id");

    const auto candidate_collection_report =
        session.candidate_collection_report("cand-hero", "bin-review");
    require(candidate_collection_report.collection.asset_count == 1,
            "candidate collection report should expose the shared asset");
    require(candidate_collection_report.collection.clip_count == 1,
            "candidate collection report should isolate the candidate clip");
    require(candidate_collection_report.collection.sequence_count == 1,
            "candidate collection report should isolate one sequence");
    require(candidate_collection_report.collection.version_count == 1,
            "candidate collection report should isolate one version");
    require(candidate_collection_report.collection.review_round_count == 1,
            "candidate collection report should isolate one review round");
    require(candidate_collection_report.collection.candidate_count == 1,
            "candidate collection report should keep the candidate reference");
    require(candidate_collection_report.collection.adopted_count == 0,
            "candidate collection report should not leak the adopted reference");
    require(candidate_collection_report.collection.sites.size() == 1,
            "candidate collection report should expose one reference site");
    require(candidate_collection_report.collection.sites[0].source_bin_id == "bin-review",
            "candidate collection report should preserve the source bin");
    require(candidate_collection_report.collection.sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate collection report should resolve the candidate collection kind");
    require(candidate_collection_report.collection.sites[0].candidate,
            "candidate collection report should keep the candidate state");
    require(!candidate_collection_report.collection.sites[0].adopted,
            "candidate collection report should exclude the adopted state");
    require(candidate_collection_report.collection.sites[0].version_id == "v-candidate",
            "candidate collection report should preserve the candidate clip version id");
    require(candidate_collection_report.collection.sites[0].sequence_version_id == "cut-candidate",
            "candidate collection report should preserve the candidate batch sequence version id");

    const auto candidate_collection_asset_report =
        session.candidate_collection_asset_report("cand-hero",
                                                  "bin-review",
                                                  asset_query);
    require(candidate_collection_asset_report.asset_id == mixed_asset.id,
            "candidate collection asset report should resolve the shared asset");
    require(candidate_collection_asset_report.clip_count == 1,
            "candidate collection asset report should isolate one clip");
    require(candidate_collection_asset_report.sequence_count == 1,
            "candidate collection asset report should isolate one sequence");
    require(candidate_collection_asset_report.candidate_count == 1,
            "candidate collection asset report should preserve candidate state");
    require(candidate_collection_asset_report.adopted_count == 0,
            "candidate collection asset report should exclude adopted state");
    require(candidate_collection_asset_report.sites.size() == 1,
            "candidate collection asset report should expose one site");
    require(candidate_collection_asset_report.sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate collection asset report should stay bound to the candidate collection");

    const auto candidate_asset_report =
        session.candidate_asset_report("cand-hero", "bin-review", asset_query);
    require_matching_collection_asset_report(candidate_asset_report,
                                             candidate_collection_asset_report,
                                             "candidate asset helper parity");

    const auto exact_candidate_collection_asset_report =
        session.exact_collection_asset_report(CollectionKind::CandidateSet,
                                              "cand-hero",
                                              "bin-review",
                                              asset_query);
    require_matching_collection_asset_report(exact_candidate_collection_asset_report,
                                             candidate_collection_asset_report,
                                             "exact candidate helper parity");

    TimelineAssetReferenceQuery missing_asset_query;
    missing_asset_query.asset_key = "missing-asset";
    const auto missing_bin_asset_report =
        session.bin_asset_report("bin-review", missing_asset_query);
    require(missing_bin_asset_report.asset_key == "missing-asset",
            "missing bin-scoped asset report should echo the requested asset key");
    require(missing_bin_asset_report.clip_count == 0,
            "missing bin-scoped asset report should stay empty");
    require(missing_bin_asset_report.sites.empty(),
            "missing bin-scoped asset report should not expose sites");
}

void assert_collection_ingress_session_flow(const fs::path& root) {
    const fs::path source_path = root / "media" / "collection_ingress.mov";
    write_text(source_path, "collection-ingress");

    Sequence sequence(make_sequence_settings("Collection Session"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession session(ingress, &history);

    AssetInfo hero_asset = make_video_asset(source_path, "Hero Select");

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-review", "Review Bin");
    builder.set_version("v2", 2);
    builder.set_shooting_day("day-01");
    builder.set_character("hero");
    builder.set_tags({"hero", "select"});
    auto append_result = builder.add_asset(hero_asset);
    require(append_result.ok(), "collection builder should accept a valid asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;
    options.sequence_version_id = "cut-review";
    options.review_round_id = "review-02";

    const auto request =
        require_value(session.build_request(builder, options),
                      "collection ingress build_request");
    require(request.items.size() == 1,
            "collection ingress request should expose one item");
    require(request.items[0].grouping.collection.kind == CollectionKind::Bin,
            "collection ingress request should preserve the bin collection kind");
    require(request.items[0].grouping.collection.source_bin_id == "bin-review",
            "collection ingress request should preserve the source bin");
    require(request.items[0].grouping.version_id == "v2",
            "collection ingress request should preserve the version id");
    require(request.items[0].grouping.tags.size() == 2,
            "collection ingress request should preserve tags");

    const auto plan =
        require_value(session.plan(builder, options), "collection ingress plan");
    require(plan.accepted, "collection ingress plan should be accepted");
    require(plan.items.size() == 1,
            "collection ingress plan should expose one item");
    require(plan.items[0].track_name == "Adopted Review Bin",
            "collection ingress plan should resolve the adopted track");

    const auto preflight =
        require_value(session.preflight(request),
                      "collection ingress preflight");
    require(preflight.accepted, "collection ingress preflight should succeed");
    require(preflight.items.size() == 1,
            "collection ingress preflight should expose one item");

    const auto placed =
        require_value(session.place(builder, options), "collection ingress placement");
    require(placed.placed.size() == 1,
            "collection ingress placement should place one item");
    require(history.count() == 1,
            "collection ingress placement should record history");
    require(history.snapshots()[0].description
                == "Placed 1 item(s) into Collection Session",
            "collection ingress history description mismatch");

    const auto bin_report = session.bin_collection_report("bin-review");
    require(bin_report.collection.asset_count == 1,
            "bin collection report should expose one asset");
    require(bin_report.collection.clip_count == 1,
            "bin collection report should expose one clip");
    require(bin_report.assets.size() == 1,
            "bin collection report should expose one asset summary");
    require(bin_report.journal.size() == 1,
            "bin collection report should expose one journal entry");

    const auto tag_report = session.tag_report("select", "bin-review");
    require(tag_report.collection.asset_count == 1,
            "tag report should expose one asset");
    require(tag_report.collection.clip_count == 1,
            "tag report should expose one clip");

    TimelineAssetReferenceQuery asset_query;
    asset_query.asset_id = hero_asset.id;
    const auto asset_report = session.asset_report(asset_query);
    require(asset_report.clip_count == 1,
            "asset report should expose one clip");
    require(asset_report.sequence_count == 1,
            "asset report should expose one owning sequence");
    require(asset_report.sites.size() == 1,
            "asset report should expose one reference site");
    require(asset_report.sites[0].sequence_version_id == "cut-review",
            "asset report should preserve the sequence version id");
    require(asset_report.sites[0].version_id == "v2",
            "asset report should preserve the clip version id");
    require(asset_report.sites[0].review_round_id == "review-02",
            "asset report should preserve the review round id");

    const auto tag_asset_report =
        session.tag_asset_report("select", "bin-review", asset_query);
    require(tag_asset_report.asset_id == hero_asset.id,
            "tag asset report should resolve the requested asset");
    require(tag_asset_report.clip_count == 1,
            "tag asset report should expose one clip");
    require(tag_asset_report.sequence_count == 1,
            "tag asset report should expose one sequence");
    require(tag_asset_report.sites.size() == 1,
            "tag asset report should expose one tag-bound site");
    require(tag_asset_report.sites[0].source_bin_id == "bin-review",
            "tag asset report should preserve the source bin");
    require(tag_asset_report.sites[0].collection_kind == CollectionKind::Bin,
            "tag asset report should resolve the dimension-bound bin clip before formal tag collections");

    const auto mixed_version_report = session.version_report("cut-review");
    require(mixed_version_report.collection.asset_count == 1,
            "version report should resolve the batch sequence version separately from clip version ids");
    require(mixed_version_report.assets.size() == 1,
            "version report should expose one mixed-case asset summary");
    require(mixed_version_report.assets[0].sites.size() == 1,
            "version report should expose one mixed-case reference site");
    require(mixed_version_report.assets[0].sites[0].sequence_version_id == "cut-review",
            "version report should preserve the batch-level sequence version id on mixed-case sites");
    require(mixed_version_report.assets[0].sites[0].version_id == "v2",
            "version report should keep the clip-level version id clip-scoped on mixed-case sites");
    require(mixed_version_report.journal.size() == 1,
            "version report should keep mixed-case journal coverage aligned");

    const auto mixed_version_asset_report =
        session.version_asset_report("cut-review", "bin-review", asset_query);
    require(mixed_version_asset_report.asset_id == hero_asset.id,
            "version asset report should resolve the mixed version asset");
    require(mixed_version_asset_report.clip_count == 1,
            "version asset report should expose one mixed-version clip");
    require(mixed_version_asset_report.sequence_count == 1,
            "version asset report should expose one mixed-version sequence");
    require(mixed_version_asset_report.sites.size() == 1,
            "version asset report should expose one mixed-version site");
    require(mixed_version_asset_report.sites[0].sequence_version_id == "cut-review",
            "version asset report should preserve the batch sequence version id");
    require(mixed_version_asset_report.sites[0].version_id == "v2",
            "version asset report should preserve the clip version id");

    const fs::path tag_collection_source_path =
        root / "media" / "collection_ingress_tag_set.mov";
    write_text(tag_collection_source_path, "collection-ingress-tag-set");

    AssetInfo tag_collection_asset =
        make_video_asset(tag_collection_source_path, "Hero Select Set");

    CollectionPlacementBuilder tag_collection_builder;
    tag_collection_builder.set_tag_collection({"select", "hero", "select", ""},
                                              "Hero Selects",
                                              "bin-review");
    auto tag_collection_add = tag_collection_builder.add_asset(tag_collection_asset);
    require(tag_collection_add.ok(),
            "collection builder should accept a tag-set asset");

    TimelineCollectionPlacementBuildOptions tag_collection_options;
    tag_collection_options.sequence = &sequence;
    tag_collection_options.mode = PlacementMode::Append;

    const auto tag_collection_request =
        require_value(session.build_request(tag_collection_builder, tag_collection_options),
                      "collection ingress tag-set build_request");
    require(tag_collection_request.items.size() == 1,
            "tag-set request should expose one item");
    require(tag_collection_request.items[0].grouping.collection.kind
                == CollectionKind::TagSet,
            "tag-set request should preserve the tag-set collection kind");
    require(tag_collection_request.items[0].grouping.tags.size() == 2,
            "tag-set request should deduplicate empty and repeated tags");
    require(tag_collection_request.items[0].grouping.tags[0] == "hero"
                && tag_collection_request.items[0].grouping.tags[1] == "select",
            "tag-set request should canonicalize tag ordering");
    require(tag_collection_request.items[0].grouping.collection.collection_key
                == "hero,select",
            "tag-set request should canonicalize the collection key");

    const auto tag_collection_place =
        require_value(session.place(tag_collection_builder, tag_collection_options),
                      "collection ingress tag-set placement");
    require(tag_collection_place.placed.size() == 1,
            "tag-set collection ingress should place one item");

    const auto canonical_tag_collection_report =
        session.tag_collection_report({"hero", "select"}, "bin-review");
    require(canonical_tag_collection_report.collection.asset_count == 1,
            "canonical tag-set report should expose one asset");
    require(canonical_tag_collection_report.collection.clip_count == 1,
            "canonical tag-set report should expose one clip");
    require(canonical_tag_collection_report.collection.collection_key == "hero,select",
            "canonical tag-set report should preserve the normalized collection key");

    TimelineAssetReferenceQuery tag_collection_asset_query;
    tag_collection_asset_query.asset_id = tag_collection_asset.id;
    const auto canonical_tag_collection_asset_report =
        session.tag_collection_asset_report({"select", "hero"},
                                            "bin-review",
                                            tag_collection_asset_query);
    require(canonical_tag_collection_asset_report.asset_id == tag_collection_asset.id,
            "canonical tag-set asset report should resolve the requested asset");
    require(canonical_tag_collection_asset_report.clip_count == 1,
            "canonical tag-set asset report should expose one clip");
    require(canonical_tag_collection_asset_report.sequence_count == 1,
            "canonical tag-set asset report should expose one sequence");
    require(canonical_tag_collection_asset_report.sites.size() == 1,
            "canonical tag-set asset report should expose one site");
    require(canonical_tag_collection_asset_report.sites[0].collection_kind
                == CollectionKind::TagSet,
            "canonical tag-set asset report should stay bound to the tag collection");

    const auto exact_tag_collection_asset_report =
        session.exact_collection_asset_report(CollectionKind::TagSet,
                                              "hero,select",
                                              "bin-review",
                                              tag_collection_asset_query);
    require_matching_collection_asset_report(exact_tag_collection_asset_report,
                                             canonical_tag_collection_asset_report,
                                             "exact tag helper parity");

    const auto reordered_tag_collection_report =
        session.tag_collection_report({"select", "hero"}, "bin-review");
    require(reordered_tag_collection_report.collection.asset_count == 1,
            "reordered tag-set report should resolve the same asset");
    require(reordered_tag_collection_report.collection.clip_count == 1,
            "reordered tag-set report should resolve the same clip");
    require(reordered_tag_collection_report.journal.size() == 1,
            "reordered tag-set report should keep journal coverage");

    const fs::path version_collection_source_path =
        root / "media" / "collection_ingress_version_collection.mov";
    write_text(version_collection_source_path,
               "collection-ingress-version-collection");

    AssetInfo version_collection_asset =
        make_video_asset(version_collection_source_path, "Version Collection");

    CollectionPlacementBuilder version_collection_builder;
    version_collection_builder.set_version_collection("v3",
                                                      3,
                                                      "Version 3",
                                                      "bin-review");
    auto version_collection_add =
        version_collection_builder.add_asset(version_collection_asset);
    require(version_collection_add.ok(),
            "collection builder should accept a version collection asset");

    TimelineCollectionPlacementBuildOptions version_collection_options;
    version_collection_options.sequence = &sequence;
    version_collection_options.mode = PlacementMode::Append;

    const auto version_collection_place =
        require_value(session.place(version_collection_builder,
                                    version_collection_options),
                      "collection ingress version collection placement");
    require(version_collection_place.placed.size() == 1,
            "version collection ingress should place one item");

    const auto bound_version_collection_report =
        session.version_collection_report("v3", "bin-review");
    require(bound_version_collection_report.collection.kind == CollectionKind::VersionSet,
            "version collection report should preserve the version collection kind");
    require(bound_version_collection_report.collection.asset_count == 1,
            "version collection report should expose one collection-bound asset");
    require(bound_version_collection_report.collection.clip_count == 1,
            "version collection report should expose one collection-bound clip");
    require(bound_version_collection_report.assets.size() == 1,
            "version collection report should expose one asset summary");
    require(bound_version_collection_report.journal.size() == 1,
            "version collection report should keep journal coverage aligned");

    TimelineAssetReferenceQuery version_collection_asset_query;
    version_collection_asset_query.asset_id = version_collection_asset.id;
    const auto version_collection_asset_report =
        session.version_collection_asset_report("v3",
                                                "bin-review",
                                                version_collection_asset_query);
    require(version_collection_asset_report.asset_id == version_collection_asset.id,
            "version collection asset report should resolve the requested asset");
    require(version_collection_asset_report.clip_count == 1,
            "version collection asset report should expose one clip");
    require(version_collection_asset_report.sequence_count == 1,
            "version collection asset report should expose one sequence");
    require(version_collection_asset_report.sites.size() == 1,
            "version collection asset report should expose one site");
    require(version_collection_asset_report.sites[0].collection_kind
                == CollectionKind::VersionSet,
            "version collection asset report should stay bound to version collections");
    require(version_collection_asset_report.sites[0].version_id == "v3",
            "version collection asset report should preserve the version id");
    require(version_collection_asset_report.sites[0].version_order == 3,
            "version collection asset report should preserve the version order");

    const auto exact_version_collection_asset_report =
        session.exact_collection_asset_report(CollectionKind::VersionSet,
                                              "v3",
                                              "bin-review",
                                              version_collection_asset_query);
    require_matching_collection_asset_report(exact_version_collection_asset_report,
                                             version_collection_asset_report,
                                             "exact version helper parity");

    const fs::path batch_bound_source_path =
        root / "media" / "collection_ingress_batch_bound.mov";
    write_text(batch_bound_source_path, "collection-ingress-batch-bound");

    AssetInfo batch_bound_asset =
        make_video_asset(batch_bound_source_path, "Batch Bound Hero");

    CollectionPlacementBuilder batch_bound_builder;
    batch_bound_builder.set_bin_collection("bin-review", "Review Bin");
    auto batch_bound_add = batch_bound_builder.add_asset(batch_bound_asset);
    require(batch_bound_add.ok(),
            "collection builder should accept a batch-bound asset");

    TimelineCollectionPlacementBuildOptions batch_bound_options;
    batch_bound_options.sequence = &sequence;
    batch_bound_options.mode = PlacementMode::Append;
    batch_bound_options.sequence_version_id = "cut-batch-v3";
    batch_bound_options.review_round_id = "review-batch-only";

    const auto batch_bound_place =
        require_value(session.place(batch_bound_builder, batch_bound_options),
                      "collection ingress batch-bound placement");
    require(batch_bound_place.placed.size() == 1,
            "batch-bound collection ingress should place one item");
    require(batch_bound_place.placed[0].review_round_id == "review-batch-only",
            "batch-bound placement should preserve the batch-level review round id");

    const auto version_report = session.version_report("cut-batch-v3");
    require(version_report.collection.asset_count == 1,
            "version report should resolve batch-level sequence versions");
    require(version_report.collection.clip_count == 1,
            "version report should expose one clip for the batch-level version");
    require(version_report.assets.size() == 1,
            "version report should expose one asset summary");
    require(version_report.assets[0].sites.size() == 1,
            "version report should expose one reference site");
    require(version_report.assets[0].sites[0].sequence_version_id == "cut-batch-v3",
            "version report should preserve the batch-level sequence version id");
    require(version_report.assets[0].sites[0].version_id.empty(),
            "version report should keep batch-level sites clip-version-free");
    require(version_report.journal.size() == 1,
            "version report should keep journal coverage in sync with summary coverage");

    const auto version_collection_report =
        session.version_collection_report("cut-batch-v3");
    require(version_collection_report.collection.kind == CollectionKind::VersionSet,
            "version collection report should preserve the version collection kind");
    require(version_collection_report.collection.clip_count == 0,
            "version collection report should exclude batch-level sequence versions");
    require(version_collection_report.assets.empty(),
            "version collection report should stay empty without version-collection clips");
    require(version_collection_report.journal.empty(),
            "version collection report should not expose unrelated journal entries");

    const auto review_round_report =
        session.review_round_report("review-batch-only", "bin-review");
    require(review_round_report.collection.kind == CollectionKind::ReviewRound,
            "review-round report should preserve the review-round collection kind");
    require(review_round_report.collection.clip_count == 0,
            "review-round report should exclude batch-level review rounds");
    require(review_round_report.assets.empty(),
            "review-round report should stay empty without review-round collection clips");
    require(review_round_report.journal.empty(),
            "review-round report should not expose unrelated journal entries");

    const auto review_round_collection_report =
        session.review_round_collection_report("review-batch-only");
    require(review_round_collection_report.collection.kind == CollectionKind::ReviewRound,
            "review-round collection report should preserve the review-round collection kind");
    require(review_round_collection_report.collection.clip_count == 0,
            "review-round collection report should exclude batch-level review rounds");
    require(review_round_collection_report.assets.empty(),
            "review-round collection report should stay empty without review-round collection clips");
    require(review_round_collection_report.journal.empty(),
            "review-round collection report should not expose unrelated journal entries");

    const fs::path review_round_collection_source_path =
        root / "media" / "collection_ingress_review_round_collection.mov";
    write_text(review_round_collection_source_path,
               "collection-ingress-review-round-collection");

    AssetInfo review_round_collection_asset =
        make_video_asset(review_round_collection_source_path, "Review Round Collection");

    CollectionPlacementBuilder review_round_collection_builder;
    review_round_collection_builder.set_review_round_collection("review-batch-only",
                                                                "Review Batch",
                                                                "bin-review");
    auto review_round_collection_add =
        review_round_collection_builder.add_asset(review_round_collection_asset);
    require(review_round_collection_add.ok(),
            "collection builder should accept a review-round collection asset");

    TimelineCollectionPlacementBuildOptions review_round_collection_options;
    review_round_collection_options.sequence = &sequence;
    review_round_collection_options.mode = PlacementMode::Append;

    const auto review_round_collection_place =
        require_value(session.place(review_round_collection_builder,
                                    review_round_collection_options),
                      "collection ingress review-round collection placement");
    require(review_round_collection_place.placed.size() == 1,
            "review-round collection ingress should place one item");

    const auto bound_review_round_report =
        session.review_round_report("review-batch-only", "bin-review");
    require(bound_review_round_report.collection.asset_count == 1,
            "review-round report should expose one collection-bound asset");
    require(bound_review_round_report.collection.clip_count == 1,
            "review-round report should expose one collection-bound clip");
    require(bound_review_round_report.assets.size() == 1,
            "review-round report should expose one asset summary");
    require(bound_review_round_report.journal.size() == 1,
            "review-round report should keep journal coverage aligned");

    const auto bound_review_round_collection_report =
        session.review_round_collection_report("review-batch-only", "bin-review");
    require(bound_review_round_collection_report.collection.asset_count == 1,
            "review-round collection report should expose one collection-bound asset");
    require(bound_review_round_collection_report.collection.clip_count == 1,
            "review-round collection report should expose one collection-bound clip");
    require(bound_review_round_collection_report.assets.size() == 1,
            "review-round collection report should expose one asset summary");
    require(bound_review_round_collection_report.journal.size() == 1,
            "review-round collection report should keep journal coverage aligned");

    TimelineAssetReferenceQuery review_round_collection_asset_query;
    review_round_collection_asset_query.asset_id = review_round_collection_asset.id;
    const auto review_round_collection_asset_report =
        session.review_round_collection_asset_report("review-batch-only",
                                                     "bin-review",
                                                     review_round_collection_asset_query);
    require(review_round_collection_asset_report.asset_id
                == review_round_collection_asset.id,
            "review-round collection asset report should resolve the requested asset");
    require(review_round_collection_asset_report.clip_count == 1,
            "review-round collection asset report should expose one clip");
    require(review_round_collection_asset_report.sequence_count == 1,
            "review-round collection asset report should expose one sequence");
    require(review_round_collection_asset_report.sites.size() == 1,
            "review-round collection asset report should expose one site");
    require(review_round_collection_asset_report.sites[0].collection_kind
                == CollectionKind::ReviewRound,
            "review-round collection asset report should stay bound to review-round collections");
    require(review_round_collection_asset_report.sites[0].review_round_id
                == "review-batch-only",
            "review-round collection asset report should preserve the review-round id");

    const auto review_round_asset_report =
        session.review_round_asset_report("review-batch-only",
                                          "bin-review",
                                          review_round_collection_asset_query);
    require_matching_collection_asset_report(review_round_asset_report,
                                             review_round_collection_asset_report,
                                             "review-round asset helper parity");

    const auto exact_review_round_collection_asset_report =
        session.exact_collection_asset_report(CollectionKind::ReviewRound,
                                              "review-batch-only",
                                              "bin-review",
                                              review_round_collection_asset_query);
    require_matching_collection_asset_report(
        exact_review_round_collection_asset_report,
        review_round_collection_asset_report,
        "exact review-round helper parity");

    Sequence reflux_sequence(make_sequence_settings("Collection Reflux Session"));
    CollectionPlacementBuilder reflux_builder;
    auto reflux_import =
        reflux_builder.add_collection_report(version_report);
    require(reflux_import.ok(),
            "batch-version reflux import should accept the version report");

    TimelineCollectionPlacementBuildOptions reflux_options;
    reflux_options.sequence = &reflux_sequence;
    reflux_options.mode = PlacementMode::Append;

    const auto reflux_request =
        require_value(session.build_request(reflux_builder, reflux_options),
                      "collection ingress batch-version reflux build_request");
    require(reflux_request.items.size() == 1,
            "batch-version reflux request should expose one item");
    require(reflux_request.items[0].grouping.version_id == "cut-batch-v3",
            "batch-version reflux request should restore the batch-level sequence version id");
    require(reflux_request.items[0].grouping.version_order == 0,
            "batch-version reflux request should not synthesize a clip-level version order");

    const auto reflux_place =
        require_value(session.place(reflux_builder, reflux_options),
                      "collection ingress batch-version reflux placement");
    require(reflux_place.placed.size() == 1,
            "batch-version reflux placement should place one item");
    require(reflux_place.placed[0].version_id == "cut-batch-v3",
            "batch-version reflux placement should preserve the restored version id");

    const fs::path reflux_collection_source_path =
        root / "media" / "collection_ingress_reflux_collection.mov";
    write_text(reflux_collection_source_path,
               "collection-ingress-reflux-collection");

    AssetInfo reflux_collection_asset =
        make_video_asset(reflux_collection_source_path, "Reflux Collection");

    CollectionPlacementBuilder reflux_collection_builder;
    reflux_collection_builder.set_reflux_collection("reflux-pass",
                                                    "Reflux Pass",
                                                    "bin-review");
    EditabilitySpec reflux_spec;
    reflux_spec.spec_name = "editorial-reflux";
    reflux_spec.spec_revision = "r1";
    reflux_spec.width = 1920;
    reflux_spec.height = 1080;
    reflux_spec.frame_rate = Rational(24, 1);
    reflux_collection_builder.set_spec_defaults(reflux_spec);
    auto reflux_collection_add =
        reflux_collection_builder.add_asset(reflux_collection_asset);
    require(reflux_collection_add.ok(),
            "reflux collection builder should accept the formal reflux asset");

    TimelineCollectionPlacementBuildOptions reflux_collection_options;
    reflux_collection_options.sequence = &sequence;
    reflux_collection_options.mode = PlacementMode::Append;

    const auto reflux_collection_place =
        require_value(session.place(reflux_collection_builder,
                                    reflux_collection_options),
                      "collection ingress reflux collection placement");
    require(reflux_collection_place.placed.size() == 1,
            "reflux collection placement should place one item");

    const auto reflux_collection_report =
        session.reflux_collection_report("reflux-pass", "bin-review");
    require(reflux_collection_report.collection.kind == CollectionKind::Reflux,
            "reflux collection report should preserve the reflux collection kind");
    require(reflux_collection_report.collection.asset_count == 1,
            "reflux collection report should expose one collection-bound asset");
    require(reflux_collection_report.collection.clip_count == 1,
            "reflux collection report should expose one collection-bound clip");
    require(reflux_collection_report.assets.size() == 1,
            "reflux collection report should expose one asset summary");
    require(reflux_collection_report.journal.size() == 1,
            "reflux collection report should expose one journal entry");
    require(reflux_collection_report.collection.sites.size() == 1,
            "reflux collection report should expose one reference site");
    require(reflux_collection_report.collection.sites[0].collection_kind
                == CollectionKind::Reflux,
            "reflux collection report should stay bound to reflux collections");
    require(reflux_collection_report.collection.sites[0].source_path
                == reflux_collection_source_path.string(),
            "reflux collection report should preserve the reflux asset source path");

    const auto reflux_report = session.reflux_report("reflux-pass", "bin-review");
    require(reflux_report.collection.asset_count == 1,
            "legacy reflux report should still resolve the formal reflux collection");
    require(reflux_report.collection.clip_count == 1,
            "legacy reflux report should still expose one clip");

    TimelineAssetReferenceQuery reflux_collection_asset_query;
    reflux_collection_asset_query.asset_id = reflux_collection_asset.id;
    const auto reflux_collection_asset_report =
        session.reflux_collection_asset_report("reflux-pass",
                                               "bin-review",
                                               reflux_collection_asset_query);
    require(reflux_collection_asset_report.asset_id == reflux_collection_asset.id,
            "reflux collection asset report should resolve the requested asset");
    require(reflux_collection_asset_report.clip_count == 1,
            "reflux collection asset report should expose one clip");
    require(reflux_collection_asset_report.sequence_count == 1,
            "reflux collection asset report should expose one sequence");
    require(reflux_collection_asset_report.sites.size() == 1,
            "reflux collection asset report should expose one site");
    require(reflux_collection_asset_report.sites[0].collection_kind
                == CollectionKind::Reflux,
            "reflux collection asset report should stay bound to reflux collections");
    require(reflux_collection_asset_report.sites[0].source_path
                == reflux_collection_source_path.string(),
            "reflux collection asset report should preserve the reflux asset source path");

    const auto reflux_asset_report =
        session.reflux_asset_report("reflux-pass",
                                    "bin-review",
                                    reflux_collection_asset_query);
    require_matching_collection_asset_report(reflux_asset_report,
                                             reflux_collection_asset_report,
                                             "reflux asset helper parity");

    const auto exact_reflux_collection_asset_report =
        session.exact_collection_asset_report(CollectionKind::Reflux,
                                              "reflux-pass",
                                              "bin-review",
                                              reflux_collection_asset_query);
    require_matching_collection_asset_report(exact_reflux_collection_asset_report,
                                             reflux_collection_asset_report,
                                             "exact reflux helper parity");
}

void assert_editing_surface_exposes_collection_reentry_controls(
    const fs::path& root) {
    const fs::path source_path =
        root / "media" / "editing_surface_collection_reentry.mov";
    write_text(source_path, "editing-surface-collection-reentry");

    Sequence adopted_sequence(make_sequence_settings("Editing Surface Adopted"));
    Sequence candidate_sequence(make_sequence_settings("Editing Surface Candidate"));
    Sequence import_sequence(make_sequence_settings("Editing Surface Import"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    AssetInfo asset = make_video_asset(source_path, "Editing Surface Hero");

    CollectionPlacementBuilder adopted_builder;
    adopted_builder.set_bin_collection("bin-surface", "Surface Bin");
    adopted_builder.set_version("v-formal", 2);
    adopted_builder.set_source_range(Rational(1, 1), Rational(7, 2));
    auto adopted_add = adopted_builder.add_asset(asset);
    require(adopted_add.ok(),
            "editing-surface adopted builder should accept the shared asset");

    TimelineCollectionPlacementBuildOptions adopted_options;
    adopted_options.sequence = &adopted_sequence;
    adopted_options.mode = PlacementMode::Append;
    adopted_options.review_round_id = "review-formal";

    const auto adopted_place =
        require_value(session.place(adopted_builder, adopted_options),
                      "editing-surface adopted placement");
    require(adopted_place.placed.size() == 1,
            "editing-surface adopted placement should place one item");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-surface",
                                               "Surface Candidates",
                                               "bin-surface");
    require(candidate_builder.grouping_defaults().candidate_set_id == "cand-surface",
            "editing-surface candidate builder should materialize the candidate-set id");
    require(candidate_builder.grouping_defaults().candidate_set_label
                == "Surface Candidates",
            "editing-surface candidate builder should materialize the candidate-set label");
    candidate_builder.set_version("v-candidate", 7);
    candidate_builder.set_source_range(Rational(2, 1), Rational(5, 1));
    auto candidate_add = candidate_builder.add_asset(asset);
    require(candidate_add.ok(),
            "editing-surface candidate builder should accept the shared asset");

    TimelineCollectionPlacementBuildOptions candidate_options;
    candidate_options.sequence = &candidate_sequence;
    candidate_options.mode = PlacementMode::Append;
    candidate_options.review_round_id = "review-candidate";

    const auto candidate_place =
        require_value(session.place(candidate_builder, candidate_options),
                      "editing-surface candidate placement");
    require(candidate_place.placed.size() == 1,
            "editing-surface candidate placement should place one item");

    TimelineAssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    const auto scoped_report =
        session.collection_asset_report(hola::editing::make_dimension_collection_query(
                                            TimelineCollectionKind::Bin,
                                            "bin-surface"),
                                        asset_query);
    require(scoped_report.clip_count == 2,
            "editing-surface scoped report should expose both references");
    require(scoped_report.sites.size() == 2,
            "editing-surface scoped report should preserve both source sites");
    bool saw_formal_source_range = false;
    bool saw_candidate_source_range = false;
    for (const auto& site : scoped_report.sites) {
        if (site.version_id == "v-formal") {
            require(site.source_in == Rational(1, 1),
                    "editing-surface scoped report should preserve the formal source in");
            require(site.source_out == Rational(7, 2),
                    "editing-surface scoped report should preserve the formal source out");
            saw_formal_source_range = true;
        }
        if (site.version_id == "v-candidate") {
            require(site.source_in == Rational(2, 1),
                    "editing-surface scoped report should preserve the candidate source in");
            require(site.source_out == Rational(5, 1),
                    "editing-surface scoped report should preserve the candidate source out");
            saw_candidate_source_range = true;
        }
    }
    require(saw_formal_source_range,
            "editing-surface scoped report should expose the formal source range");
    require(saw_candidate_source_range,
            "editing-surface scoped report should expose the candidate source range");

    CollectionPlacementBuilder import_builder;
    TimelineCollectionReferenceImportOptions import_options;
    import_options.selection_policy =
        TimelineCollectionReferenceSelectionPolicy::PreferCandidateHighestVersion;
    import_options.preserve_lane_flags = false;
    auto import_add =
        import_builder.add_collection_asset_summary(scoped_report, import_options);
    require(import_add.ok(),
            "editing-surface import builder should accept the scoped report");

    TimelineCollectionPlacementBuildOptions build_options;
    build_options.sequence = &import_sequence;
    build_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(session.build_request(import_builder, build_options),
                      "editing-surface import build_request");
    require(import_request.items.size() == 1,
            "editing-surface import should build one item");
    require(import_request.items[0].grouping.collection.kind
                == TimelineCollectionKind::CandidateSet,
            "editing-surface import should select the candidate collection via editing aliases");
    require(import_request.items[0].grouping.version_id == "v-candidate",
            "editing-surface import should preserve the candidate version binding");
    require(import_request.items[0].grouping.review_round_id == "review-candidate",
            "editing-surface import should preserve the candidate review-round binding");
    require(import_request.items[0].candidate_only,
            "editing-surface import should keep candidate collections on the candidate lane");
    require(import_request.items[0].source_in == Rational(2, 1),
            "editing-surface import should preserve the candidate source in");
    require(import_request.items[0].source_out == Rational(5, 1),
            "editing-surface import should preserve the candidate source out");

    const auto exact_report = session.collection_report(
        hola::editing::make_exact_collection_query(
            TimelineCollectionKind::CandidateSet,
            "cand-surface",
            "bin-surface"));
    require(exact_report.collection.asset_count == 1,
            "editing-surface exact query helper should resolve the candidate collection");
    require(exact_report.collection.clip_count == 1,
            "editing-surface exact query helper should isolate the candidate clip");
}

void assert_editing_surface_summary_import_seeds_collection_defaults_for_followup_assets(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Editing Summary Followup"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    TimelineCollectionPlacementBuildOptions build_options;
    build_options.sequence = &sequence;
    build_options.mode = PlacementMode::Append;

    TimelineCollectionAssetReferenceSummary candidate_summary;
    candidate_summary.asset_id = StableId::generate();
    candidate_summary.asset_key = "editing-candidate-followup-summary";
    candidate_summary.display_name = "Editing Candidate Followup Summary";

    AssetReferenceSite candidate_site;
    candidate_site.collection_kind = TimelineCollectionKind::CandidateSet;
    candidate_site.collection_key = "cand-edit-followup";
    candidate_site.collection_label = "Editing Followup Candidates";
    candidate_site.source_bin_id = "bin-edit-followup";
    candidate_site.version_id = "v-edit-candidate";
    candidate_site.version_order = 4;
    candidate_site.source_path =
        (root / "media" / "editing_candidate_followup_summary.mov").string();
    candidate_site.lane = TimelineLane::Candidate;
    candidate_site.candidate = true;
    candidate_summary.sites.push_back(candidate_site);

    TimelineCollectionPlacementBuilder single_builder;
    auto single_import_add =
        single_builder.add_collection_asset_summary(candidate_summary);
    require(single_import_add.ok(),
            "editing single summary import should accept the candidate summary");
    require(single_builder.collection().kind == TimelineCollectionKind::CandidateSet,
            "editing single summary import should seed the candidate collection kind");
    require(single_builder.collection().collection_key == "cand-edit-followup",
            "editing single summary import should seed the candidate collection key");
    require(single_builder.collection().source_bin_id == "bin-edit-followup",
            "editing single summary import should seed the candidate source bin");
    require(single_builder.grouping_defaults().candidate_set_id == "cand-edit-followup",
            "editing single summary import should materialize the candidate-set id");

    const fs::path single_followup_path =
        root / "media" / "editing_candidate_followup_extra.mov";
    write_text(single_followup_path, "editing-candidate-followup-extra");
    auto single_followup_add = single_builder.add_asset(
        make_video_asset(single_followup_path,
                         "Editing Candidate Followup Extra"));
    require(single_followup_add.ok(),
            "editing single summary import should allow followup assets");

    const auto single_request =
        require_value(session.build_request(single_builder, build_options),
                      "editing single summary followup build_request");
    require(single_request.items.size() == 2,
            "editing single summary followup should build the imported and followup items");
    const auto& single_followup_item = single_request.items[1];
    require(single_followup_item.grouping.collection.kind
                == TimelineCollectionKind::CandidateSet,
            "editing single summary followup should preserve the candidate collection kind");
    require(single_followup_item.grouping.collection.collection_key
                == "cand-edit-followup",
            "editing single summary followup should inherit the candidate collection key");
    require(single_followup_item.grouping.collection.source_bin_id
                == "bin-edit-followup",
            "editing single summary followup should inherit the candidate source bin");
    require(single_followup_item.grouping.candidate_set_id == "cand-edit-followup",
            "editing single summary followup should inherit the candidate-set id");
    require(single_followup_item.candidate_only,
            "editing single summary followup should stay on the candidate lane");
    require(single_request.target.preferred_lane == TimelineLane::Candidate,
            "editing single summary followup should keep the builder lane preference");

    TimelineCollectionAssetReferenceSummary version_summary_a;
    version_summary_a.asset_id = StableId::generate();
    version_summary_a.asset_key = "editing-version-followup-a";
    version_summary_a.display_name = "Editing Version Followup A";

    AssetReferenceSite version_site_a;
    version_site_a.collection_kind = TimelineCollectionKind::VersionSet;
    version_site_a.collection_key = "v-edit-followup";
    version_site_a.collection_label = "Editing Followup Version";
    version_site_a.source_bin_id = "bin-edit-followup";
    version_site_a.version_id = "v-edit-followup";
    version_site_a.version_order = 9;
    version_site_a.source_path =
        (root / "media" / "editing_version_followup_a.mov").string();
    version_summary_a.sites.push_back(version_site_a);

    TimelineCollectionAssetReferenceSummary version_summary_b;
    version_summary_b.asset_id = StableId::generate();
    version_summary_b.asset_key = "editing-version-followup-b";
    version_summary_b.display_name = "Editing Version Followup B";

    AssetReferenceSite version_site_b = version_site_a;
    version_site_b.source_path =
        (root / "media" / "editing_version_followup_b.mov").string();
    version_summary_b.sites.push_back(version_site_b);

    TimelineCollectionPlacementBuilder batch_builder;
    auto batch_import_add = batch_builder.add_collection_asset_summaries(
        {version_summary_a, version_summary_b});
    require(batch_import_add.ok(),
            "editing batch summary import should accept matching version summaries");
    require(batch_builder.collection().kind == TimelineCollectionKind::VersionSet,
            "editing batch summary import should seed the version collection kind");
    require(batch_builder.collection().collection_key == "v-edit-followup",
            "editing batch summary import should seed the version collection key");
    require(batch_builder.collection().source_bin_id == "bin-edit-followup",
            "editing batch summary import should seed the version source bin");
    require(batch_builder.grouping_defaults().version_id == "v-edit-followup",
            "editing batch summary import should materialize the version binding");
    require(batch_builder.grouping_defaults().version_order == 9,
            "editing batch summary import should preserve the version order");

    const fs::path batch_followup_path =
        root / "media" / "editing_version_followup_extra.mov";
    write_text(batch_followup_path, "editing-version-followup-extra");
    auto batch_followup_add = batch_builder.add_asset(
        make_video_asset(batch_followup_path,
                         "Editing Version Followup Extra"));
    require(batch_followup_add.ok(),
            "editing batch summary import should allow followup assets");

    const auto batch_request =
        require_value(session.build_request(batch_builder, build_options),
                      "editing batch summary followup build_request");
    require(batch_request.items.size() == 3,
            "editing batch summary followup should build the imported and followup items");
    const auto& batch_followup_item = batch_request.items[2];
    require(batch_followup_item.grouping.collection.kind
                == TimelineCollectionKind::VersionSet,
            "editing batch summary followup should preserve the version collection kind");
    require(batch_followup_item.grouping.collection.collection_key
                == "v-edit-followup",
            "editing batch summary followup should inherit the version collection key");
    require(batch_followup_item.grouping.collection.source_bin_id
                == "bin-edit-followup",
            "editing batch summary followup should inherit the version source bin");
    require(batch_followup_item.grouping.version_id == "v-edit-followup",
            "editing batch summary followup should inherit the version binding");
    require(batch_followup_item.grouping.version_order == 9,
            "editing batch summary followup should inherit the version order");

    TimelineCollectionAssetReferenceSummary batch_seeded_summary_a;
    batch_seeded_summary_a.asset_id = StableId::generate();
    batch_seeded_summary_a.asset_key = "editing-batch-seeded-followup-a";
    batch_seeded_summary_a.display_name = "Editing Batch Seeded Followup A";

    AssetReferenceSite batch_seeded_site;
    batch_seeded_site.collection_kind = TimelineCollectionKind::VersionSet;
    batch_seeded_site.collection_key = "v-edit-batch-seeded";
    batch_seeded_site.collection_label = "Editing Batch Seeded Version";
    batch_seeded_site.source_bin_id = "bin-edit-batch-seeded";
    batch_seeded_site.version_id = "v-edit-batch-seeded";
    batch_seeded_site.version_order = 12;
    batch_seeded_site.source_path =
        (root / "media" / "editing_batch_seeded_followup_a.mov").string();
    batch_seeded_site.source_in = Rational(6, 1);
    batch_seeded_site.source_out = Rational(11, 1);
    batch_seeded_site.adopted = true;
    batch_seeded_site.editability_spec.spec_name = "editing-batch-spec";
    batch_seeded_site.editability_spec.spec_revision = "r6";
    batch_seeded_site.editability_spec.width = 2048;
    batch_seeded_site.editability_spec.height = 1152;
    batch_seeded_site.editability_spec.frame_rate = Rational(25, 1);
    batch_seeded_summary_a.sites.push_back(batch_seeded_site);

    TimelineCollectionAssetReferenceSummary batch_seeded_summary_b;
    batch_seeded_summary_b.asset_id = StableId::generate();
    batch_seeded_summary_b.asset_key = "editing-batch-seeded-followup-b";
    batch_seeded_summary_b.display_name = "Editing Batch Seeded Followup B";

    AssetReferenceSite batch_seeded_site_b = batch_seeded_site;
    batch_seeded_site_b.source_path =
        (root / "media" / "editing_batch_seeded_followup_b.mov").string();
    batch_seeded_summary_b.sites.push_back(batch_seeded_site_b);

    TimelineCollectionPlacementBuilder batch_seeded_builder;
    auto batch_seeded_add = batch_seeded_builder.add_collection_asset_summaries(
        {batch_seeded_summary_a, batch_seeded_summary_b});
    require(batch_seeded_add.ok(),
            "editing matching batch import should accept shared version summaries");
    require(batch_seeded_builder.spec_defaults().spec_name == "editing-batch-spec",
            "editing matching batch import should seed the builder spec defaults");
    require(batch_seeded_builder.spec_defaults().spec_revision == "r6",
            "editing matching batch import should seed the builder spec revision");
    require(batch_seeded_builder.spec_defaults().width == 2048,
            "editing matching batch import should seed the builder spec width");
    require(batch_seeded_builder.spec_defaults().height == 1152,
            "editing matching batch import should seed the builder spec height");
    require(batch_seeded_builder.spec_defaults().frame_rate == Rational(25, 1),
            "editing matching batch import should seed the builder spec frame rate");

    const fs::path batch_seeded_followup_path =
        root / "media" / "editing_batch_seeded_followup_extra.mov";
    write_text(batch_seeded_followup_path, "editing-batch-seeded-followup-extra");
    auto batch_seeded_followup_add = batch_seeded_builder.add_asset(
        make_video_asset(batch_seeded_followup_path,
                         "Editing Batch Seeded Followup Extra"));
    require(batch_seeded_followup_add.ok(),
            "editing matching batch import should allow followup assets");

    const auto batch_seeded_request =
        require_value(session.build_request(batch_seeded_builder, build_options),
                      "editing matching batch followup build_request");
    require(batch_seeded_request.items.size() == 3,
            "editing matching batch import should build imported and followup items");
    const auto& batch_seeded_followup_item = batch_seeded_request.items[2];
    require(batch_seeded_followup_item.grouping.collection.kind
                == TimelineCollectionKind::VersionSet,
            "editing matching batch followup should preserve the version collection kind");
    require(batch_seeded_followup_item.grouping.collection.collection_key
                == "v-edit-batch-seeded",
            "editing matching batch followup should inherit the version collection key");
    require(batch_seeded_followup_item.grouping.version_id == "v-edit-batch-seeded",
            "editing matching batch followup should inherit the version binding");
    require(batch_seeded_followup_item.grouping.version_order == 12,
            "editing matching batch followup should inherit the version order");
    require(batch_seeded_followup_item.adopted,
            "editing matching batch followup should inherit the adopted lane");
    require(!batch_seeded_followup_item.candidate_only,
            "editing matching batch followup should stay off the candidate lane");
    require(batch_seeded_followup_item.source_in == Rational(6, 1),
            "editing matching batch followup should inherit the shared source in");
    require(batch_seeded_followup_item.source_out == Rational(11, 1),
            "editing matching batch followup should inherit the shared source out");
    require(batch_seeded_followup_item.spec.spec_name == "editing-batch-spec",
            "editing matching batch followup should inherit the shared spec name");
    require(batch_seeded_followup_item.spec.spec_revision == "r6",
            "editing matching batch followup should inherit the shared spec revision");
    require(batch_seeded_followup_item.spec.width == 2048,
            "editing matching batch followup should inherit the shared spec width");
    require(batch_seeded_followup_item.spec.height == 1152,
            "editing matching batch followup should inherit the shared spec height");
    require(batch_seeded_followup_item.spec.frame_rate == Rational(25, 1),
            "editing matching batch followup should inherit the shared spec frame rate");

    TimelineCollectionAssetReferenceSummary mixed_summary_a;
    mixed_summary_a.asset_id = StableId::generate();
    mixed_summary_a.asset_key = "editing-mixed-followup-a";
    mixed_summary_a.display_name = "Editing Mixed Followup A";

    AssetReferenceSite mixed_site_a;
    mixed_site_a.collection_kind = TimelineCollectionKind::VersionSet;
    mixed_site_a.collection_key = "v-edit-batch-mixed";
    mixed_site_a.collection_label = "Editing Batch Mixed Version";
    mixed_site_a.source_bin_id = "bin-edit-batch-mixed";
    mixed_site_a.version_id = "v-edit-batch-mixed";
    mixed_site_a.version_order = 13;
    mixed_site_a.source_path =
        (root / "media" / "editing_mixed_followup_a.mov").string();
    mixed_site_a.source_in = Rational(1, 1);
    mixed_site_a.source_out = Rational(5, 1);
    mixed_site_a.adopted = true;
    mixed_site_a.editability_spec.spec_name = "editing-mixed-spec-a";
    mixed_site_a.editability_spec.spec_revision = "r1";
    mixed_site_a.editability_spec.width = 1024;
    mixed_site_a.editability_spec.height = 576;
    mixed_site_a.editability_spec.frame_rate = Rational(24, 1);
    mixed_summary_a.sites.push_back(mixed_site_a);

    TimelineCollectionAssetReferenceSummary mixed_summary_b;
    mixed_summary_b.asset_id = StableId::generate();
    mixed_summary_b.asset_key = "editing-mixed-followup-b";
    mixed_summary_b.display_name = "Editing Mixed Followup B";

    AssetReferenceSite mixed_site_b = mixed_site_a;
    mixed_site_b.source_path =
        (root / "media" / "editing_mixed_followup_b.mov").string();
    mixed_site_b.source_in = Rational(2, 1);
    mixed_site_b.source_out = Rational(7, 1);
    mixed_site_b.lane = TimelineLane::Candidate;
    mixed_site_b.candidate = true;
    mixed_site_b.adopted = false;
    mixed_site_b.editability_spec.spec_name = "editing-mixed-spec-b";
    mixed_site_b.editability_spec.spec_revision = "r2";
    mixed_site_b.editability_spec.width = 1280;
    mixed_site_b.editability_spec.height = 720;
    mixed_site_b.editability_spec.frame_rate = Rational(30, 1);
    mixed_summary_b.sites.push_back(mixed_site_b);

    TimelineCollectionPlacementBuilder mixed_builder;
    auto mixed_add = mixed_builder.add_collection_asset_summaries(
        {mixed_summary_a, mixed_summary_b});
    require(mixed_add.ok(),
            "editing mixed batch import should still accept matching collection summaries");
    require(mixed_builder.collection().kind == TimelineCollectionKind::VersionSet,
            "editing mixed batch import should still seed the version collection kind");
    require(mixed_builder.collection().collection_key == "v-edit-batch-mixed",
            "editing mixed batch import should still seed the version collection key");
    require(mixed_builder.grouping_defaults().version_id == "v-edit-batch-mixed",
            "editing mixed batch import should still seed the version binding");
    require(mixed_builder.grouping_defaults().version_order == 13,
            "editing mixed batch import should still seed the version order");
    require(mixed_builder.spec_defaults().spec_name.empty(),
            "editing mixed batch import should not seed conflicting spec defaults");
    require(mixed_builder.spec_defaults().spec_revision.empty(),
            "editing mixed batch import should not seed conflicting spec revisions");
    require(mixed_builder.spec_defaults().width == 0,
            "editing mixed batch import should not seed conflicting spec widths");
    require(mixed_builder.spec_defaults().height == 0,
            "editing mixed batch import should not seed conflicting spec heights");
    require(mixed_builder.spec_defaults().frame_rate.is_zero(),
            "editing mixed batch import should not seed conflicting spec frame rates");

    const fs::path mixed_followup_path =
        root / "media" / "editing_mixed_followup_extra.mov";
    write_text(mixed_followup_path, "editing-mixed-followup-extra");
    auto mixed_followup_add = mixed_builder.add_asset(
        make_video_asset(mixed_followup_path,
                         "Editing Mixed Followup Extra"));
    require(mixed_followup_add.ok(),
            "editing mixed batch import should still allow followup assets");

    const auto mixed_request =
        require_value(session.build_request(mixed_builder, build_options),
                      "editing mixed batch followup build_request");
    require(mixed_request.items.size() == 3,
            "editing mixed batch import should build imported and followup items");
    const auto& mixed_followup_item = mixed_request.items[2];
    require(mixed_followup_item.grouping.collection.kind
                == TimelineCollectionKind::VersionSet,
            "editing mixed batch followup should preserve the version collection kind");
    require(mixed_followup_item.grouping.collection.collection_key
                == "v-edit-batch-mixed",
            "editing mixed batch followup should inherit the version collection key");
    require(mixed_followup_item.grouping.version_id == "v-edit-batch-mixed",
            "editing mixed batch followup should inherit the version binding");
    require(mixed_followup_item.grouping.version_order == 13,
            "editing mixed batch followup should inherit the version order");
    require(!mixed_followup_item.candidate_only,
            "editing mixed batch followup should not inherit conflicting candidate state");
    require(!mixed_followup_item.adopted,
            "editing mixed batch followup should not inherit conflicting adopted state");
    require(mixed_followup_item.source_in.is_zero(),
            "editing mixed batch followup should not inherit conflicting source in");
    require(mixed_followup_item.source_out == Rational(4, 1),
            "editing mixed batch followup should fall back to the asset duration");
    require(mixed_followup_item.spec.spec_name == "video",
            "editing mixed batch followup should keep the asset-derived spec name");
    require(mixed_followup_item.spec.spec_revision.empty(),
            "editing mixed batch followup should not inherit conflicting spec revisions");
    require(mixed_followup_item.spec.width == 1920,
            "editing mixed batch followup should keep the asset-derived spec width");
    require(mixed_followup_item.spec.height == 1080,
            "editing mixed batch followup should keep the asset-derived spec height");
    require(mixed_followup_item.spec.frame_rate == Rational(24, 1),
            "editing mixed batch followup should keep the asset-derived frame rate");
}

void assert_collection_ingress_log_accessors(const fs::path& root) {
    const fs::path source_path =
        root / "media" / "collection_ingress_log_accessors.mov";
    write_text(source_path, "collection-ingress-log-accessors");

    Sequence sequence(make_sequence_settings("Collection Log Accessors"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession session(ingress, &history);

    AssetInfo asset = make_video_asset(source_path, "Log Hero");

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-logs", "Log Bin");
    builder.set_version("v-log", 4);
    auto add = builder.add_asset(asset);
    require(add.ok(),
            "collection log accessor builder should accept the asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;
    options.sequence_version_id = "cut-log";
    options.review_round_id = "review-log";

    const auto place_result =
        require_value(session.place(builder, options),
                      "collection log accessor placement");
    require(place_result.placed.size() == 1,
            "collection log accessor placement should place one item");

    TimelineAssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    const auto collection_query = dimension_collection_query(CollectionKind::Bin,
                                                             "bin-logs");

    const auto asset_logs = session.asset_log(asset_query);
    require(asset_logs.size() == 1,
            "asset log accessor should expose one placement entry");

    const auto batch_logs = session.batch_log(place_result.batch_id);
    require(batch_logs.size() == 1,
            "batch log accessor should expose one placement entry");

    const auto clip_logs = session.clip_log(place_result.placed[0].clip_id);
    require(clip_logs.size() == 1,
            "clip log accessor should expose one placement entry");

    const auto collection_logs = session.collection_log(collection_query);
    require(collection_logs.size() == 1,
            "collection log accessor should expose one placement entry");

    const auto exact_collection_logs =
        session.exact_collection_log(CollectionKind::Bin, {}, "bin-logs");
    require(exact_collection_logs.size() == 1,
            "exact collection log accessor should expose one placement entry");

    const auto bin_logs = session.bin_collection_log("bin-logs");
    require(bin_logs.size() == 1,
            "bin collection log accessor should expose one placement entry");

    const auto& journal = session.journal();
    require(journal.size() == 1,
            "journal accessor should expose one placement entry");

    const auto& log = journal[0];
    require(log.log_id == asset_logs[0].log_id,
            "asset log accessor should preserve the journal log id");
    require(log.log_id == batch_logs[0].log_id,
            "batch log accessor should preserve the journal log id");
    require(log.log_id == clip_logs[0].log_id,
            "clip log accessor should preserve the journal log id");
    require(log.log_id == collection_logs[0].log_id,
            "collection log accessor should preserve the journal log id");
    require(log.log_id == exact_collection_logs[0].log_id,
            "exact collection log accessor should preserve the journal log id");
    require(log.log_id == bin_logs[0].log_id,
            "bin collection log accessor should preserve the journal log id");
    require(log.batch_id == place_result.batch_id,
            "journal log should preserve the placement batch id");
    require(log.clip_id == place_result.placed[0].clip_id,
            "journal log should preserve the placed clip id");
    require(log.asset_id == asset.id,
            "journal log should preserve the asset identity");
    require(log.source_path == source_path.string(),
            "journal log should preserve the source path");
    require(log.resolved_media_path == source_path.string(),
            "journal log should preserve the resolved media path");
    require(log.collection_kind == CollectionKind::Bin,
            "journal log should preserve the bin collection kind");
    require(log.collection_key == "bin-logs",
            "journal log should preserve the bin collection key");
    require(log.source_bin_id == "bin-logs",
            "journal log should preserve the source bin id");
    require(log.version_id == "v-log",
            "journal log should preserve the version binding");
    require(log.version_order == 4,
            "journal log should preserve the version order");
    require(log.sequence_name == "Collection Log Accessors",
            "journal log should preserve the destination sequence name");
    require(log.sequence_version_id == "cut-log",
            "journal log should preserve the batch sequence version id");
    require(log.review_round_id == "review-log",
            "journal log should preserve the batch review-round id");
    require(log.action == "append",
            "journal log should preserve the placement action");
    require(log.adopted && !log.candidate,
            "journal log should preserve the adopted-lane identity");
}

void assert_exact_collection_log_filters_ambiguous_keys_and_normalizes_bin_alias_inputs(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Exact Collection Log Coverage"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession session(ingress, &history);

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const fs::path bin_group_path =
        root / "media" / "timeline_ingress_exact_collection_log_bin_group.mov";
    write_text(bin_group_path, "timeline-ingress-exact-collection-log-bin-group");
    AssetInfo bin_group_asset = make_video_asset(bin_group_path, "Log Hero Group");

    CollectionPlacementBuilder bin_group_builder;
    bin_group_builder.set_bin_group_collection("grp-log", "Log Group", "bin-log");
    auto bin_group_add = bin_group_builder.add_asset(bin_group_asset);
    require(bin_group_add.ok(),
            "exact collection log bin-group builder should accept the asset");

    const auto bin_group_place =
        require_value(session.place(bin_group_builder, options),
                      "exact collection log bin-group placement");
    require(bin_group_place.placed.size() == 1,
            "exact collection log bin-group placement should place one item");

    const fs::path candidate_path =
        root / "media" / "timeline_ingress_exact_collection_log_candidate.mov";
    write_text(candidate_path, "timeline-ingress-exact-collection-log-candidate");
    AssetInfo candidate_asset = make_video_asset(candidate_path, "Log Hero Candidate");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("grp-log",
                                               "Log Group Candidates",
                                               "bin-log");
    auto candidate_add = candidate_builder.add_asset(candidate_asset);
    require(candidate_add.ok(),
            "exact collection log candidate builder should accept the asset");

    const auto candidate_place =
        require_value(session.place(candidate_builder, options),
                      "exact collection log candidate placement");
    require(candidate_place.placed.size() == 1,
            "exact collection log candidate placement should place one item");

    TimelineCollectionReferenceQuery ambiguous_query;
    ambiguous_query.collection_key = "grp-log";
    ambiguous_query.source_bin_id = "bin-log";

    const auto ambiguous_logs = session.collection_log(ambiguous_query);
    require(ambiguous_logs.size() == 2,
            "ambiguous collection log should expose both matching collection entries");

    const auto exact_logs =
        session.exact_collection_log(CollectionKind::BinGroup,
                                     "grp-log",
                                     "bin-log");
    require(exact_logs.size() == 1,
            "exact collection log should isolate the requested collection kind");
    require(exact_logs[0].collection_kind == CollectionKind::BinGroup,
            "exact collection log should preserve the requested collection kind");
    require(exact_logs[0].collection_key == "grp-log",
            "exact collection log should preserve the requested collection key");
    require(exact_logs[0].source_bin_id == "bin-log",
            "exact collection log should preserve the requested source bin");
    require(exact_logs[0].batch_id == bin_group_place.batch_id,
            "exact collection log should preserve the matching placement batch id");

    const fs::path bin_alias_path =
        root / "media" / "timeline_ingress_exact_collection_log_bin_alias.mov";
    write_text(bin_alias_path, "timeline-ingress-exact-collection-log-bin-alias");
    AssetInfo bin_alias_asset = make_video_asset(bin_alias_path, "Log Alias Asset");

    CollectionPlacementBuilder bin_alias_builder;
    bin_alias_builder.set_bin_collection("bin-log-alias", "Log Alias Bin");
    auto bin_alias_add = bin_alias_builder.add_asset(bin_alias_asset);
    require(bin_alias_add.ok(),
            "exact collection log bin-alias builder should accept the asset");

    const auto bin_alias_place =
        require_value(session.place(bin_alias_builder, options),
                      "exact collection log bin-alias placement");
    require(bin_alias_place.placed.size() == 1,
            "exact collection log bin-alias placement should place one item");

    const auto helper_logs = session.bin_collection_log("bin-log-alias");
    require(helper_logs.size() == 1,
            "bin collection log helper should expose one placement entry");

    const auto source_only_exact_logs =
        session.exact_collection_log(CollectionKind::Bin, {}, "bin-log-alias");
    require(source_only_exact_logs.size() == 1,
            "exact collection log should accept source-bin-only bin aliases");
    require(source_only_exact_logs[0].log_id == helper_logs[0].log_id,
            "source-bin-only exact collection log should match the bin helper log");

    const auto key_only_exact_logs =
        session.exact_collection_log(CollectionKind::Bin, "bin-log-alias", {});
    require(key_only_exact_logs.size() == 1,
            "exact collection log should accept collection-key-only bin aliases");
    require(key_only_exact_logs[0].log_id == helper_logs[0].log_id,
            "collection-key-only exact collection log should match the bin helper log");
    require(key_only_exact_logs[0].batch_id == bin_alias_place.batch_id,
            "collection-key-only exact collection log should preserve the matching batch id");
}

void assert_formal_collection_reentry_keeps_required_binding_when_batch_binding_is_dropped(
    const fs::path& root) {
    Sequence source_sequence(
        make_sequence_settings("Formal Collection Binding Source"));
    Sequence target_sequence(
        make_sequence_settings("Formal Collection Binding Target"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path version_source_path =
        root / "media" / "timeline_ingress_formal_version_reentry.mov";
    write_text(version_source_path, "timeline-ingress-formal-version-reentry");

    AssetInfo version_asset =
        make_video_asset(version_source_path, "Version Re-entry Hero");
    CollectionPlacementBuilder version_builder;
    version_builder.set_version_collection("v7", 7, "Version 7", "bin-formal");
    auto version_add = version_builder.add_asset(version_asset);
    require(version_add.ok(),
            "formal version re-entry builder should accept the asset");

    TimelineCollectionPlacementBuildOptions version_options;
    version_options.sequence = &source_sequence;
    version_options.mode = PlacementMode::Append;
    version_options.sequence_version_id = "cut-formal-v7";

    const auto version_place =
        require_value(session.place(version_builder, version_options),
                      "formal version re-entry placement");
    require(version_place.placed.size() == 1,
            "formal version re-entry should place one source item");

    const auto version_report =
        session.version_collection_report("v7", "bin-formal");
    require(version_report.collection.kind == CollectionKind::VersionSet,
            "formal version collection report should preserve the version kind");
    require(version_report.collection.version_order == 7,
            "formal version collection report should preserve the collection version order");
    require(version_report.assets.size() == 1,
            "formal version collection report should expose one asset");

    CollectionPlacementBuilder version_import_builder;
    CollectionReferenceImportOptions strip_version_binding;
    strip_version_binding.preserve_version_binding = false;
    auto version_import_add =
        version_import_builder.add_collection_report(version_report,
                                                    strip_version_binding);
    require(version_import_add.ok(),
            "formal version import should accept the collection report");

    TimelineCollectionPlacementBuildOptions version_import_options;
    version_import_options.sequence = &target_sequence;
    version_import_options.mode = PlacementMode::Append;

    const auto version_import_request =
        require_value(session.build_request(version_import_builder,
                                            version_import_options),
                      "formal version import build_request");
    require(version_import_request.items.size() == 1,
            "formal version import should build one item");
    require(version_import_request.items[0].grouping.collection.kind
                == CollectionKind::VersionSet,
            "formal version import should stay bound to the version collection");
    require(version_import_request.items[0].grouping.version_id == "v7",
            "formal version import should keep the collection version id");
    require(version_import_request.items[0].grouping.version_order == 7,
            "formal version import should keep the collection version order");

    const auto version_reentry_place =
        require_value(session.place(version_import_builder, version_import_options),
                      "formal version re-entry placement");
    require(version_reentry_place.placed.size() == 1,
            "formal version re-entry should place one imported item");
    require(version_reentry_place.placed[0].version_id == "v7",
            "formal version re-entry should preserve the collection version id");

    const fs::path review_source_path =
        root / "media" / "timeline_ingress_formal_review_round_reentry.mov";
    write_text(review_source_path,
               "timeline-ingress-formal-review-round-reentry");

    AssetInfo review_asset =
        make_video_asset(review_source_path, "Review Re-entry Hero");
    CollectionPlacementBuilder review_builder;
    review_builder.set_review_round_collection("review-77",
                                               "Review 77",
                                               "bin-formal");
    auto review_add = review_builder.add_asset(review_asset);
    require(review_add.ok(),
            "formal review-round re-entry builder should accept the asset");

    TimelineCollectionPlacementBuildOptions review_options;
    review_options.sequence = &source_sequence;
    review_options.mode = PlacementMode::Append;
    review_options.review_round_id = "batch-review-77";

    const auto review_place =
        require_value(session.place(review_builder, review_options),
                      "formal review-round re-entry placement");
    require(review_place.placed.size() == 1,
            "formal review-round re-entry should place one source item");

    const auto review_report =
        session.review_round_collection_report("review-77", "bin-formal");
    require(review_report.collection.kind == CollectionKind::ReviewRound,
            "formal review-round collection report should preserve the review kind");
    require(review_report.assets.size() == 1,
            "formal review-round collection report should expose one asset");

    CollectionPlacementBuilder review_import_builder;
    CollectionReferenceImportOptions strip_review_binding;
    strip_review_binding.preserve_review_round = false;
    auto review_import_add =
        review_import_builder.add_collection_report(review_report,
                                                    strip_review_binding);
    require(review_import_add.ok(),
            "formal review-round import should accept the collection report");

    TimelineCollectionPlacementBuildOptions review_import_options;
    review_import_options.sequence = &target_sequence;
    review_import_options.mode = PlacementMode::Append;

    const auto review_import_request =
        require_value(session.build_request(review_import_builder,
                                            review_import_options),
                      "formal review-round import build_request");
    require(review_import_request.items.size() == 1,
            "formal review-round import should build one item");
    require(review_import_request.items[0].grouping.collection.kind
                == CollectionKind::ReviewRound,
            "formal review-round import should stay bound to the review-round collection");
    require(review_import_request.items[0].grouping.review_round_id
                == "review-77",
            "formal review-round import should keep the collection review-round id");

    const auto review_reentry_place =
        require_value(session.place(review_import_builder, review_import_options),
                      "formal review-round re-entry placement");
    require(review_reentry_place.placed.size() == 1,
            "formal review-round re-entry should place one imported item");
    require(review_reentry_place.placed[0].review_round_id == "review-77",
            "formal review-round re-entry should preserve the collection review-round id");
}

void assert_empty_collection_report_seeds_builder_collection_defaults(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Empty Tag Collection Report Target"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    TimelineCollectionPlacementReport version_report;
    version_report.collection.kind = CollectionKind::VersionSet;
    version_report.collection.collection_key = "v-empty";
    version_report.collection.collection_label = "Version Empty";
    version_report.collection.source_bin_id = "bin-empty";
    version_report.collection.version_order = 9;

    CollectionPlacementBuilder version_builder;
    auto version_import_add = version_builder.add_collection_report(version_report);
    require(version_import_add.ok(),
            "editing empty version collection report should be accepted");

    const fs::path version_source_path =
        root / "media" / "timeline_ingress_empty_version_report.mov";
    write_text(version_source_path, "timeline-ingress-empty-version-report");

    auto version_add = version_builder.add_asset(
        make_video_asset(version_source_path, "Empty Version Report Hero"));
    require(version_add.ok(),
            "editing empty version collection report should allow adding assets");

    TimelineCollectionPlacementBuildOptions version_options;
    version_options.sequence = &sequence;
    version_options.mode = PlacementMode::Append;

    const auto version_request =
        require_value(session.build_request(version_builder, version_options),
                      "editing empty version report build_request");
    require(version_request.items.size() == 1,
            "editing empty version report should build one item");
    require(version_request.items[0].grouping.collection.kind == CollectionKind::VersionSet,
            "editing empty version report should preserve the version collection kind");
    require(version_request.items[0].grouping.collection.collection_key == "v-empty",
            "editing empty version report should preserve the collection key");
    require(version_request.items[0].grouping.collection.source_bin_id == "bin-empty",
            "editing empty version report should preserve the source bin");
    require(version_request.items[0].grouping.version_id == "v-empty",
            "editing empty version report should preserve the version binding");
    require(version_request.items[0].grouping.version_order == 9,
            "editing empty version report should preserve the version order");

    TimelineCollectionPlacementReport review_report;
    review_report.collection.kind = CollectionKind::ReviewRound;
    review_report.collection.collection_key = "review-empty";
    review_report.collection.collection_label = "Review Empty";
    review_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder review_builder;
    auto review_import_add = review_builder.add_collection_report(review_report);
    require(review_import_add.ok(),
            "editing empty review-round collection report should be accepted");

    const fs::path review_source_path =
        root / "media" / "timeline_ingress_empty_review_report.mov";
    write_text(review_source_path, "timeline-ingress-empty-review-report");

    auto review_add = review_builder.add_asset(
        make_video_asset(review_source_path, "Empty Review Report Hero"));
    require(review_add.ok(),
            "editing empty review-round collection report should allow adding assets");

    TimelineCollectionPlacementBuildOptions review_options;
    review_options.sequence = &sequence;
    review_options.mode = PlacementMode::Append;

    const auto review_request =
        require_value(session.build_request(review_builder, review_options),
                      "editing empty review-round report build_request");
    require(review_request.items.size() == 1,
            "editing empty review-round report should build one item");
    require(review_request.items[0].grouping.collection.kind == CollectionKind::ReviewRound,
            "editing empty review-round report should preserve the review collection kind");
    require(review_request.items[0].grouping.collection.collection_key == "review-empty",
            "editing empty review-round report should preserve the collection key");
    require(review_request.items[0].grouping.collection.source_bin_id == "bin-empty",
            "editing empty review-round report should preserve the source bin");
    require(review_request.items[0].grouping.review_round_id == "review-empty",
            "editing empty review-round report should preserve the review binding");

    const auto review_place =
        require_value(session.place(review_builder, review_options),
                      "editing empty review-round report placement");
    require(review_place.placed.size() == 1,
            "editing empty review-round report should place one item");

    const auto review_collection_report =
        session.review_round_collection_report("review-empty", "bin-empty");
    require(review_collection_report.collection.asset_count == 1,
            "editing empty review-round report should remain queryable through the review helper");
    require(review_collection_report.collection.clip_count == 1,
            "editing empty review-round report should place one review-bound clip");

    TimelineCollectionPlacementReport tag_report;
    tag_report.collection.kind = CollectionKind::TagSet;
    tag_report.collection.collection_key = "hero,select";
    tag_report.collection.collection_label = "Hero Selects";
    tag_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder tag_builder;
    auto tag_import_add = tag_builder.add_collection_report(tag_report);
    require(tag_import_add.ok(),
            "editing empty tag-set collection report should be accepted");

    const fs::path tag_source_path =
        root / "media" / "timeline_ingress_empty_tag_report.mov";
    write_text(tag_source_path, "timeline-ingress-empty-tag-report");

    auto tag_add = tag_builder.add_asset(
        make_video_asset(tag_source_path, "Empty Tag Report Hero"));
    require(tag_add.ok(),
            "editing empty tag-set collection report should allow adding assets");

    TimelineCollectionPlacementBuildOptions tag_options;
    tag_options.sequence = &sequence;
    tag_options.mode = PlacementMode::Append;

    const auto tag_request =
        require_value(session.build_request(tag_builder, tag_options),
                      "editing empty tag-set report build_request");
    require(tag_request.items.size() == 1,
            "editing empty tag-set report should build one item");
    require(tag_request.items[0].grouping.collection.kind == CollectionKind::TagSet,
            "editing empty tag-set report should preserve the tag-set collection kind");
    require(tag_request.items[0].grouping.collection.collection_key == "hero,select",
            "editing empty tag-set report should preserve the normalized collection key");
    require(tag_request.items[0].grouping.tags.size() == 2,
            "editing empty tag-set report should restore both tags");
    require(tag_request.items[0].grouping.tags[0] == "hero",
            "editing empty tag-set report should restore the first canonical tag");
    require(tag_request.items[0].grouping.tags[1] == "select",
            "editing empty tag-set report should restore the second canonical tag");

    TimelineCollectionPlacementReport bin_group_report;
    bin_group_report.collection.kind = CollectionKind::BinGroup;
    bin_group_report.collection.collection_key = "grp-empty";
    bin_group_report.collection.collection_label = "Group Empty";
    bin_group_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder bin_group_builder;
    auto bin_group_import_add =
        bin_group_builder.add_collection_report(bin_group_report);
    require(bin_group_import_add.ok(),
            "editing empty bin-group collection report should seed builder defaults");
    require(bin_group_builder.grouping_defaults().origin_group_id == "grp-empty",
            "editing empty bin-group collection report should seed the origin group id");
    require(bin_group_builder.grouping_defaults().origin_group_label == "Group Empty",
            "editing empty bin-group collection report should seed the origin group label");

    TimelineCollectionPlacementReport shooting_day_report;
    shooting_day_report.collection.kind = CollectionKind::ShootingDay;
    shooting_day_report.collection.collection_key = "day-empty";
    shooting_day_report.collection.collection_label = "Day Empty";
    shooting_day_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder shooting_day_builder;
    auto shooting_day_import_add =
        shooting_day_builder.add_collection_report(shooting_day_report);
    require(shooting_day_import_add.ok(),
            "editing empty shooting-day collection report should seed builder defaults");
    require(shooting_day_builder.grouping_defaults().shooting_day_id == "day-empty",
            "editing empty shooting-day collection report should seed the shooting-day id");

    TimelineCollectionPlacementReport camera_angle_report;
    camera_angle_report.collection.kind = CollectionKind::CameraAngle;
    camera_angle_report.collection.collection_key = "cam-empty";
    camera_angle_report.collection.collection_label = "Camera Empty";
    camera_angle_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder camera_angle_builder;
    auto camera_angle_import_add =
        camera_angle_builder.add_collection_report(camera_angle_report);
    require(camera_angle_import_add.ok(),
            "editing empty camera-angle collection report should seed builder defaults");
    require(camera_angle_builder.grouping_defaults().camera_angle_id == "cam-empty",
            "editing empty camera-angle collection report should seed the camera-angle id");

    TimelineCollectionPlacementReport character_report;
    character_report.collection.kind = CollectionKind::Character;
    character_report.collection.collection_key = "hero-empty";
    character_report.collection.collection_label = "Hero Empty";
    character_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder character_builder;
    auto character_import_add =
        character_builder.add_collection_report(character_report);
    require(character_import_add.ok(),
            "editing empty character collection report should seed builder defaults");
    require(character_builder.grouping_defaults().character_id == "hero-empty",
            "editing empty character collection report should seed the character id");

    const auto tag_place =
        require_value(session.place(tag_builder, tag_options),
                      "editing empty tag-set report placement");
    require(tag_place.placed.size() == 1,
            "editing empty tag-set report should place one item");

    const auto tag_collection_report =
        session.tag_collection_report({"select", "hero"}, "bin-empty");
    require(tag_collection_report.collection.asset_count == 1,
            "editing empty tag-set report should remain queryable through the tag helper");
    require(tag_collection_report.collection.clip_count == 1,
            "editing empty tag-set report should place one tag-bound clip");
}

void assert_editing_surface_make_builder_accepts_empty_formal_collection_inputs(
    const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Empty Formal Builder Source"));
    Sequence target_sequence(make_sequence_settings("Empty Formal Builder Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    const fs::path source_path =
        root / "media" / "timeline_ingress_empty_formal_builder_source.mov";
    write_text(source_path, "timeline-ingress-empty-formal-builder-source");

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_collection("bin-empty-formal-builder",
                                      "Empty Formal Builder Bin");
    auto source_add = source_builder.add_asset(
        make_video_asset(source_path, "Empty Formal Builder Source Asset"));
    require(source_add.ok(),
            "empty formal builder source should accept the batch-bound asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;
    source_options.sequence_version_id = "cut-empty-formal-builder";
    source_options.review_round_id = "review-empty-formal-builder";

    const auto source_place =
        require_value(source_session.place(source_builder, source_options),
                      "empty formal builder source placement");
    require(source_place.placed.size() == 1,
            "empty formal builder source placement should place one item");

    const auto empty_version_report =
        source_session.version_collection_report("cut-empty-formal-builder");
    require(empty_version_report.collection.kind == CollectionKind::VersionSet,
            "empty formal builder version report should preserve the collection kind");
    require(empty_version_report.assets.empty(),
            "empty formal builder version report should stay empty");

    auto report_builder_result =
        import_session.make_builder(empty_version_report);
    require(report_builder_result.ok(),
            "editing make_builder(report) should accept empty formal reports");
    auto report_builder = std::move(report_builder_result.value());
    require(report_builder.size() == 0,
            "editing make_builder(report) should not materialize placeholder items");
    require(report_builder.collection().kind == CollectionKind::VersionSet,
            "editing make_builder(report) should seed the version collection kind");
    require(report_builder.collection().collection_key == "cut-empty-formal-builder",
            "editing make_builder(report) should seed the version collection key");
    require(report_builder.grouping_defaults().version_id
                == "cut-empty-formal-builder",
            "editing make_builder(report) should seed the version binding");

    std::vector<TimelineCollectionReferenceQuery> matching_empty_queries;
    matching_empty_queries.push_back(
        hola::editing::make_exact_collection_query(CollectionKind::VersionSet,
                                                   "cut-empty-formal-builder"));
    matching_empty_queries.push_back(
        hola::editing::make_exact_collection_query(CollectionKind::VersionSet,
                                                   "cut-empty-formal-builder"));
    auto matching_query_builder_result =
        import_session.make_builder(matching_empty_queries);
    require(matching_query_builder_result.ok(),
            "editing make_builder(queries) should accept matching empty formal queries");
    auto matching_query_builder =
        std::move(matching_query_builder_result.value());
    require(matching_query_builder.size() == 0,
            "editing make_builder(queries) should not materialize empty query placeholders");
    require(matching_query_builder.collection().kind == CollectionKind::VersionSet,
            "editing make_builder(queries) should seed the matching version collection kind");
    require(matching_query_builder.collection().collection_key
                == "cut-empty-formal-builder",
            "editing make_builder(queries) should seed the matching version collection key");
    require(matching_query_builder.grouping_defaults().version_id
                == "cut-empty-formal-builder",
            "editing make_builder(queries) should seed the matching version binding");

    const fs::path matching_followup_path =
        root / "media" / "timeline_ingress_empty_formal_builder_query_batch_followup.mov";
    write_text(matching_followup_path,
               "timeline-ingress-empty-formal-builder-query-batch-followup");
    auto matching_followup_add = matching_query_builder.add_asset(
        make_video_asset(matching_followup_path,
                         "Empty Formal Builder Query Batch Followup"));
    require(matching_followup_add.ok(),
            "editing make_builder(queries) should allow matching-query followup assets");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto matching_query_request =
        require_value(import_session.build_request(matching_query_builder,
                                                   import_options),
                      "empty formal builder matching-query build_request");
    require(matching_query_request.items.size() == 1,
            "empty formal builder matching-query build_request should materialize one item");
    require(matching_query_request.items[0].grouping.collection.kind
                == CollectionKind::VersionSet,
            "empty formal builder matching-query build_request should preserve the collection kind");
    require(matching_query_request.items[0].grouping.collection.collection_key
                == "cut-empty-formal-builder",
            "empty formal builder matching-query build_request should preserve the collection key");
    require(matching_query_request.items[0].grouping.version_id
                == "cut-empty-formal-builder",
            "empty formal builder matching-query build_request should preserve the version binding");

    std::vector<TimelineCollectionReferenceQuery> conflicting_empty_queries;
    conflicting_empty_queries.push_back(
        hola::editing::make_exact_collection_query(CollectionKind::VersionSet,
                                                   "cut-empty-formal-builder"));
    conflicting_empty_queries.push_back(
        hola::editing::make_exact_collection_query(CollectionKind::ReviewRound,
                                                   "review-empty-formal-builder"));
    auto conflicting_query_builder_result =
        import_session.make_builder(conflicting_empty_queries);
    require(!conflicting_query_builder_result.ok(),
            "editing make_builder(queries) should reject conflicting empty formal queries");

    const fs::path version_followup_path =
        root / "media" / "timeline_ingress_empty_formal_builder_version_followup.mov";
    write_text(version_followup_path,
               "timeline-ingress-empty-formal-builder-version-followup");

    auto version_followup_add = report_builder.add_asset(
        make_video_asset(version_followup_path,
                         "Empty Formal Builder Version Followup"));
    require(version_followup_add.ok(),
            "editing make_builder(report) should allow followup assets");

    const auto report_request =
        require_value(import_session.build_request(report_builder, import_options),
                      "empty formal builder report build_request");
    require(report_request.items.size() == 1,
            "empty formal builder report build_request should materialize one item");
    require(report_request.items[0].grouping.collection.kind == CollectionKind::VersionSet,
            "empty formal builder report build_request should preserve the collection kind");
    require(report_request.items[0].grouping.collection.collection_key
                == "cut-empty-formal-builder",
            "empty formal builder report build_request should preserve the collection key");
    require(report_request.items[0].grouping.version_id == "cut-empty-formal-builder",
            "empty formal builder report build_request should preserve the version binding");

    const auto report_place =
        require_value(import_session.place(report_builder, import_options),
                      "empty formal builder report placement");
    require(report_place.placed.size() == 1,
            "empty formal builder report placement should place one imported item");
    require(report_place.placed[0].collection_kind == CollectionKind::VersionSet,
            "empty formal builder report placement should preserve the collection kind");
    require(report_place.placed[0].version_id == "cut-empty-formal-builder",
            "empty formal builder report placement should preserve the version binding");

    const auto imported_version_collection_report =
        import_session.version_collection_report("cut-empty-formal-builder");
    require(imported_version_collection_report.collection.asset_count == 1,
            "empty formal builder report placement should create one exact version collection asset");
    require(imported_version_collection_report.collection.clip_count == 1,
            "empty formal builder report placement should create one exact version collection clip");

    auto query_builder_result = import_session.make_builder(
        hola::editing::make_exact_collection_query(CollectionKind::ReviewRound,
                                                   "review-empty-formal-builder"));
    require(query_builder_result.ok(),
            "editing make_builder(query) should accept empty formal queries");
    auto query_builder = std::move(query_builder_result.value());
    require(query_builder.size() == 0,
            "editing make_builder(query) should not materialize placeholder items");
    require(query_builder.collection().kind == CollectionKind::ReviewRound,
            "editing make_builder(query) should seed the review-round collection kind");
    require(query_builder.collection().collection_key == "review-empty-formal-builder",
            "editing make_builder(query) should seed the review-round collection key");
    require(query_builder.grouping_defaults().review_round_id
                == "review-empty-formal-builder",
            "editing make_builder(query) should seed the review-round binding");

    const fs::path review_followup_path =
        root / "media" / "timeline_ingress_empty_formal_builder_review_followup.mov";
    write_text(review_followup_path,
               "timeline-ingress-empty-formal-builder-review-followup");

    auto review_followup_add = query_builder.add_asset(
        make_video_asset(review_followup_path,
                         "Empty Formal Builder Review Followup"));
    require(review_followup_add.ok(),
            "editing make_builder(query) should allow followup assets");

    const auto query_request =
        require_value(import_session.build_request(query_builder, import_options),
                      "empty formal builder query build_request");
    require(query_request.items.size() == 1,
            "empty formal builder query build_request should materialize one item");
    require(query_request.items[0].grouping.collection.kind == CollectionKind::ReviewRound,
            "empty formal builder query build_request should preserve the collection kind");
    require(query_request.items[0].grouping.collection.collection_key
                == "review-empty-formal-builder",
            "empty formal builder query build_request should preserve the collection key");
    require(query_request.items[0].grouping.review_round_id
                == "review-empty-formal-builder",
            "empty formal builder query build_request should preserve the review-round binding");

    const auto query_place =
        require_value(import_session.place(query_builder, import_options),
                      "empty formal builder query placement");
    require(query_place.placed.size() == 1,
            "empty formal builder query placement should place one imported item");
    require(query_place.placed[0].collection_kind == CollectionKind::ReviewRound,
            "empty formal builder query placement should preserve the collection kind");
    require(query_place.placed[0].review_round_id == "review-empty-formal-builder",
            "empty formal builder query placement should preserve the review-round binding");

    const auto imported_review_collection_report =
        import_session.review_round_collection_report("review-empty-formal-builder");
    require(imported_review_collection_report.collection.asset_count == 1,
            "empty formal builder query placement should create one exact review collection asset");
    require(imported_review_collection_report.collection.clip_count == 1,
            "empty formal builder query placement should create one exact review collection clip");
    require(history.count() == 2,
            "empty formal builder placements should record both followup imports");
}

void assert_editing_surface_set_grouping_defaults_materializes_collection_bindings() {
    struct Case {
        CollectionKind kind;
        std::string collection_key;
        std::string collection_label;
        std::string source_bin_id;
        i32 version_order = 0;
    };

    const std::vector<Case> cases = {
        {CollectionKind::BinGroup, "grp-defaults", "Defaults Group", "bin-defaults"},
        {CollectionKind::ShootingDay, "day-defaults", "Defaults Day", "bin-defaults"},
        {CollectionKind::CameraAngle, "cam-defaults", "Defaults Camera", "bin-defaults"},
        {CollectionKind::Character, "hero-defaults", "Defaults Character", "bin-defaults"},
        {CollectionKind::VersionSet, "v-defaults", "Defaults Version", "bin-defaults", 11},
        {CollectionKind::TagSet, "hero,select", "Defaults Tags", "bin-defaults"},
        {CollectionKind::ReviewRound, "review-defaults", "Defaults Review", "bin-defaults"},
    };

    for (const auto& test_case : cases) {
        MaterialGrouping grouping;
        grouping.collection = make_collection(test_case.kind,
                                              test_case.collection_key,
                                              test_case.collection_label,
                                              test_case.source_bin_id);
        grouping.version_order = test_case.version_order;

        TimelineCollectionPlacementBuilder builder;
        builder.set_grouping_defaults(grouping);

        const auto& defaults = builder.grouping_defaults();
        const std::string context =
            "editing set_grouping_defaults case[" + test_case.collection_key + "]";

        require(builder.collection().kind == test_case.kind,
                context + " should preserve the collection kind");
        require(builder.collection().collection_key == test_case.collection_key,
                context + " should preserve the collection key");
        require(builder.collection().source_bin_id == test_case.source_bin_id,
                context + " should preserve the source bin");

        switch (test_case.kind) {
        case CollectionKind::BinGroup:
            require(defaults.origin_group_id == test_case.collection_key,
                    context + " should materialize the origin group id");
            require(defaults.origin_group_label == test_case.collection_label,
                    context + " should materialize the origin group label");
            break;
        case CollectionKind::CandidateSet:
            require(defaults.candidate_set_id == test_case.collection_key,
                    context + " should materialize the candidate-set id");
            require(defaults.candidate_set_label == test_case.collection_label,
                    context + " should materialize the candidate-set label");
            break;
        case CollectionKind::ShootingDay:
            require(defaults.shooting_day_id == test_case.collection_key,
                    context + " should materialize the shooting-day id");
            break;
        case CollectionKind::CameraAngle:
            require(defaults.camera_angle_id == test_case.collection_key,
                    context + " should materialize the camera-angle id");
            break;
        case CollectionKind::Character:
            require(defaults.character_id == test_case.collection_key,
                    context + " should materialize the character id");
            break;
        case CollectionKind::VersionSet:
            require(defaults.version_id == test_case.collection_key,
                    context + " should materialize the version id");
            require(defaults.version_order == test_case.version_order,
                    context + " should preserve the version order");
            break;
        case CollectionKind::TagSet:
            require(defaults.tags.size() == 2,
                    context + " should materialize canonical tags");
            require(defaults.tags[0] == "hero",
                    context + " should materialize the first canonical tag");
            require(defaults.tags[1] == "select",
                    context + " should materialize the second canonical tag");
            break;
        case CollectionKind::ReviewRound:
            require(defaults.review_round_id == test_case.collection_key,
                    context + " should materialize the review-round id");
            break;
        default:
            fail("unexpected editing set_grouping_defaults case");
        }
    }
}

void assert_editing_surface_set_grouping_defaults_replaces_stale_lane_and_reflux_defaults(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Editing Set Grouping Defaults Reset"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    MaterialGrouping grouping;
    grouping.collection = make_collection(CollectionKind::VersionSet,
                                          "v-clean",
                                          "Clean Version",
                                          "bin-clean");
    grouping.version_order = 5;

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    auto verify_request = [&](TimelineCollectionPlacementBuilder& builder,
                              std::string asset_stem,
                              const std::string& context) {
        builder.set_grouping_defaults(grouping);

        const fs::path asset_path =
            root / "media" / (std::move(asset_stem) + ".mov");
        write_text(asset_path, context);

        auto add = builder.add_asset(
            make_video_asset(asset_path, "Editing " + asset_path.stem().string()));
        require(add.ok(), context + " should accept the asset");

        const auto request =
            require_value(session.build_request(builder, options), context + " build_request");
        require(request.items.size() == 1, context + " should build one item");
        const auto& item = request.items[0];

        require(item.grouping.collection.kind == CollectionKind::VersionSet,
                context + " should preserve the version collection kind");
        require(item.grouping.collection.collection_key == "v-clean",
                context + " should replace the collection key");
        require(item.grouping.version_id == "v-clean",
                context + " should replace the version binding");
        require(item.grouping.version_order == 5,
                context + " should preserve the version order");
        require(!item.candidate_only,
                context + " should clear stale candidate-only defaults");
        require(!item.adopted,
                context + " should clear stale adopted defaults");
        require(!item.is_reflux,
                context + " should clear stale reflux defaults");
    };

    TimelineCollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_only(true);
    candidate_builder.set_reflux(true);
    verify_request(candidate_builder,
                   "timeline_ingress_set_grouping_defaults_candidate_reset",
                   "editing set_grouping_defaults after candidate/reflux defaults");

    TimelineCollectionPlacementBuilder adopted_builder;
    adopted_builder.set_adopted(true);
    adopted_builder.set_reflux(true);
    verify_request(adopted_builder,
                   "timeline_ingress_set_grouping_defaults_adopted_reset",
                   "editing set_grouping_defaults after adopted/reflux defaults");
}

void assert_editing_surface_seeded_formal_collection_defaults_can_be_retargeted(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Editing Seeded Collection Retarget"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    struct Case {
        CollectionKind kind;
        std::string initial_key;
        std::string initial_label;
        std::string source_bin_id;
        std::string next_key;
        std::string next_label;
        std::vector<std::string> next_tags;
        i32 initial_version_order = 0;
        i32 next_version_order = 0;
    };

    const std::vector<Case> cases = {
        {CollectionKind::BinGroup,
         "grp-empty",
         "Group Empty",
         "bin-retarget",
         "grp-retarget",
         "Group Retarget"},
        {CollectionKind::ShootingDay,
         "day-empty",
         "Day Empty",
         "bin-retarget",
         "day-retarget"},
        {CollectionKind::CameraAngle,
         "cam-empty",
         "Camera Empty",
         "bin-retarget",
         "cam-retarget"},
        {CollectionKind::Character,
         "hero-empty",
         "Hero Empty",
         "bin-retarget",
         "hero-retarget"},
        {CollectionKind::VersionSet,
         "v-empty",
         "Version Empty",
         "bin-retarget",
         "v-retarget",
         {},
         {},
         9,
         12},
        {CollectionKind::TagSet,
         "hero,select",
         "Hero Selects",
         "bin-retarget",
         "pickup,select",
         {},
         {"select", "pickup", "select"}},
        {CollectionKind::ReviewRound,
         "review-empty",
         "Review Empty",
         "bin-retarget",
         "review-retarget"},
    };

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    size_t index = 0;
    for (const auto& test_case : cases) {
        TimelineCollectionPlacementReport report;
        report.collection.kind = test_case.kind;
        report.collection.collection_key = test_case.initial_key;
        report.collection.collection_label = test_case.initial_label;
        report.collection.source_bin_id = test_case.source_bin_id;
        report.collection.version_order = test_case.initial_version_order;

        TimelineCollectionPlacementBuilder builder;
        auto import_add = builder.add_collection_report(report);
        require(import_add.ok(),
                "editing seeded formal collection retarget import should be accepted");

        switch (test_case.kind) {
        case CollectionKind::BinGroup:
            builder.set_origin_group(test_case.next_key, test_case.next_label);
            break;
        case CollectionKind::ShootingDay:
            builder.set_shooting_day(test_case.next_key);
            break;
        case CollectionKind::CameraAngle:
            builder.set_camera_angle(test_case.next_key);
            break;
        case CollectionKind::Character:
            builder.set_character(test_case.next_key);
            break;
        case CollectionKind::VersionSet:
            builder.set_version(test_case.next_key, test_case.next_version_order);
            break;
        case CollectionKind::TagSet:
            builder.set_tags(test_case.next_tags);
            break;
        case CollectionKind::ReviewRound:
            builder.set_review_round(test_case.next_key);
            break;
        default:
            fail("unexpected editing seeded formal collection retarget case");
        }

        require(builder.collection().kind == test_case.kind,
                "editing seeded formal collection retarget should preserve the collection kind");
        require(builder.collection().collection_key == test_case.next_key,
                "editing seeded formal collection retarget should refresh the builder collection key");

        const fs::path asset_path =
            root / "media"
            / ("timeline_ingress_seeded_collection_retarget_"
               + std::to_string(index) + ".mov");
        write_text(asset_path,
                   "timeline-ingress-seeded-collection-retarget-"
                       + std::to_string(index));

        auto add_result = builder.add_asset(
            make_video_asset(asset_path,
                             "Editing Seeded Retarget " + std::to_string(index)));
        require(add_result.ok(),
                "editing seeded formal collection retarget builder should accept the asset");

        const auto request =
            require_value(session.build_request(builder, options),
                          "editing seeded formal collection retarget build_request");
        require(request.items.size() == 1,
                "editing seeded formal collection retarget should build one item");
        const auto& item = request.items[0];

        require(item.grouping.collection.kind == test_case.kind,
                "editing seeded formal collection retarget should preserve the collection kind");
        require(item.grouping.collection.collection_key == test_case.next_key,
                "editing seeded formal collection retarget should bind new collection key");
        require(item.grouping.collection.source_bin_id == test_case.source_bin_id,
                "editing seeded formal collection retarget should preserve the source bin");

        switch (test_case.kind) {
        case CollectionKind::BinGroup:
            require(item.grouping.origin_group_id == test_case.next_key,
                    "editing seeded bin-group retarget should bind the new origin group id");
            require(item.grouping.origin_group_label == test_case.next_label,
                    "editing seeded bin-group retarget should bind the new origin group label");
            require(builder.collection().label == test_case.next_label,
                    "editing seeded bin-group retarget should refresh the builder collection label");
            break;
        case CollectionKind::CandidateSet:
            require(item.grouping.candidate_set_id == test_case.next_key,
                    "editing seeded candidate-set retarget should bind the new candidate-set id");
            require(item.grouping.candidate_set_label == test_case.next_label,
                    "editing seeded candidate-set retarget should bind the new candidate-set label");
            require(builder.collection().label == test_case.next_label,
                    "editing seeded candidate-set retarget should refresh the builder collection label");
            break;
        case CollectionKind::ShootingDay:
            require(item.grouping.shooting_day_id == test_case.next_key,
                    "editing seeded shooting-day retarget should bind the new shooting-day id");
            break;
        case CollectionKind::CameraAngle:
            require(item.grouping.camera_angle_id == test_case.next_key,
                    "editing seeded camera-angle retarget should bind the new camera-angle id");
            break;
        case CollectionKind::Character:
            require(item.grouping.character_id == test_case.next_key,
                    "editing seeded character retarget should bind the new character id");
            break;
        case CollectionKind::VersionSet:
            require(item.grouping.version_id == test_case.next_key,
                    "editing seeded version retarget should bind the new version id");
            require(item.grouping.version_order == test_case.next_version_order,
                    "editing seeded version retarget should bind the new version order");
            break;
        case CollectionKind::TagSet:
            require(item.grouping.tags.size() == 2,
                    "editing seeded tag retarget should canonicalize duplicate tags");
            require(item.grouping.tags[0] == "pickup",
                    "editing seeded tag retarget should preserve the first canonical tag");
            require(item.grouping.tags[1] == "select",
                    "editing seeded tag retarget should preserve the second canonical tag");
            break;
        case CollectionKind::ReviewRound:
            require(item.grouping.review_round_id == test_case.next_key,
                    "editing seeded review retarget should bind the new review round id");
            break;
        default:
            fail("unexpected editing seeded formal collection retarget verification case");
        }

        ++index;
    }
}

void assert_collection_report_reentry_preserves_editability_constraints(
    const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Locked Collection Report Source"));
    Sequence target_sequence(make_sequence_settings("Locked Collection Report Target"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path source_path =
        root / "media" / "timeline_ingress_locked_collection_report.mov";
    write_text(source_path, "timeline-ingress-locked-collection-report");

    AssetInfo locked_asset = make_video_asset(source_path, "Locked Collection Report Hero");
    CollectionPlacementBuilder locked_builder;
    locked_builder.set_bin_collection("bin-locked", "Locked Bin");

    EditabilitySpec locked_seed_spec;
    locked_seed_spec.spec_name = "editorial-lock";
    locked_seed_spec.spec_revision = "v1";
    locked_builder.set_spec_defaults(locked_seed_spec);

    auto locked_add = locked_builder.add_asset(locked_asset);
    require(locked_add.ok(),
            "locked collection report source builder should accept the asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto locked_place =
        require_value(session.place(locked_builder, source_options),
                      "locked collection report source placement");
    require(locked_place.placed.size() == 1,
            "locked collection report source placement should place one item");

    EditabilitySpec locked_spec = locked_seed_spec;
    locked_spec.editable = false;
    locked_spec.allow_timeline_edit = false;
    set_clip_editability(source_sequence,
                         locked_place.placed[0].clip_id,
                         locked_spec);

    const auto locked_report = session.bin_collection_report("bin-locked");
    require(locked_report.assets.size() == 1,
            "locked collection report should expose one asset summary");
    require(locked_report.assets[0].sites.size() == 1,
            "locked collection report should expose one source site");
    require(!locked_report.assets[0].sites[0].editability_spec.editable,
            "locked collection report should preserve non-editable state");
    require(!locked_report.assets[0].sites[0].editability_spec.allow_timeline_edit,
            "locked collection report should preserve timeline edit restrictions");
    require(locked_report.assets[0].sites[0].editability_spec.spec_name == "editorial-lock",
            "locked collection report should preserve the source spec name");

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(locked_report);
    require(import_add.ok(),
            "locked collection report import should accept the report");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(session.build_request(import_builder, import_options),
                      "locked collection report import build_request");
    require(import_request.items.size() == 1,
            "locked collection report import should build one item");
    require(!import_request.items[0].spec.editable,
            "locked collection report import should preserve non-editable state");
    require(!import_request.items[0].spec.allow_timeline_edit,
            "locked collection report import should preserve timeline edit restrictions");
    require(import_request.items[0].spec.spec_name == "editorial-lock",
            "locked collection report import should preserve the source spec name");

    const auto import_preflight =
        require_value(session.preflight(import_request),
                      "locked collection report import preflight");
    require(!import_preflight.accepted,
            "locked collection report import preflight should reject non-editable reentry");
    require(import_preflight.summary.not_editable_count == 1,
            "locked collection report import preflight should count one non-editable item");
    require(import_preflight.items.size() == 1,
            "locked collection report import preflight should expose one item");
    require(has_issue_code(import_preflight.items[0].validation,
                           ValidationCode::NotEditable),
            "locked collection report import preflight should expose the not-editable issue");
}

void assert_collection_report_reentry_preserves_shared_duration_defaults(
    const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Duration Default Source"));
    Sequence target_sequence(make_sequence_settings("Duration Default Target"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path first_path =
        root / "media" / "timeline_ingress_duration_default_a.mov";
    const fs::path second_path =
        root / "media" / "timeline_ingress_duration_default_b.mov";
    const fs::path followup_path =
        root / "media" / "timeline_ingress_duration_default_followup.mov";
    write_text(first_path, "timeline-ingress-duration-default-a");
    write_text(second_path, "timeline-ingress-duration-default-b");
    write_text(followup_path, "timeline-ingress-duration-default-followup");

    PlacementItem first_item = make_video_item(
        StableId::generate(),
        "Duration Default A",
        first_path,
        make_collection(CollectionKind::Bin,
                        "bin-duration-defaults",
                        "Duration Defaults",
                        "bin-duration-defaults"));
    first_item.source_in = Rational(1, 1);
    first_item.source_out = Rational(5, 1);
    first_item.preferred_duration = Rational(4, 1);

    PlacementItem second_item = make_video_item(
        StableId::generate(),
        "Duration Default B",
        second_path,
        make_collection(CollectionKind::Bin,
                        "bin-duration-defaults",
                        "Duration Defaults",
                        "bin-duration-defaults"));
    second_item.source_in = Rational(2, 1);
    second_item.source_out = Rational(6, 1);
    second_item.preferred_duration = Rational(4, 1);

    CollectionPlacementBuilder source_builder;
    auto first_add = source_builder.append_item(first_item);
    require(first_add.ok(),
            "duration-default source builder should accept the first item");
    auto second_add = source_builder.append_item(second_item);
    require(second_add.ok(),
            "duration-default source builder should accept the second item");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto source_place =
        require_value(session.place(source_builder, source_options),
                      "duration-default source placement");
    require(source_place.placed.size() == 2,
            "duration-default source placement should place two items");

    const auto source_logs = session.batch_log(source_place.batch_id);
    require(source_logs.size() == 2,
            "duration-default source batch log should expose two entries");
    for (const auto& log : source_logs) {
        require(log.preferred_duration == Rational(4, 1),
                "duration-default source batch log should preserve the effective duration");
    }

    const auto report = session.bin_collection_report("bin-duration-defaults");
    require(report.collection.sites.size() == 2,
            "duration-default report should expose two collection sites");
    for (const auto& site : report.collection.sites) {
        require(site.preferred_duration == Rational(4, 1),
                "duration-default report should preserve the effective duration on collection sites");
    }
    require(report.assets.size() == 2,
            "duration-default report should expose two asset summaries");
    for (const auto& asset : report.assets) {
        require(asset.sites.size() == 1,
                "duration-default report should keep one site per imported asset");
        require(asset.sites[0].preferred_duration == Rational(4, 1),
                "duration-default report should preserve the effective duration on asset sites");
    }

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    require(import_add.ok(),
            "duration-default report import should accept the report");

    AssetInfo followup_asset = make_video_asset(followup_path, "Duration Default Followup");
    followup_asset.duration_seconds = 9.0;
    auto followup_add = import_builder.add_asset(followup_asset);
    require(followup_add.ok(),
            "duration-default import builder should accept the followup asset");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(session.build_request(import_builder, import_options),
                      "duration-default import build_request");
    require(import_request.items.size() == 3,
            "duration-default import request should expose the reentry pair plus followup");
    const auto& followup_item = import_request.items[2];
    require(followup_item.source_in.is_zero(),
            "duration-default followup should clear conflicting source-in defaults");
    require(followup_item.source_out.is_zero(),
            "duration-default followup should clear conflicting source-out defaults");
    require(followup_item.preferred_duration == Rational(4, 1),
            "duration-default followup should inherit the shared effective duration");

    const auto import_place =
        require_value(session.place(import_builder, import_options),
                      "duration-default import placement");
    require(import_place.placed.size() == 3,
            "duration-default import placement should place three items");
    const auto& followup_record = import_place.placed[2];
    require(followup_record.timeline_out - followup_record.timeline_in == Rational(4, 1),
            "duration-default followup placement should use the inherited effective duration");

    const auto import_logs = session.batch_log(import_place.batch_id);
    require(import_logs.size() == 3,
            "duration-default import batch log should expose three entries");
    require(import_logs[2].preferred_duration == Rational(4, 1),
            "duration-default import batch log should preserve the inherited effective duration");
}

void assert_editing_surface_reflux_nested_sequence_round_trip_preserves_structured_state() {
    Sequence source_sequence(make_sequence_settings("Editing Reflux Source"));
    Sequence target_sequence(make_sequence_settings("Editing Reflux Target"));
    Sequence imported_sequence(make_sequence_settings("Editing Reflux Imported"));

    AssetIngress ingress;
    const auto register_source = ingress.register_sequence(source_sequence);
    require(register_source.ok(),
            "editing reflux nested-sequence test should register the source sequence");
    TimelineCollectionIngressSession session(ingress);

    CollectionPlacementBuilder builder;
    builder.set_reflux_collection("reflux-roundtrip", "Reflux Round Trip", "bin-reflux");
    EditabilitySpec reflux_spec;
    reflux_spec.spec_name = "editorial-reflux";
    reflux_spec.spec_revision = "r1";
    reflux_spec.width = 1920;
    reflux_spec.height = 1080;
    reflux_spec.frame_rate = Rational(24, 1);
    builder.set_spec_defaults(reflux_spec);
    auto add_nested = builder.add_nested_sequence(source_sequence);
    require(add_nested.ok(),
            "editing reflux nested-sequence builder should accept the source sequence");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &target_sequence;
    options.mode = PlacementMode::Append;

    const auto placed =
        require_value(session.place(builder, options),
                      "editing reflux nested-sequence placement");
    require(placed.placed.size() == 1,
            "editing reflux nested-sequence placement should place one item");
    require(placed.placed[0].content_kind == PlacementContentKind::NestedSequence,
            "editing reflux nested-sequence placement should preserve nested-sequence content kind");
    require(placed.placed[0].is_reflux,
            "editing reflux nested-sequence placement should preserve reflux state");

    const auto report =
        session.reflux_collection_report("reflux-roundtrip", "bin-reflux");
    require(report.collection.asset_count == 1,
            "editing reflux nested-sequence report should expose one asset");
    require(report.collection.clip_count == 1,
            "editing reflux nested-sequence report should expose one clip");
    require(report.collection.sites.size() == 1,
            "editing reflux nested-sequence report should expose one collection site");
    require(report.collection.sites[0].content_kind == PlacementContentKind::NestedSequence,
            "editing reflux nested-sequence report should preserve nested-sequence site kind");
    require(report.collection.sites[0].is_reflux,
            "editing reflux nested-sequence report should preserve reflux state on collection sites");
    require(report.assets.size() == 1,
            "editing reflux nested-sequence report should expose one asset summary");
    require(report.assets[0].sites.size() == 1,
            "editing reflux nested-sequence asset summary should expose one site");
    require(report.assets[0].sites[0].is_reflux,
            "editing reflux nested-sequence asset summary should preserve reflux state");
    require(report.journal.size() == 1,
            "editing reflux nested-sequence report should expose one journal entry");
    require(report.journal[0].is_reflux,
            "editing reflux nested-sequence journal should preserve reflux state");
    require(report.journal[0].note == "validated_reflux",
            "editing reflux nested-sequence journal should preserve the reflux note");

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    require(import_add.ok(),
            "editing reflux nested-sequence import should accept the collection report");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &imported_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(session.build_request(import_builder, import_options),
                      "editing reflux nested-sequence build_request");
    require(import_request.items.size() == 1,
            "editing reflux nested-sequence import request should expose one item");
    require(import_request.items[0].content_kind == PlacementContentKind::NestedSequence,
            "editing reflux nested-sequence import request should preserve nested-sequence content kind");
    require(import_request.items[0].is_reflux,
            "editing reflux nested-sequence import request should preserve reflux state");

    const auto imported_place =
        require_value(session.place(import_builder, import_options),
                      "editing reflux nested-sequence import placement");
    require(imported_place.placed.size() == 1,
            "editing reflux nested-sequence import placement should place one item");
    require(imported_place.placed[0].is_reflux,
            "editing reflux nested-sequence import placement should preserve reflux state");

    const auto imported_logs = session.batch_log(imported_place.batch_id);
    require(imported_logs.size() == 1,
            "editing reflux nested-sequence import should expose one batch log entry");
    require(imported_logs[0].is_reflux,
            "editing reflux nested-sequence import log should preserve reflux state");
}

void assert_nested_sequence_collection_report_reentry(const fs::path& root) {
    Sequence nested_source(make_sequence_settings("Nested Sequence Source"));
    Sequence source_sequence(make_sequence_settings("Nested Collection Source"));
    Sequence target_sequence(make_sequence_settings("Nested Collection Target"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path nested_seed_path =
        root / "media" / "timeline_ingress_nested_seed_source.mov";
    write_text(nested_seed_path, "timeline-ingress-nested-seed-source");

    CollectionPlacementBuilder nested_seed_builder;
    nested_seed_builder.set_bin_collection("bin-nested-seed", "Nested Seed");
    auto nested_seed_add = nested_seed_builder.add_asset(
        make_video_asset(nested_seed_path, "Nested Seed"));
    require(nested_seed_add.ok(),
            "nested sequence seed builder should accept the asset");

    TimelineCollectionPlacementBuildOptions nested_seed_options;
    nested_seed_options.sequence = &nested_source;
    nested_seed_options.mode = PlacementMode::Append;

    const auto nested_seed_place =
        require_value(session.place(nested_seed_builder, nested_seed_options),
                      "nested sequence seed placement");
    require(nested_seed_place.placed.size() == 1,
            "nested sequence seed placement should place one item");

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_collection("bin-nested", "Nested Bin");
    auto nested_add = source_builder.add_nested_sequence(nested_source);
    require(nested_add.ok(),
            "nested sequence source builder should accept the nested sequence");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto source_place =
        require_value(session.place(source_builder, source_options),
                      "nested sequence source placement");
    require(source_place.placed.size() == 1,
            "nested sequence source placement should place one item");

    const auto report = session.bin_collection_report("bin-nested");
    require(report.collection.asset_count == 1,
            "nested sequence report should expose one asset");
    require(report.collection.clip_count == 1,
            "nested sequence report should expose one clip");
    require(report.assets.size() == 1,
            "nested sequence report should expose one asset summary");
    require(report.collection.sites.size() == 1,
            "nested sequence report should expose one reference site");
    require(report.assets[0].sites.size() == 1,
            "nested sequence report should expose one asset-summary site");
    require(report.assets[0].sites[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence report should preserve nested-sequence content kind");
    require(report.assets[0].sites[0].source_path
                == "sequence://" + std::to_string(nested_source.uid()),
            "nested sequence report should expose the nested source path");

    TimelineAssetReferenceQuery nested_asset_key_query;
    nested_asset_key_query.asset_key =
        "sequence:" + std::to_string(nested_source.uid());
    const auto nested_asset_report =
        session.bin_collection_asset_report("bin-nested", nested_asset_key_query);
    require_matching_collection_asset_report(nested_asset_report,
                                             report.assets[0],
                                             "nested sequence asset-key helper parity");

    const auto nested_exact_asset_report =
        session.exact_collection_asset_report(CollectionKind::Bin,
                                              {},
                                              "bin-nested",
                                              nested_asset_key_query);
    require_matching_collection_asset_report(nested_exact_asset_report,
                                             report.assets[0],
                                             "nested sequence exact asset-key parity");

    const auto nested_bin_query = dimension_collection_query(CollectionKind::Bin,
                                                             "bin-nested");
    const auto nested_generic_asset_report =
        session.collection_asset_report(nested_bin_query, nested_asset_key_query);
    require_matching_collection_asset_report(nested_generic_asset_report,
                                             report.assets[0],
                                             "nested sequence generic asset-key parity");

    const auto nested_direct_asset_report = session.asset_report(nested_asset_key_query);
    require(nested_direct_asset_report.asset_key == report.assets[0].asset_key,
            "nested sequence direct asset-key lookup should preserve the asset key");
    require(nested_direct_asset_report.source_path == report.assets[0].source_path,
            "nested sequence direct asset-key lookup should preserve the source path");
    require(nested_direct_asset_report.clip_count == report.assets[0].clip_count,
            "nested sequence direct asset-key lookup should preserve clip count");
    require(nested_direct_asset_report.sequence_count == report.assets[0].sequence_count,
            "nested sequence direct asset-key lookup should preserve sequence count");
    require(nested_direct_asset_report.sites.size() == report.assets[0].sites.size(),
            "nested sequence direct asset-key lookup should expose one site");
    require(nested_direct_asset_report.sites[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence direct asset-key lookup should preserve content kind");

    TimelineAssetReferenceQuery nested_source_query;
    nested_source_query.source_path =
        "sequence://" + std::to_string(nested_source.uid());
    const auto nested_source_asset_report =
        session.bin_collection_asset_report("bin-nested", nested_source_query);
    require_matching_collection_asset_report(nested_source_asset_report,
                                             report.assets[0],
                                             "nested sequence source-path helper parity");

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    require(import_add.ok(),
            "nested sequence collection report import should accept the report");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(session.build_request(import_builder, import_options),
                      "nested sequence import build_request");
    require(import_request.items.size() == 1,
            "nested sequence import should build one item");
    require(import_request.items[0].grouping.collection.kind == CollectionKind::Bin,
            "nested sequence import should preserve the source collection kind");
    require(import_request.items[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence import should preserve nested-sequence content kind");
    require(import_request.items[0].identity.asset_key
                == "sequence:" + std::to_string(nested_source.uid()),
            "nested sequence import should preserve the nested asset key");
    require(import_request.items[0].identity.source_path
                == "sequence://" + std::to_string(nested_source.uid()),
            "nested sequence import should preserve the nested source path");

    const auto import_preflight =
        require_value(session.preflight(import_request),
                      "nested sequence import preflight");
    require(import_preflight.accepted,
            "nested sequence import preflight should accept nested reentry");
    require(import_preflight.items.size() == 1,
            "nested sequence import preflight should report one item");
    require(import_preflight.items[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence import preflight should preserve content kind");
    require(import_preflight.items[0].resolved_media_path
                == "sequence://" + std::to_string(nested_source.uid()),
            "nested sequence import preflight should resolve the nested source path");

    const auto import_place =
        require_value(session.place(import_builder, import_options),
                      "nested sequence import placement");
    require(import_place.placed.size() == 1,
            "nested sequence import placement should place one item");
    require(import_place.placed[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence import placement should preserve content kind");
    require(import_place.placed[0].source_sequence_uid == nested_source.uid(),
            "nested sequence import placement should preserve source sequence uid");
}

void assert_nested_sequence_collection_report_reentry_rejects_missing_sequence_reference(
    const fs::path& root) {
    Sequence nested_source(make_sequence_settings("Nested Sequence Missing Ref Source"));
    Sequence source_sequence(make_sequence_settings("Nested Sequence Missing Ref Report"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path nested_seed_path =
        root / "media" / "timeline_ingress_nested_missing_ref_seed.mov";
    write_text(nested_seed_path, "timeline-ingress-nested-missing-ref-seed");

    CollectionPlacementBuilder nested_seed_builder;
    nested_seed_builder.set_bin_collection("bin-nested-missing-seed",
                                           "Nested Missing Ref Seed");
    auto nested_seed_add = nested_seed_builder.add_asset(
        make_video_asset(nested_seed_path, "Nested Missing Ref Seed"));
    require(nested_seed_add.ok(),
            "nested missing-ref seed builder should accept the asset");

    TimelineCollectionPlacementBuildOptions nested_seed_options;
    nested_seed_options.sequence = &nested_source;
    nested_seed_options.mode = PlacementMode::Append;

    const auto nested_seed_place =
        require_value(session.place(nested_seed_builder, nested_seed_options),
                      "nested missing-ref seed placement");
    require(nested_seed_place.placed.size() == 1,
            "nested missing-ref seed placement should place one item");

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_collection("bin-nested-missing", "Nested Missing Ref Bin");
    auto nested_add = source_builder.add_nested_sequence(nested_source);
    require(nested_add.ok(),
            "nested missing-ref source builder should accept the nested sequence");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto source_place =
        require_value(session.place(source_builder, source_options),
                      "nested missing-ref source placement");
    require(source_place.placed.size() == 1,
            "nested missing-ref source placement should place one item");

    auto report = session.bin_collection_report("bin-nested-missing");
    require(report.assets.size() == 1,
            "nested missing-ref report should expose one asset summary");
    require(report.assets[0].sites.size() == 1,
            "nested missing-ref report should expose one asset-summary site");
    require(report.assets[0].sites[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested missing-ref report should preserve nested-sequence content kind");

    report.assets[0].sites[0].source_path.clear();
    report.assets[0].sites[0].resolved_media_path.clear();

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    require(!import_add.ok(),
            "nested sequence import should reject reports missing sequence references");
}

void assert_collection_dimension_collection_reports(const fs::path& root) {
    const fs::path source_path =
        root / "media" / "collection_ingress_dimension_collections.mov";
    write_text(source_path, "collection-ingress-dimension-collections");

    Sequence sequence(make_sequence_settings("Dimension Collections"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession session(ingress, &history);

    AssetInfo shooting_day_asset =
        make_video_asset(source_path, "Shooting Day Hero");
    CollectionPlacementBuilder shooting_day_builder;
    shooting_day_builder.set_shooting_day_collection("day-07",
                                                     "Day 07",
                                                     "bin-plates");
    auto shooting_day_add = shooting_day_builder.add_asset(shooting_day_asset);
    require(shooting_day_add.ok(),
            "shooting-day collection builder should accept the asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    AssetInfo bin_group_asset =
        make_video_asset(root / "media" / "collection_ingress_bin_group_collection.mov",
                         "Bin Group Hero");
    write_text(root / "media" / "collection_ingress_bin_group_collection.mov",
               "collection-ingress-bin-group-collection");
    CollectionPlacementBuilder bin_group_builder;
    bin_group_builder.set_bin_group_collection("grp-hero", "Hero Group", "bin-plates");
    auto bin_group_add = bin_group_builder.add_asset(bin_group_asset);
    require(bin_group_add.ok(),
            "bin-group collection builder should accept the asset");

    const auto bin_group_place =
        require_value(session.place(bin_group_builder, options),
                      "bin-group collection placement");
    require(bin_group_place.placed.size() == 1,
            "bin-group collection placement should place one item");

    const auto bin_group_dimension_report =
        session.bin_group_report("grp-hero", "bin-plates");
    require(bin_group_dimension_report.collection.kind == CollectionKind::BinGroup,
            "bin-group report should preserve the collection kind");
    require(bin_group_dimension_report.collection.asset_count == 1,
            "bin-group report should expose one asset");
    require(bin_group_dimension_report.collection.clip_count == 1,
            "bin-group report should expose one clip");
    require(bin_group_dimension_report.collection.source_bin_id == "bin-plates",
            "bin-group report should preserve the source bin");
    require(bin_group_dimension_report.assets.size() == 1,
            "bin-group report should expose one asset summary");
    require(bin_group_dimension_report.journal.size() == 1,
            "bin-group report should expose one journal entry");
    require(bin_group_dimension_report.collection.sites.size() == 1,
            "bin-group report should expose one reference site");
    require(bin_group_dimension_report.collection.sites[0].origin_group_id == "grp-hero",
            "bin-group report should preserve the group id");

    const auto bin_group_report =
        session.bin_group_collection_report("grp-hero", "bin-plates");
    require(bin_group_report.collection.kind == CollectionKind::BinGroup,
            "bin-group collection report should preserve the collection kind");
    require(bin_group_report.collection.asset_count == 1,
            "bin-group collection report should expose one asset");
    require(bin_group_report.collection.clip_count == 1,
            "bin-group collection report should expose one clip");
    require(bin_group_report.collection.source_bin_id == "bin-plates",
            "bin-group collection report should preserve the source bin");
    require(bin_group_report.assets.size() == 1,
            "bin-group collection report should expose one asset summary");
    require(bin_group_report.journal.size() == 1,
            "bin-group collection report should expose one journal entry");
    require(bin_group_report.collection.sites.size() == 1,
            "bin-group collection report should expose one reference site");
    require(bin_group_report.collection.sites[0].origin_group_id == "grp-hero",
            "bin-group collection report should preserve the group id");

    TimelineAssetReferenceQuery bin_group_asset_query;
    bin_group_asset_query.asset_id = bin_group_asset.id;
    const auto bin_group_asset_report =
        session.bin_group_collection_asset_report("grp-hero",
                                                  "bin-plates",
                                                  bin_group_asset_query);
    require(bin_group_asset_report.asset_id == bin_group_asset.id,
            "bin-group collection asset report should resolve the requested asset");
    require(bin_group_asset_report.clip_count == 1,
            "bin-group collection asset report should expose one clip");
    require(bin_group_asset_report.sequence_count == 1,
            "bin-group collection asset report should expose one sequence");
    require(bin_group_asset_report.sites.size() == 1,
            "bin-group collection asset report should expose one site");
    require(bin_group_asset_report.sites[0].collection_kind == CollectionKind::BinGroup,
            "bin-group collection asset report should stay bound to bin-group collections");
    require(bin_group_asset_report.sites[0].origin_group_id == "grp-hero",
            "bin-group collection asset report should preserve the group id");

    const auto bin_group_dimension_asset_report =
        session.bin_group_asset_report("grp-hero", "bin-plates", bin_group_asset_query);
    require_matching_collection_asset_report(bin_group_dimension_asset_report,
                                             bin_group_asset_report,
                                             "bin-group asset helper parity");

    const auto exact_bin_group_asset_report =
        session.exact_collection_asset_report(CollectionKind::BinGroup,
                                              "grp-hero",
                                              "bin-plates",
                                              bin_group_asset_query);
    require_matching_collection_asset_report(exact_bin_group_asset_report,
                                             bin_group_asset_report,
                                             "exact bin-group helper parity");

    const auto shooting_day_place =
        require_value(session.place(shooting_day_builder, options),
                      "shooting-day collection placement");
    require(shooting_day_place.placed.size() == 1,
            "shooting-day collection placement should place one item");

    const auto shooting_day_dimension_report =
        session.shooting_day_report("day-07", "bin-plates");
    require(shooting_day_dimension_report.collection.kind == CollectionKind::ShootingDay,
            "shooting-day report should preserve the collection kind");
    require(shooting_day_dimension_report.collection.asset_count == 1,
            "shooting-day report should expose one asset");
    require(shooting_day_dimension_report.collection.clip_count == 1,
            "shooting-day report should expose one clip");
    require(shooting_day_dimension_report.collection.source_bin_id == "bin-plates",
            "shooting-day report should preserve the source bin");
    require(shooting_day_dimension_report.assets.size() == 1,
            "shooting-day report should expose one asset summary");
    require(shooting_day_dimension_report.journal.size() == 1,
            "shooting-day report should expose one journal entry");
    require(shooting_day_dimension_report.collection.sites.size() == 1,
            "shooting-day report should expose one reference site");
    require(shooting_day_dimension_report.collection.sites[0].shooting_day_id == "day-07",
            "shooting-day report should preserve the shooting-day id");

    const auto shooting_day_report =
        session.shooting_day_collection_report("day-07", "bin-plates");
    require(shooting_day_report.collection.kind == CollectionKind::ShootingDay,
            "shooting-day collection report should preserve the collection kind");
    require(shooting_day_report.collection.asset_count == 1,
            "shooting-day collection report should expose one asset");
    require(shooting_day_report.collection.clip_count == 1,
            "shooting-day collection report should expose one clip");
    require(shooting_day_report.collection.source_bin_id == "bin-plates",
            "shooting-day collection report should preserve the source bin");
    require(shooting_day_report.assets.size() == 1,
            "shooting-day collection report should expose one asset summary");
    require(shooting_day_report.journal.size() == 1,
            "shooting-day collection report should expose one journal entry");
    require(shooting_day_report.collection.sites.size() == 1,
            "shooting-day collection report should expose one reference site");
    require(shooting_day_report.collection.sites[0].shooting_day_id == "day-07",
            "shooting-day collection report should preserve the shooting-day id");

    TimelineAssetReferenceQuery shooting_day_asset_query;
    shooting_day_asset_query.asset_id = shooting_day_asset.id;
    const auto shooting_day_asset_report =
        session.shooting_day_collection_asset_report("day-07",
                                                     "bin-plates",
                                                     shooting_day_asset_query);
    require(shooting_day_asset_report.asset_id == shooting_day_asset.id,
            "shooting-day collection asset report should resolve the requested asset");
    require(shooting_day_asset_report.clip_count == 1,
            "shooting-day collection asset report should expose one clip");
    require(shooting_day_asset_report.sequence_count == 1,
            "shooting-day collection asset report should expose one sequence");
    require(shooting_day_asset_report.sites.size() == 1,
            "shooting-day collection asset report should expose one site");
    require(shooting_day_asset_report.sites[0].shooting_day_id == "day-07",
            "shooting-day collection asset report should preserve the shooting-day id");

    const auto shooting_day_dimension_asset_report =
        session.shooting_day_asset_report("day-07",
                                          "bin-plates",
                                          shooting_day_asset_query);
    require_matching_collection_asset_report(shooting_day_dimension_asset_report,
                                             shooting_day_asset_report,
                                             "shooting-day asset helper parity");

    const auto exact_shooting_day_asset_report =
        session.exact_collection_asset_report(CollectionKind::ShootingDay,
                                              "day-07",
                                              "bin-plates",
                                              shooting_day_asset_query);
    require_matching_collection_asset_report(exact_shooting_day_asset_report,
                                             shooting_day_asset_report,
                                             "exact shooting-day helper parity");

    AssetInfo camera_asset =
        make_video_asset(root / "media" / "collection_ingress_camera_collection.mov",
                         "Camera Angle Hero");
    write_text(root / "media" / "collection_ingress_camera_collection.mov",
               "collection-ingress-camera-collection");
    CollectionPlacementBuilder camera_builder;
    camera_builder.set_camera_angle_collection("cam-b", "Camera B", "bin-plates");
    auto camera_add = camera_builder.add_asset(camera_asset);
    require(camera_add.ok(),
            "camera-angle collection builder should accept the asset");

    const auto camera_place =
        require_value(session.place(camera_builder, options),
                      "camera-angle collection placement");
    require(camera_place.placed.size() == 1,
            "camera-angle collection placement should place one item");

    const auto camera_dimension_report =
        session.camera_angle_report("cam-b", "bin-plates");
    require(camera_dimension_report.collection.kind == CollectionKind::CameraAngle,
            "camera-angle report should preserve the collection kind");
    require(camera_dimension_report.collection.asset_count == 1,
            "camera-angle report should expose one asset");
    require(camera_dimension_report.collection.clip_count == 1,
            "camera-angle report should expose one clip");
    require(camera_dimension_report.collection.source_bin_id == "bin-plates",
            "camera-angle report should preserve the source bin");
    require(camera_dimension_report.assets.size() == 1,
            "camera-angle report should expose one asset summary");
    require(camera_dimension_report.journal.size() == 1,
            "camera-angle report should expose one journal entry");
    require(camera_dimension_report.collection.sites.size() == 1,
            "camera-angle report should expose one reference site");
    require(camera_dimension_report.collection.sites[0].camera_angle_id == "cam-b",
            "camera-angle report should preserve the camera-angle id");

    const auto camera_report =
        session.camera_angle_collection_report("cam-b", "bin-plates");
    require(camera_report.collection.kind == CollectionKind::CameraAngle,
            "camera-angle collection report should preserve the collection kind");
    require(camera_report.collection.asset_count == 1,
            "camera-angle collection report should expose one asset");
    require(camera_report.collection.clip_count == 1,
            "camera-angle collection report should expose one clip");
    require(camera_report.assets.size() == 1,
            "camera-angle collection report should expose one asset summary");
    require(camera_report.journal.size() == 1,
            "camera-angle collection report should expose one journal entry");
    require(camera_report.collection.sites.size() == 1,
            "camera-angle collection report should expose one reference site");
    require(camera_report.collection.sites[0].camera_angle_id == "cam-b",
            "camera-angle collection report should preserve the camera-angle id");

    TimelineAssetReferenceQuery camera_asset_query;
    camera_asset_query.asset_id = camera_asset.id;
    const auto camera_asset_report =
        session.camera_angle_collection_asset_report("cam-b",
                                                     "bin-plates",
                                                     camera_asset_query);
    require(camera_asset_report.asset_id == camera_asset.id,
            "camera-angle collection asset report should resolve the requested asset");
    require(camera_asset_report.clip_count == 1,
            "camera-angle collection asset report should expose one clip");
    require(camera_asset_report.sequence_count == 1,
            "camera-angle collection asset report should expose one sequence");
    require(camera_asset_report.sites.size() == 1,
            "camera-angle collection asset report should expose one site");
    require(camera_asset_report.sites[0].camera_angle_id == "cam-b",
            "camera-angle collection asset report should preserve the camera-angle id");

    const auto camera_dimension_asset_report =
        session.camera_angle_asset_report("cam-b", "bin-plates", camera_asset_query);
    require_matching_collection_asset_report(camera_dimension_asset_report,
                                             camera_asset_report,
                                             "camera-angle asset helper parity");

    const auto exact_camera_asset_report =
        session.exact_collection_asset_report(CollectionKind::CameraAngle,
                                              "cam-b",
                                              "bin-plates",
                                              camera_asset_query);
    require_matching_collection_asset_report(exact_camera_asset_report,
                                             camera_asset_report,
                                             "exact camera-angle helper parity");

    AssetInfo character_asset =
        make_video_asset(root / "media" / "collection_ingress_character_collection.mov",
                         "Character Hero");
    write_text(root / "media" / "collection_ingress_character_collection.mov",
               "collection-ingress-character-collection");
    CollectionPlacementBuilder character_builder;
    character_builder.set_character_collection("hero", "Hero", "bin-plates");
    auto character_add = character_builder.add_asset(character_asset);
    require(character_add.ok(),
            "character collection builder should accept the asset");

    const auto character_place =
        require_value(session.place(character_builder, options),
                      "character collection placement");
    require(character_place.placed.size() == 1,
            "character collection placement should place one item");

    const auto character_dimension_report =
        session.character_report("hero", "bin-plates");
    require(character_dimension_report.collection.kind == CollectionKind::Character,
            "character report should preserve the collection kind");
    require(character_dimension_report.collection.asset_count == 1,
            "character report should expose one asset");
    require(character_dimension_report.collection.clip_count == 1,
            "character report should expose one clip");
    require(character_dimension_report.collection.source_bin_id == "bin-plates",
            "character report should preserve the source bin");
    require(character_dimension_report.assets.size() == 1,
            "character report should expose one asset summary");
    require(character_dimension_report.journal.size() == 1,
            "character report should expose one journal entry");
    require(character_dimension_report.collection.sites.size() == 1,
            "character report should expose one reference site");
    require(character_dimension_report.collection.sites[0].character_id == "hero",
            "character report should preserve the character id");

    const auto character_report =
        session.character_collection_report("hero", "bin-plates");
    require(character_report.collection.kind == CollectionKind::Character,
            "character collection report should preserve the collection kind");
    require(character_report.collection.asset_count == 1,
            "character collection report should expose one asset");
    require(character_report.collection.clip_count == 1,
            "character collection report should expose one clip");
    require(character_report.assets.size() == 1,
            "character collection report should expose one asset summary");
    require(character_report.journal.size() == 1,
            "character collection report should expose one journal entry");
    require(character_report.collection.sites.size() == 1,
            "character collection report should expose one reference site");
    require(character_report.collection.sites[0].character_id == "hero",
            "character collection report should preserve the character id");

    TimelineAssetReferenceQuery character_asset_query;
    character_asset_query.asset_id = character_asset.id;
    const auto character_asset_report =
        session.character_collection_asset_report("hero",
                                                  "bin-plates",
                                                  character_asset_query);
    require(character_asset_report.asset_id == character_asset.id,
            "character collection asset report should resolve the requested asset");
    require(character_asset_report.clip_count == 1,
            "character collection asset report should expose one clip");
    require(character_asset_report.sequence_count == 1,
            "character collection asset report should expose one sequence");
    require(character_asset_report.sites.size() == 1,
            "character collection asset report should expose one site");
    require(character_asset_report.sites[0].character_id == "hero",
            "character collection asset report should preserve the character id");

    const auto character_dimension_asset_report =
        session.character_asset_report("hero", "bin-plates", character_asset_query);
    require_matching_collection_asset_report(character_dimension_asset_report,
                                             character_asset_report,
                                             "character asset helper parity");

    const auto exact_character_asset_report =
        session.exact_collection_asset_report(CollectionKind::Character,
                                              "hero",
                                              "bin-plates",
                                              character_asset_query);
    require_matching_collection_asset_report(exact_character_asset_report,
                                             character_asset_report,
                                             "exact character helper parity");
}

void assert_exact_collection_report_matches_formal_helper_aliases(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Exact Collection Kind Coverage"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    struct Case {
        CollectionKind kind;
        std::string collection_key;
        std::string source_bin_id;
        std::string label;
        std::vector<std::string> tags;
        i32 version_order = 0;
    };

    const std::vector<Case> cases = {
        {CollectionKind::Bin, {}, "bin-formal", "Formal Bin"},
        {CollectionKind::BinGroup, "grp-formal", "bin-formal", "Formal Group"},
        {CollectionKind::CandidateSet, "cand-formal", "bin-formal", "Formal Candidates"},
        {CollectionKind::ShootingDay, "day-12", "bin-formal", "Day 12"},
        {CollectionKind::CameraAngle, "cam-a", "bin-formal", "Camera A"},
        {CollectionKind::Character, "hero", "bin-formal", "Hero"},
        {CollectionKind::VersionSet, "v12", "bin-formal", "Version 12", {}, 12},
        {CollectionKind::TagSet,
         "hero,select",
         "bin-formal",
         "Hero Selects",
         {"select", "hero"}},
        {CollectionKind::ReviewRound, "review-12", "bin-formal", "Review 12"},
        {CollectionKind::Reflux, "reflux-12", "bin-formal", "Reflux 12"},
    };

    size_t index = 0;
    for (const auto& test_case : cases) {
        const fs::path asset_path =
            root / "media"
            / ("timeline_ingress_exact_collection_kind_"
               + std::to_string(index) + ".mov");
        write_text(asset_path,
                   "timeline-ingress-exact-collection-kind-"
                       + std::to_string(index));

        CollectionPlacementBuilder builder;
        switch (test_case.kind) {
        case CollectionKind::Bin:
            builder.set_bin_collection(test_case.source_bin_id, test_case.label);
            break;
        case CollectionKind::BinGroup:
            builder.set_bin_group_collection(test_case.collection_key,
                                             test_case.label,
                                             test_case.source_bin_id);
            break;
        case CollectionKind::CandidateSet:
            builder.set_candidate_collection(test_case.collection_key,
                                             test_case.label,
                                             test_case.source_bin_id);
            break;
        case CollectionKind::ShootingDay:
            builder.set_shooting_day_collection(test_case.collection_key,
                                                test_case.label,
                                                test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            builder.set_camera_angle_collection(test_case.collection_key,
                                                test_case.label,
                                                test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            builder.set_character_collection(test_case.collection_key,
                                             test_case.label,
                                             test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            builder.set_version_collection(test_case.collection_key,
                                           test_case.version_order,
                                           test_case.label,
                                           test_case.source_bin_id);
            break;
        case CollectionKind::TagSet:
            builder.set_tag_collection(test_case.tags,
                                       test_case.label,
                                       test_case.source_bin_id);
            break;
        case CollectionKind::ReviewRound:
            builder.set_review_round_collection(test_case.collection_key,
                                                test_case.label,
                                                test_case.source_bin_id);
            break;
        case CollectionKind::Reflux: {
            builder.set_reflux_collection(test_case.collection_key,
                                          test_case.label,
                                          test_case.source_bin_id);
            EditabilitySpec reflux_spec;
            reflux_spec.spec_name = "editorial-reflux";
            reflux_spec.spec_revision = "r1";
            reflux_spec.width = 1920;
            reflux_spec.height = 1080;
            reflux_spec.frame_rate = Rational(24, 1);
            builder.set_spec_defaults(reflux_spec);
            break;
        }
        default:
            fail("unexpected exact collection kind coverage case");
        }

        auto add_result =
            builder.add_asset(make_video_asset(asset_path,
                                               "Exact Collection Kind "
                                                   + std::to_string(index)));
        require(add_result.ok(),
                "exact collection kind coverage builder should accept the asset");

        const auto place_result =
            require_value(session.place(builder, options),
                          "exact collection kind coverage placement");
        require(place_result.placed.size() == 1,
                "exact collection kind coverage placement should place one item");

        TimelineAssetReferenceQuery asset_query;
        asset_query.asset_id = place_result.placed[0].asset_id;

        const auto exact_report =
            session.exact_collection_report(test_case.kind,
                                            test_case.collection_key,
                                            test_case.source_bin_id);
        const auto exact_log =
            session.exact_collection_log(test_case.kind,
                                         test_case.collection_key,
                                         test_case.source_bin_id);

        TimelineCollectionPlacementReport helper_report;
        TimelineCollectionAssetReferenceSummary helper_asset_report;
        std::vector<TimelinePlacementLogEntry> helper_log;
        switch (test_case.kind) {
        case CollectionKind::Bin:
            helper_report = session.bin_collection_report(test_case.source_bin_id);
            helper_asset_report =
                session.bin_collection_asset_report(test_case.source_bin_id,
                                                    asset_query);
            helper_log = session.bin_collection_log(test_case.source_bin_id);
            break;
        case CollectionKind::BinGroup:
            helper_report = session.bin_group_collection_report(test_case.collection_key,
                                                                test_case.source_bin_id);
            helper_asset_report =
                session.bin_group_collection_asset_report(test_case.collection_key,
                                                          test_case.source_bin_id,
                                                          asset_query);
            helper_log = session.bin_group_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::CandidateSet:
            helper_report = session.candidate_collection_report(test_case.collection_key,
                                                                test_case.source_bin_id);
            helper_asset_report =
                session.candidate_collection_asset_report(test_case.collection_key,
                                                          test_case.source_bin_id,
                                                          asset_query);
            helper_log = session.candidate_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::ShootingDay:
            helper_report = session.shooting_day_collection_report(test_case.collection_key,
                                                                   test_case.source_bin_id);
            helper_asset_report =
                session.shooting_day_collection_asset_report(
                    test_case.collection_key,
                    test_case.source_bin_id,
                    asset_query);
            helper_log = session.shooting_day_collection_log(test_case.collection_key,
                                                             test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            helper_report = session.camera_angle_collection_report(test_case.collection_key,
                                                                   test_case.source_bin_id);
            helper_asset_report =
                session.camera_angle_collection_asset_report(
                    test_case.collection_key,
                    test_case.source_bin_id,
                    asset_query);
            helper_log = session.camera_angle_collection_log(test_case.collection_key,
                                                             test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            helper_report = session.character_collection_report(test_case.collection_key,
                                                                test_case.source_bin_id);
            helper_asset_report =
                session.character_collection_asset_report(test_case.collection_key,
                                                          test_case.source_bin_id,
                                                          asset_query);
            helper_log = session.character_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            helper_report = session.version_collection_report(test_case.collection_key,
                                                              test_case.source_bin_id);
            helper_asset_report =
                session.version_collection_asset_report(test_case.collection_key,
                                                        test_case.source_bin_id,
                                                        asset_query);
            helper_log = session.version_collection_log(test_case.collection_key,
                                                        test_case.source_bin_id);
            break;
        case CollectionKind::TagSet:
            helper_report = session.tag_collection_report(test_case.tags,
                                                          test_case.source_bin_id);
            helper_asset_report = session.tag_collection_asset_report(test_case.tags,
                                                                      test_case.source_bin_id,
                                                                      asset_query);
            helper_log = session.tag_collection_log(test_case.tags,
                                                    test_case.source_bin_id);
            break;
        case CollectionKind::ReviewRound:
            helper_report = session.review_round_collection_report(
                test_case.collection_key,
                test_case.source_bin_id);
            helper_asset_report =
                session.review_round_collection_asset_report(
                    test_case.collection_key,
                    test_case.source_bin_id,
                    asset_query);
            helper_log = session.review_round_collection_log(
                test_case.collection_key,
                test_case.source_bin_id);
            break;
        case CollectionKind::Reflux:
            helper_report = session.reflux_collection_report(test_case.collection_key,
                                                             test_case.source_bin_id);
            helper_asset_report =
                session.reflux_collection_asset_report(test_case.collection_key,
                                                       test_case.source_bin_id,
                                                       asset_query);
            helper_log = session.reflux_collection_log(test_case.collection_key,
                                                       test_case.source_bin_id);
            break;
        default:
            fail("unexpected exact collection kind coverage helper");
        }

        require_matching_collection_report(exact_report,
                                           helper_report,
                                           "exact collection report helper parity kind "
                                               + std::to_string(index));
        const auto exact_asset_report =
            session.exact_collection_asset_report(test_case.kind,
                                                  test_case.collection_key,
                                                  test_case.source_bin_id,
                                                  asset_query);
        require_matching_collection_asset_report(
            exact_asset_report,
            helper_asset_report,
            "exact collection asset helper parity kind "
                + std::to_string(index));
        require_matching_log_entries(exact_log,
                                     helper_log,
                                     "exact collection log helper parity kind "
                                         + std::to_string(index));
        ++index;
    }
}

void assert_exact_collection_report_filters_ambiguous_collection_keys(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Exact Collection Report"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path bin_group_path =
        root / "media" / "timeline_ingress_exact_collection_bin_group.mov";
    write_text(bin_group_path, "timeline-ingress-exact-collection-bin-group");
    AssetInfo bin_group_asset = make_video_asset(bin_group_path, "Hero Group");

    CollectionPlacementBuilder bin_group_builder;
    bin_group_builder.set_bin_group_collection("grp-hero", "Hero Group", "bin-plates");
    auto bin_group_add = bin_group_builder.add_asset(bin_group_asset);
    require(bin_group_add.ok(),
            "exact collection bin-group builder should accept the asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const auto bin_group_place =
        require_value(session.place(bin_group_builder, options),
                      "exact collection bin-group placement");
    require(bin_group_place.placed.size() == 1,
            "exact collection bin-group placement should place one item");

    const fs::path candidate_path =
        root / "media" / "timeline_ingress_exact_collection_candidate.mov";
    write_text(candidate_path, "timeline-ingress-exact-collection-candidate");
    AssetInfo candidate_asset = make_video_asset(candidate_path, "Hero Candidate");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("grp-hero",
                                               "Hero Group Candidates",
                                               "bin-plates");
    auto candidate_add = candidate_builder.add_asset(candidate_asset);
    require(candidate_add.ok(),
            "exact collection candidate builder should accept the asset");

    const auto candidate_place =
        require_value(session.place(candidate_builder, options),
                      "exact collection candidate placement");
    require(candidate_place.placed.size() == 1,
            "exact collection candidate placement should place one item");

    TimelineCollectionReferenceQuery ambiguous_query;
    ambiguous_query.collection_key = "grp-hero";
    ambiguous_query.source_bin_id = "bin-plates";
    const auto ambiguous_report = session.collection_report(ambiguous_query);
    require(ambiguous_report.collection.asset_count == 2,
            "ambiguous collection report should include both matching collections");
    require(ambiguous_report.collection.clip_count == 2,
            "ambiguous collection report should include both matching clips");
    require(ambiguous_report.collection.sites.size() == 2,
            "ambiguous collection report should expose both matching sites");

    const auto exact_report =
        session.exact_collection_report(CollectionKind::BinGroup,
                                        "grp-hero",
                                        "bin-plates");
    require(exact_report.collection.kind == CollectionKind::BinGroup,
            "exact collection report should preserve the requested kind");
    require(exact_report.collection.collection_key == "grp-hero",
            "exact collection report should preserve the requested key");
    require(exact_report.collection.source_bin_id == "bin-plates",
            "exact collection report should preserve the source bin");
    require(exact_report.collection.asset_count == 1,
            "exact collection report should isolate one asset");
    require(exact_report.collection.clip_count == 1,
            "exact collection report should isolate one clip");
    require(exact_report.assets.size() == 1,
            "exact collection report should expose one asset summary");
    require(exact_report.journal.size() == 1,
            "exact collection report should expose one journal entry");
    require(exact_report.collection.sites.size() == 1,
            "exact collection report should expose one reference site");
    require(exact_report.collection.sites[0].collection_kind == CollectionKind::BinGroup,
            "exact collection report should exclude non-bin-group sites");
    require(exact_report.collection.sites[0].origin_group_id == "grp-hero",
            "exact collection report should preserve the origin group id");

    const auto dimension_report = session.bin_group_report("grp-hero", "bin-plates");
    require_matching_collection_report(dimension_report,
                                       exact_report,
                                       "bin-group dimension report should exclude candidate sets");

    const auto exact_bin_group_report =
        session.bin_group_collection_report("grp-hero", "bin-plates");
    require_matching_collection_report(exact_report,
                                       exact_bin_group_report,
                                       "generic exact collection report parity");

    const auto generic_exact_report = session.collection_report(
        exact_collection_query(CollectionKind::BinGroup,
                               "grp-hero",
                               "bin-plates"));
    require_matching_collection_report(generic_exact_report,
                                       exact_report,
                                       "public exact collection query parity");
}

void assert_collection_asset_report_requires_all_query_fields(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Collection Asset Query Fields"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const fs::path first_path =
        root / "media" / "timeline_ingress_collection_asset_query_a.mov";
    write_text(first_path, "timeline-ingress-collection-asset-query-a");
    AssetInfo first_asset = make_video_asset(first_path, "Collection Asset A");

    CollectionPlacementBuilder first_builder;
    first_builder.set_bin_collection("bin-query", "Query Bin");
    auto first_add = first_builder.add_asset(first_asset);
    require(first_add.ok(),
            "first collection asset query builder should accept the asset");
    const auto first_place =
        require_value(session.place(first_builder, options),
                      "first collection asset query placement");
    require(first_place.placed.size() == 1,
            "first collection asset query placement should place one item");

    const fs::path second_path =
        root / "media" / "timeline_ingress_collection_asset_query_b.mov";
    write_text(second_path, "timeline-ingress-collection-asset-query-b");
    AssetInfo second_asset = make_video_asset(second_path, "Collection Asset B");

    CollectionPlacementBuilder second_builder;
    second_builder.set_bin_collection("bin-query", "Query Bin");
    auto second_add = second_builder.add_asset(second_asset);
    require(second_add.ok(),
            "second collection asset query builder should accept the asset");
    const auto second_place =
        require_value(session.place(second_builder, options),
                      "second collection asset query placement");
    require(second_place.placed.size() == 1,
            "second collection asset query placement should place one item");

    const auto bin_query = dimension_collection_query(CollectionKind::Bin,
                                                      "bin-query");

    TimelineAssetReferenceQuery mismatched_query;
    mismatched_query.asset_id = first_asset.id;
    mismatched_query.asset_key = second_asset.id.to_string();
    mismatched_query.source_path = second_path.string();
    const auto mismatched_report =
        session.collection_asset_report(bin_query, mismatched_query);
    require(mismatched_report.asset_id == first_asset.id,
            "mismatched collection asset report should echo the requested asset id");
    require(mismatched_report.asset_key == second_asset.id.to_string(),
            "mismatched collection asset report should echo the requested asset key");
    require(mismatched_report.source_path == second_path.string(),
            "mismatched collection asset report should echo the requested source path");
    require(mismatched_report.clip_count == 0,
            "mismatched collection asset report should stay empty");
    require(mismatched_report.sequence_count == 0,
            "mismatched collection asset report should not report sequences");
    require(mismatched_report.sites.empty(),
            "mismatched collection asset report should not expose sites");

    TimelineAssetReferenceQuery exact_query;
    exact_query.asset_id = second_asset.id;
    exact_query.asset_key = second_asset.id.to_string();
    exact_query.source_path = second_path.string();
    const auto exact_report = session.collection_asset_report(bin_query, exact_query);
    require(exact_report.asset_id == second_asset.id,
            "collection asset report should resolve the fully matching asset");
    require(exact_report.asset_key == second_asset.id.to_string(),
            "collection asset report should preserve the fully matching asset key");
    require(exact_report.source_path == second_path.string(),
            "collection asset report should preserve the fully matching source path");
    require(exact_report.clip_count == 1,
            "collection asset report should expose one fully matching clip");
    require(exact_report.sequence_count == 1,
            "collection asset report should expose one fully matching sequence");
    require(exact_report.sites.size() == 1,
            "collection asset report should expose one fully matching site");
    require(exact_report.sites[0].collection_kind == CollectionKind::Bin,
            "collection asset report should stay bound to the scoped bin");
    require(exact_report.sites[0].source_path == second_path.string(),
            "collection asset report should preserve the matched site source path");
}

void assert_exact_collection_asset_report_requires_all_query_fields(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Exact Collection Asset Query"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const fs::path first_path =
        root / "media" / "timeline_ingress_exact_collection_asset_query_a.mov";
    write_text(first_path, "timeline-ingress-exact-collection-asset-query-a");
    AssetInfo first_asset = make_video_asset(first_path, "Exact Collection Asset A");

    CollectionPlacementBuilder first_builder;
    first_builder.set_bin_group_collection("grp-assets", "Asset Group", "bin-plates");
    auto first_add = first_builder.add_asset(first_asset);
    require(first_add.ok(),
            "first exact collection asset builder should accept the asset");
    const auto first_place =
        require_value(session.place(first_builder, options),
                      "first exact collection asset placement");
    require(first_place.placed.size() == 1,
            "first exact collection asset placement should place one item");

    const fs::path second_path =
        root / "media" / "timeline_ingress_exact_collection_asset_query_b.mov";
    write_text(second_path, "timeline-ingress-exact-collection-asset-query-b");
    AssetInfo second_asset = make_video_asset(second_path, "Exact Collection Asset B");

    CollectionPlacementBuilder second_builder;
    second_builder.set_bin_group_collection("grp-assets", "Asset Group", "bin-plates");
    auto second_add = second_builder.add_asset(second_asset);
    require(second_add.ok(),
            "second exact collection asset builder should accept the asset");
    const auto second_place =
        require_value(session.place(second_builder, options),
                      "second exact collection asset placement");
    require(second_place.placed.size() == 1,
            "second exact collection asset placement should place one item");

    TimelineAssetReferenceQuery mismatched_query;
    mismatched_query.asset_id = first_asset.id;
    mismatched_query.source_path = second_path.string();
    const auto mismatched_report =
        session.exact_collection_asset_report(CollectionKind::BinGroup,
                                              "grp-assets",
                                              "bin-plates",
                                              mismatched_query);
    require(mismatched_report.asset_id == first_asset.id,
            "mismatched exact collection asset report should echo the requested asset id");
    require(mismatched_report.source_path == second_path.string(),
            "mismatched exact collection asset report should echo the requested source path");
    require(mismatched_report.clip_count == 0,
            "mismatched exact collection asset report should stay empty");
    require(mismatched_report.sequence_count == 0,
            "mismatched exact collection asset report should not report sequences");
    require(mismatched_report.sites.empty(),
            "mismatched exact collection asset report should not expose sites");

    TimelineAssetReferenceQuery exact_query;
    exact_query.asset_id = second_asset.id;
    exact_query.source_path = second_path.string();
    const auto exact_report =
        session.exact_collection_asset_report(CollectionKind::BinGroup,
                                              "grp-assets",
                                              "bin-plates",
                                              exact_query);
    require(exact_report.asset_id == second_asset.id,
            "exact collection asset report should resolve the fully matching asset");
    require(exact_report.source_path == second_path.string(),
            "exact collection asset report should preserve the fully matching source path");
    require(exact_report.clip_count == 1,
            "exact collection asset report should expose one fully matching clip");
    require(exact_report.sequence_count == 1,
            "exact collection asset report should expose one fully matching sequence");
    require(exact_report.sites.size() == 1,
            "exact collection asset report should expose one fully matching site");
    require(exact_report.sites[0].collection_kind == CollectionKind::BinGroup,
            "exact collection asset report should stay bound to the exact collection kind");
    require(exact_report.sites[0].origin_group_id == "grp-assets",
            "exact collection asset report should preserve the exact collection key");
    require(exact_report.sites[0].source_path == second_path.string(),
            "exact collection asset report should preserve the matched site source path");
}

void assert_collection_asset_report_accepts_identity_key_alias_for_explicit_asset_key(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Collection Asset Identity Key Alias"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path source_path =
        root / "media" / "timeline_ingress_collection_asset_identity_key_alias.mov";
    write_text(source_path, "timeline-ingress-collection-asset-identity-key-alias");

    const StableId asset_id = StableId::generate();
    CollectionPlacementBuilder builder;
    PlacementItem item = make_video_item(asset_id,
                                         "Identity Key Alias Asset",
                                         source_path,
                                         make_collection(CollectionKind::Bin,
                                                         "bin-identity-key",
                                                         "Identity Key Bin",
                                                         "bin-identity-key"));
    item.identity.asset_key = "asset-explicit-key";
    auto append_result = builder.append_item(std::move(item));
    require(append_result.ok(),
            "identity-key alias builder should accept the explicit-key asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const auto place_result =
        require_value(session.place(builder, options),
                      "identity-key alias placement");
    require(place_result.placed.size() == 1,
            "identity-key alias placement should place one item");

    TimelineAssetReferenceQuery identity_key_query;
    identity_key_query.asset_key = asset_id.to_string();

    const auto direct_asset_report = session.asset_report(identity_key_query);
    require(direct_asset_report.asset_id == asset_id,
            "direct asset report should resolve the identity-key alias");
    require(direct_asset_report.clip_count == 1,
            "direct asset report should expose one clip for the identity-key alias");

    const auto collection_query = dimension_collection_query(CollectionKind::Bin,
                                                             "bin-identity-key");

    const auto scoped_report =
        session.collection_asset_report(collection_query, identity_key_query);
    require(scoped_report.asset_id == asset_id,
            "collection asset report should resolve the identity-key alias");
    require(scoped_report.asset_key == "asset-explicit-key",
            "collection asset report should preserve the stored explicit asset key");
    require(scoped_report.clip_count == 1,
            "collection asset report should expose one matching clip");
    require(scoped_report.sequence_count == 1,
            "collection asset report should expose one matching sequence");
    require(scoped_report.sites.size() == 1,
            "collection asset report should expose one matching site");
    require(scoped_report.sites[0].clip_id == place_result.placed[0].clip_id,
            "collection asset report should preserve the matched site clip");

    const auto exact_report =
        session.bin_collection_asset_report("bin-identity-key", identity_key_query);
    require_matching_collection_asset_report(exact_report,
                                             scoped_report,
                                             "identity-key alias exact bin helper parity");

    const auto generic_exact_report =
        session.exact_collection_asset_report(CollectionKind::Bin,
                                              {},
                                              "bin-identity-key",
                                              identity_key_query);
    require_matching_collection_asset_report(generic_exact_report,
                                             scoped_report,
                                             "identity-key alias generic exact helper parity");
}

void assert_exact_collection_report_normalizes_bin_alias_inputs(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Exact Bin Alias Report"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path source_path =
        root / "media" / "timeline_ingress_exact_bin_alias_report.mov";
    write_text(source_path, "timeline-ingress-exact-bin-alias-report");

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-alias", "Alias Bin");
    auto add_result = builder.add_asset(make_video_asset(source_path, "Alias Asset"));
    require(add_result.ok(),
            "exact bin alias report builder should accept the asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const auto place_result =
        require_value(session.place(builder, options),
                      "exact bin alias report placement");
    require(place_result.placed.size() == 1,
            "exact bin alias report placement should place one item");

    const auto helper_report = session.bin_collection_report("bin-alias");
    const auto source_only_exact_report =
        session.exact_collection_report(CollectionKind::Bin, {}, "bin-alias");
    require_matching_collection_report(source_only_exact_report,
                                       helper_report,
                                       "exact bin source-only alias parity");

    const auto key_only_exact_report =
        session.exact_collection_report(CollectionKind::Bin, "bin-alias", {});
    require_matching_collection_report(key_only_exact_report,
                                       helper_report,
                                       "exact bin key-only alias parity");
}

void assert_exact_collection_asset_report_normalizes_bin_alias_inputs(
    const fs::path& root) {
    Sequence sequence(make_sequence_settings("Exact Bin Alias Asset Report"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    const fs::path source_path =
        root / "media" / "timeline_ingress_exact_bin_alias_asset_report.mov";
    write_text(source_path, "timeline-ingress-exact-bin-alias-asset-report");

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-alias-asset", "Alias Asset Bin");
    AssetInfo asset = make_video_asset(source_path, "Alias Asset Exact");
    auto add_result = builder.add_asset(asset);
    require(add_result.ok(),
            "exact bin alias asset report builder should accept the asset");

    TimelineCollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;

    const auto place_result =
        require_value(session.place(builder, options),
                      "exact bin alias asset report placement");
    require(place_result.placed.size() == 1,
            "exact bin alias asset report placement should place one item");

    TimelineAssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    const auto helper_report =
        session.bin_collection_asset_report("bin-alias-asset", asset_query);
    require(helper_report.asset_id == asset.id,
            "exact bin alias asset helper should resolve the placed asset");
    require(helper_report.clip_count == 1,
            "exact bin alias asset helper should expose one clip");

    const auto source_only_exact_report =
        session.exact_collection_asset_report(CollectionKind::Bin,
                                              {},
                                              "bin-alias-asset",
                                              asset_query);
    require_matching_collection_asset_report(source_only_exact_report,
                                             helper_report,
                                             "exact bin asset source-only alias parity");

    const auto key_only_exact_report =
        session.exact_collection_asset_report(CollectionKind::Bin,
                                              "bin-alias-asset",
                                              {},
                                              asset_query);
    require_matching_collection_asset_report(key_only_exact_report,
                                             helper_report,
                                             "exact bin asset key-only alias parity");
}

void assert_collection_query_direct_place_from_exact_bin(const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Direct Bin Query Source"));
    Sequence target_sequence(make_sequence_settings("Direct Bin Query Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    const fs::path source_path =
        root / "media" / "timeline_ingress_direct_bin_query.mov";
    write_text(source_path, "timeline-ingress-direct-bin-query");

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_collection("bin-direct-query", "Direct Query Bin");
    AssetInfo asset = make_video_asset(source_path, "Direct Query Hero");
    auto source_add = source_builder.add_asset(asset);
    require(source_add.ok(),
            "direct bin query source builder should accept the asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto source_place =
        require_value(source_session.place(source_builder, source_options),
                      "direct bin query source placement");
    require(source_place.placed.size() == 1,
            "direct bin query source placement should place one item");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(import_session.build_request(CollectionKind::Bin,
                                                  {},
                                                  "bin-direct-query",
                                                  import_options),
                      "direct bin query build_request");
    require(import_request.items.size() == 1,
            "direct bin query build_request should materialize one item");
    require(import_request.items[0].identity.asset_id == asset.id,
            "direct bin query build_request should preserve the asset identity");
    require(import_request.items[0].grouping.collection.kind == CollectionKind::Bin,
            "direct bin query build_request should preserve the collection kind");
    require(import_request.items[0].grouping.collection.source_bin_id == "bin-direct-query",
            "direct bin query build_request should preserve the source bin id");
    require(import_request.items[0].identity.source_path == source_path.string(),
            "direct bin query build_request should preserve the source path");

    const auto import_plan =
        require_value(import_session.plan(CollectionKind::Bin,
                                          {},
                                          "bin-direct-query",
                                          import_options),
                      "direct bin query plan");
    require(import_plan.accepted,
            "direct bin query plan should accept the imported collection");
    require(import_plan.accepted_count == 1,
            "direct bin query plan should accept one item");
    require(import_plan.items.size() == 1,
            "direct bin query plan should expose one item");
    require(import_plan.items[0].collection_kind == CollectionKind::Bin,
            "direct bin query plan should preserve the collection kind");
    require(import_plan.items[0].source_bin_id == "bin-direct-query",
            "direct bin query plan should preserve the source bin id");

    const auto import_preflight =
        require_value(import_session.preflight(CollectionKind::Bin,
                                              {},
                                              "bin-direct-query",
                                              import_options),
                      "direct bin query preflight");
    require(import_preflight.accepted,
            "direct bin query preflight should accept the imported collection");
    require(import_preflight.accepted_count == 1,
            "direct bin query preflight should accept one item");
    require(import_preflight.items.size() == 1,
            "direct bin query preflight should expose one item");
    require(import_preflight.items[0].source_bin_id == "bin-direct-query",
            "direct bin query preflight should preserve the source bin id");

    const auto import_place =
        require_value(import_session.place(CollectionKind::Bin,
                                          {},
                                          "bin-direct-query",
                                          import_options),
                      "direct bin query placement");
    require(import_place.placed.size() == 1,
            "direct bin query placement should place one imported item");
    require(import_place.placed[0].asset_id == asset.id,
            "direct bin query placement should preserve the asset identity");
    require(import_place.placed[0].collection_kind == CollectionKind::Bin,
            "direct bin query placement should preserve the collection kind");
    require(import_place.placed[0].source_bin_id == "bin-direct-query",
            "direct bin query placement should preserve the source bin id");
    require(import_place.placed[0].source_path == source_path.string(),
            "direct bin query placement should preserve the source path");
    require(history.count() == 1,
            "direct bin query placement should record one history annotation");

    const auto direct_bin_report =
        import_session.bin_collection_report("bin-direct-query");
    require(direct_bin_report.collection.asset_count == 1,
            "direct bin query report should stay scoped to one asset");
    require(direct_bin_report.collection.clip_count == 2,
            "direct bin query report should expose the source and imported clips");
    require(direct_bin_report.collection.sequence_count == 2,
            "direct bin query report should expose both sequences");
    require(direct_bin_report.journal.size() == 2,
            "direct bin query report should expose both placement logs");
}

void assert_tag_queries_direct_place_support_exact_sets_and_multi_tag_filters(
    const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Direct Tag Query Source"));
    Sequence exact_target_sequence(make_sequence_settings("Direct Tag Exact Target"));
    Sequence filter_target_sequence(make_sequence_settings("Direct Tag Filter Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    const fs::path loose_source_path =
        root / "media" / "timeline_ingress_direct_tag_filter.mov";
    write_text(loose_source_path, "timeline-ingress-direct-tag-filter");

    CollectionPlacementBuilder loose_builder;
    loose_builder.set_bin_collection("bin-tag-query", "Tag Query Bin");
    loose_builder.set_tags({"select", "hero"});
    AssetInfo loose_asset = make_video_asset(loose_source_path, "Tag Filter Hero");
    auto loose_add = loose_builder.add_asset(loose_asset);
    require(loose_add.ok(),
            "direct tag filter source builder should accept the loose-tag asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto loose_place =
        require_value(source_session.place(loose_builder, source_options),
                      "direct tag filter source placement");
    require(loose_place.placed.size() == 1,
            "direct tag filter source placement should place one loose-tag item");

    const fs::path exact_source_path =
        root / "media" / "timeline_ingress_direct_tag_exact.mov";
    write_text(exact_source_path, "timeline-ingress-direct-tag-exact");

    CollectionPlacementBuilder exact_builder;
    exact_builder.set_tag_collection({"hero", "select"}, "Hero Select Set", "bin-tag-query");
    AssetInfo exact_asset = make_video_asset(exact_source_path, "Tag Set Hero");
    auto exact_add = exact_builder.add_asset(exact_asset);
    require(exact_add.ok(),
            "direct tag exact source builder should accept the formal tag-set asset");

    const auto exact_source_place =
        require_value(source_session.place(exact_builder, source_options),
                      "direct tag exact source placement");
    require(exact_source_place.placed.size() == 1,
            "direct tag exact source placement should place one formal tag-set item");

    const auto filter_query =
        make_tag_filter_query({"select", "hero"}, "bin-tag-query");
    const auto filter_source_report =
        import_session.collection_report(filter_query, false);
    require(filter_source_report.collection.kind == CollectionKind::TagSet,
            "direct tag filter report should stay scoped to tag queries");
    require(filter_source_report.collection.collection_key == "hero,select",
            "direct tag filter report should canonicalize the requested tag set");
    require(filter_source_report.collection.asset_count == 2,
            "direct tag filter report should expose both tagged assets");
    require(filter_source_report.collection.clip_count == 2,
            "direct tag filter report should expose both tagged clips");
    require(filter_source_report.collection.sequence_count == 1,
            "direct tag filter report should stay bound to the source sequence");

    TimelineCollectionPlacementBuildOptions exact_import_options;
    exact_import_options.sequence = &exact_target_sequence;
    exact_import_options.mode = PlacementMode::Append;

    const auto exact_import_request =
        require_value(import_session.build_request({"select", "hero"},
                                                  "bin-tag-query",
                                                  exact_import_options),
                      "direct exact tag query build_request");
    require(exact_import_request.items.size() == 1,
            "direct exact tag query build_request should materialize one item");
    require(exact_import_request.items[0].identity.asset_id == exact_asset.id,
            "direct exact tag query build_request should preserve the formal tag-set asset");
    require(exact_import_request.items[0].grouping.collection.kind == CollectionKind::TagSet,
            "direct exact tag query build_request should preserve the tag-set kind");
    require(exact_import_request.items[0].grouping.collection.collection_key
                == "hero,select",
            "direct exact tag query build_request should preserve the canonical tag-set key");
    require(exact_import_request.items[0].grouping.tags.size() == 2,
            "direct exact tag query build_request should materialize both canonical tags");
    require(exact_import_request.items[0].grouping.tags[0] == "hero"
                && exact_import_request.items[0].grouping.tags[1] == "select",
            "direct exact tag query build_request should canonicalize the imported tags");

    const auto exact_import_plan =
        require_value(import_session.plan({"select", "hero"},
                                          "bin-tag-query",
                                          exact_import_options),
                      "direct exact tag query plan");
    require(exact_import_plan.accepted,
            "direct exact tag query plan should accept the formal tag-set import");
    require(exact_import_plan.accepted_count == 1,
            "direct exact tag query plan should accept one item");
    require(exact_import_plan.items.size() == 1,
            "direct exact tag query plan should expose one item");
    require(exact_import_plan.items[0].collection_kind == CollectionKind::TagSet,
            "direct exact tag query plan should preserve the tag-set kind");

    const auto exact_import_preflight =
        require_value(import_session.preflight({"select", "hero"},
                                               "bin-tag-query",
                                               exact_import_options),
                      "direct exact tag query preflight");
    require(exact_import_preflight.accepted,
            "direct exact tag query preflight should accept the formal tag-set import");
    require(exact_import_preflight.accepted_count == 1,
            "direct exact tag query preflight should accept one item");
    require(exact_import_preflight.items.size() == 1,
            "direct exact tag query preflight should expose one item");
    require(exact_import_preflight.items[0].collection_kind == CollectionKind::TagSet,
            "direct exact tag query preflight should preserve the tag-set kind");

    const auto exact_import_place =
        require_value(import_session.place({"select", "hero"},
                                           "bin-tag-query",
                                           exact_import_options),
                      "direct exact tag query placement");
    require(exact_import_place.placed.size() == 1,
            "direct exact tag query placement should place one formal tag-set item");
    require(exact_import_place.placed[0].asset_id == exact_asset.id,
            "direct exact tag query placement should preserve the formal tag-set asset");
    require(exact_import_place.placed[0].collection_kind == CollectionKind::TagSet,
            "direct exact tag query placement should preserve the tag-set kind");

    import_session.unregister_sequence(exact_target_sequence.uid());
    require(!import_session.is_sequence_registered(exact_target_sequence.uid()),
            "direct exact tag query unregister should detach the exact import target");

    TimelineCollectionPlacementBuildOptions filter_import_options;
    filter_import_options.sequence = &filter_target_sequence;
    filter_import_options.mode = PlacementMode::Append;

    const auto filter_import_request =
        require_value(import_session.build_request(filter_query, filter_import_options),
                      "direct tag filter build_request");
    require(filter_import_request.items.size() == 2,
            "direct tag filter build_request should materialize both tagged items");
    const auto has_request_item = [&](const StableId& asset_id, CollectionKind kind) {
        return std::any_of(filter_import_request.items.begin(),
                           filter_import_request.items.end(),
                           [&](const PlacementItem& item) {
                               return item.identity.asset_id == asset_id
                                   && item.grouping.collection.kind == kind
                                   && item.grouping.tags.size() == 2
                                   && item.grouping.tags[0] == "hero"
                                   && item.grouping.tags[1] == "select";
                           });
    };
    require(has_request_item(loose_asset.id, CollectionKind::Bin),
            "direct tag filter build_request should preserve the loose-tag bin item");
    require(has_request_item(exact_asset.id, CollectionKind::TagSet),
            "direct tag filter build_request should preserve the formal tag-set item");

    const auto filter_import_preflight =
        require_value(import_session.preflight(filter_query, filter_import_options),
                      "direct tag filter preflight");
    require(filter_import_preflight.accepted,
            "direct tag filter preflight should accept the multi-tag import");
    require(filter_import_preflight.accepted_count == 2,
            "direct tag filter preflight should accept both tagged items");
    require(filter_import_preflight.items.size() == 2,
            "direct tag filter preflight should expose both tagged items");
    const auto has_preflight_item = [&](const StableId& asset_id, CollectionKind kind) {
        return std::any_of(filter_import_preflight.items.begin(),
                           filter_import_preflight.items.end(),
                           [&](const TimelineCollectionPlacementPlanItem& item) {
                               return item.asset_id == asset_id
                                   && item.collection_kind == kind;
                           });
    };
    require(has_preflight_item(loose_asset.id, CollectionKind::Bin),
            "direct tag filter preflight should preserve the loose-tag bin item");
    require(has_preflight_item(exact_asset.id, CollectionKind::TagSet),
            "direct tag filter preflight should preserve the formal tag-set item");

    const auto filter_import_place =
        require_value(import_session.place(filter_query, filter_import_options),
                      "direct tag filter placement");
    require(filter_import_place.placed.size() == 2,
            "direct tag filter placement should place both tagged items");
    const auto has_placed_item = [&](const StableId& asset_id, CollectionKind kind) {
        return std::any_of(filter_import_place.placed.begin(),
                           filter_import_place.placed.end(),
                           [&](const PlacementRecord& record) {
                               return record.asset_id == asset_id
                                   && record.collection_kind == kind;
                           });
    };
    require(has_placed_item(loose_asset.id, CollectionKind::Bin),
            "direct tag filter placement should preserve the loose-tag bin item");
    require(has_placed_item(exact_asset.id, CollectionKind::TagSet),
            "direct tag filter placement should preserve the formal tag-set item");
    require(history.count() == 2,
            "direct tag query placements should record both history annotations");
}

void assert_collection_report_direct_place_from_bin_group(const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Direct Group Report Source"));
    Sequence target_sequence(make_sequence_settings("Direct Group Report Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    const fs::path source_path =
        root / "media" / "timeline_ingress_direct_group_report.mov";
    write_text(source_path, "timeline-ingress-direct-group-report");

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_group_collection("grp-direct-report",
                                            "Direct Report Group",
                                            "bin-plates");
    AssetInfo asset = make_video_asset(source_path, "Direct Report Hero");
    auto source_add = source_builder.add_asset(asset);
    require(source_add.ok(),
            "direct group report source builder should accept the asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const auto source_place =
        require_value(source_session.place(source_builder, source_options),
                      "direct group report source placement");
    require(source_place.placed.size() == 1,
            "direct group report source placement should place one item");

    const auto source_report =
        import_session.bin_group_collection_report("grp-direct-report", "bin-plates");
    require(source_report.assets.size() == 1,
            "direct group report source report should expose one asset summary");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(import_session.build_request(source_report, import_options),
                      "direct group report build_request");
    require(import_request.items.size() == 1,
            "direct group report build_request should materialize one item");
    require(import_request.items[0].grouping.collection.kind == CollectionKind::BinGroup,
            "direct group report build_request should preserve the collection kind");
    require(import_request.items[0].grouping.origin_group_id == "grp-direct-report",
            "direct group report build_request should preserve the group id");
    require(import_request.items[0].grouping.collection.source_bin_id == "bin-plates",
            "direct group report build_request should preserve the source bin id");

    const auto import_plan =
        require_value(import_session.plan(source_report, import_options),
                      "direct group report plan");
    require(import_plan.accepted,
            "direct group report plan should accept the imported collection");
    require(import_plan.accepted_count == 1,
            "direct group report plan should accept one item");
    require(import_plan.items.size() == 1,
            "direct group report plan should expose one item");
    require(import_plan.items[0].collection_kind == CollectionKind::BinGroup,
            "direct group report plan should preserve the collection kind");
    require(import_plan.items[0].origin_group_id == "grp-direct-report",
            "direct group report plan should preserve the group id");
    require(import_plan.items[0].source_bin_id == "bin-plates",
            "direct group report plan should preserve the source bin id");

    const auto import_place =
        require_value(import_session.place(source_report, import_options),
                      "direct group report placement");
    require(import_place.placed.size() == 1,
            "direct group report placement should place one imported item");
    require(import_place.placed[0].collection_kind == CollectionKind::BinGroup,
            "direct group report placement should preserve the collection kind");
    require(import_place.placed[0].origin_group_id == "grp-direct-report",
            "direct group report placement should preserve the group id");
    require(import_place.placed[0].source_bin_id == "bin-plates",
            "direct group report placement should preserve the source bin id");
    require(import_place.placed[0].asset_id == asset.id,
            "direct group report placement should preserve the asset identity");
    require(history.count() == 1,
            "direct group report placement should record one history annotation");

    const auto imported_report =
        import_session.bin_group_collection_report("grp-direct-report", "bin-plates");
    require(imported_report.collection.asset_count == 1,
            "direct group report helper should stay scoped to one asset");
    require(imported_report.collection.clip_count == 2,
            "direct group report helper should expose the source and imported clips");
    require(imported_report.collection.sequence_count == 2,
            "direct group report helper should expose both sequences");
    require(imported_report.journal.size() == 2,
            "direct group report helper should expose both placement logs");
}

void assert_exact_collection_direct_place_supports_dimension_and_version_kinds(
    const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Direct Exact Collection Source"));
    Sequence target_sequence(make_sequence_settings("Direct Exact Collection Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    struct ExactCollectionCase {
        CollectionKind kind = CollectionKind::Bin;
        std::string collection_key;
        std::string collection_label;
        std::string source_bin_id;
        std::string asset_name;
        std::string file_stem;
        i32 version_order = 0;
    };

    const std::vector<ExactCollectionCase> cases = {
        {CollectionKind::ShootingDay,
         "day-direct-exact",
         "Direct Exact Day",
         "bin-direct-exact",
         "Direct Exact Day Hero",
         "shooting_day"},
        {CollectionKind::CameraAngle,
         "cam-direct-exact",
         "Direct Exact Camera",
         "bin-direct-exact",
         "Direct Exact Camera Hero",
         "camera_angle"},
        {CollectionKind::Character,
         "hero-direct-exact",
         "Direct Exact Character",
         "bin-direct-exact",
         "Direct Exact Character Hero",
         "character"},
        {CollectionKind::VersionSet,
         "v-direct-exact",
         "Direct Exact Version",
         "bin-direct-exact",
         "Direct Exact Version Hero",
         "version",
         33},
    };

    const auto seed_builder = [&](const ExactCollectionCase& test_case,
                                  CollectionPlacementBuilder& builder) {
        switch (test_case.kind) {
        case CollectionKind::ShootingDay:
            builder.set_shooting_day_collection(test_case.collection_key,
                                                test_case.collection_label,
                                                test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            builder.set_camera_angle_collection(test_case.collection_key,
                                                test_case.collection_label,
                                                test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            builder.set_character_collection(test_case.collection_key,
                                            test_case.collection_label,
                                            test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            builder.set_version_collection(test_case.collection_key,
                                           test_case.version_order,
                                           test_case.collection_label,
                                           test_case.source_bin_id);
            break;
        default:
            fail("unsupported exact direct-place collection kind");
        }
    };

    const auto require_item_binding =
        [&](const ExactCollectionCase& test_case, const PlacementItem& item) {
            require(item.grouping.collection.kind == test_case.kind,
                    "exact collection direct-place item should preserve the collection kind");
            require(item.grouping.collection.collection_key == test_case.collection_key,
                    "exact collection direct-place item should preserve the collection key");
            require(item.grouping.collection.source_bin_id == test_case.source_bin_id,
                    "exact collection direct-place item should preserve the source bin id");

            switch (test_case.kind) {
            case CollectionKind::ShootingDay:
                require(item.grouping.shooting_day_id == test_case.collection_key,
                        "exact shooting-day direct-place item should preserve the day id");
                break;
            case CollectionKind::CameraAngle:
                require(item.grouping.camera_angle_id == test_case.collection_key,
                        "exact camera-angle direct-place item should preserve the camera id");
                break;
            case CollectionKind::Character:
                require(item.grouping.character_id == test_case.collection_key,
                        "exact character direct-place item should preserve the character id");
                break;
            case CollectionKind::VersionSet:
                require(item.grouping.version_id == test_case.collection_key,
                        "exact version direct-place item should preserve the version id");
                require(item.grouping.version_order == test_case.version_order,
                        "exact version direct-place item should preserve the version order");
                break;
            default:
                fail("unsupported exact direct-place item binding kind");
            }
        };

    const auto require_plan_binding =
        [&](const ExactCollectionCase& test_case,
            const TimelineCollectionPlacementPlanItem& item) {
            require(item.collection_kind == test_case.kind,
                    "exact collection direct-place plan should preserve the collection kind");
            require(item.collection_key == test_case.collection_key,
                    "exact collection direct-place plan should preserve the collection key");
            require(item.source_bin_id == test_case.source_bin_id,
                    "exact collection direct-place plan should preserve the source bin id");

            switch (test_case.kind) {
            case CollectionKind::ShootingDay:
                require(item.shooting_day_id == test_case.collection_key,
                        "exact shooting-day direct-place plan should preserve the day id");
                break;
            case CollectionKind::CameraAngle:
                require(item.camera_angle_id == test_case.collection_key,
                        "exact camera-angle direct-place plan should preserve the camera id");
                break;
            case CollectionKind::Character:
                require(item.character_id == test_case.collection_key,
                        "exact character direct-place plan should preserve the character id");
                break;
            case CollectionKind::VersionSet:
                require(item.version_id == test_case.collection_key,
                        "exact version direct-place plan should preserve the version id");
                require(item.version_order == test_case.version_order,
                        "exact version direct-place plan should preserve the version order");
                break;
            default:
                fail("unsupported exact direct-place plan binding kind");
            }
        };

    const auto require_record_binding =
        [&](const ExactCollectionCase& test_case, const PlacementRecord& record) {
            require(record.collection_kind == test_case.kind,
                    "exact collection direct-place record should preserve the collection kind");
            require(record.collection_key == test_case.collection_key,
                    "exact collection direct-place record should preserve the collection key");
            require(record.source_bin_id == test_case.source_bin_id,
                    "exact collection direct-place record should preserve the source bin id");

            switch (test_case.kind) {
            case CollectionKind::ShootingDay:
                require(record.shooting_day_id == test_case.collection_key,
                        "exact shooting-day direct-place record should preserve the day id");
                break;
            case CollectionKind::CameraAngle:
                require(record.camera_angle_id == test_case.collection_key,
                        "exact camera-angle direct-place record should preserve the camera id");
                break;
            case CollectionKind::Character:
                require(record.character_id == test_case.collection_key,
                        "exact character direct-place record should preserve the character id");
                break;
            case CollectionKind::VersionSet:
                require(record.version_id == test_case.collection_key,
                        "exact version direct-place record should preserve the version id");
                require(record.version_order == test_case.version_order,
                        "exact version direct-place record should preserve the version order");
                break;
            default:
                fail("unsupported exact direct-place record binding kind");
            }
        };

    for (const auto& test_case : cases) {
        const fs::path source_path =
            root / "media"
            / ("timeline_ingress_direct_exact_" + test_case.file_stem + ".mov");
        write_text(source_path,
                   "timeline-ingress-direct-exact-" + test_case.file_stem);

        CollectionPlacementBuilder source_builder;
        seed_builder(test_case, source_builder);

        AssetInfo asset = make_video_asset(source_path, test_case.asset_name);
        auto source_add = source_builder.add_asset(asset);
        require(source_add.ok(),
                "exact collection direct-place source builder should accept the asset");

        const auto source_place =
            require_value(source_session.place(source_builder, source_options),
                          "exact collection direct-place source placement");
        require(source_place.placed.size() == 1,
                "exact collection direct-place source placement should place one item");

        const auto import_request =
            require_value(import_session.build_request(test_case.kind,
                                                      test_case.collection_key,
                                                      test_case.source_bin_id,
                                                      import_options),
                          "exact collection direct-place build_request");
        require(import_request.items.size() == 1,
                "exact collection direct-place build_request should materialize one item");
        require(import_request.items[0].identity.asset_id == asset.id,
                "exact collection direct-place build_request should preserve the asset identity");
        require(import_request.items[0].identity.source_path == source_path.string(),
                "exact collection direct-place build_request should preserve the source path");
        require_item_binding(test_case, import_request.items[0]);

        const auto import_plan =
            require_value(import_session.plan(test_case.kind,
                                              test_case.collection_key,
                                              test_case.source_bin_id,
                                              import_options),
                          "exact collection direct-place plan");
        require(import_plan.accepted,
                "exact collection direct-place plan should accept the collection import");
        require(import_plan.accepted_count == 1,
                "exact collection direct-place plan should accept one item");
        require(import_plan.items.size() == 1,
                "exact collection direct-place plan should expose one item");
        require(import_plan.items[0].asset_id == asset.id,
                "exact collection direct-place plan should preserve the asset identity");
        require(import_plan.items[0].source_path == source_path.string(),
                "exact collection direct-place plan should preserve the source path");
        require_plan_binding(test_case, import_plan.items[0]);

        const auto import_place =
            require_value(import_session.place(test_case.kind,
                                               test_case.collection_key,
                                               test_case.source_bin_id,
                                               import_options),
                          "exact collection direct-place placement");
        require(import_place.placed.size() == 1,
                "exact collection direct-place placement should place one item");
        require(import_place.placed[0].asset_id == asset.id,
                "exact collection direct-place placement should preserve the asset identity");
        require(import_place.placed[0].source_path == source_path.string(),
                "exact collection direct-place placement should preserve the source path");
        require_record_binding(test_case, import_place.placed[0]);

        TimelineCollectionPlacementReport imported_report;
        switch (test_case.kind) {
        case CollectionKind::ShootingDay:
            imported_report = import_session.shooting_day_collection_report(
                test_case.collection_key,
                test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            imported_report = import_session.camera_angle_collection_report(
                test_case.collection_key,
                test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            imported_report = import_session.character_collection_report(
                test_case.collection_key,
                test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            imported_report = import_session.version_collection_report(
                test_case.collection_key,
                test_case.source_bin_id);
            break;
        default:
            fail("unsupported exact direct-place report kind");
        }

        require(imported_report.collection.asset_count == 1,
                "exact collection direct-place report should stay scoped to one asset");
        require(imported_report.collection.clip_count == 2,
                "exact collection direct-place report should expose the source and imported clips");
        require(imported_report.collection.sequence_count == 2,
                "exact collection direct-place report should expose both sequences");
    }

    require(history.count() == static_cast<i32>(cases.size()),
            "exact collection direct-place placements should record one history annotation per collection");
}

void assert_collection_asset_summary_direct_reentry(const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Summary Reentry Source"));
    Sequence target_sequence(make_sequence_settings("Summary Reentry Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    const fs::path source_path =
        root / "media" / "timeline_ingress_summary_direct_reentry.mov";
    write_text(source_path, "timeline-ingress-summary-direct-reentry");

    CollectionPlacementBuilder source_builder;
    source_builder.set_candidate_collection("cand-summary-reentry",
                                            "Summary Reentry Candidates",
                                            "bin-summary-reentry");
    source_builder.set_version("v-summary-reentry", 12);
    source_builder.set_review_round("review-summary-reentry");
    AssetInfo asset = make_video_asset(source_path, "Summary Reentry Hero");
    auto source_add = source_builder.add_asset(asset);
    require(source_add.ok(),
            "summary direct reentry source builder should accept the asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;
    source_options.sequence_version_id = "cut-summary-reentry";

    const auto source_place =
        require_value(source_session.place(source_builder, source_options),
                      "summary direct reentry source placement");
    require(source_place.placed.size() == 1,
            "summary direct reentry source placement should place one item");

    TimelineAssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    const auto source_summary = source_session.candidate_collection_asset_report(
        "cand-summary-reentry",
        "bin-summary-reentry",
        asset_query);
    require(source_summary.asset_id == asset.id,
            "summary direct reentry should resolve the source asset summary");
    require(source_summary.sites.size() == 1,
            "summary direct reentry source summary should expose one source site");
    require(source_summary.sites[0].candidate,
            "summary direct reentry source summary should preserve candidate placement");

    auto import_builder_result = import_session.make_builder(source_summary);
    require(import_builder_result.ok(),
            "summary direct reentry make_builder(summary) should accept the source summary");
    auto import_builder = std::move(import_builder_result.value());
    require(import_builder.size() == 1,
            "summary direct reentry make_builder(summary) should materialize one item");
    require(import_builder.collection().kind == CollectionKind::CandidateSet,
            "summary direct reentry make_builder(summary) should seed the collection kind");
    require(import_builder.collection().collection_key == "cand-summary-reentry",
            "summary direct reentry make_builder(summary) should seed the collection key");
    require(import_builder.collection().source_bin_id == "bin-summary-reentry",
            "summary direct reentry make_builder(summary) should seed the source bin");
    require(import_builder.grouping_defaults().candidate_set_id == "cand-summary-reentry",
            "summary direct reentry make_builder(summary) should seed the candidate-set binding");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(import_session.build_request(source_summary, import_options),
                      "summary direct reentry build_request");
    require(import_request.items.size() == 1,
            "summary direct reentry build_request should materialize one item");
    require(import_request.target.preferred_lane == TimelineLane::Candidate,
            "summary direct reentry build_request should target the candidate lane");
    require(import_request.items[0].identity.asset_id == asset.id,
            "summary direct reentry build_request should preserve the asset identity");
    require(import_request.items[0].grouping.collection.kind == CollectionKind::CandidateSet,
            "summary direct reentry build_request should preserve the collection kind");
    require(import_request.items[0].grouping.collection.collection_key
                == "cand-summary-reentry",
            "summary direct reentry build_request should preserve the collection key");
    require(import_request.items[0].grouping.collection.source_bin_id
                == "bin-summary-reentry",
            "summary direct reentry build_request should preserve the source bin id");
    require(import_request.items[0].grouping.candidate_set_id == "cand-summary-reentry",
            "summary direct reentry build_request should preserve the candidate-set id");
    require(import_request.items[0].grouping.version_id == "v-summary-reentry",
            "summary direct reentry build_request should preserve the version id");
    require(import_request.items[0].grouping.review_round_id
                == "review-summary-reentry",
            "summary direct reentry build_request should preserve the review-round id");
    require(import_request.items[0].identity.source_path == source_path.string(),
            "summary direct reentry build_request should preserve the source path");

    const auto import_plan =
        require_value(import_session.plan(source_summary, import_options),
                      "summary direct reentry plan");
    require(import_plan.accepted,
            "summary direct reentry plan should accept the imported asset");
    require(import_plan.accepted_count == 1,
            "summary direct reentry plan should accept one item");
    require(import_plan.items.size() == 1,
            "summary direct reentry plan should expose one item");
    require(import_plan.items[0].collection_kind == CollectionKind::CandidateSet,
            "summary direct reentry plan should preserve the collection kind");
    require(import_plan.items[0].candidate_set_id == "cand-summary-reentry",
            "summary direct reentry plan should preserve the candidate-set id");
    require(import_plan.items[0].version_id == "v-summary-reentry",
            "summary direct reentry plan should preserve the version id");
    require(import_plan.items[0].review_round_id == "review-summary-reentry",
            "summary direct reentry plan should preserve the review-round id");
    require(import_plan.items[0].source_bin_id == "bin-summary-reentry",
            "summary direct reentry plan should preserve the source bin id");

    const auto import_preflight =
        require_value(import_session.preflight(source_summary, import_options),
                      "summary direct reentry preflight");
    require(import_preflight.accepted,
            "summary direct reentry preflight should accept the imported asset");
    require(import_preflight.accepted_count == 1,
            "summary direct reentry preflight should accept one item");
    require(import_preflight.items.size() == 1,
            "summary direct reentry preflight should expose one item");
    require(import_preflight.items[0].collection_kind == CollectionKind::CandidateSet,
            "summary direct reentry preflight should preserve the collection kind");
    require(import_preflight.items[0].candidate_set_id == "cand-summary-reentry",
            "summary direct reentry preflight should preserve the candidate-set id");
    require(import_preflight.items[0].version_id == "v-summary-reentry",
            "summary direct reentry preflight should preserve the version id");
    require(import_preflight.items[0].review_round_id == "review-summary-reentry",
            "summary direct reentry preflight should preserve the review-round id");
    require(import_preflight.items[0].source_bin_id == "bin-summary-reentry",
            "summary direct reentry preflight should preserve the source bin id");

    const auto import_place =
        require_value(import_session.place(source_summary, import_options),
                      "summary direct reentry placement");
    require(import_place.placed.size() == 1,
            "summary direct reentry placement should place one imported item");
    require(import_place.placed[0].asset_id == asset.id,
            "summary direct reentry placement should preserve the asset identity");
    require(import_place.placed[0].collection_kind == CollectionKind::CandidateSet,
            "summary direct reentry placement should preserve the collection kind");
    require(import_place.placed[0].candidate_set_id == "cand-summary-reentry",
            "summary direct reentry placement should preserve the candidate-set id");
    require(import_place.placed[0].version_id == "v-summary-reentry",
            "summary direct reentry placement should preserve the version id");
    require(import_place.placed[0].review_round_id == "review-summary-reentry",
            "summary direct reentry placement should preserve the review-round id");
    require(import_place.placed[0].source_bin_id == "bin-summary-reentry",
            "summary direct reentry placement should preserve the source bin id");
    require(import_place.placed[0].source_path == source_path.string(),
            "summary direct reentry placement should preserve the source path");
    require(history.count() == 1,
            "summary direct reentry placement should record one history annotation");

    const auto imported_report = import_session.candidate_collection_report(
        "cand-summary-reentry",
        "bin-summary-reentry");
    require(imported_report.collection.asset_count == 1,
            "summary direct reentry helper should stay scoped to one asset");
    require(imported_report.collection.clip_count == 2,
            "summary direct reentry helper should expose the source and imported clips");
    require(imported_report.collection.sequence_count == 2,
            "summary direct reentry helper should expose both sequences");
    require(imported_report.collection.version_count == 1,
            "summary direct reentry helper should preserve the version binding");
    require(imported_report.collection.review_round_count == 1,
            "summary direct reentry helper should preserve the review-round binding");
}

void assert_collection_asset_summary_batch_direct_reentry(const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Summary Batch Source"));
    Sequence target_sequence(make_sequence_settings("Summary Batch Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    const fs::path first_path =
        root / "media" / "timeline_ingress_summary_batch_direct_reentry_a.mov";
    const fs::path second_path =
        root / "media" / "timeline_ingress_summary_batch_direct_reentry_b.mov";
    write_text(first_path, "timeline-ingress-summary-batch-direct-reentry-a");
    write_text(second_path, "timeline-ingress-summary-batch-direct-reentry-b");

    CollectionPlacementBuilder source_builder;
    source_builder.set_version_collection("v-summary-batch",
                                          21,
                                          "Summary Batch Version",
                                          "bin-summary-batch");
    source_builder.set_version("v-summary-batch", 21);
    source_builder.set_review_round("review-summary-batch");

    AssetInfo first_asset = make_video_asset(first_path, "Summary Batch Hero A");
    auto first_add = source_builder.add_asset(first_asset);
    require(first_add.ok(),
            "summary batch direct reentry source builder should accept the first asset");

    AssetInfo second_asset = make_video_asset(second_path, "Summary Batch Hero B");
    auto second_add = source_builder.add_asset(second_asset);
    require(second_add.ok(),
            "summary batch direct reentry source builder should accept the second asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;
    source_options.sequence_version_id = "cut-summary-batch";

    const auto source_place =
        require_value(source_session.place(source_builder, source_options),
                      "summary batch direct reentry source placement");
    require(source_place.placed.size() == 2,
            "summary batch direct reentry source placement should place both assets");

    const auto source_report = source_session.version_collection_report(
        "v-summary-batch",
        "bin-summary-batch");
    require(source_report.collection.asset_count == 2,
            "summary batch direct reentry source report should expose two assets");
    require(source_report.collection.clip_count == 2,
            "summary batch direct reentry source report should expose two source clips");
    require(source_report.collection.version_count == 1,
            "summary batch direct reentry source report should preserve one version binding");
    require(source_report.collection.review_round_count == 1,
            "summary batch direct reentry source report should preserve one review round");
    require(source_report.assets.size() == 2,
            "summary batch direct reentry source report should expose two asset summaries");

    auto import_builder_result = import_session.make_builder(source_report.assets);
    require(import_builder_result.ok(),
            "summary batch direct reentry make_builder(summaries) should accept the source summaries");
    auto import_builder = std::move(import_builder_result.value());
    require(import_builder.size() == 2,
            "summary batch direct reentry make_builder(summaries) should materialize two items");
    require(import_builder.collection().kind == CollectionKind::VersionSet,
            "summary batch direct reentry make_builder(summaries) should seed the version collection kind");
    require(import_builder.collection().collection_key == "v-summary-batch",
            "summary batch direct reentry make_builder(summaries) should seed the version collection key");
    require(import_builder.collection().source_bin_id == "bin-summary-batch",
            "summary batch direct reentry make_builder(summaries) should seed the source bin");
    require(import_builder.grouping_defaults().version_id == "v-summary-batch",
            "summary batch direct reentry make_builder(summaries) should seed the version binding");
    require(import_builder.grouping_defaults().version_order == 21,
            "summary batch direct reentry make_builder(summaries) should preserve the version order");
    require(import_builder.grouping_defaults().review_round_id
                == "review-summary-batch",
            "summary batch direct reentry make_builder(summaries) should seed the review-round binding");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(import_session.build_request(source_report.assets, import_options),
                      "summary batch direct reentry build_request");
    require(import_request.items.size() == 2,
            "summary batch direct reentry build_request should materialize two items");
    const auto has_request_item =
        [&](const StableId& asset_id, const fs::path& source_path) {
            return std::any_of(import_request.items.begin(),
                               import_request.items.end(),
                               [&](const PlacementItem& item) {
                                   return item.identity.asset_id == asset_id
                                       && item.identity.source_path == source_path.string()
                                       && item.grouping.collection.kind
                                              == CollectionKind::VersionSet
                                       && item.grouping.collection.collection_key
                                              == "v-summary-batch"
                                       && item.grouping.collection.source_bin_id
                                              == "bin-summary-batch"
                                       && item.grouping.version_id == "v-summary-batch"
                                       && item.grouping.version_order == 21
                                       && item.grouping.review_round_id
                                              == "review-summary-batch";
                               });
        };
    require(has_request_item(first_asset.id, first_path),
            "summary batch direct reentry build_request should preserve the first asset summary");
    require(has_request_item(second_asset.id, second_path),
            "summary batch direct reentry build_request should preserve the second asset summary");

    const auto import_plan =
        require_value(import_session.plan(source_report.assets, import_options),
                      "summary batch direct reentry plan");
    require(import_plan.accepted,
            "summary batch direct reentry plan should accept the imported summaries");
    require(import_plan.accepted_count == 2,
            "summary batch direct reentry plan should accept both items");
    require(import_plan.summary.adopted_count == 2,
            "summary batch direct reentry plan should count both adopted items");

    const auto import_preflight =
        require_value(import_session.preflight(source_report.assets, import_options),
                      "summary batch direct reentry preflight");
    require(import_preflight.accepted,
            "summary batch direct reentry preflight should accept the imported summaries");
    require(import_preflight.items.size() == 2,
            "summary batch direct reentry preflight should expose two items");
    const auto has_preflight_item =
        [&](const StableId& asset_id, const fs::path& source_path) {
            return std::any_of(import_preflight.items.begin(),
                               import_preflight.items.end(),
                               [&](const BatchPlacementPreflightItem& item) {
                                   return item.asset_id == asset_id
                                       && item.source_path == source_path.string()
                                       && item.collection_kind == CollectionKind::VersionSet
                                       && item.collection_key == "v-summary-batch"
                                       && item.source_bin_id == "bin-summary-batch"
                                       && item.version_id == "v-summary-batch"
                                       && item.version_order == 21
                                       && item.review_round_id
                                              == "review-summary-batch";
                               });
        };
    require(has_preflight_item(first_asset.id, first_path),
            "summary batch direct reentry preflight should preserve the first asset summary");
    require(has_preflight_item(second_asset.id, second_path),
            "summary batch direct reentry preflight should preserve the second asset summary");

    const auto import_place =
        require_value(import_session.place(source_report.assets, import_options),
                      "summary batch direct reentry placement");
    require(import_place.placed.size() == 2,
            "summary batch direct reentry placement should place both imported items");
    require(import_place.skipped.empty(),
            "summary batch direct reentry placement should not skip accepted items");
    const auto has_placed_record =
        [&](const StableId& asset_id, const fs::path& source_path) {
            return std::any_of(import_place.placed.begin(),
                               import_place.placed.end(),
                               [&](const PlacementRecord& record) {
                                   return record.asset_id == asset_id
                                       && record.source_path == source_path.string()
                                       && record.collection_kind
                                              == CollectionKind::VersionSet
                                       && record.collection_key == "v-summary-batch"
                                       && record.source_bin_id == "bin-summary-batch"
                                       && record.version_id == "v-summary-batch"
                                       && record.version_order == 21
                                       && record.review_round_id
                                              == "review-summary-batch"
                                       && record.adopted;
                               });
        };
    require(has_placed_record(first_asset.id, first_path),
            "summary batch direct reentry placement should preserve the first asset summary");
    require(has_placed_record(second_asset.id, second_path),
            "summary batch direct reentry placement should preserve the second asset summary");
    require(history.count() == 1,
            "summary batch direct reentry placement should record one history annotation");

    const auto imported_report = import_session.version_collection_report(
        "v-summary-batch",
        "bin-summary-batch");
    require(imported_report.collection.asset_count == 2,
            "summary batch direct reentry helper should stay scoped to two assets");
    require(imported_report.collection.clip_count == 4,
            "summary batch direct reentry helper should expose the source and imported clips");
    require(imported_report.collection.sequence_count == 2,
            "summary batch direct reentry helper should expose both sequences");
    require(imported_report.collection.version_count == 1,
            "summary batch direct reentry helper should preserve the version binding");
    require(imported_report.collection.review_round_count == 1,
            "summary batch direct reentry helper should preserve the review-round binding");
}

void assert_multi_collection_query_direct_batch_reentry(const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Multi Query Source"));
    Sequence target_sequence(make_sequence_settings("Multi Query Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;

    const fs::path candidate_path =
        root / "media" / "timeline_ingress_multi_query_candidate.mov";
    write_text(candidate_path, "timeline-ingress-multi-query-candidate");
    AssetInfo candidate_asset =
        make_video_asset(candidate_path, "Multi Query Candidate");
    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-multi-query",
                                               "Multi Query Candidates",
                                               "bin-multi-query");
    auto candidate_add = candidate_builder.add_asset(candidate_asset);
    require(candidate_add.ok(),
            "multi-query candidate builder should accept the candidate asset");
    const auto candidate_place =
        require_value(source_session.place(candidate_builder, source_options),
                      "multi-query candidate source placement");
    require(candidate_place.placed.size() == 1,
            "multi-query candidate source placement should place one item");

    const fs::path day_path =
        root / "media" / "timeline_ingress_multi_query_day.mov";
    write_text(day_path, "timeline-ingress-multi-query-day");
    AssetInfo day_asset = make_video_asset(day_path, "Multi Query Day");
    CollectionPlacementBuilder day_builder;
    day_builder.set_shooting_day_collection("day-03",
                                            "Day 03",
                                            "bin-multi-query");
    auto day_add = day_builder.add_asset(day_asset);
    require(day_add.ok(),
            "multi-query shooting-day builder should accept the day asset");
    const auto day_place =
        require_value(source_session.place(day_builder, source_options),
                      "multi-query shooting-day source placement");
    require(day_place.placed.size() == 1,
            "multi-query shooting-day source placement should place one item");

    const fs::path group_path =
        root / "media" / "timeline_ingress_multi_query_group.mov";
    write_text(group_path, "timeline-ingress-multi-query-group");
    AssetInfo group_asset = make_video_asset(group_path, "Multi Query Group");
    CollectionPlacementBuilder group_builder;
    group_builder.set_bin_group_collection("grp-scene-07",
                                           "Scene 07",
                                           "bin-multi-query");
    auto group_add = group_builder.add_asset(group_asset);
    require(group_add.ok(),
            "multi-query bin-group builder should accept the grouped asset");
    const auto group_place =
        require_value(source_session.place(group_builder, source_options),
                      "multi-query bin-group source placement");
    require(group_place.placed.size() == 1,
            "multi-query bin-group source placement should place one item");

    std::vector<TimelineCollectionReferenceQuery> queries;
    queries.push_back(make_exact_collection_query(CollectionKind::CandidateSet,
                                                  "cand-multi-query",
                                                  "bin-multi-query"));
    queries.push_back(make_exact_collection_query(CollectionKind::ShootingDay,
                                                  "day-03",
                                                  "bin-multi-query"));
    queries.push_back(make_exact_collection_query(CollectionKind::BinGroup,
                                                  "grp-scene-07",
                                                  "bin-multi-query"));

    auto import_builder_result = import_session.make_builder(queries);
    require(import_builder_result.ok(),
            "multi-query make_builder should accept the collection queries");
    auto import_builder = std::move(import_builder_result.value());
    require(import_builder.size() == 3,
            "multi-query make_builder should materialize one item per query");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;

    const auto import_request =
        require_value(import_session.build_request(queries, import_options),
                      "multi-query build_request");
    require(import_request.items.size() == 3,
            "multi-query build_request should materialize three items");
    require(import_request.items[0].identity.asset_id == candidate_asset.id,
            "multi-query build_request should preserve the candidate asset identity");
    require(import_request.items[0].grouping.collection.kind
                == CollectionKind::CandidateSet,
            "multi-query build_request should preserve the candidate collection kind");
    require(import_request.items[0].grouping.candidate_set_id == "cand-multi-query",
            "multi-query build_request should preserve the candidate-set id");
    require(import_request.items[0].candidate_only,
            "multi-query build_request should preserve the candidate lane");
    require(import_request.items[1].identity.asset_id == day_asset.id,
            "multi-query build_request should preserve the day asset identity");
    require(import_request.items[1].grouping.collection.kind
                == CollectionKind::ShootingDay,
            "multi-query build_request should preserve the shooting-day collection kind");
    require(import_request.items[1].grouping.collection.collection_key == "day-03",
            "multi-query build_request should preserve the shooting-day key");
    require(import_request.items[2].identity.asset_id == group_asset.id,
            "multi-query build_request should preserve the group asset identity");
    require(import_request.items[2].grouping.collection.kind
                == CollectionKind::BinGroup,
            "multi-query build_request should preserve the bin-group collection kind");
    require(import_request.items[2].grouping.origin_group_id == "grp-scene-07",
            "multi-query build_request should preserve the origin-group id");

    const auto import_plan =
        require_value(import_session.plan(queries, import_options),
                      "multi-query plan");
    require(import_plan.accepted,
            "multi-query plan should accept the merged collection request");
    require(import_plan.accepted_count == 3,
            "multi-query plan should accept all query items");
    require(import_plan.summary.candidate_count == 1,
            "multi-query plan should count one candidate item");
    require(import_plan.summary.adopted_count == 2,
            "multi-query plan should count two adopted items");

    const auto import_preflight =
        require_value(import_session.preflight(queries, import_options),
                      "multi-query preflight");
    require(import_preflight.accepted,
            "multi-query preflight should accept the merged collection request");
    require(import_preflight.items.size() == 3,
            "multi-query preflight should expose three items");
    require(import_preflight.items[0].collection_kind == CollectionKind::CandidateSet,
            "multi-query preflight should preserve the candidate collection kind");
    require(import_preflight.items[1].collection_kind == CollectionKind::ShootingDay,
            "multi-query preflight should preserve the shooting-day collection kind");
    require(import_preflight.items[2].collection_kind == CollectionKind::BinGroup,
            "multi-query preflight should preserve the bin-group collection kind");

    const auto import_place =
        require_value(import_session.place(queries, import_options),
                      "multi-query placement");
    require(import_place.placed.size() == 3,
            "multi-query placement should place all imported items");
    require(import_place.skipped.empty(),
            "multi-query placement should not skip accepted query items");
    require(import_place.placed[0].collection_kind == CollectionKind::CandidateSet,
            "multi-query placement should preserve the candidate collection kind");
    require(import_place.placed[0].candidate,
            "multi-query placement should preserve the candidate lane");
    require(import_place.placed[1].collection_kind == CollectionKind::ShootingDay,
            "multi-query placement should preserve the shooting-day collection kind");
    require(import_place.placed[1].adopted,
            "multi-query placement should keep adopted routing for the day item");
    require(import_place.placed[2].collection_kind == CollectionKind::BinGroup,
            "multi-query placement should preserve the bin-group collection kind");
    require(import_place.placed[2].adopted,
            "multi-query placement should keep adopted routing for the group item");
    require(history.count() == 1,
            "multi-query placement should record one history annotation");

    const auto candidate_report =
        import_session.candidate_collection_report("cand-multi-query",
                                                   "bin-multi-query");
    require(candidate_report.collection.clip_count == 2,
            "multi-query candidate report should expose the source and imported clips");
    require(candidate_report.collection.sequence_count == 2,
            "multi-query candidate report should expose both sequences");

    const auto day_report =
        import_session.shooting_day_collection_report("day-03", "bin-multi-query");
    require(day_report.collection.clip_count == 2,
            "multi-query shooting-day report should expose the source and imported clips");
    require(day_report.collection.sequence_count == 2,
            "multi-query shooting-day report should expose both sequences");

    const auto group_report =
        import_session.bin_group_collection_report("grp-scene-07", "bin-multi-query");
    require(group_report.collection.clip_count == 2,
            "multi-query bin-group report should expose the source and imported clips");
    require(group_report.collection.sequence_count == 2,
            "multi-query bin-group report should expose both sequences");
}

void assert_overlapping_collection_queries_dedupe_import_sites(const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Overlap Query Source"));
    Sequence target_sequence(make_sequence_settings("Overlap Query Target"));
    AssetIngress ingress;
    EditHistory history;
    TimelineCollectionIngressSession source_session(ingress);
    TimelineCollectionIngressSession import_session(ingress, &history);

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;
    source_options.duplicate_assets = DuplicateAssetPolicy::AllowDuplicate;

    const fs::path shared_path =
        root / "media" / "timeline_ingress_overlap_query_shared.mov";
    write_text(shared_path, "timeline-ingress-overlap-query-shared");
    AssetInfo shared_asset =
        make_video_asset(shared_path, "Overlap Query Shared");

    CollectionPlacementBuilder adopted_builder;
    adopted_builder.set_shooting_day_collection("day-overlap",
                                                "Overlap Day",
                                                "bin-overlap");
    adopted_builder.set_origin_group("grp-overlap", "Overlap Group");
    auto adopted_add = adopted_builder.add_asset(shared_asset);
    require(adopted_add.ok(),
            "overlap-query adopted builder should accept the shared asset");
    const auto adopted_place =
        require_value(source_session.place(adopted_builder, source_options),
                      "overlap-query adopted source placement");
    require(adopted_place.placed.size() == 1,
            "overlap-query adopted source placement should place one item");
    require(adopted_place.placed[0].collection_kind == CollectionKind::ShootingDay,
            "overlap-query adopted source placement should preserve the shooting-day kind");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-overlap",
                                               "Overlap Candidates",
                                               "bin-overlap");
    auto candidate_add = candidate_builder.add_asset(shared_asset);
    require(candidate_add.ok(),
            "overlap-query candidate builder should accept the shared asset");
    const auto candidate_place =
        require_value(source_session.place(candidate_builder, source_options),
                      "overlap-query candidate source placement");
    require(candidate_place.placed.size() == 1,
            "overlap-query candidate source placement should place one item");
    require(candidate_place.placed[0].candidate,
            "overlap-query candidate source placement should preserve the candidate lane");

    std::vector<TimelineCollectionReferenceQuery> queries;
    queries.push_back(make_exact_collection_query(CollectionKind::CandidateSet,
                                                  "cand-overlap",
                                                  "bin-overlap"));
    queries.push_back(make_exact_collection_query(CollectionKind::ShootingDay,
                                                  "day-overlap",
                                                  "bin-overlap"));
    queries.push_back(make_dimension_collection_query(CollectionKind::BinGroup,
                                                      "bin-overlap",
                                                      "grp-overlap"));

    auto import_builder_result = import_session.make_builder(queries);
    require(import_builder_result.ok(),
            "overlap-query make_builder should accept the collection queries");
    auto import_builder = std::move(import_builder_result.value());
    require(import_builder.size() == 2,
            "overlap-query make_builder should dedupe the overlapping adopted import");

    TimelineCollectionPlacementBuildOptions import_options;
    import_options.sequence = &target_sequence;
    import_options.mode = PlacementMode::Append;
    import_options.duplicate_assets = DuplicateAssetPolicy::AllowDuplicate;

    const auto import_request =
        require_value(import_session.build_request(queries, import_options),
                      "overlap-query build_request");
    require(import_request.items.size() == 2,
            "overlap-query build_request should materialize one candidate and one adopted item");
    require(import_request.items[0].identity.asset_id == shared_asset.id,
            "overlap-query build_request should preserve the shared asset identity");
    require(import_request.items[1].identity.asset_id == shared_asset.id,
            "overlap-query build_request should preserve the shared asset identity");
    require(import_request.items[0].candidate_only,
            "overlap-query build_request should preserve the candidate import");
    require(import_request.items[0].grouping.collection.kind
                == CollectionKind::CandidateSet,
            "overlap-query build_request should keep the candidate collection kind");
    require(import_request.items[1].adopted,
            "overlap-query build_request should preserve the adopted import");
    require(import_request.items[1].grouping.collection.kind
                == CollectionKind::ShootingDay,
            "overlap-query build_request should keep the original adopted collection kind");

    const auto import_plan =
        require_value(import_session.plan(queries, import_options),
                      "overlap-query plan");
    require(import_plan.accepted,
            "overlap-query plan should accept the deduped imports");
    require(import_plan.accepted_count == 2,
            "overlap-query plan should expose two deduped items");
    require(import_plan.summary.candidate_count == 1,
            "overlap-query plan should count one candidate item");
    require(import_plan.summary.adopted_count == 1,
            "overlap-query plan should count one adopted item");

    const auto import_preflight =
        require_value(import_session.preflight(queries, import_options),
                      "overlap-query preflight");
    require(import_preflight.accepted,
            "overlap-query preflight should accept the deduped imports");
    require(import_preflight.items.size() == 2,
            "overlap-query preflight should expose the deduped items");
    require(import_preflight.items[0].collection_kind == CollectionKind::CandidateSet,
            "overlap-query preflight should keep the candidate collection kind");
    require(import_preflight.items[1].collection_kind == CollectionKind::ShootingDay,
            "overlap-query preflight should keep the adopted collection kind");

    const auto import_place =
        require_value(import_session.place(queries, import_options),
                      "overlap-query placement");
    require(import_place.placed.size() == 2,
            "overlap-query placement should place only the deduped items");
    require(import_place.skipped.empty(),
            "overlap-query placement should not skip after deduping");
    require(import_place.placed[0].candidate,
            "overlap-query placement should preserve the candidate import");
    require(import_place.placed[1].adopted,
            "overlap-query placement should preserve the adopted import");
    require(history.count() == 1,
            "overlap-query placement should record one history annotation");

    const auto candidate_report =
        import_session.candidate_collection_report("cand-overlap", "bin-overlap");
    require(candidate_report.collection.clip_count == 2,
            "overlap-query candidate report should expose the source and imported candidate clips");
    require(candidate_report.collection.sequence_count == 2,
            "overlap-query candidate report should expose both sequences");

    const auto day_report =
        import_session.shooting_day_collection_report("day-overlap", "bin-overlap");
    require(day_report.collection.clip_count == 2,
            "overlap-query shooting-day report should avoid duplicate adopted imports");
    require(day_report.collection.sequence_count == 2,
            "overlap-query shooting-day report should expose both sequences");

    const auto group_report =
        import_session.bin_group_report("grp-overlap", "bin-overlap");
    require(group_report.collection.clip_count == 2,
            "overlap-query bin-group report should reuse the adopted import instead of duplicating it");
    require(group_report.collection.sequence_count == 2,
            "overlap-query bin-group report should expose both sequences");
}

void assert_prime_sequence_registry_populates_bin_usage_reports(const fs::path& root) {
    SequenceManager manager;
    Sequence* source_sequence = manager.create_sequence(
        make_sequence_settings("Prime Registry Source"));
    require(source_sequence != nullptr,
            "prime sequence registry should create the source sequence");

    AssetIngress source_ingress;
    TimelineCollectionIngressSession source_session(source_ingress);

    const fs::path source_path = root / "media" / "timeline_ingress_prime_registry.mov";
    write_text(source_path, "timeline-ingress-prime-registry");

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-prime-registry", "Prime Registry Bin");
    builder.set_version("v-prime-registry", 7);
    builder.set_review_round("review-prime-registry");
    auto add_result =
        builder.add_asset(make_video_asset(source_path, "Prime Registry Hero"));
    require(add_result.ok(),
            "prime sequence registry source builder should accept the asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = source_sequence;
    source_options.mode = PlacementMode::Append;
    source_options.sequence_version_id = "cut-prime-registry";

    const auto source_place =
        require_value(source_session.place(builder, source_options),
                      "prime sequence registry source placement");
    require(source_place.placed.size() == 1,
            "prime sequence registry source placement should place one item");

    AssetIngress query_ingress;
    TimelineCollectionIngressSession query_session(query_ingress);

    const auto empty_usage = query_session.bin_usage_report("bin-prime-registry");
    require(empty_usage.bin.asset_count == 0,
            "prime sequence registry should start with an empty bin usage report");
    require(empty_usage.bin.clip_count == 0,
            "prime sequence registry should start with zero clips");
    require(empty_usage.assets.empty(),
            "prime sequence registry should start with no asset summaries");
    require(query_session.journal().empty(),
            "prime sequence registry should not synthesize journal entries");

    const auto primed_count =
        require_value(query_session.prime_sequence_registry(manager),
                      "prime sequence registry registration");
    require(primed_count == 1,
            "prime sequence registry should register the manager-owned source sequence");

    const auto duplicate_prime_count =
        require_value(query_session.prime_sequence_registry(manager),
                      "prime sequence registry duplicate registration");
    require(duplicate_prime_count == 0,
            "prime sequence registry should skip sequences that are already registered");

    const auto usage = query_session.bin_usage_report("bin-prime-registry");
    require(usage.bin.asset_count == 1,
            "prime sequence registry should expose one asset in the bin usage report");
    require(usage.bin.clip_count == 1,
            "prime sequence registry should expose one clip in the bin usage report");
    require(usage.bin.sequence_count == 1,
            "prime sequence registry should expose one sequence in the bin usage report");
    require(usage.bin.version_count == 1,
            "prime sequence registry should preserve the formal version binding");
    require(usage.bin.review_round_count == 1,
            "prime sequence registry should preserve the formal review-round binding");
    require(usage.assets.size() == 1,
            "prime sequence registry should expose one asset summary");

    const auto& asset = usage.assets[0];
    require(asset.clip_count == 1,
            "prime sequence registry asset summary should expose one clip");
    require(asset.sequence_count == 1,
            "prime sequence registry asset summary should expose one sequence");
    require(asset.version_count == 1,
            "prime sequence registry asset summary should expose one version binding");
    require(asset.review_round_count == 1,
            "prime sequence registry asset summary should expose one review-round binding");
    require(asset.sites.size() == 1,
            "prime sequence registry asset summary should expose one site");
    require(asset.sites[0].sequence_name == "Prime Registry Source",
            "prime sequence registry asset site should preserve the source sequence name");
    require(asset.sites[0].sequence_version_id == "cut-prime-registry",
            "prime sequence registry asset site should preserve the sequence version id");
    require(asset.sites[0].version_id == "v-prime-registry",
            "prime sequence registry asset site should preserve the formal version id");
    require(asset.sites[0].review_round_id == "review-prime-registry",
            "prime sequence registry asset site should preserve the formal review-round id");
    require(query_session.journal().empty(),
            "prime sequence registry should keep the query ingress journal empty");

    const u64 source_sequence_uid = source_sequence->uid();
    require(manager.remove_sequence(source_sequence_uid),
            "prime sequence registry should allow removing the unreferenced source sequence");

    const auto sync_count =
        require_value(query_session.sync_sequence_registry(manager),
                      "prime sequence registry sync after removal");
    require(sync_count == 1,
            "prime sequence registry sync should remove the stale registration");
    require(!query_session.is_sequence_registered(source_sequence_uid),
            "prime sequence registry sync should drop the removed sequence");

    const auto empty_usage_after_sync =
        query_session.bin_usage_report("bin-prime-registry");
    require(empty_usage_after_sync.bin.asset_count == 0,
            "prime sequence registry sync should clear removed bin usage assets");
    require(empty_usage_after_sync.bin.clip_count == 0,
            "prime sequence registry sync should clear removed bin usage clips");
    require(empty_usage_after_sync.assets.empty(),
            "prime sequence registry sync should clear removed asset summaries");
}

void assert_editing_surface_sequence_registry_bindings_drive_query_reports(
    const fs::path& root) {
    Sequence source_sequence(make_sequence_settings("Registry Binding Source"));

    AssetIngress source_ingress;
    TimelineCollectionIngressSession source_session(source_ingress);

    const fs::path source_path =
        root / "media" / "timeline_ingress_registry_binding.mov";
    write_text(source_path, "timeline-ingress-registry-binding");

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-registry-binding", "Registry Binding Bin");
    auto add_result =
        builder.add_asset(make_video_asset(source_path, "Registry Binding Hero"));
    require(add_result.ok(),
            "sequence registry binding source builder should accept the asset");

    TimelineCollectionPlacementBuildOptions source_options;
    source_options.sequence = &source_sequence;
    source_options.mode = PlacementMode::Append;
    source_options.sequence_version_id = "cut-registry-binding";
    source_options.review_round_id = "review-registry-binding";

    const auto source_place =
        require_value(source_session.place(builder, source_options),
                      "sequence registry binding source placement");
    require(source_place.placed.size() == 1,
            "sequence registry binding source placement should place one item");

    set_clip_registry_bindings(source_sequence,
                               source_place.placed[0].clip_id,
                               {},
                               {});

    AssetIngress query_ingress;
    TimelineCollectionIngressSession query_session(query_ingress);
    require(!query_session.is_sequence_registered(source_sequence.uid()),
            "sequence registry binding query session should start detached");

    const auto empty_version_report =
        query_session.version_report("cut-registry-binding", "bin-registry-binding");
    require(empty_version_report.collection.clip_count == 0,
            "sequence registry binding version report should stay empty before registration");
    const auto empty_review_report =
        query_session.review_round_report("review-registry-binding",
                                          "bin-registry-binding");
    require(empty_review_report.collection.clip_count == 0,
            "sequence registry binding review report should stay empty before registration");

    const auto register_result =
        query_session.register_sequence(source_sequence,
                                        "cut-registry-binding",
                                        "review-registry-binding");
    require(register_result.ok(),
            "sequence registry binding query session should register the source sequence");
    require(query_session.is_sequence_registered(source_sequence.uid()),
            "sequence registry binding query session should track the registered sequence");

    const auto version_report =
        query_session.version_report("cut-registry-binding", "bin-registry-binding");
    require(version_report.collection.kind == CollectionKind::VersionSet,
            "sequence registry binding version report should preserve the version kind");
    require(version_report.collection.asset_count == 1,
            "sequence registry binding version report should expose one asset");
    require(version_report.collection.clip_count == 1,
            "sequence registry binding version report should expose one clip");
    require(version_report.collection.sequence_count == 1,
            "sequence registry binding version report should expose one sequence");
    require(version_report.collection.version_count == 1,
            "sequence registry binding version report should expose one version binding");
    require(version_report.collection.review_round_count == 1,
            "sequence registry binding version report should preserve the review binding");
    require(version_report.collection.sites.size() == 1,
            "sequence registry binding version report should expose one collection site");
    require(version_report.collection.sites[0].sequence_version_id == "cut-registry-binding",
            "sequence registry binding version site should use the registered sequence version");
    require(version_report.collection.sites[0].review_round_id == "review-registry-binding",
            "sequence registry binding version site should use the registered review binding");

    const auto review_report =
        query_session.review_round_report("review-registry-binding",
                                          "bin-registry-binding");
    require(review_report.collection.kind == CollectionKind::ReviewRound,
            "sequence registry binding review report should preserve the review kind");
    require(review_report.collection.asset_count == 1,
            "sequence registry binding review report should expose one asset");
    require(review_report.collection.clip_count == 1,
            "sequence registry binding review report should expose one clip");
    require(review_report.collection.version_count == 1,
            "sequence registry binding review report should preserve the version binding");
    require(review_report.collection.review_round_count == 1,
            "sequence registry binding review report should expose one review binding");
    require(review_report.collection.sites.size() == 1,
            "sequence registry binding review report should expose one collection site");
    require(review_report.collection.sites[0].sequence_version_id == "cut-registry-binding",
            "sequence registry binding review site should use the registered sequence version");
    require(review_report.collection.sites[0].review_round_id == "review-registry-binding",
            "sequence registry binding review site should use the registered review binding");

    const auto usage = query_session.bin_usage_report("bin-registry-binding");
    require(usage.bin.asset_count == 1,
            "sequence registry binding bin usage should expose one asset");
    require(usage.bin.clip_count == 1,
            "sequence registry binding bin usage should expose one clip");
    require(usage.bin.sequence_count == 1,
            "sequence registry binding bin usage should expose one sequence");
    require(usage.bin.version_count == 1,
            "sequence registry binding bin usage should expose one version binding");
    require(usage.bin.review_round_count == 1,
            "sequence registry binding bin usage should expose one review binding");
    require(usage.assets.size() == 1,
            "sequence registry binding bin usage should expose one asset summary");
    require(usage.assets[0].sequence_count == 1,
            "sequence registry binding asset summary should expose one sequence");
    require(usage.assets[0].version_count == 1,
            "sequence registry binding asset summary should expose one version binding");
    require(usage.assets[0].review_round_count == 1,
            "sequence registry binding asset summary should expose one review binding");
    require(usage.assets[0].sites.size() == 1,
            "sequence registry binding asset summary should expose one site");
    require(usage.assets[0].sites[0].sequence_version_id == "cut-registry-binding",
            "sequence registry binding asset site should use the registered sequence version");
    require(usage.assets[0].sites[0].review_round_id == "review-registry-binding",
            "sequence registry binding asset site should use the registered review binding");

    query_session.unregister_sequence(source_sequence.uid());
    require(!query_session.is_sequence_registered(source_sequence.uid()),
            "sequence registry binding unregister should remove the sequence");
    const auto empty_usage_after_unregister =
        query_session.bin_usage_report("bin-registry-binding");
    require(empty_usage_after_unregister.bin.asset_count == 0,
            "sequence registry binding unregister should clear the bin usage report");
    require(empty_usage_after_unregister.assets.empty(),
            "sequence registry binding unregister should clear asset summaries");

    const auto reregister_result =
        query_session.register_sequence(source_sequence,
                                        "cut-registry-binding",
                                        "review-registry-binding");
    require(reregister_result.ok(),
            "sequence registry binding query session should re-register the source sequence");
    query_session.clear_sequence_registry();
    require(!query_session.is_sequence_registered(source_sequence.uid()),
            "sequence registry binding clear should empty the registry");
    const auto empty_usage_after_clear =
        query_session.bin_usage_report("bin-registry-binding");
    require(empty_usage_after_clear.bin.asset_count == 0,
            "sequence registry binding clear should reset the bin usage report");
    require(empty_usage_after_clear.assets.empty(),
            "sequence registry binding clear should reset asset summaries");
}

void assert_sequence_registry_prime_and_sync_ignore_render_cycles() {
    SequenceManager manager;
    Sequence* cycle_a = manager.create_sequence(make_sequence_settings("Cycle Registry A"));
    Sequence* cycle_b = manager.create_sequence(make_sequence_settings("Cycle Registry B"));
    Sequence* standalone =
        manager.create_sequence(make_sequence_settings("Cycle Registry Standalone"));

    require(cycle_a && cycle_b && standalone,
            "cycle registry coverage should create managed sequences");

    add_nested_reference(*cycle_a, *cycle_b);
    add_nested_reference(*cycle_b, *cycle_a);
    require(!manager.render_order().ok(),
            "cycle registry coverage should prove render order is blocked by the cycle");

    AssetIngress query_ingress;
    TimelineCollectionIngressSession query_session(query_ingress);

    const auto primed_count =
        require_value(query_session.prime_sequence_registry(manager),
                      "cycle registry prime");
    require(primed_count == 3,
            "cycle registry prime should register every live sequence without render order");
    require(query_session.is_sequence_registered(cycle_a->uid())
                && query_session.is_sequence_registered(cycle_b->uid())
                && query_session.is_sequence_registered(standalone->uid()),
            "cycle registry prime should register cycle and standalone sequences alike");

    const u64 standalone_uid = standalone->uid();
    require(manager.remove_sequence(standalone_uid),
            "cycle registry sync should still allow removing the unrelated standalone sequence");

    const auto synced_count =
        require_value(query_session.sync_sequence_registry(manager),
                      "cycle registry sync after standalone removal");
    require(synced_count == 1,
            "cycle registry sync should drop stale registrations even when render order fails");
    require(!query_session.is_sequence_registered(standalone_uid),
            "cycle registry sync should unregister the removed standalone sequence");
    require(query_session.is_sequence_registered(cycle_a->uid())
                && query_session.is_sequence_registered(cycle_b->uid()),
            "cycle registry sync should preserve live cycle registrations");
}

void assert_collection_report_counts_survive_without_journal(const fs::path& root) {
    const fs::path primary_path = root / "media" / "editing_report_counts.mov";
    const fs::path proxy_path = root / "media" / "editing_report_counts_proxy.mov";
    write_text(primary_path, "editing-report-counts");
    write_text(proxy_path, "editing-report-counts-proxy");

    Sequence sequence(make_sequence_settings("Editing Report Counts"));
    AssetIngress ingress;
    TimelineCollectionIngressSession session(ingress);

    AssetInfo primary_asset = make_video_asset(primary_path, "Editing Counted Hero");
    CollectionPlacementBuilder primary_builder;
    primary_builder.set_bin_collection("bin-editing-counts", "Editing Count Bin");
    auto primary_add = primary_builder.add_asset(primary_asset);
    require(primary_add.ok(),
            "editing report-count primary builder should accept the asset");

    TimelineCollectionPlacementBuildOptions primary_options;
    primary_options.sequence = &sequence;
    primary_options.mode = PlacementMode::Append;
    const auto primary_place =
        require_value(session.place(primary_builder, primary_options),
                      "editing report-count primary placement");
    require(primary_place.placed.size() == 1,
            "editing report-count primary placement should place one item");

    AssetInfo proxy_asset = make_video_asset(root / "missing" / "editing_proxy_missing.mov",
                                             "Editing Proxy Hero");
    proxy_asset.proxy_path = proxy_path.string();
    CollectionPlacementBuilder proxy_builder;
    proxy_builder.set_bin_collection("bin-editing-counts", "Editing Count Bin");
    auto proxy_add = proxy_builder.add_asset(proxy_asset);
    require(proxy_add.ok(),
            "editing report-count proxy builder should accept the asset");

    TimelineCollectionPlacementBuildOptions proxy_options;
    proxy_options.sequence = &sequence;
    proxy_options.mode = PlacementMode::Append;
    proxy_options.broken_links = LinkFailurePolicy::UseProxy;
    const auto proxy_place =
        require_value(session.place(proxy_builder, proxy_options),
                      "editing report-count proxy placement");
    require(proxy_place.placed.size() == 1,
            "editing report-count proxy placement should place one item");
    require(proxy_place.placed[0].used_proxy,
            "editing report-count proxy placement should use the proxy branch");

    AssetInfo offline_asset =
        make_video_asset(root / "missing" / "editing_offline_missing.mov",
                         "Editing Offline Hero");
    CollectionPlacementBuilder offline_builder;
    offline_builder.set_bin_collection("bin-editing-counts", "Editing Count Bin");
    auto offline_add = offline_builder.add_asset(offline_asset);
    require(offline_add.ok(),
            "editing report-count offline builder should accept the asset");

    TimelineCollectionPlacementBuildOptions offline_options;
    offline_options.sequence = &sequence;
    offline_options.mode = PlacementMode::Append;
    offline_options.broken_links = LinkFailurePolicy::CreateOfflinePlaceholder;
    const auto offline_place =
        require_value(session.place(offline_builder, offline_options),
                      "editing report-count offline placement");
    require(offline_place.placed.size() == 1,
            "editing report-count offline placement should place one placeholder item");
    require(offline_place.placed[0].offline_placeholder,
            "editing report-count offline placement should create a placeholder");

    CollectionPlacementBuilder duplicate_builder;
    duplicate_builder.set_bin_collection("bin-editing-counts", "Editing Count Bin");
    auto duplicate_add = duplicate_builder.add_asset(primary_asset);
    require(duplicate_add.ok(),
            "editing report-count duplicate builder should accept the asset");

    TimelineCollectionPlacementBuildOptions duplicate_options;
    duplicate_options.sequence = &sequence;
    duplicate_options.mode = PlacementMode::Append;
    const auto duplicate_place =
        require_value(session.place(duplicate_builder, duplicate_options),
                      "editing report-count duplicate placement");
    require(duplicate_place.placed.empty() && duplicate_place.skipped.size() == 1,
            "editing report-count duplicate placement should skip one item");
    require(duplicate_place.skipped[0].code == ValidationCode::DuplicateAsset,
            "editing report-count duplicate placement should record a duplicate-asset skip");

    const auto report_without_journal =
        session.bin_report("bin-editing-counts", false);
    require(report_without_journal.journal.empty(),
            "editing report-count report without journal should omit raw log entries");
    require(report_without_journal.proxy_count == 1,
            "editing report-count report without journal should preserve proxy count");
    require(report_without_journal.offline_placeholder_count == 1,
            "editing report-count report without journal should preserve placeholder count");
    require(report_without_journal.skipped_count == 1,
            "editing report-count report without journal should preserve skipped count");
    require(report_without_journal.collection.proxy_count == 1,
            "editing report-count collection summary should preserve proxy count");
    require(report_without_journal.collection.offline_placeholder_count == 1,
            "editing report-count collection summary should preserve placeholder count");
    require(report_without_journal.assets.size() == 3,
            "editing report-count report should expose primary, proxy, and placeholder assets");
    i32 asset_proxy_count = 0;
    i32 asset_placeholder_count = 0;
    for (const auto& summary : report_without_journal.assets) {
        asset_proxy_count += summary.proxy_count;
        asset_placeholder_count += summary.offline_placeholder_count;
    }
    require(asset_proxy_count == 1,
            "editing report-count asset summaries should preserve proxy count");
    require(asset_placeholder_count == 1,
            "editing report-count asset summaries should preserve placeholder count");

    const auto usage = session.bin_usage_report("bin-editing-counts");
    require(usage.bin.proxy_count == 1,
            "editing report-count bin usage should preserve proxy count");
    require(usage.bin.offline_placeholder_count == 1,
            "editing report-count bin usage should preserve placeholder count");
    require(usage.collections.size() == 1,
            "editing report-count bin usage should expose one collection breakdown");
    require(usage.collections[0].proxy_count == 1,
            "editing report-count collection breakdown should preserve proxy count");
    require(usage.collections[0].offline_placeholder_count == 1,
            "editing report-count collection breakdown should preserve placeholder count");

    const auto report_with_journal =
        session.bin_report("bin-editing-counts", true);
    require(report_with_journal.journal.size() == 4,
            "editing report-count report with journal should expose every placement log");
    require(report_with_journal.proxy_count == report_without_journal.proxy_count,
            "editing report-count report with journal should match proxy count");
    require(report_with_journal.offline_placeholder_count
                == report_without_journal.offline_placeholder_count,
            "editing report-count report with journal should match placeholder count");
    require(report_with_journal.skipped_count == report_without_journal.skipped_count,
            "editing report-count report with journal should match skipped count");
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "hola_timeline_ingress_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    try {
        assert_timeline_ingress_session_flow(root);
        assert_collection_ingress_mixed_reference_reports(root);
        assert_editing_surface_exposes_collection_reentry_controls(root);
        assert_editing_surface_summary_import_seeds_collection_defaults_for_followup_assets(
            root);
        assert_collection_ingress_log_accessors(root);
        assert_exact_collection_log_filters_ambiguous_keys_and_normalizes_bin_alias_inputs(
            root);
        assert_collection_ingress_session_flow(root);
        assert_formal_collection_reentry_keeps_required_binding_when_batch_binding_is_dropped(
            root);
        assert_empty_collection_report_seeds_builder_collection_defaults(root);
        assert_editing_surface_make_builder_accepts_empty_formal_collection_inputs(
            root);
        assert_editing_surface_set_grouping_defaults_materializes_collection_bindings();
        assert_editing_surface_set_grouping_defaults_replaces_stale_lane_and_reflux_defaults(
            root);
        assert_editing_surface_seeded_formal_collection_defaults_can_be_retargeted(
            root);
        assert_collection_report_reentry_preserves_editability_constraints(root);
        assert_collection_report_reentry_preserves_shared_duration_defaults(root);
        assert_editing_surface_reflux_nested_sequence_round_trip_preserves_structured_state();
        assert_nested_sequence_collection_report_reentry(root);
        assert_nested_sequence_collection_report_reentry_rejects_missing_sequence_reference(
            root);
        assert_collection_dimension_collection_reports(root);
        assert_exact_collection_report_matches_formal_helper_aliases(root);
        assert_exact_collection_report_filters_ambiguous_collection_keys(root);
        assert_collection_asset_report_requires_all_query_fields(root);
        assert_exact_collection_asset_report_requires_all_query_fields(root);
        assert_collection_asset_report_accepts_identity_key_alias_for_explicit_asset_key(
            root);
        assert_exact_collection_report_normalizes_bin_alias_inputs(root);
        assert_exact_collection_asset_report_normalizes_bin_alias_inputs(root);
        assert_collection_query_direct_place_from_exact_bin(root);
        assert_tag_queries_direct_place_support_exact_sets_and_multi_tag_filters(root);
        assert_collection_report_direct_place_from_bin_group(root);
        assert_exact_collection_direct_place_supports_dimension_and_version_kinds(root);
        assert_collection_asset_summary_direct_reentry(root);
        assert_collection_asset_summary_batch_direct_reentry(root);
        assert_multi_collection_query_direct_batch_reentry(root);
        assert_overlapping_collection_queries_dedupe_import_sites(root);
        assert_prime_sequence_registry_populates_bin_usage_reports(root);
        assert_editing_surface_sequence_registry_bindings_drive_query_reports(root);
        assert_collection_report_counts_survive_without_journal(root);
        assert_sequence_registry_prime_and_sync_ignore_render_cycles();
        fs::remove_all(root, ec);
        std::cout << "timeline_ingress_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    }
}
