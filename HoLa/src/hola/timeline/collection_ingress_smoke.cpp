#include "hola/timeline/collection_ingress.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using namespace hola;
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

void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open file: " + path.string());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    require(out.good(), "failed to write file: " + path.string());
}

void require_matching_collection_asset_report(
    const CollectionAssetReferenceSummary& actual,
    const CollectionAssetReferenceSummary& expected,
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
        require(actual_site.candidate == expected_site.candidate,
                site_context + " candidate flag mismatch");
        require(actual_site.adopted == expected_site.adopted,
                site_context + " adopted flag mismatch");
    }
}

void require_matching_collection_report(const CollectionPlacementReport& actual,
                                        const CollectionPlacementReport& expected,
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
        require(actual_site.candidate == expected_site.candidate,
                site_context + " candidate flag mismatch");
        require(actual_site.adopted == expected_site.adopted,
                site_context + " adopted flag mismatch");
    }
}

void require_matching_log_entries(const std::vector<PlacementLogEntry>& actual,
                                  const std::vector<PlacementLogEntry>& expected,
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
        require(actual_entry.action == expected_entry.action,
                entry_context + " action mismatch");
    }
}

const CollectionReferenceSummary* find_collection_summary(
    const std::vector<CollectionReferenceSummary>& summaries,
    CollectionKind kind,
    std::string_view collection_key,
    std::string_view source_bin_id = {}) {
    for (const auto& summary : summaries) {
        if (summary.kind != kind || summary.collection_key != collection_key) {
            continue;
        }
        if (!source_bin_id.empty() && summary.source_bin_id != source_bin_id) {
            continue;
        }
        return &summary;
    }
    return nullptr;
}

bool has_issue_code(const ValidationResult& validation, ValidationCode code) {
    for (const auto& issue : validation.issues) {
        if (issue.code == code) {
            return true;
        }
    }
    return false;
}

