#include "hola/timeline/asset_ingest.h"
#include "hola/timeline/collection_ingress.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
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

AssetInfo make_video_asset(const fs::path& source_path, std::string name) {
    AssetInfo asset;
    asset.id = StableId::generate();
    asset.name = std::move(name);
    asset.source_path = source_path.string();
    asset.media_type = "video";
    asset.width = 1920;
    asset.height = 1080;
    asset.frame_rate = 24.0;
    asset.duration_seconds = 5.0;
    return asset;
}

bool has_issue_code(const ValidationResult& result, ValidationCode code) {
    return std::any_of(result.issues.begin(), result.issues.end(),
                       [code](const ValidationIssue& issue) {
                           return issue.code == code;
                       });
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
                              std::string asset_key,
                              std::string display_name,
                              const fs::path& source_path,
                              const fs::path& proxy_path,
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
    item.identity.source_path = source_path.empty() ? std::string() : source_path.string();
    item.identity.proxy_path = proxy_path.empty() ? std::string() : proxy_path.string();
    item.grouping.collection = std::move(collection);
    item.grouping.origin_group_id = std::move(origin_group_id);
    item.grouping.origin_group_label = std::move(origin_group_label);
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
    item.spec.spec_name = "timeline-entry";
    item.spec.spec_revision = "r1";
    item.spec.width = 1920;
    item.spec.height = 1080;
    item.spec.frame_rate = Rational(24, 1);
    item.source_in = Rational(0);
    item.source_out = Rational(5, 1);
    item.preferred_duration = Rational(0);
    item.content_kind = PlacementContentKind::VideoClip;
    item.candidate_only = candidate_only;
    item.adopted = adopted;
    return item;
}

PlacementItem make_reflux_item(const fs::path& source_path, bool with_spec) {
    PlacementItem item = make_video_item(StableId::generate(),
                                         "asset-reflux",
                                         "Reflux Clip",
                                         source_path,
                                         {},
                                         make_collection(CollectionKind::Reflux,
                                                         "reflux-pass",
                                                         "Reflux",
                                                         "bin-main"),
                                         "group-reflux",
                                         "Reflux Group",
                                         "day-03",
                                         "R",
                                         "hero",
                                         "v-reflux",
                                         3,
                                         "round-reflux",
                                         {"reflux"},
                                         false,
                                         true);
    item.is_reflux = true;
    if (!with_spec) {
        item.spec.spec_name.clear();
        item.spec.spec_revision.clear();
    }
    return item;
}

void seed_nested_source_sequence(Sequence& sequence,
                                 std::string_view media_id,
                                 const Rational& duration) {
    TrackNode* track = nullptr;
    const auto& tracks = sequence.timeline()->video_tracks();
    if (!tracks.empty() && tracks.front()) {
        track = tracks.front().get();
    } else {
        track = sequence.timeline()->add_video_track("Nested Source");
    }

    auto clip = std::make_shared<ClipNode>();
    clip->set_in_point(Rational(0));
    clip->set_out_point(duration);
    clip->set_media_in(Rational(0));
    clip->set_media_path(std::string(media_id));
    clip->set_label(std::string(media_id));
    track->add_clip(clip);
}

std::string sequence_asset_key(const Sequence& sequence) {
    return "sequence:" + std::to_string(sequence.uid());
}

const PlacementRecord* find_record(const BatchPlacementResult& result,
                                   std::string_view asset_key,
                                   TimelineLane lane) {
    for (const auto& record : result.placed) {
        if (record.asset_key == asset_key && record.lane == lane) {
            return &record;
        }
    }
    return nullptr;
}

const PlacementLogEntry* find_log(const std::vector<PlacementLogEntry>& entries,
                                  std::string_view asset_key,
                                  bool skipped) {
    for (const auto& entry : entries) {
        if (entry.asset_key == asset_key && entry.skipped == skipped) {
            return &entry;
        }
    }
    return nullptr;
}

size_t count_log_actions(const std::vector<PlacementLogEntry>& entries,
                         std::string_view action) {
    return static_cast<size_t>(std::count_if(entries.begin(),
                                             entries.end(),
                                             [action](const PlacementLogEntry& entry) {
                                                 return entry.action == action;
                                             }));
}

std::vector<StableId> collect_asset_clip_ids(const Sequence& sequence,
                                             const StableId& asset_id) {
    std::vector<StableId> ids;
    auto collect = [&](const auto& tracks) {
        for (const auto& track : tracks) {
            if (!track) {
                continue;
            }
            for (const auto& clip : track->clips()) {
                const auto* asset_clip = dynamic_cast<const AssetEntryClipNode*>(clip.get());
                if (!asset_clip || asset_clip->asset_id() != asset_id) {
                    continue;
                }
                ids.push_back(asset_clip->stable_id());
            }
        }
    };

    collect(sequence.timeline()->video_tracks());
    collect(sequence.timeline()->audio_tracks());
    return ids;
}

const CollectionAssetReferenceSummary* find_asset_summary(
    const std::vector<CollectionAssetReferenceSummary>& summaries,
    std::string_view asset_key) {
    for (const auto& summary : summaries) {
        if (summary.asset_key == asset_key) {
            return &summary;
        }
    }
    return nullptr;
}

bool has_video_track(const Sequence& sequence, std::string_view name) {
    return std::any_of(sequence.timeline()->video_tracks().begin(),
                       sequence.timeline()->video_tracks().end(),
                       [name](const auto& track) {
                           return track && track->name() == name;
                       });
}

void assert_asset_ingest_rules() {
    const fs::path root = fs::temp_directory_path() / "hola_asset_ingest_smoke";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path hero_source = root / "media" / "hero_a.mov";
    const fs::path proxy_only = root / "proxy" / "hero_b_proxy.mov";
    const fs::path reflux_source = root / "media" / "reflux.mov";
    write_text(hero_source, "hero-a");
    write_text(proxy_only, "hero-b-proxy");
    write_text(reflux_source, "reflux");

    SequenceSettings settings;
    settings.name = "Cut 01";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;

    const StableId asset_a = StableId::generate();
    const StableId asset_b = StableId::generate();
    const StableId asset_c = StableId::generate();

    BatchPlacementRequest request;
    request.sequence = &sequence;
    request.mode = PlacementMode::Append;
    request.target.position = Rational(0);
    request.target.gap_after = Rational(0);
    request.name_conflicts = NameConflictPolicy::RenameIncoming;
    request.version_conflicts = VersionConflictPolicy::PreferHighestOrder;
    request.duplicate_assets = DuplicateAssetPolicy::SkipDuplicate;
    request.broken_links = LinkFailurePolicy::CreateOfflinePlaceholder;
    request.prefer_proxy = false;
    request.keep_lane_separation = true;
    request.sequence_version_id = "cut-01";
    request.review_round_id = "review-a";

    request.items.push_back(make_video_item(asset_a,
                                            "asset-a",
                                            "HeroTake",
                                            hero_source,
                                            {},
                                            make_collection(CollectionKind::Bin,
                                                            "bin-main",
                                                            "Bin Main",
                                                            "bin-main"),
                                            "group-hero",
                                            "Hero Group",
                                            "day-01",
                                            "A",
                                            "hero",
                                            "v2",
                                            2,
                                            "round-hero",
                                            {"hero", "select"},
                                            false,
                                            true));
    request.items.push_back(make_video_item(asset_a,
                                            "asset-a",
                                            "HeroTake",
                                            hero_source,
                                            {},
                                            make_collection(CollectionKind::CandidateSet,
                                                            "cand-hero",
                                                            "Bin Main",
                                                            "bin-main"),
                                            "group-candidate",
                                            "Candidate Group",
                                            "day-01",
                                            "A",
                                            "hero",
                                            "v1",
                                            1,
                                            "round-try",
                                            {"hero", "candidate"},
                                            true,
                                            false));
    request.items.push_back(make_video_item(asset_b,
                                            "asset-b",
                                            "HeroTake",
                                            root / "missing" / "hero_b.mov",
                                            proxy_only,
                                            make_collection(CollectionKind::ShootingDay,
                                                            "day-01",
                                                            "Bin Main",
                                                            "bin-main"),
                                            "group-proxy",
                                            "Proxy Group",
                                            "day-01",
                                            "B",
                                            "villain",
                                            {},
                                            0,
                                            {},
                                            {"hero", "proxy"},
                                            false,
                                            true));
    request.items.push_back(make_video_item(asset_a,
                                            "asset-a",
                                            "HeroTake Old",
                                            hero_source,
                                            {},
                                            make_collection(CollectionKind::VersionSet,
                                                            "v1",
                                                            "Bin Main",
                                                            "bin-main"),
                                            "group-version",
                                            "Version Group",
                                            "day-02",
                                            "D",
                                            "hero",
                                            "v1",
                                            1,
                                            "round-old",
                                            {"hero", "version"},
                                            false,
                                            true));
    request.items.push_back(make_video_item(asset_c,
                                            "asset-c",
                                            "OfflinePlate",
                                            root / "missing" / "offline.mov",
                                            root / "missing" / "offline_proxy.mov",
                                            make_collection(CollectionKind::TagSet,
                                                            "hero",
                                                            "Bin Main",
                                                            "bin-main"),
                                            "group-offline",
                                            "Offline Group",
                                            "day-02",
                                            "C",
                                            "hero",
                                            {},
                                            0,
                                            {},
                                            {"hero", "offline"},
                                            false,
                                            true));

    auto preflight_result = ingress.preflight(request);
    if (!preflight_result.ok()) {
        fail("asset ingest preflight failed: " + preflight_result.error().to_string());
    }

    const BatchPlacementPreflightReport& preflight = preflight_result.value();
    require(!preflight.accepted, "duplicate version preflight should be rejected");
    require(preflight.items.size() == 5, "preflight should expose all batch items");
    require(preflight.accepted_count == 4, "preflight accepted count mismatch");
    require(preflight.rejected_count == 1, "preflight rejected count mismatch");
    require(preflight.summary.total_count == 5, "preflight total count mismatch");
    require(preflight.summary.candidate_count == 1, "preflight candidate count mismatch");
    require(preflight.summary.adopted_count == 4, "preflight adopted count mismatch");
    require(preflight.summary.proxy_count == 1, "preflight proxy count mismatch");
    require(preflight.summary.offline_placeholder_count == 1,
            "preflight offline placeholder count mismatch");
    require(preflight.summary.duplicate_version_count == 1,
            "preflight duplicate version count mismatch");
    require(preflight.summary.broken_link_count == 2,
            "preflight broken-link count mismatch");
    require(preflight.summary.warning_count == 2,
            "preflight warning count mismatch");

    require(preflight.items[0].disposition == PlacementPreviewDisposition::Ready,
            "adopted item should be ready");
    require(preflight.items[0].track_name == "Adopted Bin Main",
            "adopted item track name mismatch");
    require(preflight.items[0].ingress_route.find("adopted/bin:bin-main") == 0,
            "adopted item route mismatch");

    require(preflight.items[1].lane == TimelineLane::Candidate,
            "candidate item lane mismatch");
    require(preflight.items[1].disposition == PlacementPreviewDisposition::Ready,
            "candidate item should be ready");
    require(preflight.items[1].track_name == "Candidate Bin Main",
            "candidate item track name mismatch");
    require(preflight.items[1].ingress_route.find("candidate/candidate_set:cand-hero/bin:bin-main") == 0,
            "candidate item route mismatch");

    require(preflight.items[2].disposition == PlacementPreviewDisposition::UseProxyBranch,
            "proxy item should plan the proxy branch");
    require(preflight.items[2].used_proxy, "proxy item should set used_proxy");
    require(preflight.items[2].resolved_media_path == proxy_only.string(),
            "proxy item resolved media mismatch");

    require(preflight.items[3].disposition == PlacementPreviewDisposition::Rejected,
            "lower version should be rejected at preflight");
    require(has_issue_code(preflight.items[3].validation, ValidationCode::DuplicateVersion),
            "duplicate version item should report duplicate version");

    require(preflight.items[4].disposition
                == PlacementPreviewDisposition::CreateOfflinePlaceholder,
            "offline item should plan an offline placeholder");
    require(preflight.items[4].offline_placeholder,
            "offline item should mark offline placeholder");
    require(preflight.items[4].resolved_media_path.find("offline://") == 0,
            "offline placeholder path mismatch");

    auto place_result = ingress.place(request);
    if (!place_result.ok()) {
        fail("asset ingest placement failed: " + place_result.error().to_string());
    }

    const BatchPlacementResult& batch = place_result.value();
    require(batch.placed.size() == 4, "expected four placed clips");
    require(batch.skipped.size() == 1, "expected one skipped clip");
    require(batch.skipped[0].code == ValidationCode::DuplicateVersion,
            "expected lower version to be skipped");

    const PlacementRecord* adopted_record = find_record(batch, "asset-a", TimelineLane::Adopted);
    const PlacementRecord* candidate_record = find_record(batch, "asset-a", TimelineLane::Candidate);
    const PlacementRecord* proxy_record = find_record(batch, "asset-b", TimelineLane::Adopted);
    const PlacementRecord* offline_record = find_record(batch, "asset-c", TimelineLane::Adopted);
    require(adopted_record != nullptr, "missing adopted asset-a record");
    require(candidate_record != nullptr, "missing candidate asset-a record");
    require(proxy_record != nullptr, "missing proxy asset-b record");
    require(offline_record != nullptr, "missing offline asset-c record");

    require(adopted_record->ingress_route.find("adopted/bin:bin-main") == 0,
            "bin route should preserve bin identifier");
    require(candidate_record->ingress_route.find("candidate/candidate_set:cand-hero/bin:bin-main") == 0,
            "candidate route should preserve candidate set and source bin");
    require(proxy_record->ingress_route.find("adopted/shooting_day:day-01/bin:bin-main") == 0,
            "shooting day route should preserve day identifier");
    require(offline_record->ingress_route.find("adopted/tag_set:hero/bin:bin-main") == 0,
            "tag route should preserve tag identifier");

    require(proxy_record->resolved_name == "HeroTake (2)",
            "name conflict should rename incoming adopted clip");
    require(proxy_record->used_proxy, "proxy-only source should resolve to proxy");
    require(proxy_record->resolved_media_path == proxy_only.string(),
            "resolved proxy path mismatch");
    require(proxy_record->shooting_day_id == "day-01", "proxy record day mismatch");
    require(proxy_record->camera_angle_id == "B", "proxy record camera mismatch");
    require(proxy_record->character_id == "villain", "proxy record character mismatch");

    require(offline_record->offline_placeholder, "offline source should create placeholder");
    require(offline_record->resolved_media_path.find("offline://") == 0,
            "offline placeholder path mismatch");

    require(sequence.timeline()->video_tracks().size() == 2,
            "candidate/adopted separation should create two video tracks");
    require(has_video_track(sequence, "Adopted Bin Main"),
            "missing adopted track");
    require(has_video_track(sequence, "Candidate Bin Main"),
            "missing candidate track");

    const auto logs = ingress.batch_log(batch.batch_id);
    require(logs.size() == 5, "expected one log entry per input item");

    const PlacementLogEntry* proxy_log = find_log(logs, "asset-b", false);
    const PlacementLogEntry* skipped_log = find_log(logs, "asset-a", true);
    require(proxy_log != nullptr, "missing proxy batch log");
    require(skipped_log != nullptr, "missing skipped batch log");
    require(proxy_log->used_proxy, "proxy batch log should preserve proxy flag");
    require(proxy_log->collection_kind == CollectionKind::ShootingDay,
            "proxy batch log should preserve collection kind");
    require(proxy_log->shooting_day_id == "day-01", "proxy batch log day mismatch");
    require(proxy_log->camera_angle_id == "B", "proxy batch log camera mismatch");
    require(proxy_log->origin_group_id == "group-proxy", "proxy batch log group mismatch");
    require(proxy_log->resolved_media_path == proxy_only.string(),
            "proxy batch log path mismatch");
    require(skipped_log->version_id == "v1", "skipped batch log version mismatch");
    require(skipped_log->note.find("Higher version already exists") != std::string::npos,
            "skipped batch log should explain version conflict");

    AssetReferenceQuery asset_query;
    asset_query.asset_id = asset_a;
    asset_query.asset_key = "asset-a";
    AssetReferenceSummary asset_summary = ingress.reference_summary(asset_query);
    require(asset_summary.clip_count == 2, "asset-a should appear in two clips");
    require(asset_summary.sequence_count == 1, "asset-a should appear in one sequence");
    require(asset_summary.version_count == 2, "asset-a should span two versions");
    require(asset_summary.review_round_count == 2, "asset-a should span two review rounds");
    require(asset_summary.candidate_count == 1, "asset-a should have one candidate reference");
    require(asset_summary.adopted_count == 1, "asset-a should have one adopted reference");
    require(asset_summary.sites.size() == 2, "asset-a should expose two reference sites");
    require(std::any_of(asset_summary.sites.begin(), asset_summary.sites.end(),
                        [](const AssetReferenceSite& site) {
                            return site.collection_kind == CollectionKind::CandidateSet
                                && site.origin_group_id == "group-candidate"
                                && site.camera_angle_id == "A";
                        }),
            "candidate site should preserve grouping metadata");

    CollectionReferenceQuery bin_query;
    bin_query.source_bin_id = "bin-main";
    auto bin_assets = ingress.collection_asset_reference_summaries(bin_query);
    require(bin_assets.size() == 3, "bin view should expose three referenced assets");
    const CollectionAssetReferenceSummary* bin_asset_a =
        find_asset_summary(bin_assets, "asset-a");
    require(bin_asset_a != nullptr, "bin view should include asset-a");
    require(bin_asset_a->clip_count == 2, "bin view asset-a clip count mismatch");
    require(bin_asset_a->sequence_count == 1, "bin view asset-a sequence count mismatch");
    require(bin_asset_a->version_count == 2, "bin view asset-a version count mismatch");
    require(bin_asset_a->review_round_count == 2, "bin view asset-a review count mismatch");

    CollectionReferenceQuery camera_query;
    camera_query.source_bin_id = "bin-main";
    camera_query.shooting_day_id = "day-01";
    camera_query.camera_angle_id = "A";
    camera_query.character_id = "hero";
    CollectionReferenceSummary camera_summary = ingress.collection_reference_summary(camera_query);
    require(camera_summary.asset_count == 1, "camera/day/character view should isolate one asset");
    require(camera_summary.clip_count == 2, "camera/day/character view should find two clips");
    require(camera_summary.sites.size() == 2, "camera/day/character sites mismatch");
    require(std::all_of(camera_summary.sites.begin(), camera_summary.sites.end(),
                        [](const CollectionReferenceSite& site) {
                            return site.shooting_day_id == "day-01"
                                && site.camera_angle_id == "A"
                                && site.character_id == "hero";
                        }),
            "collection sites should preserve structured grouping metadata");

    BatchPlacementRequest reflux_request;
    reflux_request.sequence = &sequence;
    reflux_request.items.push_back(make_reflux_item(reflux_source, false));
    auto bad_reflux = ingress.preflight(reflux_request);
    if (!bad_reflux.ok()) {
        fail("reflux preflight failed unexpectedly: " + bad_reflux.error().to_string());
    }
    require(!bad_reflux.value().accepted, "reflux without spec should be rejected");
    require(bad_reflux.value().summary.reflux_count == 1,
            "reflux summary should count the rejected reflux item");
    require(bad_reflux.value().summary.spec_mismatch_count == 1,
            "reflux summary should count the spec mismatch");
    require(has_issue_code(bad_reflux.value().items[0].validation, ValidationCode::SpecMismatch),
            "reflux rejection should report spec mismatch");
    require(bad_reflux.value().items[0].disposition == PlacementPreviewDisposition::Rejected,
            "invalid reflux item should be rejected");

    BatchPlacementRequest valid_reflux_request;
    valid_reflux_request.sequence = &sequence;
    valid_reflux_request.items.push_back(make_reflux_item(reflux_source, true));
    auto good_reflux = ingress.preflight(valid_reflux_request);
    if (!good_reflux.ok()) {
        fail("valid reflux preflight failed unexpectedly: " + good_reflux.error().to_string());
    }
    require(good_reflux.value().accepted, "reflux with spec should pass preflight");
    require(good_reflux.value().accepted_count == 1, "valid reflux accepted count mismatch");
    require(good_reflux.value().summary.reflux_count == 1,
            "valid reflux summary should count the reflux item");
    require(good_reflux.value().items[0].disposition == PlacementPreviewDisposition::Ready,
            "valid reflux item should be ready");

    fs::remove_all(root, ec);
}