SequenceSettings make_sequence_settings(std::string name) {
    SequenceSettings settings;
    settings.name = std::move(name);
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    return settings;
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

AssetInfo make_video_asset(std::string name, std::string source_path) {
    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = std::move(name);
    asset.source_path = std::move(source_path);
    asset.media_type = "video";
    asset.width = 3840;
    asset.height = 2160;
    asset.frame_rate = 23.976;
    asset.duration_seconds = 12.5;
    return asset;
}

CollectionRef make_collection(CollectionKind kind,
                              std::string key,
                              std::string label,
                              std::string source_bin_id) {
    if (kind == CollectionKind::Bin) {
        if (key.empty()) {
            key = source_bin_id;
        }
        if (source_bin_id.empty()) {
            source_bin_id = key;
        }
    }

    CollectionRef collection;
    collection.collection_id = StableId::generate();
    collection.kind = kind;
    collection.collection_key = std::move(key);
    collection.label = std::move(label);
    collection.source_bin_id = std::move(source_bin_id);
    return collection;
}

PlacementItem make_video_item(StableId asset_id,
                              std::string asset_key,
                              std::string display_name,
                              std::string source_path,
                              std::string proxy_path,
                              CollectionRef collection,
                              std::string origin_group_id,
                              std::string origin_group_label,
                              std::string shooting_day_id,
                              std::string camera_angle_id,
                              std::string character_id,
                              std::string version_id,
                              i32 version_order,
                              std::string review_round_id,
                              std::vector<std::string> tags,
                              bool candidate_only,
                              bool adopted) {
    PlacementItem item;
    item.identity.asset_id = asset_id;
    item.identity.asset_key = std::move(asset_key);
    item.identity.display_name = std::move(display_name);
    item.identity.source_path = std::move(source_path);
    item.identity.proxy_path = std::move(proxy_path);
    item.grouping.collection = std::move(collection);
    item.grouping.origin_group_id = std::move(origin_group_id);
    item.grouping.origin_group_label = std::move(origin_group_label);
    if (item.grouping.collection.kind == CollectionKind::CandidateSet) {
        item.grouping.candidate_set_id = item.grouping.collection.collection_key;
        item.grouping.candidate_set_label = item.grouping.collection.label;
    }
    item.grouping.shooting_day_id = std::move(shooting_day_id);
    item.grouping.camera_angle_id = std::move(camera_angle_id);
    item.grouping.character_id = std::move(character_id);
    item.grouping.version_id = std::move(version_id);
    item.grouping.version_order = version_order;
    item.grouping.review_round_id = std::move(review_round_id);
    item.grouping.tags = std::move(tags);
    item.spec.editable = true;
    item.spec.locked = false;
    item.spec.allow_timeline_edit = true;
    item.spec.spec_name = "video";
    item.spec.spec_revision = "r1";
    item.spec.width = 3840;
    item.spec.height = 2160;
    item.spec.frame_rate = Rational(24, 1);
    item.source_in = Rational(0);
    item.source_out = Rational(5, 1);
    item.preferred_duration = Rational(0);
    item.content_kind = PlacementContentKind::VideoClip;
    item.candidate_only = candidate_only;
    item.adopted = adopted;
    return item;
}

BatchPlacementRequest build_request(CollectionPlacementBuilder& builder,
                                    Sequence& sequence) {
    CollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;
    options.keep_lane_separation = true;
    auto request = builder.build(options);
    if (!request.ok()) {
        fail("builder.build failed: " + request.error().to_string());
    }
    return request.value();
}

void require_single_item(const BatchPlacementRequest& request,
                         CollectionKind kind) {
    require(request.items.size() == 1, "expected exactly one placement item");
    require(request.items[0].grouping.collection.kind == kind,
            "unexpected collection kind");
}

void assert_missing_collection_is_rejected() {
    CollectionPlacementBuilder builder;
    PlacementItem item;
    item.identity.asset_key = "asset-no-collection";
    auto result = builder.append_item(std::move(item));
    require(!result.ok(), "missing collection identity should be rejected");
}

void assert_bin_collection_defaults(Sequence& sequence) {
    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-main", "Main Bin");
    auto add = builder.add_asset(make_video_asset("Hero", "F:/media/hero.mov"));
    if (!add.ok()) {
        fail("set_bin_collection add failed: " + add.error().to_string());
    }

    BatchPlacementRequest request = build_request(builder, sequence);
    require_single_item(request, CollectionKind::Bin);
    const auto& item = request.items[0];
    require(item.grouping.collection.source_bin_id == "bin-main",
            "bin collection should preserve source bin");
    require(item.grouping.collection.collection_key == "bin-main",
            "bin collection should normalize collection key");
}

void assert_group_and_candidate_defaults(Sequence& sequence) {
    CollectionPlacementBuilder group_builder;
    group_builder.set_bin_group_collection("grp-main", "Main Group", "bin-main");
    auto group_add = group_builder.add_asset(make_video_asset("Hero", "F:/media/group.mov"));
    if (!group_add.ok()) {
        fail("set_bin_group_collection add failed: " + group_add.error().to_string());
    }
    BatchPlacementRequest group_request = build_request(group_builder, sequence);
    require_single_item(group_request, CollectionKind::BinGroup);
    require(group_request.items[0].grouping.origin_group_id == "grp-main",
            "bin-group collection should bind origin group id");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-hero", "Hero Candidates", "bin-main");
    require(candidate_builder.grouping_defaults().candidate_set_id == "cand-hero",
            "candidate collection should materialize the candidate-set id");
    require(candidate_builder.grouping_defaults().candidate_set_label
                == "Hero Candidates",
            "candidate collection should materialize the candidate-set label");
    auto candidate_add =
        candidate_builder.add_asset(make_video_asset("Hero", "F:/media/candidate.mov"));
    if (!candidate_add.ok()) {
        fail("set_candidate_collection add failed: " + candidate_add.error().to_string());
    }
    BatchPlacementRequest candidate_request = build_request(candidate_builder, sequence);
    require_single_item(candidate_request, CollectionKind::CandidateSet);
    require(candidate_request.items[0].candidate_only,
            "candidate collection should force candidate lane");
    require(!candidate_request.items[0].adopted,
            "candidate collection should not mark items adopted");
    require(candidate_request.target.preferred_lane == TimelineLane::Candidate,
            "candidate builder should target candidate lane");
}

void assert_version_tag_and_reflux_defaults(Sequence& sequence) {
    CollectionPlacementBuilder version_builder;
    version_builder.set_version_collection("v3", 3, "Version 3", "bin-main");
    auto version_add =
        version_builder.add_asset(make_video_asset("Hero", "F:/media/version.mov"));
    if (!version_add.ok()) {
        fail("set_version_collection add failed: " + version_add.error().to_string());
    }
    BatchPlacementRequest version_request = build_request(version_builder, sequence);
    require_single_item(version_request, CollectionKind::VersionSet);
    require(version_request.items[0].grouping.version_id == "v3",
            "version collection should bind version id");
    require(version_request.items[0].grouping.version_order == 3,
            "version collection should bind version order");

    CollectionPlacementBuilder tag_builder;
    tag_builder.set_tag_collection({"hero", "select"}, "Hero Selects", "bin-main");
    auto tag_add = tag_builder.add_asset(make_video_asset("Hero", "F:/media/tag.mov"));
    if (!tag_add.ok()) {
        fail("set_tag_collection add failed: " + tag_add.error().to_string());
    }
    BatchPlacementRequest tag_request = build_request(tag_builder, sequence);
    require_single_item(tag_request, CollectionKind::TagSet);
    require(tag_request.items[0].grouping.tags.size() == 2,
            "tag collection should preserve tags");
    require(tag_request.items[0].grouping.collection.collection_key == "hero,select",
            "tag collection should normalize collection key");

    CollectionPlacementBuilder reflux_builder;
    reflux_builder.set_reflux_collection("reflux-pass", "Reflux", "bin-main");
    EditabilitySpec spec;
    spec.spec_name = "reflux-spec";
    spec.spec_revision = "r1";
    spec.width = 1920;
    spec.height = 1080;
    spec.frame_rate = Rational(24, 1);
    reflux_builder.set_spec_defaults(spec);
    auto reflux_add =
        reflux_builder.add_asset(make_video_asset("Hero", "F:/media/reflux.mov"));
    if (!reflux_add.ok()) {
        fail("set_reflux_collection add failed: " + reflux_add.error().to_string());
    }
    BatchPlacementRequest reflux_request = build_request(reflux_builder, sequence);
    require_single_item(reflux_request, CollectionKind::Reflux);
    require(reflux_request.items[0].is_reflux,
            "reflux collection should mark items as reflux");
}

void assert_reusing_builder_resets_collection_defaults(Sequence& sequence) {
    CollectionPlacementBuilder builder;
    builder.set_candidate_collection("cand-hero", "Hero Candidates", "bin-main");
    builder.set_shooting_day("day-01");
    builder.set_tags({"hero", "select"});
    builder.set_reflux(true);

    builder.set_bin_collection("bin-review", "Review Bin");
    auto add = builder.add_asset(make_video_asset("Review", "F:/media/review.mov"));
    if (!add.ok()) {
        fail("reused builder add failed: " + add.error().to_string());
    }

    BatchPlacementRequest request = build_request(builder, sequence);
    require_single_item(request, CollectionKind::Bin);
    const auto& item = request.items[0];
    require(!item.candidate_only,
            "switching away from a candidate collection should clear candidate lane defaults");
    require(!item.is_reflux,
            "switching away from a reflux collection should clear reflux defaults");
    require(item.grouping.shooting_day_id.empty(),
            "switching collection kinds should clear stale shooting-day defaults");
    require(item.grouping.tags.empty(),
            "switching collection kinds should clear stale tag defaults");
    require(item.grouping.collection.source_bin_id == "bin-review",
            "reused builder should adopt the new bin identity");
}

void assert_collection_asset_summary_import_uses_selected_site_media_identity(
    Sequence& sequence) {
    CollectionAssetReferenceSummary summary;
    summary.asset_id = StableId::generate();
    summary.asset_key = "branching-hero";
    summary.display_name = "Branching Hero";
    summary.source_path = "F:/media/adopted_summary_source.mov";
    summary.proxy_path = "F:/media/proxies/adopted_summary_proxy.mov";

    AssetReferenceSite adopted_site;
    adopted_site.collection_kind = CollectionKind::VersionSet;
    adopted_site.collection_key = "v2";
    adopted_site.collection_label = "Version 2";
    adopted_site.source_bin_id = "bin-branch";
    adopted_site.version_id = "v2";
    adopted_site.version_order = 2;
    adopted_site.source_path = "F:/media/adopted_site_source.mov";
    adopted_site.proxy_path = "F:/media/proxies/adopted_site_proxy.mov";
    adopted_site.source_in = Rational(1, 1);
    adopted_site.source_out = Rational(4, 1);
    adopted_site.lane = TimelineLane::Adopted;
    adopted_site.adopted = true;
    summary.sites.push_back(adopted_site);

    AssetReferenceSite candidate_site;
    candidate_site.collection_kind = CollectionKind::CandidateSet;
    candidate_site.collection_key = "cand-branch";
    candidate_site.collection_label = "Branch Candidates";
    candidate_site.source_bin_id = "bin-branch";
    candidate_site.version_id = "v1";
    candidate_site.version_order = 1;
    candidate_site.source_path = "F:/media/candidate_site_source.mov";
    candidate_site.proxy_path = "F:/media/proxies/candidate_site_proxy.mov";
    candidate_site.source_in = Rational(3, 2);
    candidate_site.source_out = Rational(9, 2);
    candidate_site.lane = TimelineLane::Candidate;
    candidate_site.candidate = true;
    summary.sites.push_back(candidate_site);

    CollectionPlacementBuilder builder;
    CollectionReferenceImportOptions options;
    options.selection_policy =
        CollectionReferenceSelectionPolicy::PreferCandidateHighestVersion;
    auto add = builder.add_collection_asset_summary(summary, options);
    if (!add.ok()) {
        fail("selected-site identity import failed: "
             + add.error().to_string());
    }

    BatchPlacementRequest request = build_request(builder, sequence);
    require_single_item(request, CollectionKind::CandidateSet);
    const auto& item = request.items[0];
    require(item.identity.source_path == candidate_site.source_path,
            "selected-site import should prefer the chosen site source path");
    require(item.identity.proxy_path == candidate_site.proxy_path,
            "selected-site import should prefer the chosen site proxy path");
    require(item.source_in == candidate_site.source_in,
            "selected-site import should preserve the chosen site source in");
    require(item.source_out == candidate_site.source_out,
            "selected-site import should preserve the chosen site source out");
    require(item.grouping.version_id == "v1",
            "selected-site import should preserve the chosen site version");
    require(item.candidate_only,
            "selected-site import should preserve the chosen site lane");

    CollectionPlacementBuilder highest_version_builder;
    CollectionReferenceImportOptions highest_version_options;
    highest_version_options.selection_policy =
        CollectionReferenceSelectionPolicy::HighestVersion;
    auto highest_version_add =
        highest_version_builder.add_collection_asset_summary(summary,
                                                             highest_version_options);
    if (!highest_version_add.ok()) {
        fail("highest-version identity import failed: "
             + highest_version_add.error().to_string());
    }

    BatchPlacementRequest highest_version_request =
        build_request(highest_version_builder, sequence);
    require_single_item(highest_version_request, CollectionKind::CandidateSet);
    const auto& highest_version_item = highest_version_request.items[0];
    require(highest_version_item.identity.source_path == candidate_site.source_path,
            "highest-version import should pick the highest-version site source path");
    require(highest_version_item.identity.proxy_path == candidate_site.proxy_path,
            "highest-version import should pick the highest-version site proxy path");
    require(highest_version_item.source_in == candidate_site.source_in,
            "highest-version import should preserve the chosen site source in");
    require(highest_version_item.source_out == candidate_site.source_out,
            "highest-version import should preserve the chosen site source out");
    require(highest_version_item.grouping.version_id == "v1",
            "highest-version import should preserve the chosen site version id");
    require(highest_version_item.grouping.version_order == 1,
            "highest-version import should preserve the chosen site version order");
    require(highest_version_item.candidate_only,
            "highest-version import should preserve the chosen candidate lane");

    CollectionPlacementBuilder first_referenced_builder;
    CollectionReferenceImportOptions first_referenced_options;
    first_referenced_options.selection_policy =
        CollectionReferenceSelectionPolicy::FirstReferenced;
    auto first_referenced_add =
        first_referenced_builder.add_collection_asset_summary(summary,
                                                              first_referenced_options);
    if (!first_referenced_add.ok()) {
        fail("first-referenced identity import failed: "
             + first_referenced_add.error().to_string());
    }

    BatchPlacementRequest first_referenced_request =
        build_request(first_referenced_builder, sequence);
    require_single_item(first_referenced_request, CollectionKind::VersionSet);
    const auto& first_referenced_item = first_referenced_request.items[0];
    require(first_referenced_item.identity.source_path == adopted_site.source_path,
            "first-referenced import should keep the first site source path");
    require(first_referenced_item.identity.proxy_path == adopted_site.proxy_path,
            "first-referenced import should keep the first site proxy path");
    require(first_referenced_item.source_in == adopted_site.source_in,
            "first-referenced import should preserve the first site source in");
    require(first_referenced_item.source_out == adopted_site.source_out,
            "first-referenced import should preserve the first site source out");
    require(first_referenced_item.grouping.version_id == "v2",
            "first-referenced import should preserve the first site version id");
    require(first_referenced_item.grouping.version_order == 2,
            "first-referenced import should preserve the first site version order");
    require(first_referenced_item.adopted,
            "first-referenced import should preserve the first site lane");

    CollectionPlacementBuilder strict_adopted_builder;
    CollectionReferenceImportOptions strict_adopted_options;
    strict_adopted_options.selection_policy =
        CollectionReferenceSelectionPolicy::StrictAdoptedHighestVersion;
    auto strict_adopted_add =
        strict_adopted_builder.add_collection_asset_summary(summary,
                                                            strict_adopted_options);
    if (!strict_adopted_add.ok()) {
        fail("strict-adopted identity import failed: "
             + strict_adopted_add.error().to_string());
    }

    BatchPlacementRequest strict_adopted_request =
        build_request(strict_adopted_builder, sequence);
    require_single_item(strict_adopted_request, CollectionKind::VersionSet);
    const auto& strict_adopted_item = strict_adopted_request.items[0];
    require(strict_adopted_item.identity.source_path == adopted_site.source_path,
            "strict-adopted import should not fall through to the candidate site");
    require(strict_adopted_item.adopted,
            "strict-adopted import should preserve the adopted lane");

    CollectionPlacementBuilder strict_candidate_builder;
    CollectionReferenceImportOptions strict_candidate_options;
    strict_candidate_options.selection_policy =
        CollectionReferenceSelectionPolicy::StrictCandidateHighestVersion;
    auto strict_candidate_add =
        strict_candidate_builder.add_collection_asset_summary(summary,
                                                              strict_candidate_options);
    if (!strict_candidate_add.ok()) {
        fail("strict-candidate identity import failed: "
             + strict_candidate_add.error().to_string());
    }

    BatchPlacementRequest strict_candidate_request =
        build_request(strict_candidate_builder, sequence);
    require_single_item(strict_candidate_request, CollectionKind::CandidateSet);
    const auto& strict_candidate_item = strict_candidate_request.items[0];
    require(strict_candidate_item.identity.source_path == candidate_site.source_path,
            "strict-candidate import should choose the candidate site");
    require(strict_candidate_item.candidate_only,
            "strict-candidate import should preserve the candidate lane");

    CollectionAssetReferenceSummary candidate_only_summary;
    candidate_only_summary.asset_id = StableId::generate();
    candidate_only_summary.asset_key = "candidate-only-branch";
    candidate_only_summary.display_name = "Candidate Only Branch";
    candidate_only_summary.sites.push_back(candidate_site);

    CollectionPlacementBuilder no_adopted_builder;
    auto no_adopted_add =
        no_adopted_builder.add_collection_asset_summary(candidate_only_summary,
                                                        strict_adopted_options);
    require(!no_adopted_add.ok(),
            "strict-adopted import should reject candidate-only summaries");

    CollectionAssetReferenceSummary adopted_only_summary;
    adopted_only_summary.asset_id = StableId::generate();
    adopted_only_summary.asset_key = "adopted-only-branch";
    adopted_only_summary.display_name = "Adopted Only Branch";
    adopted_only_summary.sites.push_back(adopted_site);

    CollectionPlacementBuilder no_candidate_builder;
    auto no_candidate_add =
        no_candidate_builder.add_collection_asset_summary(adopted_only_summary,
                                                          strict_candidate_options);
    require(!no_candidate_add.ok(),
            "strict-candidate import should reject adopted-only summaries");
}

void assert_collection_asset_summary_import_seeds_collection_defaults_for_followup_assets(
    Sequence& sequence) {
    CollectionAssetReferenceSummary candidate_summary;
    candidate_summary.asset_id = StableId::generate();
    candidate_summary.asset_key = "candidate-followup-summary";
    candidate_summary.display_name = "Candidate Followup Summary";

    AssetReferenceSite candidate_site;
    candidate_site.collection_kind = CollectionKind::CandidateSet;
    candidate_site.collection_key = "cand-followup";
    candidate_site.collection_label = "Followup Candidates";
    candidate_site.source_bin_id = "bin-followup";
    candidate_site.version_id = "v-candidate";
    candidate_site.version_order = 7;
    candidate_site.source_path = "F:/media/candidate_followup_summary.mov";
    candidate_site.lane = TimelineLane::Candidate;
    candidate_site.candidate = true;
    candidate_summary.sites.push_back(candidate_site);

    CollectionPlacementBuilder single_builder;
    auto single_import_add =
        single_builder.add_collection_asset_summary(candidate_summary);
    require(single_import_add.ok(),
            "single summary import should accept the candidate summary");
    require(single_builder.collection().kind == CollectionKind::CandidateSet,
            "single summary import should seed the candidate collection kind");
    require(single_builder.collection().collection_key == "cand-followup",
            "single summary import should seed the candidate collection key");
    require(single_builder.collection().source_bin_id == "bin-followup",
            "single summary import should seed the candidate source bin");
    require(single_builder.grouping_defaults().candidate_set_id == "cand-followup",
            "single summary import should materialize the candidate-set id");

    auto single_followup_add = single_builder.add_asset(
        make_video_asset("Candidate Followup Extra",
                         "F:/media/candidate_followup_extra.mov"));
    require(single_followup_add.ok(),
            "single summary import should allow followup assets on the same builder");

    BatchPlacementRequest single_request = build_request(single_builder, sequence);
    require(single_request.items.size() == 2,
            "single summary import should build the imported and followup items");
    const auto& single_followup_item = single_request.items[1];
    require(single_followup_item.grouping.collection.kind
                == CollectionKind::CandidateSet,
            "single summary followup should preserve the candidate collection kind");
    require(single_followup_item.grouping.collection.collection_key == "cand-followup",
            "single summary followup should inherit the candidate collection key");
    require(single_followup_item.grouping.collection.source_bin_id == "bin-followup",
            "single summary followup should inherit the candidate source bin");
    require(single_followup_item.grouping.candidate_set_id == "cand-followup",
            "single summary followup should inherit the candidate-set id");
    require(single_followup_item.candidate_only,
            "single summary followup should stay on the candidate lane");
    require(single_request.target.preferred_lane == TimelineLane::Candidate,
            "single summary followup should keep the builder lane preference");

    CollectionAssetReferenceSummary version_summary_a;
    version_summary_a.asset_id = StableId::generate();
    version_summary_a.asset_key = "version-followup-a";
    version_summary_a.display_name = "Version Followup A";

    AssetReferenceSite version_site_a;
    version_site_a.collection_kind = CollectionKind::VersionSet;
    version_site_a.collection_key = "v-followup";
    version_site_a.collection_label = "Followup Version";
    version_site_a.source_bin_id = "bin-followup";
    version_site_a.version_id = "v-followup";
    version_site_a.version_order = 8;
    version_site_a.source_path = "F:/media/version_followup_a.mov";
    version_summary_a.sites.push_back(version_site_a);

    CollectionAssetReferenceSummary version_summary_b;
    version_summary_b.asset_id = StableId::generate();
    version_summary_b.asset_key = "version-followup-b";
    version_summary_b.display_name = "Version Followup B";

    AssetReferenceSite version_site_b = version_site_a;
    version_site_b.source_path = "F:/media/version_followup_b.mov";
    version_summary_b.sites.push_back(version_site_b);

    CollectionPlacementBuilder batch_builder;
    auto batch_import_add = batch_builder.add_collection_asset_summaries(
        {version_summary_a, version_summary_b});
    require(batch_import_add.ok(),
            "batch summary import should accept matching version summaries");
    require(batch_builder.collection().kind == CollectionKind::VersionSet,
            "batch summary import should seed the version collection kind");
    require(batch_builder.collection().collection_key == "v-followup",
            "batch summary import should seed the version collection key");
    require(batch_builder.collection().source_bin_id == "bin-followup",
            "batch summary import should seed the version source bin");
    require(batch_builder.grouping_defaults().version_id == "v-followup",
            "batch summary import should materialize the version binding");
    require(batch_builder.grouping_defaults().version_order == 8,
            "batch summary import should preserve the version order");

    auto batch_followup_add = batch_builder.add_asset(
        make_video_asset("Version Followup Extra",
                         "F:/media/version_followup_extra.mov"));
    require(batch_followup_add.ok(),
            "batch summary import should allow followup assets on the same builder");

    BatchPlacementRequest batch_request = build_request(batch_builder, sequence);
    require(batch_request.items.size() == 3,
            "batch summary import should build the imported and followup items");
    const auto& batch_followup_item = batch_request.items[2];
    require(batch_followup_item.grouping.collection.kind == CollectionKind::VersionSet,
            "batch summary followup should preserve the version collection kind");
    require(batch_followup_item.grouping.collection.collection_key == "v-followup",
            "batch summary followup should inherit the version collection key");
    require(batch_followup_item.grouping.collection.source_bin_id == "bin-followup",
            "batch summary followup should inherit the version source bin");
    require(batch_followup_item.grouping.version_id == "v-followup",
            "batch summary followup should inherit the version binding");
    require(batch_followup_item.grouping.version_order == 8,
            "batch summary followup should inherit the version order");
}

void assert_collection_import_preserves_item_state_and_seeds_followup_defaults() {
    Sequence sequence(make_sequence_settings("Collection Import Item Defaults"));

    CollectionAssetReferenceSummary seeded_summary;
    seeded_summary.asset_id = StableId::generate();
    seeded_summary.asset_key = "seeded-followup-summary";
    seeded_summary.display_name = "Seeded Followup Summary";

    AssetReferenceSite seeded_site;
    seeded_site.collection_kind = CollectionKind::VersionSet;
    seeded_site.collection_key = "v-seeded";
    seeded_site.collection_label = "Seeded Version";
    seeded_site.source_bin_id = "bin-seeded";
    seeded_site.version_id = "v-seeded";
    seeded_site.version_order = 11;
    seeded_site.source_path = "F:/media/seeded_followup_summary.mov";
    seeded_site.source_in = Rational(3, 1);
    seeded_site.source_out = Rational(9, 1);
    seeded_site.adopted = true;
    seeded_site.editability_spec.spec_name = "seeded-spec";
    seeded_site.editability_spec.spec_revision = "r2";
    seeded_site.editability_spec.width = 2048;
    seeded_site.editability_spec.height = 858;
    seeded_site.editability_spec.frame_rate = Rational(24, 1);
    seeded_summary.sites.push_back(seeded_site);

    CollectionPlacementBuilder seeded_builder;
    auto seeded_import_add =
        seeded_builder.add_collection_asset_summary(seeded_summary);
    require(seeded_import_add.ok(),
            "single import should accept an adopted version summary");
    require(seeded_builder.spec_defaults().spec_name == "seeded-spec",
            "single import should seed the builder spec defaults");
    require(seeded_builder.spec_defaults().spec_revision == "r2",
            "single import should seed the builder spec revision");
    require(seeded_builder.spec_defaults().width == 2048,
            "single import should seed the builder spec width");
    require(seeded_builder.spec_defaults().height == 858,
            "single import should seed the builder spec height");
    require(seeded_builder.spec_defaults().frame_rate == Rational(24, 1),
            "single import should seed the builder spec frame rate");

    auto seeded_followup_add = seeded_builder.add_asset(
        make_video_asset("Seeded Followup Extra",
                         "F:/media/seeded_followup_extra.mov"));
    require(seeded_followup_add.ok(),
            "single import should allow followup assets after seeding item defaults");

    BatchPlacementRequest seeded_request = build_request(seeded_builder, sequence);
    require(seeded_request.items.size() == 2,
            "single import should build the imported and followup items");
    const auto& seeded_followup_item = seeded_request.items[1];
    require(seeded_followup_item.grouping.collection.kind == CollectionKind::VersionSet,
            "single import followup should preserve the version collection kind");
    require(seeded_followup_item.grouping.collection.collection_key == "v-seeded",
            "single import followup should inherit the version collection key");
    require(seeded_followup_item.grouping.version_id == "v-seeded",
            "single import followup should inherit the version binding");
    require(seeded_followup_item.grouping.version_order == 11,
            "single import followup should inherit the version order");
    require(seeded_followup_item.adopted,
            "single import followup should inherit the adopted lane");
    require(seeded_followup_item.source_in == Rational(3, 1),
            "single import followup should inherit the source in");
    require(seeded_followup_item.source_out == Rational(9, 1),
            "single import followup should inherit the source out");
    require(seeded_followup_item.spec.spec_name == "seeded-spec",
            "single import followup should inherit the source spec name");
    require(seeded_followup_item.spec.spec_revision == "r2",
            "single import followup should inherit the source spec revision");
    require(seeded_followup_item.spec.width == 2048,
            "single import followup should inherit the source spec width");
    require(seeded_followup_item.spec.height == 858,
            "single import followup should inherit the source spec height");
    require(seeded_followup_item.spec.frame_rate == Rational(24, 1),
            "single import followup should inherit the source spec frame rate");

    CollectionAssetReferenceSummary clean_summary;
    clean_summary.asset_id = StableId::generate();
    clean_summary.asset_key = "clean-import-summary";
    clean_summary.display_name = "Clean Import Summary";

    AssetReferenceSite clean_site;
    clean_site.collection_kind = CollectionKind::Bin;
    clean_site.collection_key = "bin-clean-import";
    clean_site.collection_label = "Clean Import Bin";
    clean_site.source_bin_id = "bin-clean-import";
    clean_site.source_path = "F:/media/clean_import_summary.mov";
    clean_summary.sites.push_back(clean_site);

    CollectionPlacementBuilder stale_builder;
    EditabilitySpec stale_spec;
    stale_spec.spec_name = "stale-import-spec";
    stale_spec.spec_revision = "stale-r1";
    stale_spec.width = 4096;
    stale_spec.height = 2160;
    stale_spec.frame_rate = Rational(48, 1);
    stale_builder.set_spec_defaults(stale_spec);
    stale_builder.set_source_range(Rational(5, 1), Rational(13, 1));
    stale_builder.set_preferred_duration(Rational(8, 1));
    stale_builder.set_content_kind(PlacementContentKind::NestedSequence);

    auto stale_import_add = stale_builder.add_collection_asset_summary(clean_summary);
    require(stale_import_add.ok(),
            "import should ignore stale builder item defaults");

    BatchPlacementRequest stale_request = build_request(stale_builder, sequence);
    require_single_item(stale_request, CollectionKind::Bin);
    const auto& stale_import_item = stale_request.items[0];
    require(stale_import_item.content_kind == PlacementContentKind::VideoClip,
            "import should preserve the incoming clip content kind");
    require(stale_import_item.source_in.is_zero(),
            "import should not inherit a stale source in");
    require(stale_import_item.source_out.is_zero(),
            "import should not inherit a stale source out");
    require(stale_import_item.preferred_duration.is_zero(),
            "import should not inherit a stale preferred duration");
    require(stale_import_item.spec.spec_name.empty(),
            "import should not inherit a stale source spec name");
    require(stale_import_item.spec.spec_revision.empty(),
            "import should not inherit a stale source spec revision");
    require(stale_import_item.spec.width == 0,
            "import should not inherit a stale source spec width");
    require(stale_import_item.spec.height == 0,
            "import should not inherit a stale source spec height");
    require(stale_import_item.spec.frame_rate.is_zero(),
            "import should not inherit a stale source spec frame rate");

    CollectionAssetReferenceSummary batch_seeded_summary_a;
    batch_seeded_summary_a.asset_id = StableId::generate();
    batch_seeded_summary_a.asset_key = "batch-seeded-followup-a";
    batch_seeded_summary_a.display_name = "Batch Seeded Followup A";

    AssetReferenceSite batch_seeded_site;
    batch_seeded_site.collection_kind = CollectionKind::VersionSet;
    batch_seeded_site.collection_key = "v-batch-seeded";
    batch_seeded_site.collection_label = "Batch Seeded Version";
    batch_seeded_site.source_bin_id = "bin-batch-seeded";
    batch_seeded_site.version_id = "v-batch-seeded";
    batch_seeded_site.version_order = 17;
    batch_seeded_site.source_path = "F:/media/batch_seeded_followup_a.mov";
    batch_seeded_site.source_in = Rational(4, 1);
    batch_seeded_site.source_out = Rational(10, 1);
    batch_seeded_site.adopted = true;
    batch_seeded_site.editability_spec.spec_name = "batch-seeded-spec";
    batch_seeded_site.editability_spec.spec_revision = "r5";
    batch_seeded_site.editability_spec.width = 2048;
    batch_seeded_site.editability_spec.height = 1152;
    batch_seeded_site.editability_spec.frame_rate = Rational(25, 1);
    batch_seeded_summary_a.sites.push_back(batch_seeded_site);

    CollectionAssetReferenceSummary batch_seeded_summary_b;
    batch_seeded_summary_b.asset_id = StableId::generate();
    batch_seeded_summary_b.asset_key = "batch-seeded-followup-b";
    batch_seeded_summary_b.display_name = "Batch Seeded Followup B";

    AssetReferenceSite batch_seeded_site_b = batch_seeded_site;
    batch_seeded_site_b.source_path = "F:/media/batch_seeded_followup_b.mov";
    batch_seeded_summary_b.sites.push_back(batch_seeded_site_b);

    CollectionPlacementBuilder batch_seeded_builder;
    auto batch_seeded_add = batch_seeded_builder.add_collection_asset_summaries(
        {batch_seeded_summary_a, batch_seeded_summary_b});
    require(batch_seeded_add.ok(),
            "matching batch import should accept shared version summaries");
    require(batch_seeded_builder.spec_defaults().spec_name == "batch-seeded-spec",
            "matching batch import should seed the builder spec defaults");
    require(batch_seeded_builder.spec_defaults().spec_revision == "r5",
            "matching batch import should seed the builder spec revision");
    require(batch_seeded_builder.spec_defaults().width == 2048,
            "matching batch import should seed the builder spec width");
    require(batch_seeded_builder.spec_defaults().height == 1152,
            "matching batch import should seed the builder spec height");
    require(batch_seeded_builder.spec_defaults().frame_rate == Rational(25, 1),
            "matching batch import should seed the builder spec frame rate");

    auto batch_seeded_followup_add = batch_seeded_builder.add_asset(
        make_video_asset("Batch Seeded Followup Extra",
                         "F:/media/batch_seeded_followup_extra.mov"));
    require(batch_seeded_followup_add.ok(),
            "matching batch import should allow followup assets");

    BatchPlacementRequest batch_seeded_request =
        build_request(batch_seeded_builder, sequence);
    require(batch_seeded_request.items.size() == 3,
            "matching batch import should build imported and followup items");
    const auto& batch_seeded_followup_item = batch_seeded_request.items[2];
    require(batch_seeded_followup_item.grouping.collection.kind
                == CollectionKind::VersionSet,
            "matching batch followup should preserve the version collection kind");
    require(batch_seeded_followup_item.grouping.collection.collection_key
                == "v-batch-seeded",
            "matching batch followup should inherit the version collection key");
    require(batch_seeded_followup_item.grouping.version_id == "v-batch-seeded",
            "matching batch followup should inherit the version binding");
    require(batch_seeded_followup_item.grouping.version_order == 17,
            "matching batch followup should inherit the version order");
    require(batch_seeded_followup_item.adopted,
            "matching batch followup should inherit the adopted lane");
    require(!batch_seeded_followup_item.candidate_only,
            "matching batch followup should stay off the candidate lane");
    require(batch_seeded_followup_item.source_in == Rational(4, 1),
            "matching batch followup should inherit the shared source in");
    require(batch_seeded_followup_item.source_out == Rational(10, 1),
            "matching batch followup should inherit the shared source out");
    require(batch_seeded_followup_item.spec.spec_name == "batch-seeded-spec",
            "matching batch followup should inherit the shared spec name");
    require(batch_seeded_followup_item.spec.spec_revision == "r5",
            "matching batch followup should inherit the shared spec revision");
    require(batch_seeded_followup_item.spec.width == 2048,
            "matching batch followup should inherit the shared spec width");
    require(batch_seeded_followup_item.spec.height == 1152,
            "matching batch followup should inherit the shared spec height");
    require(batch_seeded_followup_item.spec.frame_rate == Rational(25, 1),
            "matching batch followup should inherit the shared spec frame rate");

    CollectionAssetReferenceSummary mixed_summary_a;
    mixed_summary_a.asset_id = StableId::generate();
    mixed_summary_a.asset_key = "mixed-followup-a";
    mixed_summary_a.display_name = "Mixed Followup A";

    AssetReferenceSite mixed_site_a;
    mixed_site_a.collection_kind = CollectionKind::VersionSet;
    mixed_site_a.collection_key = "v-batch-mixed";
    mixed_site_a.collection_label = "Batch Mixed Version";
    mixed_site_a.source_bin_id = "bin-batch-mixed";
    mixed_site_a.version_id = "v-batch-mixed";
    mixed_site_a.version_order = 18;
    mixed_site_a.source_path = "F:/media/mixed_followup_a.mov";
    mixed_site_a.source_in = Rational(1, 1);
    mixed_site_a.source_out = Rational(6, 1);
    mixed_site_a.adopted = true;
    mixed_site_a.editability_spec.spec_name = "mixed-spec-a";
    mixed_site_a.editability_spec.spec_revision = "r1";
    mixed_site_a.editability_spec.width = 1024;
    mixed_site_a.editability_spec.height = 576;
    mixed_site_a.editability_spec.frame_rate = Rational(24, 1);
    mixed_summary_a.sites.push_back(mixed_site_a);

    CollectionAssetReferenceSummary mixed_summary_b;
    mixed_summary_b.asset_id = StableId::generate();
    mixed_summary_b.asset_key = "mixed-followup-b";
    mixed_summary_b.display_name = "Mixed Followup B";

    AssetReferenceSite mixed_site_b = mixed_site_a;
    mixed_site_b.source_path = "F:/media/mixed_followup_b.mov";
    mixed_site_b.source_in = Rational(2, 1);
    mixed_site_b.source_out = Rational(8, 1);
    mixed_site_b.lane = TimelineLane::Candidate;
    mixed_site_b.candidate = true;
    mixed_site_b.adopted = false;
    mixed_site_b.editability_spec.spec_name = "mixed-spec-b";
    mixed_site_b.editability_spec.spec_revision = "r2";
    mixed_site_b.editability_spec.width = 1280;
    mixed_site_b.editability_spec.height = 720;
    mixed_site_b.editability_spec.frame_rate = Rational(30, 1);
    mixed_summary_b.sites.push_back(mixed_site_b);

    CollectionPlacementBuilder mixed_builder;
    auto mixed_add = mixed_builder.add_collection_asset_summaries(
        {mixed_summary_a, mixed_summary_b});
    require(mixed_add.ok(),
            "mixed batch import should still accept matching collection summaries");
    require(mixed_builder.collection().kind == CollectionKind::VersionSet,
            "mixed batch import should still seed the collection kind");
    require(mixed_builder.collection().collection_key == "v-batch-mixed",
            "mixed batch import should still seed the collection key");
    require(mixed_builder.grouping_defaults().version_id == "v-batch-mixed",
            "mixed batch import should still seed the version binding");
    require(mixed_builder.grouping_defaults().version_order == 18,
            "mixed batch import should still seed the version order");
    require(mixed_builder.spec_defaults().spec_name.empty(),
            "mixed batch import should not seed conflicting spec defaults");
    require(mixed_builder.spec_defaults().spec_revision.empty(),
            "mixed batch import should not seed conflicting spec revisions");
    require(mixed_builder.spec_defaults().width == 0,
            "mixed batch import should not seed conflicting spec widths");
    require(mixed_builder.spec_defaults().height == 0,
            "mixed batch import should not seed conflicting spec heights");
    require(mixed_builder.spec_defaults().frame_rate.is_zero(),
            "mixed batch import should not seed conflicting spec frame rates");

    auto mixed_followup_add = mixed_builder.add_asset(
        make_video_asset("Mixed Followup Extra",
                         "F:/media/mixed_followup_extra.mov"));
    require(mixed_followup_add.ok(),
            "mixed batch import should still allow followup assets");

    BatchPlacementRequest mixed_request = build_request(mixed_builder, sequence);
    require(mixed_request.items.size() == 3,
            "mixed batch import should build imported and followup items");
    const auto& mixed_followup_item = mixed_request.items[2];
    require(mixed_followup_item.grouping.collection.kind == CollectionKind::VersionSet,
            "mixed batch followup should preserve the version collection kind");
    require(mixed_followup_item.grouping.collection.collection_key == "v-batch-mixed",
            "mixed batch followup should inherit the version collection key");
    require(mixed_followup_item.grouping.version_id == "v-batch-mixed",
            "mixed batch followup should inherit the version binding");
    require(mixed_followup_item.grouping.version_order == 18,
            "mixed batch followup should inherit the version order");
    require(!mixed_followup_item.candidate_only,
            "mixed batch followup should not inherit conflicting candidate state");
    require(!mixed_followup_item.adopted,
            "mixed batch followup should not inherit conflicting adopted state");
    require(mixed_followup_item.source_in.is_zero(),
            "mixed batch followup should not inherit conflicting source in");
    require(mixed_followup_item.source_out == Rational(25, 2),
            "mixed batch followup should fall back to the asset duration");
    require(mixed_followup_item.spec.spec_name == "video",
            "mixed batch followup should keep the asset-derived spec name");
    require(mixed_followup_item.spec.spec_revision.empty(),
            "mixed batch followup should not inherit conflicting spec revisions");
    require(mixed_followup_item.spec.width == 3840,
            "mixed batch followup should keep the asset-derived spec width");
    require(mixed_followup_item.spec.height == 2160,
            "mixed batch followup should keep the asset-derived spec height");
    require(mixed_followup_item.spec.frame_rate != Rational(24, 1)
                && mixed_followup_item.spec.frame_rate != Rational(30, 1),
            "mixed batch followup should keep the asset-derived frame rate");
}

void assert_collection_report_reentry() {
    SequenceSettings settings;
    settings.name = "Collection Report Source";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence source_sequence(settings);
    settings.name = "Collection Report Target";
    Sequence target_sequence(settings);

    AssetInfo hero = make_video_asset("Hero", "F:/media/hero_roundtrip.mov");
    hero.proxy_path = "F:/media/proxies/hero_roundtrip_proxy.mov";

    AssetIngress ingress;

    CollectionPlacementBuilder adopted_builder;
    adopted_builder.set_version_collection("v2", 2, "Version 2", "bin-main");
    adopted_builder.set_adopted(true);
    adopted_builder.set_source_range(Rational(2, 1), Rational(11, 2));
    auto adopted_add = adopted_builder.add_asset(hero);
    if (!adopted_add.ok()) {
        fail("adopted source add failed: " + adopted_add.error().to_string());
    }
    BatchPlacementRequest adopted_request = build_request(adopted_builder, source_sequence);
    auto adopted_place = ingress.place(adopted_request);
    if (!adopted_place.ok() || adopted_place.value().placed.size() != 1) {
        fail("adopted source placement failed");
    }

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-hero", "Hero Candidates", "bin-main");
    candidate_builder.set_version("v1", 1);
    candidate_builder.set_source_range(Rational(7, 2), Rational(19, 2));
    auto candidate_add = candidate_builder.add_asset(hero);
    if (!candidate_add.ok()) {
        fail("candidate source add failed: " + candidate_add.error().to_string());
    }
    BatchPlacementRequest candidate_request = build_request(candidate_builder, source_sequence);
    auto candidate_place = ingress.place(candidate_request);
    if (!candidate_place.ok() || candidate_place.value().placed.size() != 1) {
        fail("candidate source placement failed");
    }

    CollectionReferenceView view(ingress);
    const auto query = dimension_collection_query(CollectionKind::Bin, "bin-main");
    CollectionPlacementReport report = view.inspect_collection(query);

    require(report.collection.asset_count == 1,
            "collection report should aggregate the hero asset");
    require(report.collection.clip_count == 2,
            "collection report should include both source placements");
    require(report.collection.candidate_count == 1,
            "collection report should count one candidate placement");
    require(report.collection.adopted_count == 1,
            "collection report should count one adopted placement");
    require(report.assets.size() == 1,
            "collection report should expose one asset summary");
    require(report.journal.size() == 2,
            "collection report should expose both journal entries");
    require(report.assets[0].sites.size() == 2,
            "collection report should preserve both reference sites");
    bool saw_adopted_source_range = false;
    bool saw_candidate_source_range = false;
    for (const auto& site : report.assets[0].sites) {
        if (site.version_id == "v2") {
            require(site.source_in == Rational(2, 1),
                    "collection report should preserve the adopted source in");
            require(site.source_out == Rational(11, 2),
                    "collection report should preserve the adopted source out");
            saw_adopted_source_range = true;
        }
        if (site.version_id == "v1") {
            require(site.source_in == Rational(7, 2),
                    "collection report should preserve the candidate source in");
            require(site.source_out == Rational(19, 2),
                    "collection report should preserve the candidate source out");
            saw_candidate_source_range = true;
        }
    }
    require(saw_adopted_source_range,
            "collection report should expose the adopted source range");
    require(saw_candidate_source_range,
            "collection report should expose the candidate source range");

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    if (!import_add.ok()) {
        fail("default collection report import failed: "
             + import_add.error().to_string());
    }
    BatchPlacementRequest import_request = build_request(import_builder, target_sequence);
    require_single_item(import_request, CollectionKind::VersionSet);
    const auto& default_item = import_request.items[0];
    require(default_item.grouping.version_id == "v2",
            "default import should prefer the adopted highest version");
    require(default_item.grouping.version_order == 2,
            "default import should preserve the adopted version order");
    require(default_item.adopted, "default import should preserve adopted state");
    require(!default_item.candidate_only,
            "default import should not downgrade to candidate");
    require(default_item.identity.source_path == hero.source_path,
            "default import should preserve source path");
    require(default_item.identity.proxy_path == hero.proxy_path,
            "default import should preserve proxy path");
    require(default_item.source_in == Rational(2, 1),
            "default import should preserve the adopted source in");
    require(default_item.source_out == Rational(11, 2),
            "default import should preserve the adopted source out");

    AssetInfo locked_hero =
        make_video_asset("Locked Hero", "F:/media/hero_locked_roundtrip.mov");
    CollectionPlacementBuilder locked_builder;
    locked_builder.set_bin_collection("bin-locked", "Locked Bin");
    EditabilitySpec locked_seed_spec;
    locked_seed_spec.spec_name = "editorial-lock";
    locked_seed_spec.spec_revision = "v1";
    locked_builder.set_spec_defaults(locked_seed_spec);
    auto locked_add = locked_builder.add_asset(locked_hero);
    if (!locked_add.ok()) {
        fail("locked source add failed: " + locked_add.error().to_string());
    }
    BatchPlacementRequest locked_request = build_request(locked_builder, source_sequence);
    auto locked_place = ingress.place(locked_request);
    if (!locked_place.ok()) {
        fail("locked source placement failed: "
             + locked_place.error().to_string());
    }
    if (locked_place.value().placed.size() != 1) {
        std::string detail = "locked source placement failed: placed="
            + std::to_string(locked_place.value().placed.size())
            + " skipped=" + std::to_string(locked_place.value().skipped.size());
        if (!locked_place.value().skipped.empty()) {
            detail += " first_skip=" + locked_place.value().skipped.front().message;
        }
        fail(detail);
    }

    EditabilitySpec locked_spec = locked_seed_spec;
    locked_spec.editable = false;
    locked_spec.allow_timeline_edit = false;
    set_clip_editability(source_sequence,
                         locked_place.value().placed[0].clip_id,
                         locked_spec);

    const auto locked_query =
        dimension_collection_query(CollectionKind::Bin, "bin-locked");
    CollectionPlacementReport locked_report = view.inspect_collection(locked_query);
    require(locked_report.assets.size() == 1,
            "locked report should expose one asset summary");
    require(locked_report.assets[0].sites.size() == 1,
            "locked report should expose one site");
    require(!locked_report.assets[0].sites[0].editability_spec.editable,
            "locked report should preserve editability");
    require(!locked_report.assets[0].sites[0].editability_spec.allow_timeline_edit,
            "locked report should preserve timeline editability restrictions");
    require(locked_report.assets[0].sites[0].editability_spec.spec_name == "editorial-lock",
            "locked report should preserve the original spec name");

    CollectionPlacementBuilder locked_import_builder;
    auto locked_import_add = locked_import_builder.add_collection_report(locked_report);
    if (!locked_import_add.ok()) {
        fail("locked collection report import failed: "
             + locked_import_add.error().to_string());
    }
    BatchPlacementRequest locked_import_request =
        build_request(locked_import_builder, target_sequence);
    require_single_item(locked_import_request, CollectionKind::Bin);
    require(!locked_import_request.items[0].spec.editable,
            "locked import should preserve non-editable state");
    require(!locked_import_request.items[0].spec.allow_timeline_edit,
            "locked import should preserve timeline editability restrictions");
    require(locked_import_request.items[0].spec.spec_name == "editorial-lock",
            "locked import should preserve the source spec name");

    auto locked_preflight = ingress.preflight(locked_import_request);
    if (!locked_preflight.ok()) {
        fail("locked import preflight failed: " + locked_preflight.error().to_string());
    }
    require(!locked_preflight.value().accepted,
            "locked import preflight should reject non-editable reentry");
    require(locked_preflight.value().summary.not_editable_count == 1,
            "locked import preflight should count one non-editable item");
    require(has_issue_code(locked_preflight.value().items[0].validation,
                           ValidationCode::NotEditable),
            "locked import preflight should expose the not-editable issue");

    CollectionPlacementBuilder candidate_import_builder;
    CollectionReferenceImportOptions candidate_import_options;
    candidate_import_options.selection_policy =
        CollectionReferenceSelectionPolicy::PreferCandidateHighestVersion;
    auto candidate_import_add =
        candidate_import_builder.add_collection_asset_summaries(
            report.assets,
            candidate_import_options);
    if (!candidate_import_add.ok()) {
        fail("candidate collection report import failed: "
             + candidate_import_add.error().to_string());
    }
    BatchPlacementRequest candidate_import_request =
        build_request(candidate_import_builder, target_sequence);
    require_single_item(candidate_import_request, CollectionKind::CandidateSet);
    const auto& candidate_item = candidate_import_request.items[0];
    require(candidate_item.grouping.version_id == "v1",
            "candidate-preferring import should select the candidate version");
    require(candidate_item.grouping.version_order == 1,
            "candidate-preferring import should preserve candidate version order");
    require(candidate_item.candidate_only,
            "candidate-preferring import should preserve candidate state");
    require(!candidate_item.adopted,
            "candidate-preferring import should not mark the item adopted");
    require(candidate_item.source_in == Rational(7, 2),
            "candidate-preferring import should preserve the candidate source in");
    require(candidate_item.source_out == Rational(19, 2),
            "candidate-preferring import should preserve the candidate source out");

    AssetInfo batch_version_asset =
        make_video_asset("Batch Version Hero", "F:/media/hero_batch_version.mov");

    CollectionPlacementBuilder batch_version_builder;
    batch_version_builder.set_bin_collection("bin-main", "Main Bin");
    auto batch_version_add = batch_version_builder.add_asset(batch_version_asset);
    if (!batch_version_add.ok()) {
        fail("batch version source add failed: "
             + batch_version_add.error().to_string());
    }

    CollectionPlacementBuildOptions batch_version_options;
    batch_version_options.sequence = &source_sequence;
    batch_version_options.mode = PlacementMode::Append;
    batch_version_options.keep_lane_separation = true;
    batch_version_options.sequence_version_id = "cut-batch-v3";
    auto batch_version_request = batch_version_builder.build(batch_version_options);
    if (!batch_version_request.ok()) {
        fail("batch version source build failed: "
             + batch_version_request.error().to_string());
    }

    auto batch_version_place = ingress.place(batch_version_request.value());
    if (!batch_version_place.ok() || batch_version_place.value().placed.size() != 1) {
        fail("batch version source placement failed");
    }

    const auto batch_version_query =
        dimension_collection_query(CollectionKind::VersionSet,
                                   {},
                                   {},
                                   {},
                                   {},
                                   {},
                                   "cut-batch-v3");
    CollectionPlacementReport batch_version_report =
        view.inspect_collection(batch_version_query);
    require(batch_version_report.collection.asset_count == 1,
            "batch-version report should isolate one asset");
    require(batch_version_report.assets.size() == 1,
            "batch-version report should expose one asset summary");
    require(batch_version_report.assets[0].sites.size() == 1,
            "batch-version report should expose one reference site");
    require(batch_version_report.assets[0].sites[0].sequence_version_id == "cut-batch-v3",
            "batch-version report should preserve the batch-level sequence version id");
    require(batch_version_report.assets[0].sites[0].version_id.empty(),
            "batch-version source site should stay clip-version-free");

    CollectionPlacementBuilder batch_version_import_builder;
    auto batch_version_import_add =
        batch_version_import_builder.add_collection_report(batch_version_report);
    if (!batch_version_import_add.ok()) {
        fail("batch-version collection report import failed: "
             + batch_version_import_add.error().to_string());
    }

    BatchPlacementRequest batch_version_import_request =
        build_request(batch_version_import_builder, target_sequence);
    require_single_item(batch_version_import_request, CollectionKind::Bin);
    const auto& batch_version_item = batch_version_import_request.items[0];
    require(batch_version_item.grouping.version_id == "cut-batch-v3",
            "batch-version import should reuse the batch-level sequence version id");
    require(batch_version_item.grouping.version_order == 0,
            "batch-version import should not synthesize a clip-level version order");
}

void assert_empty_collection_report_seeds_builder_collection_defaults() {
    Sequence sequence(make_sequence_settings("Empty Collection Report Target"));

    CollectionPlacementReport version_report;
    version_report.collection.kind = CollectionKind::VersionSet;
    version_report.collection.collection_key = "v-empty";
    version_report.collection.collection_label = "Version Empty";
    version_report.collection.source_bin_id = "bin-empty";
    version_report.collection.version_order = 9;

    CollectionPlacementBuilder version_builder;
    auto version_import_add = version_builder.add_collection_report(version_report);
    require(version_import_add.ok(),
            "empty version collection report should be accepted");
    require(version_builder.size() == 0,
            "empty version collection report should not synthesize placement items");
    require(version_builder.collection().kind == CollectionKind::VersionSet,
            "empty version collection report should seed the builder collection kind");
    require(version_builder.collection().collection_key == "v-empty",
            "empty version collection report should seed the builder collection key");
    require(version_builder.collection().source_bin_id == "bin-empty",
            "empty version collection report should seed the builder source bin");

    AssetInfo version_asset =
        make_video_asset("Empty Version Hero", "F:/media/empty_version_report.mov");
    auto version_add = version_builder.add_asset(version_asset);
    require(version_add.ok(),
            "builder should allow new assets after seeding from an empty version report");

    BatchPlacementRequest version_request = build_request(version_builder, sequence);
    require_single_item(version_request, CollectionKind::VersionSet);
    require(version_request.items[0].grouping.collection.collection_key == "v-empty",
            "empty version collection report should preserve the collection key");
    require(version_request.items[0].grouping.collection.source_bin_id == "bin-empty",
            "empty version collection report should preserve the source bin");
    require(version_request.items[0].grouping.version_id == "v-empty",
            "empty version collection report should preserve the version binding");
    require(version_request.items[0].grouping.version_order == 9,
            "empty version collection report should preserve the version order");

    CollectionPlacementReport review_report;
    review_report.collection.kind = CollectionKind::ReviewRound;
    review_report.collection.collection_key = "review-empty";
    review_report.collection.collection_label = "Review Empty";
    review_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder review_builder;
    auto review_import_add = review_builder.add_collection_report(review_report);
    require(review_import_add.ok(),
            "empty review-round collection report should be accepted");
    require(review_builder.collection().kind == CollectionKind::ReviewRound,
            "empty review-round collection report should seed the builder collection kind");

    AssetInfo review_asset =
        make_video_asset("Empty Review Hero", "F:/media/empty_review_report.mov");
    auto review_add = review_builder.add_asset(review_asset);
    require(review_add.ok(),
            "builder should allow new assets after seeding from an empty review report");

    BatchPlacementRequest review_request = build_request(review_builder, sequence);
    require_single_item(review_request, CollectionKind::ReviewRound);
    require(review_request.items[0].grouping.collection.collection_key == "review-empty",
            "empty review-round collection report should preserve the collection key");
    require(review_request.items[0].grouping.review_round_id == "review-empty",
            "empty review-round collection report should preserve the review binding");

    CollectionPlacementReport tag_report;
    tag_report.collection.kind = CollectionKind::TagSet;
    tag_report.collection.collection_key = "hero,select";
    tag_report.collection.collection_label = "Hero Selects";
    tag_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder tag_builder;
    auto tag_import_add = tag_builder.add_collection_report(tag_report);
    require(tag_import_add.ok(),
            "empty tag-set collection report should be accepted");
    require(tag_builder.collection().kind == CollectionKind::TagSet,
            "empty tag-set collection report should seed the builder collection kind");

    AssetInfo tag_asset =
        make_video_asset("Empty Tag Hero", "F:/media/empty_tag_report.mov");
    auto tag_add = tag_builder.add_asset(tag_asset);
    require(tag_add.ok(),
            "builder should allow new assets after seeding from an empty tag-set report");

    BatchPlacementRequest tag_request = build_request(tag_builder, sequence);
    require_single_item(tag_request, CollectionKind::TagSet);
    require(tag_request.items[0].grouping.collection.collection_key == "hero,select",
            "empty tag-set collection report should preserve the normalized collection key");
    require(tag_request.items[0].grouping.tags.size() == 2,
            "empty tag-set collection report should restore both tags");
    require(tag_request.items[0].grouping.tags[0] == "hero",
            "empty tag-set collection report should restore the first canonical tag");
    require(tag_request.items[0].grouping.tags[1] == "select",
            "empty tag-set collection report should restore the second canonical tag");

    CollectionPlacementReport bin_group_report;
    bin_group_report.collection.kind = CollectionKind::BinGroup;
    bin_group_report.collection.collection_key = "grp-empty";
    bin_group_report.collection.collection_label = "Group Empty";
    bin_group_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder bin_group_builder;
    auto bin_group_import_add =
        bin_group_builder.add_collection_report(bin_group_report);
    require(bin_group_import_add.ok(),
            "empty bin-group collection report should seed builder defaults");
    require(bin_group_builder.grouping_defaults().origin_group_id == "grp-empty",
            "empty bin-group collection report should seed the origin group id");
    require(bin_group_builder.grouping_defaults().origin_group_label == "Group Empty",
            "empty bin-group collection report should seed the origin group label");

    CollectionPlacementReport shooting_day_report;
    shooting_day_report.collection.kind = CollectionKind::ShootingDay;
    shooting_day_report.collection.collection_key = "day-empty";
    shooting_day_report.collection.collection_label = "Day Empty";
    shooting_day_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder shooting_day_builder;
    auto shooting_day_import_add =
        shooting_day_builder.add_collection_report(shooting_day_report);
    require(shooting_day_import_add.ok(),
            "empty shooting-day collection report should seed builder defaults");
    require(shooting_day_builder.grouping_defaults().shooting_day_id == "day-empty",
            "empty shooting-day collection report should seed the shooting-day id");

    CollectionPlacementReport camera_angle_report;
    camera_angle_report.collection.kind = CollectionKind::CameraAngle;
    camera_angle_report.collection.collection_key = "cam-empty";
    camera_angle_report.collection.collection_label = "Camera Empty";
    camera_angle_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder camera_angle_builder;
    auto camera_angle_import_add =
        camera_angle_builder.add_collection_report(camera_angle_report);
    require(camera_angle_import_add.ok(),
            "empty camera-angle collection report should seed builder defaults");
    require(camera_angle_builder.grouping_defaults().camera_angle_id == "cam-empty",
            "empty camera-angle collection report should seed the camera-angle id");

    CollectionPlacementReport character_report;
    character_report.collection.kind = CollectionKind::Character;
    character_report.collection.collection_key = "hero-empty";
    character_report.collection.collection_label = "Hero Empty";
    character_report.collection.source_bin_id = "bin-empty";

    CollectionPlacementBuilder character_builder;
    auto character_import_add =
        character_builder.add_collection_report(character_report);
    require(character_import_add.ok(),
            "empty character collection report should seed builder defaults");
    require(character_builder.grouping_defaults().character_id == "hero-empty",
            "empty character collection report should seed the character id");
}

void assert_set_grouping_defaults_materializes_collection_bindings() {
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

        CollectionPlacementBuilder builder;
        builder.set_grouping_defaults(grouping);

        const auto& defaults = builder.grouping_defaults();
        const std::string context =
            "set_grouping_defaults case[" + test_case.collection_key + "]";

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
            fail("unexpected set_grouping_defaults case");
        }
    }
}