void assert_insert_mode_logs_impacted_existing_ingress_clips() {
    const fs::path root =
        fs::temp_directory_path() / "hola_asset_ingest_insert_impacts";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path base_source = root / "media" / "insert_base.mov";
    const fs::path insert_source = root / "media" / "insert_incoming.mov";
    write_text(base_source, "insert-base");
    write_text(insert_source, "insert-incoming");

    SequenceSettings settings;
    settings.name = "Insert Journal Impacts";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    const StableId base_asset_id = StableId::generate();

    PlacementItem base_item = make_video_item(base_asset_id,
                                              "asset-insert-base",
                                              "Insert Base",
                                              base_source,
                                              {},
                                              make_collection(CollectionKind::Bin,
                                                              "bin-insert-impact",
                                                              "Insert Impact Bin",
                                                              "bin-insert-impact"),
                                              "group-insert",
                                              "Insert Group",
                                              {},
                                              {},
                                              {},
                                              {},
                                              0,
                                              {},
                                              {},
                                              false,
                                              true);

    BatchPlacementRequest base_request;
    base_request.sequence = &sequence;
    base_request.mode = PlacementMode::Append;
    base_request.items.push_back(std::move(base_item));
    auto base_result = ingress.place(base_request);
    require(base_result.ok() && base_result.value().placed.size() == 1,
            "insert impact setup should place the base clip");

    PlacementItem insert_item = make_video_item(StableId::generate(),
                                                "asset-insert-incoming",
                                                "Insert Incoming",
                                                insert_source,
                                                {},
                                                make_collection(CollectionKind::Bin,
                                                                "bin-insert-impact",
                                                                "Insert Impact Bin",
                                                                "bin-insert-impact"),
                                                "group-insert",
                                                "Insert Group",
                                                {},
                                                {},
                                                {},
                                                {},
                                                0,
                                                {},
                                                {},
                                                false,
                                                true);

    BatchPlacementRequest insert_request;
    insert_request.sequence = &sequence;
    insert_request.mode = PlacementMode::Insert;
    insert_request.target.position = Rational(2, 1);
    insert_request.items.push_back(std::move(insert_item));
    auto insert_result = ingress.place(insert_request);
    require(insert_result.ok() && insert_result.value().placed.size() == 1,
            "insert impact placement should place the incoming clip");

    AssetReferenceQuery base_query;
    base_query.asset_id = base_asset_id;
    const auto base_summary = ingress.reference_summary(base_query);
    require(base_summary.clip_count == 2,
            "insert impact summary should expose the split live references");

    const auto base_logs = ingress.asset_log(base_query);
    require(base_logs.size() == 3,
            "insert impact asset log should include append plus both affected existing-clip logs");
    require(count_log_actions(base_logs, "append") == 1,
            "insert impact asset log should keep the original append entry");
    require(count_log_actions(base_logs, "insert_adjust_existing") == 1,
            "insert impact asset log should log the trimmed existing clip");
    require(count_log_actions(base_logs, "insert_split_existing") == 1,
            "insert impact asset log should log the split continuation clip");

    CollectionReferenceQuery collection_query;
    collection_query.kind = CollectionKind::Bin;
    collection_query.collection_key = "bin-insert-impact";
    collection_query.source_bin_id = "bin-insert-impact";
    collection_query.require_kind_match = true;

    const auto collection_logs = ingress.collection_log(collection_query);
    require(collection_logs.size() == 4,
            "insert impact collection log should include the incoming insert and both existing-clip impact logs");

    auto clip_ids = collect_asset_clip_ids(sequence, base_asset_id);
    require(clip_ids.size() == 2,
            "insert impact sequence should retain two live clips for the base asset");
    std::vector<size_t> clip_log_sizes;
    clip_log_sizes.reserve(clip_ids.size());
    for (const auto& clip_id : clip_ids) {
        clip_log_sizes.push_back(ingress.clip_log(clip_id).size());
    }
    std::sort(clip_log_sizes.begin(), clip_log_sizes.end());
    require(clip_log_sizes == std::vector<size_t>{1, 2},
            "insert impact clip logs should keep the original clip history and log the split continuation");

    fs::remove_all(root, ec);
}

void assert_overwrite_mode_logs_removed_existing_ingress_clips() {
    const fs::path root =
        fs::temp_directory_path() / "hola_asset_ingest_overwrite_impacts";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path base_source = root / "media" / "overwrite_base.mov";
    const fs::path overwrite_source = root / "media" / "overwrite_incoming.mov";
    write_text(base_source, "overwrite-base");
    write_text(overwrite_source, "overwrite-incoming");

    SequenceSettings settings;
    settings.name = "Overwrite Journal Impacts";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    Sequence sequence(settings);

    AssetIngress ingress;
    const StableId base_asset_id = StableId::generate();

    PlacementItem base_item = make_video_item(base_asset_id,
                                              "asset-overwrite-base",
                                              "Overwrite Base",
                                              base_source,
                                              {},
                                              make_collection(CollectionKind::Bin,
                                                              "bin-overwrite-impact",
                                                              "Overwrite Impact Bin",
                                                              "bin-overwrite-impact"),
                                              "group-overwrite",
                                              "Overwrite Group",
                                              {},
                                              {},
                                              {},
                                              {},
                                              0,
                                              {},
                                              {},
                                              false,
                                              true);

    BatchPlacementRequest base_request;
    base_request.sequence = &sequence;
    base_request.mode = PlacementMode::Append;
    base_request.items.push_back(std::move(base_item));
    auto base_result = ingress.place(base_request);
    require(base_result.ok() && base_result.value().placed.size() == 1,
            "overwrite impact setup should place the base clip");

    PlacementItem overwrite_item = make_video_item(StableId::generate(),
                                                   "asset-overwrite-incoming",
                                                   "Overwrite Incoming",
                                                   overwrite_source,
                                                   {},
                                                   make_collection(CollectionKind::Bin,
                                                                   "bin-overwrite-impact",
                                                                   "Overwrite Impact Bin",
                                                                   "bin-overwrite-impact"),
                                                   "group-overwrite",
                                                   "Overwrite Group",
                                                   {},
                                                   {},
                                                   {},
                                                   {},
                                                   0,
                                                   {},
                                                   {},
                                                   false,
                                                   true);

    BatchPlacementRequest overwrite_request;
    overwrite_request.sequence = &sequence;
    overwrite_request.mode = PlacementMode::Overwrite;
    overwrite_request.target.position = Rational(0);
    overwrite_request.items.push_back(std::move(overwrite_item));
    auto overwrite_result = ingress.place(overwrite_request);
    require(overwrite_result.ok() && overwrite_result.value().placed.size() == 1,
            "overwrite impact placement should place the incoming clip");

    AssetReferenceQuery base_query;
    base_query.asset_id = base_asset_id;
    const auto base_summary = ingress.reference_summary(base_query);
    require(base_summary.clip_count == 0,
            "overwrite impact summary should drop the removed base clip from live references");

    const auto base_logs = ingress.asset_log(base_query);
    require(base_logs.size() == 2,
            "overwrite impact asset log should retain append and removal history");
    require(count_log_actions(base_logs, "append") == 1,
            "overwrite impact asset log should keep the original append entry");
    require(count_log_actions(base_logs, "overwrite_remove_existing") == 1,
            "overwrite impact asset log should log removal of the replaced clip");

    CollectionReferenceQuery collection_query;
    collection_query.kind = CollectionKind::Bin;
    collection_query.collection_key = "bin-overwrite-impact";
    collection_query.source_bin_id = "bin-overwrite-impact";
    collection_query.require_kind_match = true;

    const auto live_collection = ingress.collection_reference_summary(collection_query);
    require(live_collection.clip_count == 1,
            "overwrite impact live collection summary should keep only the incoming replacement");
    const auto collection_logs = ingress.collection_log(collection_query);
    require(collection_logs.size() == 3,
            "overwrite impact collection log should retain the removed existing clip history");

    fs::remove_all(root, ec);
}