void assert_set_grouping_defaults_replaces_stale_lane_and_reflux_defaults(
    Sequence& sequence) {
    MaterialGrouping grouping;
    grouping.collection = make_collection(CollectionKind::VersionSet,
                                          "v-clean",
                                          "Clean Version",
                                          "bin-clean");
    grouping.version_order = 5;

    auto verify_request = [&](CollectionPlacementBuilder& builder,
                              std::string asset_name,
                              std::string asset_path,
                              const std::string& context) {
        builder.set_grouping_defaults(grouping);

        auto add = builder.add_asset(
            make_video_asset(std::move(asset_name), std::move(asset_path)));
        require(add.ok(), context + " should accept the asset");

        BatchPlacementRequest request = build_request(builder, sequence);
        require_single_item(request, CollectionKind::VersionSet);
        const auto& item = request.items[0];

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

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_only(true);
    candidate_builder.set_reflux(true);
    verify_request(candidate_builder,
                   "Candidate Reset Hero",
                   "F:/media/set_grouping_defaults_candidate_reset.mov",
                   "set_grouping_defaults after candidate/reflux defaults");

    CollectionPlacementBuilder adopted_builder;
    adopted_builder.set_adopted(true);
    adopted_builder.set_reflux(true);
    verify_request(adopted_builder,
                   "Adopted Reset Hero",
                   "F:/media/set_grouping_defaults_adopted_reset.mov",
                   "set_grouping_defaults after adopted/reflux defaults");
}

void assert_seeded_formal_collection_defaults_can_be_retargeted() {
    Sequence sequence(make_sequence_settings("Seeded Collection Default Retarget"));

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

    size_t index = 0;
    for (const auto& test_case : cases) {
        CollectionPlacementReport report;
        report.collection.kind = test_case.kind;
        report.collection.collection_key = test_case.initial_key;
        report.collection.collection_label = test_case.initial_label;
        report.collection.source_bin_id = test_case.source_bin_id;
        report.collection.version_order = test_case.initial_version_order;

        CollectionPlacementBuilder builder;
        auto import_add = builder.add_collection_report(report);
        require(import_add.ok(),
                "seeded formal collection retarget import should be accepted");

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
            fail("unexpected seeded formal collection retarget case");
        }

        require(builder.collection().kind == test_case.kind,
                "seeded formal collection retarget should preserve the collection kind");
        require(builder.collection().collection_key == test_case.next_key,
                "seeded formal collection retarget should refresh the builder collection key");

        AssetInfo asset = make_video_asset(
            "Seeded Retarget " + std::to_string(index),
            "F:/media/seeded_collection_retarget_" + std::to_string(index) + ".mov");
        auto add_result = builder.add_asset(asset);
        require(add_result.ok(),
                "seeded formal collection retarget builder should accept the asset");

        BatchPlacementRequest request = build_request(builder, sequence);
        require_single_item(request, test_case.kind);
        const auto& item = request.items[0];

        require(item.grouping.collection.collection_key == test_case.next_key,
                "seeded formal collection retarget should bind new collection key");
        require(item.grouping.collection.source_bin_id == test_case.source_bin_id,
                "seeded formal collection retarget should preserve the source bin");

        switch (test_case.kind) {
        case CollectionKind::BinGroup:
            require(item.grouping.origin_group_id == test_case.next_key,
                    "seeded bin-group retarget should bind the new origin group id");
            require(item.grouping.origin_group_label == test_case.next_label,
                    "seeded bin-group retarget should bind the new origin group label");
            require(builder.collection().label == test_case.next_label,
                    "seeded bin-group retarget should refresh the builder collection label");
            break;
        case CollectionKind::CandidateSet:
            require(item.grouping.candidate_set_id == test_case.next_key,
                    "seeded candidate-set retarget should bind the new candidate-set id");
            require(item.grouping.candidate_set_label == test_case.next_label,
                    "seeded candidate-set retarget should bind the new candidate-set label");
            require(builder.collection().label == test_case.next_label,
                    "seeded candidate-set retarget should refresh the builder collection label");
            break;
        case CollectionKind::ShootingDay:
            require(item.grouping.shooting_day_id == test_case.next_key,
                    "seeded shooting-day retarget should bind the new shooting-day id");
            break;
        case CollectionKind::CameraAngle:
            require(item.grouping.camera_angle_id == test_case.next_key,
                    "seeded camera-angle retarget should bind the new camera-angle id");
            break;
        case CollectionKind::Character:
            require(item.grouping.character_id == test_case.next_key,
                    "seeded character retarget should bind the new character id");
            break;
        case CollectionKind::VersionSet:
            require(item.grouping.version_id == test_case.next_key,
                    "seeded version retarget should bind the new version id");
            require(item.grouping.version_order == test_case.next_version_order,
                    "seeded version retarget should bind the new version order");
            break;
        case CollectionKind::TagSet:
            require(item.grouping.tags.size() == 2,
                    "seeded tag retarget should canonicalize duplicate tags");
            require(item.grouping.tags[0] == "pickup",
                    "seeded tag retarget should preserve the first canonical tag");
            require(item.grouping.tags[1] == "select",
                    "seeded tag retarget should preserve the second canonical tag");
            break;
        case CollectionKind::ReviewRound:
            require(item.grouping.review_round_id == test_case.next_key,
                    "seeded review retarget should bind the new review round id");
            break;
        default:
            fail("unexpected seeded formal collection retarget verification case");
        }

        ++index;
    }
}