void assert_nested_sequence_ingest_rules() {
    AssetIngress ingress;

    SequenceSettings settings;
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    settings.name = "Intro";
    Sequence intro(settings);
    seed_nested_source_sequence(intro, "intro-source", Rational(3, 1));

    settings.name = "Scene";
    Sequence scene(settings);
    seed_nested_source_sequence(scene, "scene-source", Rational(4, 1));

    settings.name = "Master";
    Sequence master(settings);

    CollectionPlacementBuilder scene_builder;
    scene_builder.set_bin_collection("bin-scenes", "Scenes");
    auto scene_add = scene_builder.add_nested_sequence(intro);
    if (!scene_add.ok()) {
        fail("scene nested builder add failed: " + scene_add.error().to_string());
    }

    CollectionPlacementBuildOptions scene_options;
    scene_options.sequence = &scene;
    scene_options.mode = PlacementMode::Append;
    scene_options.sequence_version_id = "scene-v1";
    scene_options.review_round_id = "review-scene";

    auto scene_request = scene_builder.build(scene_options);
    if (!scene_request.ok()) {
        fail("scene nested builder failed: " + scene_request.error().to_string());
    }
    require(scene_request.value().items.size() == 1,
            "scene nested request should expose one item");
    require(scene_request.value().items[0].content_kind
                == PlacementContentKind::NestedSequence,
            "scene nested request should preserve nested-sequence content kind");
    require(scene_request.value().items[0].identity.asset_key == sequence_asset_key(intro),
            "scene nested request should default the sequence asset key");
    require(scene_request.value().items[0].spec.spec_name == "nested_sequence",
            "scene nested request should default the nested-sequence spec name");

    auto scene_preflight = ingress.preflight(scene_request.value());
    if (!scene_preflight.ok()) {
        fail("scene nested preflight failed: " + scene_preflight.error().to_string());
    }
    require(scene_preflight.value().accepted,
            "scene nested preflight should be accepted");
    require(scene_preflight.value().items.size() == 1,
            "scene nested preflight should expose one item");
    require(scene_preflight.value().items[0].content_kind
                == PlacementContentKind::NestedSequence,
            "scene nested preflight should classify the nested content kind");
    require(scene_preflight.value().items[0].resolved_media_path
                == "sequence://" + std::to_string(intro.uid()),
            "scene nested preflight should resolve the sequence media path");

    auto scene_result = ingress.place(scene_request.value());
    if (!scene_result.ok()) {
        fail("scene nested placement failed: " + scene_result.error().to_string());
    }
    require(scene_result.value().placed.size() == 1,
            "scene nested placement should place one clip");
    require(scene_result.value().placed[0].content_kind
                == PlacementContentKind::NestedSequence,
            "scene nested placement should preserve the nested content kind");
    require(scene_result.value().placed[0].source_sequence_uid == intro.uid(),
            "scene nested placement should preserve the source sequence uid");
    require(scene_result.value().placed[0].resolved_media_path
                == "sequence://" + std::to_string(intro.uid()),
            "scene nested placement should resolve the sequence media path");
    require(scene_result.value().placed[0].timeline_out
                == scene_result.value().placed[0].timeline_in + intro.duration(),
            "scene nested placement should adopt the child sequence duration");

    CollectionPlacementBuilder master_builder;
    master_builder.set_version_collection("master-v1", 1, "Master", "bin-scenes");
    auto master_add = master_builder.add_nested_sequence(scene);
    if (!master_add.ok()) {
        fail("master nested builder add failed: " + master_add.error().to_string());
    }

    CollectionPlacementBuildOptions master_options;
    master_options.sequence = &master;
    master_options.mode = PlacementMode::Append;
    master_options.sequence_version_id = "master-v1";
    master_options.review_round_id = "review-master";

    auto master_request = master_builder.build(master_options);
    if (!master_request.ok()) {
        fail("master nested builder failed: " + master_request.error().to_string());
    }

    auto master_result = ingress.place(master_request.value());
    if (!master_result.ok()) {
        fail("master nested placement failed: " + master_result.error().to_string());
    }
    require(master_result.value().placed.size() == 1,
            "master nested placement should place one clip");
    require(master_result.value().placed[0].source_sequence_uid == scene.uid(),
            "master nested placement should preserve the nested scene uid");

    AssetReferenceQuery scene_query;
    scene_query.asset_key = sequence_asset_key(scene);
    auto scene_summary = ingress.reference_summary(scene_query);
    require(scene_summary.clip_count == 1,
            "scene asset summary should expose one nested clip");
    require(scene_summary.sequence_count == 1,
            "scene asset summary should expose one owning sequence");
    require(scene_summary.sites.size() == 1,
            "scene asset summary should expose one nested site");
    require(scene_summary.sites[0].resolved_media_path
                == "sequence://" + std::to_string(scene.uid()),
            "scene asset summary should preserve the sequence media path");

    CollectionPlacementBuilder cycle_builder;
    cycle_builder.set_bin_collection("bin-scenes", "Scenes");
    auto cycle_add = cycle_builder.add_nested_sequence(master);
    if (!cycle_add.ok()) {
        fail("cycle nested builder add failed: " + cycle_add.error().to_string());
    }

    CollectionPlacementBuildOptions cycle_options;
    cycle_options.sequence = &intro;
    cycle_options.mode = PlacementMode::Append;
    cycle_options.sequence_version_id = "intro-v1";
    cycle_options.review_round_id = "review-cycle";

    auto cycle_request = cycle_builder.build(cycle_options);
    if (!cycle_request.ok()) {
        fail("cycle nested builder failed: " + cycle_request.error().to_string());
    }

    auto cycle_preflight = ingress.preflight(cycle_request.value());
    if (!cycle_preflight.ok()) {
        fail("cycle nested preflight failed: " + cycle_preflight.error().to_string());
    }
    require(!cycle_preflight.value().accepted,
            "cycle nested preflight should be rejected");
    require(cycle_preflight.value().summary.nested_sequence_cycle_count == 1,
            "cycle nested preflight should count one cycle rejection");
    require(cycle_preflight.value().items.size() == 1,
            "cycle nested preflight should expose one item");
    require(cycle_preflight.value().items[0].disposition
                == PlacementPreviewDisposition::Rejected,
            "cycle nested item should be rejected");
    require(has_issue_code(cycle_preflight.value().items[0].validation,
                           ValidationCode::NestedSequenceCycle),
            "cycle nested item should report a nested-sequence cycle");

    auto cycle_result = ingress.place(cycle_request.value());
    if (!cycle_result.ok()) {
        fail("cycle nested placement failed unexpectedly: "
             + cycle_result.error().to_string());
    }
    require(cycle_result.value().placed.empty(),
            "cycle nested placement should not place any clips");
    require(cycle_result.value().skipped.size() == 1,
            "cycle nested placement should skip one clip");
    require(cycle_result.value().skipped[0].code == ValidationCode::NestedSequenceCycle,
            "cycle nested placement should preserve the cycle validation code");

    require(ingress.journal().size() == 3,
            "nested sequence journal should include two placements and one skipped cycle");
}

void assert_reference_summary_keeps_sequence_and_clip_versions_separate() {
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / "hola_asset_ingest_binding_contract";
    fs::remove_all(root, ec);

    const fs::path source_path = root / "media" / "binding_contract.mov";
    write_text(source_path, "binding-contract");

    SequenceSettings settings;
    settings.name = "Binding Contract";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence sequence(settings);
    AssetIngress ingress;

    CollectionPlacementBuilder builder;
    builder.set_bin_collection("bin-review", "Review Bin");
    builder.set_version("v2", 2);
    auto add_result =
        builder.add_asset(make_video_asset(source_path, "Binding Contract Clip"));
    if (!add_result.ok()) {
        fail("binding contract add failed: " + add_result.error().to_string());
    }

    CollectionPlacementBuildOptions options;
    options.sequence = &sequence;
    options.mode = PlacementMode::Append;
    options.keep_lane_separation = true;
    options.sequence_version_id = "cut-review";
    options.review_round_id = "review-02";

    auto request = builder.build(options);
    if (!request.ok()) {
        fail("binding contract build failed: " + request.error().to_string());
    }

    auto placed = ingress.place(request.value());
    if (!placed.ok()) {
        fail("binding contract placement failed: " + placed.error().to_string());
    }
    require(placed.value().placed.size() == 1,
            "binding contract placement should place one clip");

    AssetReferenceQuery asset_query;
    asset_query.asset_id = placed.value().placed[0].asset_id;
    const auto asset_summary = ingress.reference_summary(asset_query);
    require(asset_summary.sites.size() == 1,
            "binding contract asset summary should expose one site");
    require(asset_summary.sites[0].sequence_version_id == "cut-review",
            "asset summary should preserve the batch sequence version id");
    require(asset_summary.sites[0].version_id == "v2",
            "asset summary should preserve the clip version id");
    require(asset_summary.sites[0].review_round_id == "review-02",
            "asset summary should preserve the review round id");

    CollectionReferenceQuery collection_query;
    collection_query.source_bin_id = "bin-review";
    collection_query.require_kind_match = true;
    const auto collection_summary = ingress.collection_reference_summary(collection_query);
    require(collection_summary.sites.size() == 1,
            "binding contract collection summary should expose one site");
    require(collection_summary.sites[0].sequence_version_id == "cut-review",
            "collection summary should preserve the batch sequence version id");
    require(collection_summary.sites[0].version_id == "v2",
            "collection summary should preserve the clip version id");
    require(collection_summary.sites[0].review_round_id == "review-02",
            "collection summary should preserve the review round id");

    const auto collection_assets = ingress.collection_asset_reference_summaries(collection_query);
    require(collection_assets.size() == 1,
            "binding contract collection asset summaries should expose one asset");
    require(collection_assets[0].sites.size() == 1,
            "binding contract collection asset summary should expose one site");
    require(collection_assets[0].sites[0].sequence_version_id == "cut-review",
            "collection asset summary should preserve the batch sequence version id");
    require(collection_assets[0].sites[0].version_id == "v2",
            "collection asset summary should preserve the clip version id");
    require(collection_assets[0].sites[0].review_round_id == "review-02",
            "collection asset summary should preserve the review round id");

    fs::remove_all(root, ec);
}