void assert_bin_usage_report_reads_through_bin_report() {
    SequenceSettings settings;
    settings.name = "Bin Usage Report";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence adopted_sequence(settings);
    settings.name = "Bin Usage Candidate";
    Sequence candidate_sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    AssetInfo asset =
        make_video_asset("Usage Hero", "F:/media/bin_usage_report.mov");

    CollectionPlacementBuilder adopted_builder;
    adopted_builder.set_bin_collection("bin-usage", "Usage Bin");
    adopted_builder.set_version("v-adopted", 2);
    auto adopted_add = adopted_builder.add_asset(asset);
    if (!adopted_add.ok()) {
        fail("bin usage adopted add failed: "
             + adopted_add.error().to_string());
    }

    CollectionPlacementBuildOptions adopted_options;
    adopted_options.sequence = &adopted_sequence;
    adopted_options.mode = PlacementMode::Append;
    adopted_options.sequence_version_id = "cut-adopted";
    adopted_options.review_round_id = "review-adopted";
    auto adopted_request = adopted_builder.build(adopted_options);
    if (!adopted_request.ok()) {
        fail("bin usage adopted build failed: "
             + adopted_request.error().to_string());
    }
    auto adopted_place = ingress.place(adopted_request.value());
    if (!adopted_place.ok() || adopted_place.value().placed.size() != 1) {
        fail("bin usage adopted placement failed");
    }

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("cand-usage",
                                               "Usage Candidates",
                                               "bin-usage");
    candidate_builder.set_version("v-candidate", 5);
    auto candidate_add = candidate_builder.add_asset(asset);
    if (!candidate_add.ok()) {
        fail("bin usage candidate add failed: "
             + candidate_add.error().to_string());
    }

    CollectionPlacementBuildOptions candidate_options;
    candidate_options.sequence = &candidate_sequence;
    candidate_options.mode = PlacementMode::Append;
    candidate_options.sequence_version_id = "cut-candidate";
    candidate_options.review_round_id = "review-candidate";
    auto candidate_request = candidate_builder.build(candidate_options);
    if (!candidate_request.ok()) {
        fail("bin usage candidate build failed: "
             + candidate_request.error().to_string());
    }
    auto candidate_place = ingress.place(candidate_request.value());
    if (!candidate_place.ok() || candidate_place.value().placed.size() != 1) {
        fail("bin usage candidate placement failed");
    }

    const auto report = view.bin_report("bin-usage", false);
    const auto usage = view.bin_usage_report("bin-usage");
    require(usage.bin.kind == CollectionKind::Bin,
            "bin usage report should stay scoped to the bin kind");
    require(usage.bin.collection_key == "bin-usage",
            "bin usage report should preserve the bin identity");
    require(usage.bin.asset_count == report.collection.asset_count,
            "bin usage report should preserve asset count");
    require(usage.bin.clip_count == report.collection.clip_count,
            "bin usage report should preserve clip count");
    require(usage.bin.sequence_count == report.collection.sequence_count,
            "bin usage report should preserve sequence count");
    require(usage.bin.version_count == report.collection.version_count,
            "bin usage report should preserve version count");
    require(usage.bin.review_round_count == report.collection.review_round_count,
            "bin usage report should preserve review-round count");
    require(usage.bin.candidate_count == report.collection.candidate_count,
            "bin usage report should preserve candidate count");
    require(usage.bin.adopted_count == report.collection.adopted_count,
            "bin usage report should preserve adopted count");
    require(usage.assets.size() == report.assets.size(),
            "bin usage report should preserve asset summaries");
    require(usage.assets.size() == 1,
            "bin usage report should expose one shared asset summary");
    require(usage.collections.size() == 2,
            "bin usage report should expose the formal and candidate collection breakdowns");
    require_matching_collection_asset_report(usage.assets[0],
                                             report.assets[0],
                                             "bin usage report asset parity");

    const auto* formal_summary = find_collection_summary(usage.collections,
                                                         CollectionKind::Bin,
                                                         "bin-usage",
                                                         "bin-usage");
    require(formal_summary != nullptr,
            "bin usage report should include the formal bin collection summary");
    require(formal_summary->asset_count == 1,
            "formal bin summary should preserve the shared asset count");
    require(formal_summary->clip_count == 1,
            "formal bin summary should isolate the adopted clip");
    require(formal_summary->sequence_count == 1,
            "formal bin summary should isolate the adopted sequence");
    require(formal_summary->version_count == 1,
            "formal bin summary should preserve the adopted version binding");
    require(formal_summary->review_round_count == 1,
            "formal bin summary should preserve the adopted review round");
    require(formal_summary->candidate_count == 0,
            "formal bin summary should not count candidate usage");
    require(formal_summary->adopted_count == 1,
            "formal bin summary should count adopted usage");
    require(formal_summary->sites.size() == 1,
            "formal bin summary should expose one site");
    require(formal_summary->sites[0].collection_kind == CollectionKind::Bin,
            "formal bin summary should stay attached to the formal bin");
    require(formal_summary->sites[0].review_round_id == "review-adopted",
            "formal bin summary should preserve the adopted review round");

    const auto* candidate_summary = find_collection_summary(usage.collections,
                                                            CollectionKind::CandidateSet,
                                                            "cand-usage",
                                                            "bin-usage");
    require(candidate_summary != nullptr,
            "bin usage report should include the candidate-set collection summary");
    require(candidate_summary->asset_count == 1,
            "candidate summary should preserve the shared asset count");
    require(candidate_summary->clip_count == 1,
            "candidate summary should isolate the candidate clip");
    require(candidate_summary->sequence_count == 1,
            "candidate summary should isolate the candidate sequence");
    require(candidate_summary->version_count == 1,
            "candidate summary should preserve the candidate version binding");
    require(candidate_summary->review_round_count == 1,
            "candidate summary should preserve the candidate review round");
    require(candidate_summary->candidate_count == 1,
            "candidate summary should count candidate usage");
    require(candidate_summary->adopted_count == 0,
            "candidate summary should exclude adopted usage");
    require(candidate_summary->sites.size() == 1,
            "candidate summary should expose one site");
    require(candidate_summary->sites[0].collection_kind == CollectionKind::CandidateSet,
            "candidate summary should stay attached to the candidate collection");
    require(candidate_summary->sites[0].review_round_id == "review-candidate",
            "candidate summary should preserve the candidate review round");

    const auto candidate_usage =
        view.bin_usage_report("bin-usage", CollectionLaneScope::CandidateOnly);
    require(candidate_usage.bin.kind == CollectionKind::Bin,
            "candidate lane bin usage should remain bin-scoped");
    require(candidate_usage.bin.asset_count == 1,
            "candidate lane bin usage should keep the shared asset");
    require(candidate_usage.bin.clip_count == 1,
            "candidate lane bin usage should isolate the candidate clip");
    require(candidate_usage.bin.sequence_count == 1,
            "candidate lane bin usage should isolate one sequence");
    require(candidate_usage.bin.version_count == 1,
            "candidate lane bin usage should isolate one version");
    require(candidate_usage.bin.review_round_count == 1,
            "candidate lane bin usage should isolate one review round");
    require(candidate_usage.bin.candidate_count == 1,
            "candidate lane bin usage should keep candidate usage");
    require(candidate_usage.bin.adopted_count == 0,
            "candidate lane bin usage should exclude adopted usage");
    require(candidate_usage.collections.size() == 1,
            "candidate lane bin usage should expose one filtered collection");
    require(candidate_usage.collections[0].kind == CollectionKind::CandidateSet,
            "candidate lane bin usage should keep the candidate collection");
    require(candidate_usage.assets.size() == 1,
            "candidate lane bin usage should expose one filtered asset summary");
    require(candidate_usage.assets[0].candidate_count == 1,
            "candidate lane bin usage asset summary should keep candidate usage");
    require(candidate_usage.assets[0].adopted_count == 0,
            "candidate lane bin usage asset summary should exclude adopted usage");
    require(candidate_usage.assets[0].sites.size() == 1,
            "candidate lane bin usage asset summary should expose one site");
    require(candidate_usage.assets[0].sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate lane bin usage asset site should stay attached to the candidate collection");

    AssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    auto candidate_query = dimension_collection_query(CollectionKind::Bin, "bin-usage");
    candidate_query.lane_scope = CollectionLaneScope::CandidateOnly;
    const auto candidate_report = view.inspect_collection(candidate_query, false);
    require(candidate_report.collection.kind == CollectionKind::Bin,
            "candidate lane bin report should remain bin-scoped");
    require(candidate_report.collection.asset_count == 1,
            "candidate lane bin report should keep the shared asset");
    require(candidate_report.collection.clip_count == 1,
            "candidate lane bin report should isolate the candidate clip");
    require(candidate_report.collection.sequence_count == 1,
            "candidate lane bin report should isolate one sequence");
    require(candidate_report.collection.version_count == 1,
            "candidate lane bin report should isolate one version");
    require(candidate_report.collection.review_round_count == 1,
            "candidate lane bin report should isolate one review round");
    require(candidate_report.collection.candidate_count == 1,
            "candidate lane bin report should keep candidate usage");
    require(candidate_report.collection.adopted_count == 0,
            "candidate lane bin report should exclude adopted usage");
    require(candidate_report.collection.sites.size() == 1,
            "candidate lane bin report should expose one site");
    require(candidate_report.collection.sites[0].collection_kind
                == CollectionKind::CandidateSet,
            "candidate lane bin report should point at the candidate collection");
    require(candidate_report.collection.sites[0].candidate,
            "candidate lane bin report should keep candidate state");
    require(!candidate_report.collection.sites[0].adopted,
            "candidate lane bin report should clear adopted state");
    require(candidate_report.assets.size() == 1,
            "candidate lane bin report should expose one asset summary");
    const auto candidate_asset_report =
        view.collection_asset_report(candidate_query, asset_query);
    require_matching_collection_asset_report(candidate_asset_report,
                                             candidate_report.assets[0],
                                             "candidate lane asset report parity");
    const auto candidate_logs = view.collection_log(candidate_query);
    require(candidate_logs.size() == 1,
            "candidate lane bin log should isolate one placement record");
    require(candidate_logs[0].candidate,
            "candidate lane bin log should keep candidate state");
    require(!candidate_logs[0].adopted,
            "candidate lane bin log should clear adopted state");
    require(candidate_logs[0].collection_kind == CollectionKind::CandidateSet,
            "candidate lane bin log should stay attached to the candidate collection");

    auto adopted_query = dimension_collection_query(CollectionKind::Bin, "bin-usage");
    adopted_query.lane_scope = CollectionLaneScope::AdoptedOnly;
    const auto adopted_report = view.inspect_collection(adopted_query, false);
    require(adopted_report.collection.kind == CollectionKind::Bin,
            "adopted lane bin report should remain bin-scoped");
    require(adopted_report.collection.asset_count == 1,
            "adopted lane bin report should keep the shared asset");
    require(adopted_report.collection.clip_count == 1,
            "adopted lane bin report should isolate the adopted clip");
    require(adopted_report.collection.sequence_count == 1,
            "adopted lane bin report should isolate one sequence");
    require(adopted_report.collection.version_count == 1,
            "adopted lane bin report should isolate one version");
    require(adopted_report.collection.review_round_count == 1,
            "adopted lane bin report should isolate one review round");
    require(adopted_report.collection.candidate_count == 0,
            "adopted lane bin report should exclude candidate usage");
    require(adopted_report.collection.adopted_count == 1,
            "adopted lane bin report should keep adopted usage");
    require(adopted_report.collection.sites.size() == 1,
            "adopted lane bin report should expose one site");
    require(adopted_report.collection.sites[0].collection_kind
                == CollectionKind::Bin,
            "adopted lane bin report should stay attached to the formal bin");
    require(!adopted_report.collection.sites[0].candidate,
            "adopted lane bin report should clear candidate state");
    require(adopted_report.collection.sites[0].adopted,
            "adopted lane bin report should keep adopted state");
    require(adopted_report.assets.size() == 1,
            "adopted lane bin report should expose one asset summary");
    const auto adopted_asset_report =
        view.collection_asset_report(adopted_query, asset_query);
    require_matching_collection_asset_report(adopted_asset_report,
                                             adopted_report.assets[0],
                                             "adopted lane asset report parity");
    const auto adopted_logs = view.collection_log(adopted_query);
    require(adopted_logs.size() == 1,
            "adopted lane bin log should isolate one placement record");
    require(!adopted_logs[0].candidate,
            "adopted lane bin log should clear candidate state");
    require(adopted_logs[0].adopted,
            "adopted lane bin log should keep adopted state");
    require(adopted_logs[0].collection_kind == CollectionKind::Bin,
            "adopted lane bin log should stay attached to the formal bin");

    const auto adopted_usage =
        view.bin_usage_report("bin-usage", CollectionLaneScope::AdoptedOnly);
    require(adopted_usage.bin.kind == CollectionKind::Bin,
            "adopted lane bin usage should remain bin-scoped");
    require(adopted_usage.bin.asset_count == 1,
            "adopted lane bin usage should keep the shared asset");
    require(adopted_usage.bin.clip_count == 1,
            "adopted lane bin usage should isolate the adopted clip");
    require(adopted_usage.bin.sequence_count == 1,
            "adopted lane bin usage should isolate one sequence");
    require(adopted_usage.bin.version_count == 1,
            "adopted lane bin usage should isolate one version");
    require(adopted_usage.bin.review_round_count == 1,
            "adopted lane bin usage should isolate one review round");
    require(adopted_usage.bin.candidate_count == 0,
            "adopted lane bin usage should exclude candidate usage");
    require(adopted_usage.bin.adopted_count == 1,
            "adopted lane bin usage should keep adopted usage");
    require(adopted_usage.collections.size() == 1,
            "adopted lane bin usage should expose one filtered collection");
    require(adopted_usage.collections[0].kind == CollectionKind::Bin,
            "adopted lane bin usage should keep the formal bin collection");
    require(adopted_usage.assets.size() == 1,
            "adopted lane bin usage should expose one filtered asset summary");
    require(adopted_usage.assets[0].candidate_count == 0,
            "adopted lane bin usage asset summary should exclude candidate usage");
    require(adopted_usage.assets[0].adopted_count == 1,
            "adopted lane bin usage asset summary should keep adopted usage");
    require(adopted_usage.assets[0].sites.size() == 1,
            "adopted lane bin usage asset summary should expose one site");
    require(adopted_usage.assets[0].sites[0].collection_kind == CollectionKind::Bin,
            "adopted lane bin usage asset site should stay attached to the formal bin");
}

void assert_nested_sequence_collection_report_reentry() {
    SequenceSettings settings;
    settings.name = "Nested Sequence Source";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence nested_source(settings);
    settings.name = "Nested Collection Source";
    Sequence source_sequence(settings);
    settings.name = "Nested Collection Target";
    Sequence target_sequence(settings);

    AssetIngress ingress;

    CollectionPlacementBuilder nested_seed_builder;
    nested_seed_builder.set_bin_collection("bin-nested-seed", "Nested Seed");
    auto nested_seed_add = nested_seed_builder.add_asset(
        make_video_asset("Nested Seed", "F:/media/nested_seed_source.mov"));
    if (!nested_seed_add.ok()) {
        fail("nested seed add failed: " + nested_seed_add.error().to_string());
    }
    auto nested_seed_place = ingress.place(build_request(nested_seed_builder, nested_source));
    if (!nested_seed_place.ok() || nested_seed_place.value().placed.size() != 1) {
        fail("nested seed placement failed");
    }

    CollectionPlacementBuilder source_builder;
    source_builder.set_bin_collection("bin-nested", "Nested Bin");
    auto nested_add = source_builder.add_nested_sequence(nested_source);
    if (!nested_add.ok()) {
        fail("nested sequence source add failed: " + nested_add.error().to_string());
    }
    auto source_place = ingress.place(build_request(source_builder, source_sequence));
    if (!source_place.ok() || source_place.value().placed.size() != 1) {
        fail("nested sequence source placement failed");
    }

    CollectionReferenceView view(ingress);
    const auto report = view.bin_collection_report("bin-nested");
    require(report.collection.asset_count == 1,
            "nested sequence report should expose one asset");
    require(report.collection.clip_count == 1,
            "nested sequence report should expose one clip");
    require(report.assets.size() == 1,
            "nested sequence report should expose one asset summary");
    require(report.assets[0].sites.size() == 1,
            "nested sequence report should expose one site");
    require(report.assets[0].sites[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence report should preserve nested-sequence content kind");
    require(report.assets[0].sites[0].source_path
                == "sequence://" + std::to_string(nested_source.uid()),
            "nested sequence report should expose the nested source path");

    AssetReferenceQuery nested_asset_key_query;
    nested_asset_key_query.asset_key =
        "sequence:" + std::to_string(nested_source.uid());
    const auto nested_asset_report =
        view.bin_collection_asset_report("bin-nested", nested_asset_key_query);
    require_matching_collection_asset_report(nested_asset_report,
                                             report.assets[0],
                                             "nested sequence asset-key helper parity");

    const auto nested_exact_asset_report =
        view.exact_collection_asset_report(CollectionKind::Bin,
                                           {},
                                           "bin-nested",
                                           nested_asset_key_query);
    require_matching_collection_asset_report(nested_exact_asset_report,
                                             report.assets[0],
                                             "nested sequence exact asset-key parity");

    const auto nested_bin_query =
        dimension_collection_query(CollectionKind::Bin, "bin-nested");
    const auto nested_generic_asset_report =
        view.collection_asset_report(nested_bin_query, nested_asset_key_query);
    require_matching_collection_asset_report(nested_generic_asset_report,
                                             report.assets[0],
                                             "nested sequence generic asset-key parity");

    const auto nested_direct_asset_report =
        view.inspect_asset(nested_asset_key_query);
    require(nested_direct_asset_report.asset_key == report.assets[0].asset_key,
            "nested sequence direct asset-key lookup should preserve the asset key");
    require(nested_direct_asset_report.source_path == report.assets[0].source_path,
            "nested sequence direct asset-key lookup should preserve the source path");
    require(nested_direct_asset_report.sites.size() == report.assets[0].sites.size(),
            "nested sequence direct asset-key lookup should expose one site");
    require(nested_direct_asset_report.sites[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence direct asset-key lookup should preserve content kind");

    AssetReferenceQuery nested_source_query;
    nested_source_query.source_path = "sequence://" + std::to_string(nested_source.uid());
    const auto nested_source_asset_report =
        view.bin_collection_asset_report("bin-nested", nested_source_query);
    require_matching_collection_asset_report(nested_source_asset_report,
                                             report.assets[0],
                                             "nested sequence source-path helper parity");

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    if (!import_add.ok()) {
        fail("nested sequence collection report import failed: "
             + import_add.error().to_string());
    }

    BatchPlacementRequest import_request = build_request(import_builder, target_sequence);
    require_single_item(import_request, CollectionKind::Bin);
    require(import_request.items[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence import should preserve nested-sequence content kind");
    require(import_request.items[0].identity.asset_key
                == "sequence:" + std::to_string(nested_source.uid()),
            "nested sequence import should preserve the nested asset key");
    require(import_request.items[0].identity.source_path
                == "sequence://" + std::to_string(nested_source.uid()),
            "nested sequence import should preserve the nested source path");

    auto import_preflight = ingress.preflight(import_request);
    if (!import_preflight.ok()) {
        fail("nested sequence import preflight failed: "
             + import_preflight.error().to_string());
    }
    require(import_preflight.value().accepted,
            "nested sequence import preflight should accept nested reentry");
    require(import_preflight.value().items.size() == 1,
            "nested sequence import preflight should report one item");
    require(import_preflight.value().items[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence import preflight should preserve content kind");
    require(import_preflight.value().items[0].resolved_media_path
                == "sequence://" + std::to_string(nested_source.uid()),
            "nested sequence import preflight should resolve the nested source path");

    auto import_place = ingress.place(import_request);
    if (!import_place.ok() || import_place.value().placed.size() != 1) {
        fail("nested sequence import placement failed");
    }
    require(import_place.value().placed[0].content_kind
                == PlacementContentKind::NestedSequence,
            "nested sequence import placement should preserve content kind");
    require(import_place.value().placed[0].source_sequence_uid == nested_source.uid(),
            "nested sequence import placement should preserve source sequence uid");
}

void assert_reflux_nested_sequence_round_trip_preserves_structured_state() {
    Sequence source_sequence(make_sequence_settings("Reflux Source Sequence"));
    Sequence target_sequence(make_sequence_settings("Reflux Target Sequence"));
    Sequence imported_sequence(make_sequence_settings("Reflux Imported Sequence"));

    AssetIngress ingress;
    const auto register_source = ingress.register_sequence(source_sequence);
    require(register_source.ok(),
            "reflux nested-sequence test should register the source sequence");
    CollectionReferenceView view(ingress);

    CollectionPlacementBuilder builder;
    builder.set_reflux_collection("reflux-roundtrip", "Reflux Round Trip", "bin-reflux");
    EditabilitySpec reflux_spec;
    reflux_spec.spec_name = "reflux-sequence";
    reflux_spec.spec_revision = "r1";
    reflux_spec.width = 1920;
    reflux_spec.height = 1080;
    reflux_spec.frame_rate = Rational(24, 1);
    builder.set_spec_defaults(reflux_spec);
    auto add_nested = builder.add_nested_sequence(source_sequence);
    require(add_nested.ok(),
            "reflux nested-sequence builder should accept the source sequence");

    const auto placed = ingress.place(build_request(builder, target_sequence));
    require(placed.ok() && placed.value().placed.size() == 1,
            "reflux nested-sequence placement should place one item");
    require(placed.value().placed[0].content_kind == PlacementContentKind::NestedSequence,
            "reflux nested-sequence placement should preserve nested-sequence content kind");
    require(placed.value().placed[0].is_reflux,
            "reflux nested-sequence placement should preserve reflux state");

    const auto report =
        view.reflux_collection_report("reflux-roundtrip", "bin-reflux");
    require(report.collection.asset_count == 1,
            "reflux nested-sequence report should expose one asset");
    require(report.collection.clip_count == 1,
            "reflux nested-sequence report should expose one clip");
    require(report.collection.sites.size() == 1,
            "reflux nested-sequence report should expose one collection site");
    require(report.collection.sites[0].content_kind == PlacementContentKind::NestedSequence,
            "reflux nested-sequence report should preserve nested-sequence site kind");
    require(report.collection.sites[0].is_reflux,
            "reflux nested-sequence report should preserve reflux state on collection sites");
    require(report.assets.size() == 1,
            "reflux nested-sequence report should expose one asset summary");
    require(report.assets[0].sites.size() == 1,
            "reflux nested-sequence asset summary should expose one site");
    require(report.assets[0].sites[0].is_reflux,
            "reflux nested-sequence asset summary should preserve reflux state");
    require(report.journal.size() == 1,
            "reflux nested-sequence report should expose one journal entry");
    require(report.journal[0].is_reflux,
            "reflux nested-sequence journal should preserve reflux state");
    require(report.journal[0].note == "validated_reflux",
            "reflux nested-sequence journal should preserve the reflux note");

    CollectionPlacementBuilder import_builder;
    auto import_add = import_builder.add_collection_report(report);
    require(import_add.ok(),
            "reflux nested-sequence import should accept the collection report");
    BatchPlacementRequest import_request = build_request(import_builder, imported_sequence);
    require(import_request.items.size() == 1,
            "reflux nested-sequence import request should expose one item");
    require(import_request.items[0].content_kind == PlacementContentKind::NestedSequence,
            "reflux nested-sequence import request should preserve nested-sequence content kind");
    require(import_request.items[0].is_reflux,
            "reflux nested-sequence import request should preserve reflux state");

    const auto imported_place = ingress.place(import_request);
    require(imported_place.ok() && imported_place.value().placed.size() == 1,
            "reflux nested-sequence import placement should place one item");
    require(imported_place.value().placed[0].is_reflux,
            "reflux nested-sequence import placement should preserve reflux state");

    const auto imported_logs = view.batch_log(imported_place.value().batch_id);
    require(imported_logs.size() == 1,
            "reflux nested-sequence import should expose one batch log entry");
    require(imported_logs[0].is_reflux,
            "reflux nested-sequence import log should preserve reflux state");
}

void assert_formal_collection_reentry_keeps_required_binding_when_batch_binding_is_dropped() {
    SequenceSettings settings;
    settings.name = "Formal Collection Binding Source";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence source_sequence(settings);
    settings.name = "Formal Collection Binding Target";
    Sequence target_sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    AssetInfo version_asset =
        make_video_asset("Version Hero", "F:/media/formal_version_reentry.mov");
    CollectionPlacementBuilder version_builder;
    version_builder.set_version_collection("v7", 7, "Version 7", "bin-formal");
    auto version_add = version_builder.add_asset(version_asset);
    if (!version_add.ok()) {
        fail("formal version source add failed: "
             + version_add.error().to_string());
    }

    CollectionPlacementBuildOptions version_options;
    version_options.sequence = &source_sequence;
    version_options.mode = PlacementMode::Append;
    version_options.sequence_version_id = "cut-formal-v7";
    auto version_request = version_builder.build(version_options);
    if (!version_request.ok()) {
        fail("formal version source build failed: "
             + version_request.error().to_string());
    }
    auto version_place = ingress.place(version_request.value());
    if (!version_place.ok() || version_place.value().placed.size() != 1) {
        fail("formal version source placement failed");
    }

    CollectionPlacementReport version_report =
        view.exact_collection_report(CollectionKind::VersionSet,
                                     "v7",
                                     "bin-formal");
    require(version_report.assets.size() == 1,
            "formal version report should expose one asset summary");
    require(version_report.collection.version_order == 7,
            "formal version report should preserve the collection version order");

    CollectionPlacementBuilder version_import_builder;
    CollectionReferenceImportOptions strip_version_binding;
    strip_version_binding.preserve_version_binding = false;
    auto version_import_add =
        version_import_builder.add_collection_report(version_report,
                                                    strip_version_binding);
    if (!version_import_add.ok()) {
        fail("formal version import without batch binding failed: "
             + version_import_add.error().to_string());
    }

    BatchPlacementRequest version_import_request =
        build_request(version_import_builder, target_sequence);
    require_single_item(version_import_request, CollectionKind::VersionSet);
    require(version_import_request.items[0].grouping.version_id == "v7",
            "formal version import should keep the collection version id");
    require(version_import_request.items[0].grouping.version_order == 7,
            "formal version import should keep the collection version order");

    AssetInfo review_asset =
        make_video_asset("Review Hero", "F:/media/formal_review_reentry.mov");
    CollectionPlacementBuilder review_builder;
    review_builder.set_review_round_collection("review-77",
                                               "Review 77",
                                               "bin-formal");
    auto review_add = review_builder.add_asset(review_asset);
    if (!review_add.ok()) {
        fail("formal review-round source add failed: "
             + review_add.error().to_string());
    }

    CollectionPlacementBuildOptions review_options;
    review_options.sequence = &source_sequence;
    review_options.mode = PlacementMode::Append;
    review_options.review_round_id = "batch-review-77";
    auto review_request = review_builder.build(review_options);
    if (!review_request.ok()) {
        fail("formal review-round source build failed: "
             + review_request.error().to_string());
    }
    auto review_place = ingress.place(review_request.value());
    if (!review_place.ok() || review_place.value().placed.size() != 1) {
        fail("formal review-round source placement failed");
    }

    CollectionPlacementReport review_report =
        view.exact_collection_report(CollectionKind::ReviewRound,
                                     "review-77",
                                     "bin-formal");
    require(review_report.assets.size() == 1,
            "formal review-round report should expose one asset summary");

    CollectionPlacementBuilder review_import_builder;
    CollectionReferenceImportOptions strip_review_binding;
    strip_review_binding.preserve_review_round = false;
    auto review_import_add =
        review_import_builder.add_collection_report(review_report,
                                                    strip_review_binding);
    if (!review_import_add.ok()) {
        fail("formal review-round import without batch binding failed: "
             + review_import_add.error().to_string());
    }

    BatchPlacementRequest review_import_request =
        build_request(review_import_builder, target_sequence);
    require_single_item(review_import_request, CollectionKind::ReviewRound);
    require(review_import_request.items[0].grouping.review_round_id == "review-77",
            "formal review-round import should keep the collection review-round id");
}

void assert_bin_group_exact_collection_report() {
    SequenceSettings settings;
    settings.name = "Bin Group Exact Collection";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence sequence(settings);
    AssetIngress ingress;

    CollectionPlacementBuilder bin_group_builder;
    bin_group_builder.set_bin_group_collection("grp-hero", "Hero Group", "bin-plates");
    auto bin_group_add =
        bin_group_builder.add_asset(make_video_asset("Hero Group", "F:/media/group_exact.mov"));
    if (!bin_group_add.ok()) {
        fail("bin-group exact source add failed: "
             + bin_group_add.error().to_string());
    }

    BatchPlacementRequest bin_group_request = build_request(bin_group_builder, sequence);
    auto bin_group_place = ingress.place(bin_group_request);
    if (!bin_group_place.ok() || bin_group_place.value().placed.size() != 1) {
        fail("bin-group exact source placement failed");
    }

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("grp-hero",
                                               "Hero Group Candidates",
                                               "bin-plates");
    auto candidate_add =
        candidate_builder.add_asset(make_video_asset("Hero Candidate",
                                                     "F:/media/group_exact_candidate.mov"));
    if (!candidate_add.ok()) {
        fail("bin-group exact candidate add failed: "
             + candidate_add.error().to_string());
    }

    BatchPlacementRequest candidate_request = build_request(candidate_builder, sequence);
    auto candidate_place = ingress.place(candidate_request);
    if (!candidate_place.ok() || candidate_place.value().placed.size() != 1) {
        fail("bin-group exact candidate placement failed");
    }

    CollectionReferenceView view(ingress);

    CollectionReferenceQuery ambiguous_query;
    ambiguous_query.collection_key = "grp-hero";
    ambiguous_query.source_bin_id = "bin-plates";
    CollectionPlacementReport ambiguous_report =
        view.inspect_collection(ambiguous_query);
    require(ambiguous_report.collection.asset_count == 2,
            "ambiguous collection-key report should include both matching collections");
    require(ambiguous_report.collection.clip_count == 2,
            "ambiguous collection-key report should include both matching clips");

    CollectionPlacementReport exact_report =
        view.bin_group_collection_report("grp-hero", "bin-plates");
    require(exact_report.collection.kind == CollectionKind::BinGroup,
            "bin-group exact report should preserve the bin-group kind");
    require(exact_report.collection.collection_key == "grp-hero",
            "bin-group exact report should preserve the collection key");
    require(exact_report.collection.source_bin_id == "bin-plates",
            "bin-group exact report should preserve the source bin");
    require(exact_report.collection.asset_count == 1,
            "bin-group exact report should isolate one asset");
    require(exact_report.collection.clip_count == 1,
            "bin-group exact report should isolate one clip");
    require(exact_report.assets.size() == 1,
            "bin-group exact report should expose one asset summary");
    require(exact_report.journal.size() == 1,
            "bin-group exact report should expose one journal entry");
    require(exact_report.collection.sites.size() == 1,
            "bin-group exact report should expose one reference site");
    require(exact_report.collection.sites[0].collection_kind == CollectionKind::BinGroup,
            "bin-group exact report should exclude non-bin-group sites");
    require(exact_report.collection.sites[0].origin_group_id == "grp-hero",
            "bin-group exact report should preserve the origin group id");

    CollectionPlacementReport dimension_report =
        view.bin_group_report("grp-hero", "bin-plates");
    require_matching_collection_report(dimension_report,
                                       exact_report,
                                       "bin-group dimension report should exclude candidate sets");
}

void assert_exact_collection_reports_cover_formal_collection_kinds() {
    SequenceSettings settings;
    settings.name = "Exact Collection Kind Coverage";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence sequence(settings);
    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    struct Case {
        CollectionKind kind;
        std::string collection_key;
        std::string source_bin_id;
        std::vector<std::string> tags;
        bool reflux = false;
        bool candidate_only = false;
        bool adopted = true;
    };

    const std::vector<Case> cases = {
        {CollectionKind::Bin, {}, "bin-formal"},
        {CollectionKind::CandidateSet, "cand-formal", "bin-formal", {}, false, true, false},
        {CollectionKind::ShootingDay, "day-12", "bin-formal"},
        {CollectionKind::CameraAngle, "cam-a", "bin-formal"},
        {CollectionKind::Character, "hero", "bin-formal"},
        {CollectionKind::VersionSet, "v12", "bin-formal"},
        {CollectionKind::TagSet, "hero,select", "bin-formal", {"select", "hero"}},
        {CollectionKind::ReviewRound, "review-12", "bin-formal"},
        {CollectionKind::Reflux, "reflux-12", "bin-formal", {}, true},
    };

    size_t index = 0;
    for (const auto& test_case : cases) {
        CollectionRef collection = make_collection(test_case.kind,
                                                   test_case.collection_key,
                                                   "Formal Collection",
                                                   test_case.source_bin_id);
        PlacementItem item = make_video_item(StableId::generate(),
                                             "asset-kind-" + std::to_string(index),
                                             "Kind " + std::to_string(index),
                                             "F:/media/exact_kind_" + std::to_string(index) + ".mov",
                                             {},
                                             std::move(collection),
                                             test_case.kind == CollectionKind::CandidateSet
                                                 ? "group-candidate"
                                                 : "group-formal",
                                             "Formal Group",
                                             test_case.kind == CollectionKind::ShootingDay
                                                 ? test_case.collection_key
                                                 : "day-formal",
                                             test_case.kind == CollectionKind::CameraAngle
                                                 ? test_case.collection_key
                                                 : "cam-formal",
                                             test_case.kind == CollectionKind::Character
                                                 ? test_case.collection_key
                                                 : "character-formal",
                                             test_case.kind == CollectionKind::VersionSet
                                                 ? test_case.collection_key
                                                 : "version-formal",
                                             test_case.kind == CollectionKind::VersionSet ? 12 : 0,
                                             test_case.kind == CollectionKind::ReviewRound
                                                 ? test_case.collection_key
                                                 : "review-formal",
                                             test_case.tags,
                                             test_case.candidate_only,
                                             test_case.adopted);
        item.is_reflux = test_case.reflux;
        if (test_case.kind == CollectionKind::Reflux) {
            item.spec.spec_name = "reflux-spec";
            item.spec.spec_revision = "r1";
        }

        BatchPlacementRequest request;
        request.sequence = &sequence;
        request.items.push_back(std::move(item));

        auto place = ingress.place(request);
        if (!place.ok() || place.value().placed.size() != 1) {
            fail("exact collection kind placement failed");
        }

        const auto report = view.exact_collection_report(test_case.kind,
                                                         test_case.collection_key,
                                                         test_case.source_bin_id);
        const std::string exact_context =
            "exact collection kind case[" + std::to_string(index) + "]";
        require(report.collection.kind == test_case.kind,
                exact_context + " should preserve the requested kind");
        require(report.collection.asset_count == 1,
                exact_context + " should isolate one asset");
        require(report.collection.clip_count == 1,
                exact_context + " should isolate one clip");
        require(report.assets.size() == 1,
                exact_context + " should expose one asset summary");
        require(report.journal.size() == 1,
                exact_context + " should expose one journal entry");
        require(report.collection.sites.size() == 1,
                exact_context + " should expose one collection site");
        require(report.collection.sites[0].collection_kind == test_case.kind,
                exact_context + " should stay bound to the requested kind");
        ++index;
    }

    const auto bin_report = view.exact_collection_report(CollectionKind::Bin, {}, "bin-formal");
    require(bin_report.collection.collection_key == "bin-formal",
            "bin exact report should derive the collection key from the source bin");
}

void assert_named_collection_helpers_match_query_parity() {
    SequenceSettings settings;
    settings.name = "Named Collection Helper Parity";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence sequence(settings);
    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    struct ExactCase {
        CollectionKind kind;
        std::string collection_key;
        std::string source_bin_id;
        std::vector<std::string> tags;
        i32 version_order = 0;
        bool reflux = false;
    };

    const std::vector<ExactCase> exact_cases = {
        {CollectionKind::Bin, {}, "bin-helper"},
        {CollectionKind::BinGroup, "grp-helper", "bin-helper"},
        {CollectionKind::CandidateSet, "cand-helper", "bin-helper"},
        {CollectionKind::ShootingDay, "day-helper", "bin-helper"},
        {CollectionKind::CameraAngle, "cam-helper", "bin-helper"},
        {CollectionKind::Character, "hero-helper", "bin-helper"},
        {CollectionKind::VersionSet, "v-helper", "bin-helper", {}, 4},
        {CollectionKind::TagSet, "hero,select", "bin-helper", {"select", "hero"}},
        {CollectionKind::ReviewRound, "review-helper", "bin-helper"},
        {CollectionKind::Reflux, "reflux-helper", "bin-helper", {}, 0, true},
    };

    size_t exact_index = 0;
    for (const auto& test_case : exact_cases) {
        const std::string path =
            "F:/media/named_exact_helper_" + std::to_string(exact_index) + ".mov";
        AssetInfo asset = make_video_asset("Named Exact " + std::to_string(exact_index), path);

        CollectionPlacementBuilder builder;
        switch (test_case.kind) {
        case CollectionKind::Bin:
            builder.set_bin_collection(test_case.source_bin_id, "Helper Bin");
            break;
        case CollectionKind::BinGroup:
            builder.set_bin_group_collection(test_case.collection_key,
                                             "Helper Group",
                                             test_case.source_bin_id);
            break;
        case CollectionKind::CandidateSet:
            builder.set_candidate_collection(test_case.collection_key,
                                             "Helper Candidate",
                                             test_case.source_bin_id);
            break;
        case CollectionKind::ShootingDay:
            builder.set_shooting_day_collection(test_case.collection_key,
                                                "Helper Day",
                                                test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            builder.set_camera_angle_collection(test_case.collection_key,
                                                "Helper Camera",
                                                test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            builder.set_character_collection(test_case.collection_key,
                                             "Helper Character",
                                             test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            builder.set_version_collection(test_case.collection_key,
                                           test_case.version_order,
                                           "Helper Version",
                                           test_case.source_bin_id);
            break;
        case CollectionKind::TagSet:
            builder.set_tag_collection(test_case.tags,
                                       "Helper Tag",
                                       test_case.source_bin_id);
            break;
        case CollectionKind::ReviewRound:
            builder.set_review_round_collection(test_case.collection_key,
                                                "Helper Review",
                                                test_case.source_bin_id);
            break;
        case CollectionKind::Reflux: {
            builder.set_reflux_collection(test_case.collection_key,
                                          "Helper Reflux",
                                          test_case.source_bin_id);
            EditabilitySpec spec;
            spec.spec_name = "reflux-spec";
            spec.spec_revision = "r1";
            spec.width = 1920;
            spec.height = 1080;
            spec.frame_rate = Rational(24, 1);
            builder.set_spec_defaults(spec);
            break;
        }
        default:
            fail("unexpected exact helper parity kind");
        }

        auto add_result = builder.add_asset(asset);
        if (!add_result.ok()) {
            fail("named exact helper add failed: " + add_result.error().to_string());
        }

        BatchPlacementRequest request = build_request(builder, sequence);
        auto place = ingress.place(request);
        if (!place.ok() || place.value().placed.size() != 1) {
            fail("named exact helper placement failed");
        }

        AssetReferenceQuery asset_query;
        asset_query.asset_id = asset.id;

        CollectionPlacementReport helper_report;
        CollectionAssetReferenceSummary helper_asset_report;
        std::vector<PlacementLogEntry> helper_log;
        switch (test_case.kind) {
        case CollectionKind::Bin:
            helper_report = view.bin_collection_report(test_case.source_bin_id);
            helper_asset_report =
                view.bin_collection_asset_report(test_case.source_bin_id, asset_query);
            helper_log = view.bin_collection_log(test_case.source_bin_id);
            break;
        case CollectionKind::BinGroup:
            helper_report = view.bin_group_collection_report(test_case.collection_key,
                                                             test_case.source_bin_id);
            helper_asset_report =
                view.bin_group_collection_asset_report(test_case.collection_key,
                                                       test_case.source_bin_id,
                                                       asset_query);
            helper_log = view.bin_group_collection_log(test_case.collection_key,
                                                       test_case.source_bin_id);
            break;
        case CollectionKind::CandidateSet:
            helper_report = view.candidate_collection_report(test_case.collection_key,
                                                             test_case.source_bin_id);
            helper_asset_report =
                view.candidate_collection_asset_report(test_case.collection_key,
                                                       test_case.source_bin_id,
                                                       asset_query);
            helper_log = view.candidate_collection_log(test_case.collection_key,
                                                       test_case.source_bin_id);
            break;
        case CollectionKind::ShootingDay:
            helper_report = view.shooting_day_collection_report(test_case.collection_key,
                                                                test_case.source_bin_id);
            helper_asset_report =
                view.shooting_day_collection_asset_report(test_case.collection_key,
                                                          test_case.source_bin_id,
                                                          asset_query);
            helper_log = view.shooting_day_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            helper_report = view.camera_angle_collection_report(test_case.collection_key,
                                                                test_case.source_bin_id);
            helper_asset_report =
                view.camera_angle_collection_asset_report(test_case.collection_key,
                                                          test_case.source_bin_id,
                                                          asset_query);
            helper_log = view.camera_angle_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            helper_report = view.character_collection_report(test_case.collection_key,
                                                             test_case.source_bin_id);
            helper_asset_report =
                view.character_collection_asset_report(test_case.collection_key,
                                                       test_case.source_bin_id,
                                                       asset_query);
            helper_log = view.character_collection_log(test_case.collection_key,
                                                       test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            helper_report = view.version_collection_report(test_case.collection_key,
                                                           test_case.source_bin_id);
            helper_asset_report =
                view.version_collection_asset_report(test_case.collection_key,
                                                     test_case.source_bin_id,
                                                     asset_query);
            helper_log = view.version_collection_log(test_case.collection_key,
                                                     test_case.source_bin_id);
            break;
        case CollectionKind::TagSet:
            helper_report = view.tag_collection_report(test_case.tags,
                                                       test_case.source_bin_id);
            helper_asset_report =
                view.tag_collection_asset_report(test_case.tags,
                                                 test_case.source_bin_id,
                                                 asset_query);
            helper_log = view.tag_collection_log(test_case.tags,
                                                 test_case.source_bin_id);
            break;
        case CollectionKind::ReviewRound:
            helper_report = view.review_round_collection_report(test_case.collection_key,
                                                                test_case.source_bin_id);
            helper_asset_report =
                view.review_round_collection_asset_report(test_case.collection_key,
                                                          test_case.source_bin_id,
                                                          asset_query);
            helper_log = view.review_round_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::Reflux:
            helper_report = view.reflux_collection_report(test_case.collection_key,
                                                          test_case.source_bin_id);
            helper_asset_report =
                view.reflux_collection_asset_report(test_case.collection_key,
                                                    test_case.source_bin_id,
                                                    asset_query);
            helper_log = view.reflux_collection_log(test_case.collection_key,
                                                    test_case.source_bin_id);
            break;
        default:
            fail("unexpected exact helper parity accessor");
        }

        const auto generic_report =
            view.exact_collection_report(test_case.kind,
                                         test_case.collection_key,
                                         test_case.source_bin_id);
        require_matching_collection_report(helper_report,
                                           generic_report,
                                           "named exact report parity");

        const auto generic_asset_report =
            view.exact_collection_asset_report(test_case.kind,
                                               test_case.collection_key,
                                               test_case.source_bin_id,
                                               asset_query);
        require_matching_collection_asset_report(helper_asset_report,
                                                 generic_asset_report,
                                                 "named exact asset parity");
        const auto generic_log =
            view.exact_collection_log(test_case.kind,
                                      test_case.collection_key,
                                      test_case.source_bin_id);
        require_matching_log_entries(helper_log,
                                     generic_log,
                                     "named exact log parity");
        ++exact_index;
    }

    struct DimensionCase {
        CollectionKind kind;
        std::string collection_key;
        std::string source_bin_id;
        std::string tag;
        i32 version_order = 0;
    };

    const std::vector<DimensionCase> dimension_cases = {
        {CollectionKind::Bin, {}, "bin-dimension"},
        {CollectionKind::BinGroup, "grp-dimension", "bin-dimension"},
        {CollectionKind::ShootingDay, "day-dimension", "bin-dimension"},
        {CollectionKind::CameraAngle, "cam-dimension", "bin-dimension"},
        {CollectionKind::Character, "hero-dimension", "bin-dimension"},
        {CollectionKind::VersionSet, "v-dimension", "bin-dimension", {}, 7},
        {CollectionKind::TagSet, "hero,select", "bin-dimension", "select"},
    };

    size_t dimension_index = 0;
    for (const auto& test_case : dimension_cases) {
        const std::string path =
            "F:/media/named_dimension_helper_" + std::to_string(dimension_index) + ".mov";
        AssetInfo asset =
            make_video_asset("Named Dimension " + std::to_string(dimension_index), path);

        CollectionPlacementBuilder builder;
        switch (test_case.kind) {
        case CollectionKind::Bin:
            builder.set_bin_collection(test_case.source_bin_id, "Dimension Bin");
            break;
        case CollectionKind::BinGroup:
            builder.set_bin_group_collection(test_case.collection_key,
                                             "Dimension Group",
                                             test_case.source_bin_id);
            break;
        case CollectionKind::ShootingDay:
            builder.set_shooting_day_collection(test_case.collection_key,
                                                "Dimension Day",
                                                test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            builder.set_camera_angle_collection(test_case.collection_key,
                                                "Dimension Camera",
                                                test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            builder.set_character_collection(test_case.collection_key,
                                             "Dimension Character",
                                             test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            builder.set_version_collection(test_case.collection_key,
                                           test_case.version_order,
                                           "Dimension Version",
                                           test_case.source_bin_id);
            break;
        case CollectionKind::TagSet:
            builder.set_tag_collection({"hero", test_case.tag},
                                       "Dimension Tag",
                                       test_case.source_bin_id);
            break;
        default:
            fail("unexpected dimension helper parity kind");
        }

        auto add_result = builder.add_asset(asset);
        if (!add_result.ok()) {
            fail("named dimension helper add failed: "
                 + add_result.error().to_string());
        }

        BatchPlacementRequest request = build_request(builder, sequence);
        auto place = ingress.place(request);
        if (!place.ok() || place.value().placed.size() != 1) {
            fail("named dimension helper placement failed");
        }

        AssetReferenceQuery asset_query;
        asset_query.asset_id = asset.id;

        CollectionReferenceQuery dimension_query;
        CollectionPlacementReport helper_report;
        CollectionAssetReferenceSummary helper_asset_report;
        std::vector<PlacementLogEntry> helper_log;
        switch (test_case.kind) {
        case CollectionKind::Bin:
            dimension_query =
                dimension_collection_query(CollectionKind::Bin,
                                           test_case.source_bin_id);
            helper_report = view.bin_report(test_case.source_bin_id);
            helper_asset_report = view.bin_asset_report(test_case.source_bin_id,
                                                        asset_query);
            helper_log = view.bin_collection_log(test_case.source_bin_id);
            break;
        case CollectionKind::BinGroup:
            dimension_query =
                dimension_collection_query(CollectionKind::BinGroup,
                                           test_case.source_bin_id,
                                           test_case.collection_key);
            helper_report = view.bin_group_report(test_case.collection_key,
                                                  test_case.source_bin_id);
            helper_asset_report = view.bin_group_asset_report(test_case.collection_key,
                                                              test_case.source_bin_id,
                                                              asset_query);
            helper_log = view.bin_group_collection_log(test_case.collection_key,
                                                       test_case.source_bin_id);
            break;
        case CollectionKind::ShootingDay:
            dimension_query =
                dimension_collection_query(CollectionKind::ShootingDay,
                                           test_case.source_bin_id,
                                           {},
                                           test_case.collection_key);
            helper_report = view.shooting_day_report(test_case.collection_key,
                                                     test_case.source_bin_id);
            helper_asset_report =
                view.shooting_day_asset_report(test_case.collection_key,
                                               test_case.source_bin_id,
                                               asset_query);
            helper_log = view.shooting_day_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::CameraAngle:
            dimension_query =
                dimension_collection_query(CollectionKind::CameraAngle,
                                           test_case.source_bin_id,
                                           {},
                                           {},
                                           test_case.collection_key);
            helper_report = view.camera_angle_report(test_case.collection_key,
                                                     test_case.source_bin_id);
            helper_asset_report =
                view.camera_angle_asset_report(test_case.collection_key,
                                               test_case.source_bin_id,
                                               asset_query);
            helper_log = view.camera_angle_collection_log(test_case.collection_key,
                                                          test_case.source_bin_id);
            break;
        case CollectionKind::Character:
            dimension_query =
                dimension_collection_query(CollectionKind::Character,
                                           test_case.source_bin_id,
                                           {},
                                           {},
                                           {},
                                           test_case.collection_key);
            helper_report = view.character_report(test_case.collection_key,
                                                  test_case.source_bin_id);
            helper_asset_report =
                view.character_asset_report(test_case.collection_key,
                                            test_case.source_bin_id,
                                            asset_query);
            helper_log = view.character_collection_log(test_case.collection_key,
                                                       test_case.source_bin_id);
            break;
        case CollectionKind::VersionSet:
            dimension_query =
                dimension_collection_query(CollectionKind::VersionSet,
                                           test_case.source_bin_id,
                                           {},
                                           {},
                                           {},
                                           {},
                                           test_case.collection_key);
            helper_report = view.version_report(test_case.collection_key,
                                                test_case.source_bin_id);
            helper_asset_report =
                view.version_asset_report(test_case.collection_key,
                                          test_case.source_bin_id,
                                          asset_query);
            helper_log = view.version_collection_log(test_case.collection_key,
                                                     test_case.source_bin_id);
            break;
        case CollectionKind::TagSet:
            dimension_query =
                dimension_collection_query(CollectionKind::TagSet,
                                           test_case.source_bin_id,
                                           {},
                                           {},
                                           {},
                                           {},
                                           {},
                                           {},
                                           test_case.tag);
            helper_report = view.tag_report(test_case.tag, test_case.source_bin_id);
            helper_asset_report =
                view.tag_asset_report(test_case.tag,
                                      test_case.source_bin_id,
                                      asset_query);
            helper_log = view.tag_collection_log({"hero", test_case.tag},
                                                 test_case.source_bin_id);
            break;
        default:
            fail("unexpected dimension helper parity accessor");
        }

        const auto generic_report = view.inspect_collection(dimension_query);
        require_matching_collection_report(helper_report,
                                           generic_report,
                                           "named dimension report parity");

        const auto generic_asset_report =
            view.collection_asset_report(dimension_query, asset_query);
        require_matching_collection_asset_report(helper_asset_report,
                                                 generic_asset_report,
                                                 "named dimension asset parity");
        const auto generic_log = view.collection_log(dimension_query);
        require_matching_log_entries(helper_log,
                                     generic_log,
                                     "named dimension log parity");
        ++dimension_index;
    }
}

void assert_exact_collection_report_filters_ambiguous_collection_keys() {
    SequenceSettings settings;
    settings.name = "Exact Collection Report";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    CollectionPlacementBuilder bin_group_builder;
    bin_group_builder.set_bin_group_collection("grp-hero",
                                               "Hero Group",
                                               "bin-plates");
    auto bin_group_add = bin_group_builder.add_asset(
        make_video_asset("Hero Group", "F:/media/exact_collection_bin_group.mov"));
    require(bin_group_add.ok(),
            "exact collection bin-group builder should accept the asset");

    const auto bin_group_place = ingress.place(build_request(bin_group_builder, sequence));
    require(bin_group_place.ok() && bin_group_place.value().placed.size() == 1,
            "exact collection bin-group placement should place one item");

    CollectionPlacementBuilder candidate_builder;
    candidate_builder.set_candidate_collection("grp-hero",
                                               "Hero Group Candidates",
                                               "bin-plates");
    auto candidate_add = candidate_builder.add_asset(
        make_video_asset("Hero Candidate",
                         "F:/media/exact_collection_candidate.mov"));
    require(candidate_add.ok(),
            "exact collection candidate builder should accept the asset");

    const auto candidate_place = ingress.place(build_request(candidate_builder, sequence));
    require(candidate_place.ok() && candidate_place.value().placed.size() == 1,
            "exact collection candidate placement should place one item");

    CollectionReferenceQuery ambiguous_query;
    ambiguous_query.collection_key = "grp-hero";
    ambiguous_query.source_bin_id = "bin-plates";
    const auto ambiguous_report = view.inspect_collection(ambiguous_query);
    require(ambiguous_report.collection.asset_count == 2,
            "ambiguous collection report should include both matching collections");
    require(ambiguous_report.collection.clip_count == 2,
            "ambiguous collection report should include both matching clips");
    require(ambiguous_report.collection.sites.size() == 2,
            "ambiguous collection report should expose both matching sites");

    const auto exact_report =
        view.exact_collection_report(CollectionKind::BinGroup,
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
    require(exact_report.collection.sites[0].collection_kind
                == CollectionKind::BinGroup,
            "exact collection report should exclude non-bin-group sites");
    require(exact_report.collection.sites[0].origin_group_id == "grp-hero",
            "exact collection report should preserve the origin group id");

    const auto exact_bin_group_report =
        view.bin_group_collection_report("grp-hero", "bin-plates");
    require_matching_collection_report(exact_report,
                                       exact_bin_group_report,
                                       "generic exact collection report parity");

    const auto generic_exact_report = view.inspect_collection(
        exact_collection_query(CollectionKind::BinGroup,
                               "grp-hero",
                               "bin-plates"));
    require_matching_collection_report(generic_exact_report,
                                       exact_report,
                                       "public exact collection query parity");
}

void assert_collection_asset_report_requires_all_query_fields() {
    SequenceSettings settings;
    settings.name = "Collection Asset Query Fields";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    AssetInfo first_asset =
        make_video_asset("Collection Asset A",
                         "F:/media/collection_asset_query_a.mov");
    CollectionPlacementBuilder first_builder;
    first_builder.set_bin_collection("bin-query", "Query Bin");
    auto first_add = first_builder.add_asset(first_asset);
    require(first_add.ok(),
            "first collection asset query builder should accept the asset");
    const auto first_place = ingress.place(build_request(first_builder, sequence));
    require(first_place.ok() && first_place.value().placed.size() == 1,
            "first collection asset query placement should place one item");

    AssetInfo second_asset =
        make_video_asset("Collection Asset B",
                         "F:/media/collection_asset_query_b.mov");
    CollectionPlacementBuilder second_builder;
    second_builder.set_bin_collection("bin-query", "Query Bin");
    auto second_add = second_builder.add_asset(second_asset);
    require(second_add.ok(),
            "second collection asset query builder should accept the asset");
    const auto second_place = ingress.place(build_request(second_builder, sequence));
    require(second_place.ok() && second_place.value().placed.size() == 1,
            "second collection asset query placement should place one item");

    const auto bin_query =
        dimension_collection_query(CollectionKind::Bin, "bin-query");

    AssetReferenceQuery mismatched_query;
    mismatched_query.asset_id = first_asset.id;
    mismatched_query.asset_key = second_asset.id.to_string();
    mismatched_query.source_path = second_asset.source_path;
    const auto mismatched_report =
        view.collection_asset_report(bin_query, mismatched_query);
    require(mismatched_report.asset_id == first_asset.id,
            "mismatched collection asset report should echo the requested asset id");
    require(mismatched_report.asset_key == second_asset.id.to_string(),
            "mismatched collection asset report should echo the requested asset key");
    require(mismatched_report.source_path == second_asset.source_path,
            "mismatched collection asset report should echo the requested source path");
    require(mismatched_report.clip_count == 0,
            "mismatched collection asset report should stay empty");
    require(mismatched_report.sequence_count == 0,
            "mismatched collection asset report should not report sequences");
    require(mismatched_report.sites.empty(),
            "mismatched collection asset report should not expose sites");

    AssetReferenceQuery exact_query;
    exact_query.asset_id = second_asset.id;
    exact_query.asset_key = second_asset.id.to_string();
    exact_query.source_path = second_asset.source_path;
    const auto exact_report = view.collection_asset_report(bin_query, exact_query);
    require(exact_report.asset_id == second_asset.id,
            "collection asset report should resolve the fully matching asset");
    require(exact_report.asset_key == second_asset.id.to_string(),
            "collection asset report should preserve the fully matching asset key");
    require(exact_report.source_path == second_asset.source_path,
            "collection asset report should preserve the fully matching source path");
    require(exact_report.clip_count == 1,
            "collection asset report should expose one fully matching clip");
    require(exact_report.sequence_count == 1,
            "collection asset report should expose one fully matching sequence");
    require(exact_report.sites.size() == 1,
            "collection asset report should expose one fully matching site");
    require(exact_report.sites[0].collection_kind == CollectionKind::Bin,
            "collection asset report should stay bound to the scoped bin");
    require(exact_report.sites[0].source_path == second_asset.source_path,
            "collection asset report should preserve the matched site source path");
}

void assert_exact_collection_asset_report_requires_all_query_fields() {
    SequenceSettings settings;
    settings.name = "Exact Collection Asset Query";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    AssetInfo first_asset =
        make_video_asset("Exact Collection Asset A",
                         "F:/media/exact_collection_asset_query_a.mov");
    CollectionPlacementBuilder first_builder;
    first_builder.set_bin_group_collection("grp-assets", "Asset Group", "bin-plates");
    auto first_add = first_builder.add_asset(first_asset);
    require(first_add.ok(),
            "first exact collection asset builder should accept the asset");
    const auto first_place = ingress.place(build_request(first_builder, sequence));
    require(first_place.ok() && first_place.value().placed.size() == 1,
            "first exact collection asset placement should place one item");

    AssetInfo second_asset =
        make_video_asset("Exact Collection Asset B",
                         "F:/media/exact_collection_asset_query_b.mov");
    CollectionPlacementBuilder second_builder;
    second_builder.set_bin_group_collection("grp-assets", "Asset Group", "bin-plates");
    auto second_add = second_builder.add_asset(second_asset);
    require(second_add.ok(),
            "second exact collection asset builder should accept the asset");
    const auto second_place = ingress.place(build_request(second_builder, sequence));
    require(second_place.ok() && second_place.value().placed.size() == 1,
            "second exact collection asset placement should place one item");

    AssetReferenceQuery mismatched_query;
    mismatched_query.asset_id = first_asset.id;
    mismatched_query.source_path = second_asset.source_path;
    const auto mismatched_report =
        view.exact_collection_asset_report(CollectionKind::BinGroup,
                                           "grp-assets",
                                           "bin-plates",
                                           mismatched_query);
    require(mismatched_report.asset_id == first_asset.id,
            "mismatched exact collection asset report should echo the requested asset id");
    require(mismatched_report.source_path == second_asset.source_path,
            "mismatched exact collection asset report should echo the requested source path");
    require(mismatched_report.clip_count == 0,
            "mismatched exact collection asset report should stay empty");
    require(mismatched_report.sequence_count == 0,
            "mismatched exact collection asset report should not report sequences");
    require(mismatched_report.sites.empty(),
            "mismatched exact collection asset report should not expose sites");

    AssetReferenceQuery exact_query;
    exact_query.asset_id = second_asset.id;
    exact_query.source_path = second_asset.source_path;
    const auto exact_report =
        view.exact_collection_asset_report(CollectionKind::BinGroup,
                                           "grp-assets",
                                           "bin-plates",
                                           exact_query);
    require(exact_report.asset_id == second_asset.id,
            "exact collection asset report should resolve the fully matching asset");
    require(exact_report.source_path == second_asset.source_path,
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
    require(exact_report.sites[0].source_path == second_asset.source_path,
            "exact collection asset report should preserve the matched site source path");
}

void assert_collection_asset_report_accepts_identity_key_alias_for_explicit_asset_key() {
    SequenceSettings settings;
    settings.name = "Collection Asset Identity Key Alias";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    const StableId asset_id = StableId::generate();
    CollectionPlacementBuilder builder;
    PlacementItem item =
        make_video_item(asset_id,
                        "asset-explicit-key",
                        "Identity Key Alias Asset",
                        "F:/media/collection_asset_identity_key_alias.mov",
                        {},
                        make_collection(CollectionKind::Bin,
                                        "bin-identity-key",
                                        "Identity Key Bin",
                                        "bin-identity-key"),
                        {},
                        {},
                        {},
                        {},
                        {},
                        {},
                        0,
                        {},
                        {},
                        false,
                        false);
    auto append_result = builder.append_item(std::move(item));
    require(append_result.ok(),
            "identity-key alias builder should accept the explicit-key asset");

    const auto place_result = ingress.place(build_request(builder, sequence));
    require(place_result.ok() && place_result.value().placed.size() == 1,
            "identity-key alias placement should place one item");

    AssetReferenceQuery identity_key_query;
    identity_key_query.asset_key = asset_id.to_string();

    const auto direct_asset_report = view.inspect_asset(identity_key_query);
    require(direct_asset_report.asset_id == asset_id,
            "direct asset report should resolve the identity-key alias");
    require(direct_asset_report.clip_count == 1,
            "direct asset report should expose one clip for the identity-key alias");

    CollectionReferenceQuery collection_query;
    collection_query.kind = CollectionKind::Bin;
    collection_query.source_bin_id = "bin-identity-key";

    const auto scoped_report =
        view.collection_asset_report(collection_query, identity_key_query);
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
    require(scoped_report.sites[0].clip_id == place_result.value().placed[0].clip_id,
            "collection asset report should preserve the matched site clip");

    const auto exact_report =
        view.bin_collection_asset_report("bin-identity-key", identity_key_query);
    require_matching_collection_asset_report(exact_report,
                                             scoped_report,
                                             "identity-key alias exact bin helper parity");

    const auto generic_exact_report =
        view.exact_collection_asset_report(CollectionKind::Bin,
                                           {},
                                           "bin-identity-key",
                                           identity_key_query);
    require_matching_collection_asset_report(generic_exact_report,
                                             scoped_report,
                                             "identity-key alias generic exact helper parity");
}

void assert_exact_collection_report_normalizes_bin_alias_inputs() {
    SequenceSettings settings;
    settings.name = "Exact Bin Alias Report";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-alias", "Alias Bin");
    auto add_result =
        builder.add_asset(make_video_asset("Alias Asset",
                                           "F:/media/exact_bin_alias_report.mov"));
    require(add_result.ok(),
            "exact bin alias report builder should accept the asset");

    const auto place_result = ingress.place(build_request(builder, sequence));
    require(place_result.ok() && place_result.value().placed.size() == 1,
            "exact bin alias report placement should place one item");

    const auto helper_report = view.bin_collection_report("bin-alias");
    const auto source_only_exact_report =
        view.exact_collection_report(CollectionKind::Bin, {}, "bin-alias");
    require_matching_collection_report(source_only_exact_report,
                                       helper_report,
                                       "exact bin source-only alias parity");

    const auto key_only_exact_report =
        view.exact_collection_report(CollectionKind::Bin, "bin-alias", {});
    require_matching_collection_report(key_only_exact_report,
                                       helper_report,
                                       "exact bin key-only alias parity");
}

void assert_exact_collection_asset_report_normalizes_bin_alias_inputs() {
    SequenceSettings settings;
    settings.name = "Exact Bin Alias Asset Report";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-alias-asset", "Alias Asset Bin");
    AssetInfo asset =
        make_video_asset("Alias Asset Exact",
                         "F:/media/exact_bin_alias_asset_report.mov");
    auto add_result = builder.add_asset(asset);
    require(add_result.ok(),
            "exact bin alias asset report builder should accept the asset");

    const auto place_result = ingress.place(build_request(builder, sequence));
    require(place_result.ok() && place_result.value().placed.size() == 1,
            "exact bin alias asset report placement should place one item");

    AssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    const auto helper_report =
        view.bin_collection_asset_report("bin-alias-asset", asset_query);
    require(helper_report.asset_id == asset.id,
            "exact bin alias asset helper should resolve the placed asset");
    require(helper_report.clip_count == 1,
            "exact bin alias asset helper should expose one clip");

    const auto source_only_exact_report =
        view.exact_collection_asset_report(CollectionKind::Bin,
                                           {},
                                           "bin-alias-asset",
                                           asset_query);
    require_matching_collection_asset_report(source_only_exact_report,
                                             helper_report,
                                             "exact bin asset source-only alias parity");

    const auto key_only_exact_report =
        view.exact_collection_asset_report(CollectionKind::Bin,
                                           "bin-alias-asset",
                                           {},
                                           asset_query);
    require_matching_collection_asset_report(key_only_exact_report,
                                             helper_report,
                                             "exact bin asset key-only alias parity");
}

void assert_collection_reference_view_log_accessors() {
    SequenceSettings settings;
    settings.name = "Collection Reference View Logs";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-view-logs", "View Log Bin");
    builder.set_version("v-view-log", 9);
    AssetInfo asset =
        make_video_asset("View Log Hero",
                         "F:/media/collection_reference_view_logs.mov");
    auto add = builder.add_asset(asset);
    require(add.ok(),
            "collection reference view log builder should accept the asset");

    const auto place_result = ingress.place(build_request(builder, sequence));
    require(place_result.ok() && place_result.value().placed.size() == 1,
            "collection reference view log placement should place one item");

    AssetReferenceQuery asset_query;
    asset_query.asset_id = asset.id;

    const auto asset_logs = view.asset_log(asset_query);
    require(asset_logs.size() == 1,
            "collection reference view asset log should expose one placement entry");

    const auto batch_logs = view.batch_log(place_result.value().batch_id);
    require(batch_logs.size() == 1,
            "collection reference view batch log should expose one placement entry");

    const auto clip_logs = view.clip_log(place_result.value().placed[0].clip_id);
    require(clip_logs.size() == 1,
            "collection reference view clip log should expose one placement entry");

    const auto collection_logs = view.bin_collection_log("bin-view-logs");
    require(collection_logs.size() == 1,
            "collection reference view collection log should expose one placement entry");

    const auto& journal = view.journal();
    require(journal.size() == 1,
            "collection reference view journal should expose one placement entry");

    const auto& log = journal[0];
    require(log.log_id == asset_logs[0].log_id,
            "collection reference view asset log should preserve the journal log id");
    require(log.log_id == batch_logs[0].log_id,
            "collection reference view batch log should preserve the journal log id");
    require(log.log_id == clip_logs[0].log_id,
            "collection reference view clip log should preserve the journal log id");
    require(log.log_id == collection_logs[0].log_id,
            "collection reference view collection log should preserve the journal log id");
    require(log.batch_id == place_result.value().batch_id,
            "collection reference view journal should preserve the placement batch id");
    require(log.clip_id == place_result.value().placed[0].clip_id,
            "collection reference view journal should preserve the placed clip id");
    require(log.asset_id == asset.id,
            "collection reference view journal should preserve the asset identity");
    require(log.collection_kind == CollectionKind::Bin,
            "collection reference view journal should preserve the collection kind");
    require(log.collection_key == "bin-view-logs",
            "collection reference view journal should preserve the collection key");
    require(log.source_bin_id == "bin-view-logs",
            "collection reference view journal should preserve the source bin id");
    require(log.version_id == "v-view-log",
            "collection reference view journal should preserve the version binding");
    require(log.version_order == 9,
            "collection reference view journal should preserve the version order");
}

void assert_collection_report_counts_survive_without_journal() {
    const fs::path root =
        fs::temp_directory_path() / "hola_collection_ingress_report_counts";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path primary_path = root / "media" / "counted.mov";
    const fs::path proxy_path = root / "media" / "counted_proxy.mov";
    write_text(primary_path, "counted");
    write_text(proxy_path, "counted-proxy");

    Sequence sequence(make_sequence_settings("Collection Report Counts"));
    AssetIngress ingress;
    CollectionReferenceView view(ingress);

    AssetInfo primary_asset =
        make_video_asset("Counted Hero", primary_path.string());
    CollectionPlacementBuilder primary_builder;
    primary_builder.set_bin_collection("bin-counts", "Count Bin");
    auto primary_add = primary_builder.add_asset(primary_asset);
    require(primary_add.ok(),
            "report-count primary builder should accept the asset");
    const auto primary_place = ingress.place(build_request(primary_builder, sequence));
    require(primary_place.ok() && primary_place.value().placed.size() == 1,
            "report-count primary placement should place one item");

    AssetInfo proxy_asset =
        make_video_asset("Proxy Hero",
                         (root / "missing" / "proxy_missing.mov").string());
    proxy_asset.proxy_path = proxy_path.string();
    CollectionPlacementBuilder proxy_builder;
    proxy_builder.set_bin_collection("bin-counts", "Count Bin");
    auto proxy_add = proxy_builder.add_asset(proxy_asset);
    require(proxy_add.ok(),
            "report-count proxy builder should accept the asset");
    auto proxy_request = build_request(proxy_builder, sequence);
    proxy_request.broken_links = LinkFailurePolicy::UseProxy;
    const auto proxy_place = ingress.place(proxy_request);
    require(proxy_place.ok() && proxy_place.value().placed.size() == 1,
            "report-count proxy placement should place one item");
    require(proxy_place.value().placed[0].used_proxy,
            "report-count proxy placement should use the proxy branch");

    AssetInfo offline_asset =
        make_video_asset("Offline Hero",
                         (root / "missing" / "offline_missing.mov").string());
    CollectionPlacementBuilder offline_builder;
    offline_builder.set_bin_collection("bin-counts", "Count Bin");
    auto offline_add = offline_builder.add_asset(offline_asset);
    require(offline_add.ok(),
            "report-count offline builder should accept the asset");
    auto offline_request = build_request(offline_builder, sequence);
    offline_request.broken_links = LinkFailurePolicy::CreateOfflinePlaceholder;
    const auto offline_place = ingress.place(offline_request);
    require(offline_place.ok() && offline_place.value().placed.size() == 1,
            "report-count offline placement should place one placeholder item");
    require(offline_place.value().placed[0].offline_placeholder,
            "report-count offline placement should create a placeholder");

    CollectionPlacementBuilder duplicate_builder;
    duplicate_builder.set_bin_collection("bin-counts", "Count Bin");
    auto duplicate_add = duplicate_builder.add_asset(primary_asset);
    require(duplicate_add.ok(),
            "report-count duplicate builder should accept the asset");
    const auto duplicate_place = ingress.place(build_request(duplicate_builder, sequence));
    require(duplicate_place.ok() && duplicate_place.value().skipped.size() == 1,
            "report-count duplicate placement should skip one item");
    require(duplicate_place.value().placed.empty(),
            "report-count duplicate placement should not place the duplicate item");
    require(duplicate_place.value().skipped[0].code == ValidationCode::DuplicateAsset,
            "report-count duplicate placement should record a duplicate-asset skip");

    const auto report_without_journal = view.bin_report("bin-counts", false);
    require(report_without_journal.journal.empty(),
            "report-count report without journal should omit raw log entries");
    require(report_without_journal.proxy_count == 1,
            "report-count report without journal should preserve proxy count");
    require(report_without_journal.offline_placeholder_count == 1,
            "report-count report without journal should preserve placeholder count");
    require(report_without_journal.skipped_count == 1,
            "report-count report without journal should preserve skipped count");
    require(report_without_journal.collection.proxy_count == 1,
            "report-count collection summary should preserve proxy count");
    require(report_without_journal.collection.offline_placeholder_count == 1,
            "report-count collection summary should preserve placeholder count");
    require(report_without_journal.assets.size() == 3,
            "report-count report should expose primary, proxy, and placeholder assets");
    i32 asset_proxy_count = 0;
    i32 asset_placeholder_count = 0;
    for (const auto& summary : report_without_journal.assets) {
        asset_proxy_count += summary.proxy_count;
        asset_placeholder_count += summary.offline_placeholder_count;
    }
    require(asset_proxy_count == 1,
            "report-count asset summaries should preserve proxy count");
    require(asset_placeholder_count == 1,
            "report-count asset summaries should preserve placeholder count");

    const auto usage = view.bin_usage_report("bin-counts");
    require(usage.bin.proxy_count == 1,
            "report-count bin usage should preserve proxy count");
    require(usage.bin.offline_placeholder_count == 1,
            "report-count bin usage should preserve placeholder count");
    require(usage.collections.size() == 1,
            "report-count bin usage should expose one collection breakdown");
    require(usage.collections[0].proxy_count == 1,
            "report-count collection breakdown should preserve proxy count");
    require(usage.collections[0].offline_placeholder_count == 1,
            "report-count collection breakdown should preserve placeholder count");

    const auto report_with_journal = view.bin_report("bin-counts", true);
    require(report_with_journal.journal.size() == 4,
            "report-count report with journal should expose every placement log");
    require(report_with_journal.proxy_count == report_without_journal.proxy_count,
            "report-count report with journal should match proxy count");
    require(report_with_journal.offline_placeholder_count
                == report_without_journal.offline_placeholder_count,
            "report-count report with journal should match placeholder count");
    require(report_with_journal.skipped_count == report_without_journal.skipped_count,
            "report-count report with journal should match skipped count");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    SequenceSettings settings;
    settings.name = "Collection Ingress Smoke";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    assert_missing_collection_is_rejected();
    assert_bin_collection_defaults(sequence);
    assert_group_and_candidate_defaults(sequence);
    assert_version_tag_and_reflux_defaults(sequence);
    assert_reusing_builder_resets_collection_defaults(sequence);
    assert_collection_asset_summary_import_uses_selected_site_media_identity(sequence);
    assert_collection_asset_summary_import_seeds_collection_defaults_for_followup_assets(
        sequence);
    assert_collection_import_preserves_item_state_and_seeds_followup_defaults();
    assert_collection_report_reentry();
    assert_empty_collection_report_seeds_builder_collection_defaults();
    assert_set_grouping_defaults_materializes_collection_bindings();
    assert_set_grouping_defaults_replaces_stale_lane_and_reflux_defaults(sequence);
    assert_seeded_formal_collection_defaults_can_be_retargeted();
    assert_bin_usage_report_reads_through_bin_report();
    assert_nested_sequence_collection_report_reentry();
    assert_reflux_nested_sequence_round_trip_preserves_structured_state();
    assert_formal_collection_reentry_keeps_required_binding_when_batch_binding_is_dropped();
    assert_bin_group_exact_collection_report();
    assert_exact_collection_reports_cover_formal_collection_kinds();
    assert_named_collection_helpers_match_query_parity();
    assert_exact_collection_report_filters_ambiguous_collection_keys();
    assert_collection_asset_report_requires_all_query_fields();
    assert_exact_collection_asset_report_requires_all_query_fields();
    assert_collection_asset_report_accepts_identity_key_alias_for_explicit_asset_key();
    assert_exact_collection_report_normalizes_bin_alias_inputs();
    assert_exact_collection_asset_report_normalizes_bin_alias_inputs();
    assert_collection_reference_view_log_accessors();
    assert_collection_report_counts_survive_without_journal();

    std::cout << "collection_ingress_smoke_ok" << std::endl;
    return 0;
}