void assert_tag_set_collection_query_compatibility() {
    AssetIngress ingress;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / "hola_asset_ingest_tagset_compat";
    fs::remove_all(root, ec);
    const fs::path source_path = root / "media" / "tagset_compat.mov";
    write_text(source_path, "tagset-compat");

    SequenceSettings settings;
    settings.name = "Compatibility";
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);

    Sequence sequence(settings);

    PlacementItem item = make_video_item(StableId::generate(),
                                         "asset-tag-compat",
                                         "Hero Select Compat",
                                         source_path,
                                         {},
                                         make_collection(CollectionKind::TagSet,
                                                         "select,hero",
                                                         "Hero Select",
                                                         "bin-compat"),
                                         "group-compat",
                                         "Compat Group",
                                         {},
                                         {},
                                         {},
                                         {},
                                         0,
                                         {},
                                         {"select", "hero"},
                                         false,
                                         true);

    BatchPlacementRequest request;
    request.sequence = &sequence;
    request.items.push_back(std::move(item));

    auto place_result = ingress.place(request);
    if (!place_result.ok()) {
        fail("tag-set compatibility placement failed: "
             + place_result.error().to_string());
    }
    require(place_result.value().placed.size() == 1,
            "tag-set compatibility placement should place one clip");

    CollectionReferenceQuery query;
    query.kind = CollectionKind::TagSet;
    query.collection_key = "hero,select";
    query.source_bin_id = "bin-compat";
    query.require_kind_match = true;

    const auto summary = ingress.collection_reference_summary(query);
    require(summary.asset_count == 1,
            "normalized tag-set query should match the stored asset");
    require(summary.clip_count == 1,
            "normalized tag-set query should match the stored clip");
    require(summary.collection_key == "hero,select",
            "tag-set summary should expose the normalized query key");
    require(summary.sites.size() == 1,
            "tag-set summary should expose one site");
    require(summary.sites[0].collection_key == "select,hero",
            "tag-set summary should preserve the stored legacy collection key");

    const auto journal = ingress.collection_log(query);
    require(journal.size() == 1,
            "normalized tag-set query should match the legacy journal entry");

    fs::remove_all(root, ec);
}

} // namespace

int main() {
    try {
        assert_asset_ingest_rules();
        assert_insert_mode_logs_impacted_existing_ingress_clips();
        assert_overwrite_mode_logs_removed_existing_ingress_clips();
        assert_nested_sequence_ingest_rules();
        assert_reference_summary_keeps_sequence_and_clip_versions_separate();
        assert_tag_set_collection_query_compatibility();
        std::cout << "asset_ingest_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    }
}
