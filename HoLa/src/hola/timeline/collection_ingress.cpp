#include "hola/timeline/collection_ingress.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <string_view>
#include <unordered_set>

namespace hola::timeline {
namespace {

bool collection_ref_is_empty(const CollectionRef& ref) {
    return ref.collection_id.is_nil()
        && ref.collection_key.empty()
        && ref.label.empty()
        && ref.source_bin_id.empty();
}

void merge_collection_ref(CollectionRef& dst, const CollectionRef& defaults) {
    const bool dst_is_empty = collection_ref_is_empty(dst);
    if (dst_is_empty) {
        dst.kind = defaults.kind;
    }
    if (dst.collection_id.is_nil()) {
        dst.collection_id = defaults.collection_id;
    }
    if (dst.collection_key.empty()) {
        dst.collection_key = defaults.collection_key;
    }
    if (dst.label.empty()) {
        dst.label = defaults.label;
    }
    if (dst.source_bin_id.empty()) {
        dst.source_bin_id = defaults.source_bin_id;
    }
}

void merge_grouping(MaterialGrouping& dst, const MaterialGrouping& defaults) {
    merge_collection_ref(dst.collection, defaults.collection);
    if (dst.origin_group_id.empty()) {
        dst.origin_group_id = defaults.origin_group_id;
    }
    if (dst.origin_group_label.empty()) {
        dst.origin_group_label = defaults.origin_group_label;
    }
    if (dst.candidate_set_id.empty()) {
        dst.candidate_set_id = defaults.candidate_set_id;
    }
    if (dst.candidate_set_label.empty()) {
        dst.candidate_set_label = defaults.candidate_set_label;
    }
    if (dst.shooting_day_id.empty()) {
        dst.shooting_day_id = defaults.shooting_day_id;
    }
    if (dst.camera_angle_id.empty()) {
        dst.camera_angle_id = defaults.camera_angle_id;
    }
    if (dst.character_id.empty()) {
        dst.character_id = defaults.character_id;
    }
    if (dst.version_id.empty()) {
        dst.version_id = defaults.version_id;
    }
    if (dst.version_order == 0) {
        dst.version_order = defaults.version_order;
    }
    if (dst.review_round_id.empty()) {
        dst.review_round_id = defaults.review_round_id;
    }
    if (dst.tags.empty()) {
        dst.tags = defaults.tags;
    }
}

bool spec_is_default_like(const EditabilitySpec& spec) {
    return spec.editable
        && !spec.locked
        && spec.allow_timeline_edit
        && spec.spec_name.empty()
        && spec.spec_revision.empty()
        && spec.width == 0
        && spec.height == 0
        && spec.frame_rate.is_zero();
}

void merge_spec(EditabilitySpec& dst, const EditabilitySpec& defaults) {
    if (spec_is_default_like(dst)) {
        dst = defaults;
        return;
    }

    if (dst.spec_name.empty()) {
        dst.spec_name = defaults.spec_name;
    }
    if (dst.spec_revision.empty()) {
        dst.spec_revision = defaults.spec_revision;
    }
    if (dst.width == 0) {
        dst.width = defaults.width;
    }
    if (dst.height == 0) {
        dst.height = defaults.height;
    }
    if (dst.frame_rate.is_zero()) {
        dst.frame_rate = defaults.frame_rate;
    }
}

void seed_followup_defaults_from_imported_item(EditabilitySpec& spec,
                                               Rational& source_in,
                                               Rational& source_out,
                                               Rational& preferred_duration,
                                               bool& candidate_only,
                                               bool& adopted,
                                               bool& is_reflux,
                                               const PlacementItem& item) {
    if (spec_is_default_like(spec) && !spec_is_default_like(item.spec)) {
        spec = item.spec;
    }
    if (source_in.is_zero() && !item.source_in.is_zero()) {
        source_in = item.source_in;
    }
    if (source_out.is_zero() && !item.source_out.is_zero()) {
        source_out = item.source_out;
    }
    if (preferred_duration.is_zero() && !item.preferred_duration.is_zero()) {
        preferred_duration = item.preferred_duration;
    }
    if (!candidate_only && !adopted && (item.candidate_only || item.adopted)) {
        candidate_only = item.candidate_only;
        adopted = item.adopted;
    }
    if (!is_reflux && item.is_reflux) {
        is_reflux = true;
    }
}

bool specs_match_for_followup_seed(const EditabilitySpec& lhs,
                                   const EditabilitySpec& rhs) {
    return lhs.editable == rhs.editable
        && lhs.locked == rhs.locked
        && lhs.allow_timeline_edit == rhs.allow_timeline_edit
        && lhs.spec_name == rhs.spec_name
        && lhs.spec_revision == rhs.spec_revision
        && lhs.width == rhs.width
        && lhs.height == rhs.height
        && lhs.frame_rate == rhs.frame_rate;
}

void seed_followup_defaults_from_imported_items(EditabilitySpec& spec,
                                                Rational& source_in,
                                                Rational& source_out,
                                                Rational& preferred_duration,
                                                bool& candidate_only,
                                                bool& adopted,
                                                bool& is_reflux,
                                                const std::vector<PlacementItem>& items) {
    if (items.empty()) {
        return;
    }

    PlacementItem seed = items.front();
    for (size_t index = 1; index < items.size(); ++index) {
        const auto& item = items[index];
        if (!specs_match_for_followup_seed(seed.spec, item.spec)) {
            seed.spec = {};
        }
        if (seed.source_in != item.source_in) {
            seed.source_in = {};
        }
        if (seed.source_out != item.source_out) {
            seed.source_out = {};
        }
        if (seed.preferred_duration != item.preferred_duration) {
            seed.preferred_duration = {};
        }
        if (seed.candidate_only != item.candidate_only
            || seed.adopted != item.adopted) {
            seed.candidate_only = false;
            seed.adopted = false;
        }
        if (seed.is_reflux != item.is_reflux) {
            seed.is_reflux = false;
        }
    }

    seed_followup_defaults_from_imported_item(spec,
                                              source_in,
                                              source_out,
                                              preferred_duration,
                                              candidate_only,
                                              adopted,
                                              is_reflux,
                                              seed);
}

std::string path_stem_or_filename(std::string_view path) {
    if (path.empty()) {
        return {};
    }

    const std::filesystem::path fs_path{std::string(path)};
    std::string name = fs_path.stem().string();
    if (!name.empty()) {
        return name;
    }
    name = fs_path.filename().string();
    if (!name.empty()) {
        return name;
    }
    return std::string(path);
}

std::string fallback_display_name(const MaterialIdentity& identity) {
    if (!identity.display_name.empty()) {
        return identity.display_name;
    }
    if (!identity.asset_key.empty()) {
        return identity.asset_key;
    }
    if (!identity.source_path.empty()) {
        return path_stem_or_filename(identity.source_path);
    }
    if (!identity.proxy_path.empty()) {
        return path_stem_or_filename(identity.proxy_path);
    }
    if (!identity.asset_id.is_nil()) {
        return identity.asset_id.to_string();
    }
    return "Clip";
}

bool contains_token(std::string_view text, std::string_view token) {
    if (text.empty() || token.empty() || token.size() > text.size()) {
        return false;
    }

    for (size_t index = 0; index + token.size() <= text.size(); ++index) {
        bool matches = true;
        for (size_t token_index = 0; token_index < token.size(); ++token_index) {
            const unsigned char lhs =
                static_cast<unsigned char>(text[index + token_index]);
            const unsigned char rhs =
                static_cast<unsigned char>(token[token_index]);
            if (std::tolower(lhs) != std::tolower(rhs)) {
                matches = false;
                break;
            }
        }
        if (matches) {
            return true;
        }
    }
    return false;
}

PlacementContentKind infer_content_kind(const AssetInfo& asset) {
    const bool looks_audio = contains_token(asset.media_type, "audio")
        || ((asset.channels > 0 || asset.sample_rate > 0)
            && asset.width == 0 && asset.height == 0
            && asset.frame_rate <= 0.0);
    return looks_audio ? PlacementContentKind::AudioClip
                       : PlacementContentKind::VideoClip;
}

std::string infer_spec_name(const AssetInfo& asset,
                            PlacementContentKind content_kind) {
    if (!asset.media_type.empty()) {
        return asset.media_type;
    }
    return content_kind == PlacementContentKind::AudioClip ? "audio" : "video";
}

std::string default_sequence_asset_key(const ::hola::Sequence& sequence) {
    return "sequence:" + std::to_string(sequence.uid());
}

std::string join_non_empty(const std::vector<std::string>& values,
                           std::string_view delimiter) {
    std::string joined;
    for (const auto& value : values) {
        if (value.empty()) {
            continue;
        }
        if (!joined.empty()) {
            joined += delimiter;
        }
        joined += value;
    }
    return joined;
}

std::vector<std::string> canonicalize_tags(std::vector<std::string> tags) {
    return canonicalize_collection_tags(std::move(tags));
}

std::vector<std::string> tags_from_collection_key(std::string_view collection_key) {
    std::vector<std::string> tags;
    if (collection_key.empty()) {
        return tags;
    }

    size_t offset = 0;
    while (offset <= collection_key.size()) {
        const size_t separator = collection_key.find(',', offset);
        if (separator == std::string_view::npos) {
            tags.emplace_back(collection_key.substr(offset));
            break;
        }

        tags.emplace_back(collection_key.substr(offset, separator - offset));
        offset = separator + 1;
    }

    return canonicalize_tags(std::move(tags));
}

std::string canonical_tag_collection_key_value(const std::vector<std::string>& tags) {
    return ::hola::timeline::canonical_tag_collection_key(tags);
}

std::string first_non_empty(std::initializer_list<std::string_view> values) {
    for (std::string_view value : values) {
        if (!value.empty()) {
            return std::string(value);
        }
    }
    return {};
}

std::string collection_usage_asset_key(const CollectionReferenceSite& site) {
    if (!site.asset_key.empty()) {
        return site.asset_key;
    }
    if (!site.asset_id.is_nil()) {
        return site.asset_id.to_string();
    }
    return site.clip_id.to_string();
}

std::string collection_usage_effective_version_binding(
    const CollectionReferenceSite& site) {
    if (!site.version_id.empty()) {
        return site.version_id;
    }
    return site.sequence_version_id;
}

std::string collection_usage_summary_key(const CollectionReferenceSite& site) {
    if (!site.collection_id.is_nil()) {
        return site.collection_id.to_string();
    }

    return std::to_string(static_cast<i32>(site.collection_kind))
        + "|" + site.source_bin_id
        + "|" + site.collection_key
        + "|" + site.collection_label;
}

struct CollectionUsageAccumulator {
    CollectionReferenceSummary summary;
    std::unordered_set<std::string> asset_keys;
    std::unordered_set<u64> sequence_ids;
    std::unordered_set<std::string> version_ids;
    std::unordered_set<std::string> review_round_ids;
};

std::vector<CollectionReferenceSummary> build_collection_usage_breakdown(
    const std::vector<CollectionReferenceSite>& sites) {
    std::vector<CollectionUsageAccumulator> accumulators;
    std::unordered_map<std::string, size_t> index_by_key;

    for (const auto& site : sites) {
        const std::string key = collection_usage_summary_key(site);
        auto [it, inserted] = index_by_key.emplace(key, accumulators.size());
        if (inserted) {
            CollectionUsageAccumulator accumulator;
            accumulator.summary.collection_id = site.collection_id;
            accumulator.summary.kind = site.collection_kind;
            accumulator.summary.collection_key = site.collection_key;
            accumulator.summary.collection_label = site.collection_label;
            accumulator.summary.source_bin_id = site.source_bin_id;
            accumulator.summary.version_order = site.collection_kind == CollectionKind::VersionSet
                ? site.version_order
                : 0;
            accumulators.push_back(std::move(accumulator));
        }

        auto& accumulator = accumulators[it->second];
        auto& summary = accumulator.summary;
        if (summary.collection_id.is_nil() && !site.collection_id.is_nil()) {
            summary.collection_id = site.collection_id;
        }
        if (summary.collection_key.empty()) {
            summary.collection_key = site.collection_key;
        }
        if (summary.collection_label.empty()) {
            summary.collection_label = site.collection_label;
        }
        if (summary.source_bin_id.empty()) {
            summary.source_bin_id = site.source_bin_id;
        }
        if (site.collection_kind == CollectionKind::VersionSet) {
            summary.version_order = std::max(summary.version_order, site.version_order);
        }

        ++summary.clip_count;
        if (site.candidate) {
            ++summary.candidate_count;
        }
        if (site.adopted) {
            ++summary.adopted_count;
        }
        if (site.used_proxy) {
            ++summary.proxy_count;
        }
        if (site.offline_placeholder) {
            ++summary.offline_placeholder_count;
        }

        const std::string asset_key = collection_usage_asset_key(site);
        if (!asset_key.empty()) {
            accumulator.asset_keys.insert(asset_key);
        }
        if (site.sequence_uid != 0) {
            accumulator.sequence_ids.insert(site.sequence_uid);
        }

        const std::string version_id = collection_usage_effective_version_binding(site);
        if (!version_id.empty()) {
            accumulator.version_ids.insert(version_id);
        }
        if (!site.review_round_id.empty()) {
            accumulator.review_round_ids.insert(site.review_round_id);
        }

        summary.sites.push_back(site);
    }

    std::vector<CollectionReferenceSummary> summaries;
    summaries.reserve(accumulators.size());
    for (auto& accumulator : accumulators) {
        accumulator.summary.asset_count = static_cast<i32>(accumulator.asset_keys.size());
        accumulator.summary.sequence_count =
            static_cast<i32>(accumulator.sequence_ids.size());
        accumulator.summary.version_count =
            static_cast<i32>(accumulator.version_ids.size());
        accumulator.summary.review_round_count =
            static_cast<i32>(accumulator.review_round_ids.size());
        summaries.push_back(std::move(accumulator.summary));
    }

    std::sort(summaries.begin(), summaries.end(),
              [](const CollectionReferenceSummary& lhs,
                 const CollectionReferenceSummary& rhs) {
                  if (lhs.kind != rhs.kind) {
                      return static_cast<i32>(lhs.kind) < static_cast<i32>(rhs.kind);
                  }

                  const std::string_view lhs_name = lhs.collection_label.empty()
                      ? std::string_view(lhs.collection_key)
                      : std::string_view(lhs.collection_label);
                  const std::string_view rhs_name = rhs.collection_label.empty()
                      ? std::string_view(rhs.collection_key)
                      : std::string_view(rhs.collection_label);
                  if (lhs_name != rhs_name) {
                      return lhs_name < rhs_name;
                  }
                  if (lhs.collection_key != rhs.collection_key) {
                      return lhs.collection_key < rhs.collection_key;
                  }
                  return lhs.source_bin_id < rhs.source_bin_id;
              });

    return summaries;
}

void accumulate_report_log_counts(CollectionPlacementReport& report,
                                  const std::vector<PlacementLogEntry>& journal) {
    for (const auto& entry : journal) {
        if (entry.used_proxy) {
            ++report.proxy_count;
        }
        if (entry.offline_placeholder) {
            ++report.offline_placeholder_count;
        }
        if (entry.skipped) {
            ++report.skipped_count;
        }
    }
}

CollectionRef make_collection_ref(CollectionKind kind,
                                  std::string collection_key,
                                  std::string label,
                                  std::string source_bin_id,
                                  StableId collection_id) {
    CollectionRef ref;
    ref.collection_id = collection_id;
    ref.kind = kind;
    ref.collection_key = std::move(collection_key);
    ref.label = std::move(label);
    ref.source_bin_id = std::move(source_bin_id);
    if (ref.kind == CollectionKind::Bin) {
        if (ref.source_bin_id.empty()) {
            ref.source_bin_id = ref.collection_key;
        }
        if (ref.collection_key.empty()) {
            ref.collection_key = ref.source_bin_id;
        }
    }
    return ref;
}

CollectionReferenceQuery make_exact_collection_query(CollectionKind kind,
                                                     std::string collection_key,
                                                     std::string source_bin_id) {
    CollectionReferenceQuery query;
    query.kind = kind;
    query.collection_key = std::move(collection_key);
    query.source_bin_id = std::move(source_bin_id);
    query.require_kind_match = true;

    if (query.kind == CollectionKind::Bin) {
        if (query.collection_key.empty()) {
            query.collection_key = query.source_bin_id;
        }
        if (query.source_bin_id.empty()) {
            query.source_bin_id = query.collection_key;
        }
    }

    return query;
}

CollectionReferenceQuery make_dimension_query(
    CollectionKind kind,
    std::string source_bin_id = {},
    std::string origin_group_id = {},
    std::string shooting_day_id = {},
    std::string camera_angle_id = {},
    std::string character_id = {},
    std::string version_id = {},
    std::string review_round_id = {},
    std::string tag = {}) {
    CollectionReferenceQuery query;
    query.kind = kind;
    query.source_bin_id = std::move(source_bin_id);
    query.origin_group_id = std::move(origin_group_id);
    query.shooting_day_id = std::move(shooting_day_id);
    query.camera_angle_id = std::move(camera_angle_id);
    query.character_id = std::move(character_id);
    query.version_id = std::move(version_id);
    query.review_round_id = std::move(review_round_id);
    query.tag = std::move(tag);
    return query;
}

CollectionAssetReferenceSummary make_empty_collection_asset_summary(
    const AssetReferenceQuery& query) {
    CollectionAssetReferenceSummary summary;
    summary.asset_id = query.asset_id;
    summary.asset_key = query.asset_key;
    summary.source_path = query.source_path;
    return summary;
}

bool matches_asset_key_query(std::string_view asset_key,
                             const CollectionAssetReferenceSummary& summary) {
    if (asset_key.empty()) {
        return false;
    }

    if (asset_key == summary.asset_key) {
        return true;
    }

    if (!summary.asset_id.is_nil() && asset_key == summary.asset_id.to_string()) {
        return true;
    }

    return std::any_of(summary.sites.begin(), summary.sites.end(),
                       [&](const AssetReferenceSite& site) {
                           return site.sequence_uid != 0
                               && asset_key
                                   == ("sequence:" + std::to_string(site.sequence_uid));
                       });
}

bool matches_asset_query(const AssetReferenceQuery& query,
                         const CollectionAssetReferenceSummary& summary) {
    bool has_filter = false;

    if (!query.asset_id.is_nil()) {
        has_filter = true;
        if (summary.asset_id.is_nil() || query.asset_id != summary.asset_id) {
            return false;
        }
    }

    if (!query.asset_key.empty()) {
        has_filter = true;
        if (!matches_asset_key_query(query.asset_key, summary)) {
            return false;
        }
    }

    if (!query.source_path.empty()) {
        has_filter = true;
        const bool source_matches =
            query.source_path == summary.source_path
            || query.source_path == summary.proxy_path
            || std::any_of(summary.sites.begin(), summary.sites.end(),
                           [&](const AssetReferenceSite& site) {
                               return query.source_path == site.source_path
                                   || query.source_path == site.proxy_path
                                   || query.source_path == site.resolved_media_path;
                           });
        if (!source_matches) {
            return false;
        }
    }

    return has_filter;
}

void reset_collection_defaults(MaterialGrouping& grouping,
                               bool& candidate_only,
                               bool& adopted,
                               bool& is_reflux) {
    grouping.collection = {};
    grouping.origin_group_id.clear();
    grouping.origin_group_label.clear();
    grouping.candidate_set_id.clear();
    grouping.candidate_set_label.clear();
    grouping.shooting_day_id.clear();
    grouping.camera_angle_id.clear();
    grouping.character_id.clear();
    grouping.version_id.clear();
    grouping.version_order = 0;
    grouping.review_round_id.clear();
    grouping.tags.clear();
    candidate_only = false;
    adopted = false;
    is_reflux = false;
}

void sync_collection_key(std::string& collection_key,
                         const std::string& grouping_key) {
    if (collection_key.empty()) {
        collection_key = grouping_key;
    }
}

void sync_grouping_key(std::string& grouping_key,
                       const std::string& collection_key) {
    if (grouping_key.empty()) {
        grouping_key = collection_key;
    }
}

void normalize_collection_binding(PlacementItem& item) {
    auto& grouping = item.grouping;
    auto& collection = grouping.collection;

    if (collection.kind == CollectionKind::Bin) {
        if (collection.source_bin_id.empty()) {
            collection.source_bin_id = collection.collection_key;
        }
        if (collection.collection_key.empty()) {
            collection.collection_key = collection.source_bin_id;
        }
    }

    switch (collection.kind) {
    case CollectionKind::BinGroup:
        sync_collection_key(collection.collection_key, grouping.origin_group_id);
        sync_grouping_key(grouping.origin_group_id, collection.collection_key);
        if (grouping.origin_group_label.empty()) {
            grouping.origin_group_label = collection.label;
        }
        if (collection.label.empty()) {
            collection.label = grouping.origin_group_label;
        }
        break;
    case CollectionKind::CandidateSet:
        sync_collection_key(collection.collection_key, grouping.candidate_set_id);
        sync_grouping_key(grouping.candidate_set_id, collection.collection_key);
        if (grouping.candidate_set_label.empty()) {
            grouping.candidate_set_label = collection.label;
        }
        if (collection.label.empty()) {
            collection.label = grouping.candidate_set_label;
        }
        item.candidate_only = true;
        item.adopted = false;
        break;
    case CollectionKind::ShootingDay:
        sync_collection_key(collection.collection_key, grouping.shooting_day_id);
        sync_grouping_key(grouping.shooting_day_id, collection.collection_key);
        break;
    case CollectionKind::CameraAngle:
        sync_collection_key(collection.collection_key, grouping.camera_angle_id);
        sync_grouping_key(grouping.camera_angle_id, collection.collection_key);
        break;
    case CollectionKind::Character:
        sync_collection_key(collection.collection_key, grouping.character_id);
        sync_grouping_key(grouping.character_id, collection.collection_key);
        break;
    case CollectionKind::VersionSet:
        sync_collection_key(collection.collection_key, grouping.version_id);
        sync_grouping_key(grouping.version_id, collection.collection_key);
        break;
    case CollectionKind::TagSet:
        grouping.tags = canonicalize_tags(std::move(grouping.tags));
        if (grouping.tags.empty()) {
            grouping.tags = tags_from_collection_key(collection.collection_key);
        }
        if (grouping.tags.empty()) {
            const std::string fallback_tag = first_non_empty({collection.label});
            if (!fallback_tag.empty()) {
                grouping.tags.push_back(std::move(fallback_tag));
            }
        }
        if (collection.collection_key.empty() && !grouping.tags.empty()) {
            collection.collection_key = canonical_tag_collection_key_value(grouping.tags);
        }
        break;
    case CollectionKind::ReviewRound:
        sync_collection_key(collection.collection_key, grouping.review_round_id);
        sync_grouping_key(grouping.review_round_id, collection.collection_key);
        break;
    case CollectionKind::Reflux:
        if (collection.collection_key.empty()) {
            collection.collection_key =
                first_non_empty({collection.label, grouping.origin_group_id});
        }
        item.is_reflux = true;
        break;
    case CollectionKind::Bin:
        break;
    }
}

void seed_grouping_defaults_from_collection(MaterialGrouping& grouping,
                                            bool& candidate_only,
                                            bool& adopted,
                                            bool& is_reflux) {
    if (collection_ref_is_empty(grouping.collection)) {
        return;
    }

    PlacementItem seed;
    seed.grouping = grouping;
    seed.candidate_only = candidate_only;
    seed.adopted = adopted;
    seed.is_reflux = is_reflux;
    normalize_collection_binding(seed);

    grouping = std::move(seed.grouping);
    candidate_only = seed.candidate_only;
    adopted = seed.adopted;
    is_reflux = seed.is_reflux;
}

bool collection_refs_match_for_default_seed(const CollectionRef& lhs,
                                            const CollectionRef& rhs) {
    if (collection_ref_is_empty(lhs) || collection_ref_is_empty(rhs)) {
        return false;
    }
    if (lhs.kind != rhs.kind) {
        return false;
    }
    if (!lhs.collection_id.is_nil()
        && !rhs.collection_id.is_nil()
        && lhs.collection_id != rhs.collection_id) {
        return false;
    }
    return lhs.collection_key == rhs.collection_key
        && lhs.source_bin_id == rhs.source_bin_id;
}

bool collect_collection_default_seed(const PlacementItem& item,
                                     CollectionRef& collection,
                                     i32& version_order) {
    collection = item.grouping.collection;
    if (collection_ref_is_empty(collection)) {
        return false;
    }
    version_order = collection.kind == CollectionKind::VersionSet
        ? item.grouping.version_order
        : 0;
    return true;
}

bool collect_collection_default_seed(const std::vector<PlacementItem>& items,
                                     CollectionRef& collection,
                                     i32& version_order) {
    if (items.empty()
        || !collect_collection_default_seed(items.front(),
                                            collection,
                                            version_order)) {
        return false;
    }

    for (size_t index = 1; index < items.size(); ++index) {
        const auto& item_collection = items[index].grouping.collection;
        if (!collection_refs_match_for_default_seed(collection, item_collection)) {
            return false;
        }
        if (!item_collection.label.empty()) {
            if (collection.label.empty()) {
                collection.label = item_collection.label;
            } else if (collection.label != item_collection.label) {
                return false;
            }
        }
        if (collection.kind == CollectionKind::VersionSet) {
            const i32 item_version_order = items[index].grouping.version_order;
            if (version_order == 0) {
                version_order = item_version_order;
            } else if (item_version_order != 0
                       && item_version_order != version_order) {
                return false;
            }
        }
    }

    return true;
}

void seed_collection_defaults_from_imported_items(
    MaterialGrouping& grouping,
    bool& candidate_only,
    bool& adopted,
    bool& is_reflux,
    const std::vector<PlacementItem>& items) {
    if (!collection_ref_is_empty(grouping.collection)) {
        return;
    }

    CollectionRef collection;
    i32 version_order = 0;
    if (!collect_collection_default_seed(items, collection, version_order)) {
        return;
    }

    reset_collection_defaults(grouping, candidate_only, adopted, is_reflux);
    grouping.collection = std::move(collection);
    if (grouping.collection.kind == CollectionKind::VersionSet) {
        grouping.version_order = version_order;
    }
    seed_grouping_defaults_from_collection(grouping,
                                           candidate_only,
                                           adopted,
                                           is_reflux);
}

void seed_collection_defaults_from_imported_item(MaterialGrouping& grouping,
                                                 bool& candidate_only,
                                                 bool& adopted,
                                                 bool& is_reflux,
                                                 const PlacementItem& item) {
    CollectionRef collection;
    i32 version_order = 0;
    if (!collection_ref_is_empty(grouping.collection)
        || !collect_collection_default_seed(item, collection, version_order)) {
        return;
    }

    reset_collection_defaults(grouping, candidate_only, adopted, is_reflux);
    grouping.collection = std::move(collection);
    if (grouping.collection.kind == CollectionKind::VersionSet) {
        grouping.version_order = version_order;
    }
    seed_grouping_defaults_from_collection(grouping,
                                           candidate_only,
                                           adopted,
                                           is_reflux);
}

void sync_collection_defaults_from_grouping(MaterialGrouping& grouping,
                                            bool& candidate_only,
                                            bool& adopted,
                                            bool& is_reflux) {
    if (collection_ref_is_empty(grouping.collection)) {
        return;
    }

    auto& collection = grouping.collection;
    switch (collection.kind) {
    case CollectionKind::Bin:
        if (collection.source_bin_id.empty()) {
            collection.source_bin_id = collection.collection_key;
        }
        if (collection.collection_key.empty()) {
            collection.collection_key = collection.source_bin_id;
        }
        break;
    case CollectionKind::BinGroup:
        collection.collection_key = grouping.origin_group_id;
        collection.label = grouping.origin_group_label;
        break;
    case CollectionKind::CandidateSet:
        collection.collection_key = grouping.candidate_set_id;
        collection.label = grouping.candidate_set_label;
        candidate_only = true;
        adopted = false;
        break;
    case CollectionKind::ShootingDay:
        collection.collection_key = grouping.shooting_day_id;
        break;
    case CollectionKind::CameraAngle:
        collection.collection_key = grouping.camera_angle_id;
        break;
    case CollectionKind::Character:
        collection.collection_key = grouping.character_id;
        break;
    case CollectionKind::VersionSet:
        collection.collection_key = grouping.version_id;
        break;
    case CollectionKind::TagSet:
        grouping.tags = canonicalize_tags(std::move(grouping.tags));
        collection.collection_key = canonical_tag_collection_key_value(grouping.tags);
        break;
    case CollectionKind::ReviewRound:
        collection.collection_key = grouping.review_round_id;
        break;
    case CollectionKind::Reflux:
        if (is_reflux && collection.collection_key.empty()) {
            collection.collection_key =
                first_non_empty({collection.label, grouping.origin_group_id});
        }
        break;
    }
}

Result<void> validate_collection_binding(const PlacementItem& item) {
    const auto& grouping = item.grouping;
    const auto& collection = grouping.collection;
    if (collection_ref_is_empty(collection)) {
        return Status::invalid_argument(
            "Collection placement entry is missing collection identity",
            "timeline.collection_ingress");
    }

    switch (collection.kind) {
    case CollectionKind::Bin:
        if (collection.source_bin_id.empty()) {
            return Status::invalid_argument(
                "Bin collection entries require a source bin identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::BinGroup:
        if (grouping.origin_group_id.empty()) {
            return Status::invalid_argument(
                "Bin-group collection entries require an origin group identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::CandidateSet:
        if (grouping.candidate_set_id.empty()) {
            return Status::invalid_argument(
                "Candidate-set collection entries require a candidate-set identifier",
                "timeline.collection_ingress");
        }
        if (!item.candidate_only || item.adopted) {
            return Status::invalid_argument(
                "Candidate-set collection entries must stay on the candidate lane",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::ShootingDay:
        if (grouping.shooting_day_id.empty()) {
            return Status::invalid_argument(
                "Shooting-day collection entries require a shooting day identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::CameraAngle:
        if (grouping.camera_angle_id.empty()) {
            return Status::invalid_argument(
                "Camera-angle collection entries require a camera angle identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::Character:
        if (grouping.character_id.empty()) {
            return Status::invalid_argument(
                "Character collection entries require a character identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::VersionSet:
        if (grouping.version_id.empty()) {
            return Status::invalid_argument(
                "Version-set collection entries require a version identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::TagSet:
        if (grouping.tags.empty()) {
            return Status::invalid_argument(
                "Tag-set collection entries require at least one tag",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::ReviewRound:
        if (grouping.review_round_id.empty()) {
            return Status::invalid_argument(
                "Review-round collection entries require a review round identifier",
                "timeline.collection_ingress");
        }
        break;
    case CollectionKind::Reflux:
        if (!item.is_reflux) {
            return Status::invalid_argument(
                "Reflux collection entries must be marked as reflux",
                "timeline.collection_ingress");
        }
        break;
    }

    return {};
}

u64 referenced_sequence_uid(std::string_view source_path,
                            std::string_view resolved_media_path,
                            std::string_view asset_key);
u64 referenced_sequence_uid(const AssetReferenceSite& site);
u64 referenced_sequence_uid(const PlacementItem& item);

Result<PlacementItem> finalize_normalized_item(PlacementItem item) {
    item.grouping.tags = canonicalize_tags(std::move(item.grouping.tags));
    normalize_collection_binding(item);

    if (item.grouping.collection.kind == CollectionKind::CandidateSet) {
        if (item.grouping.candidate_set_id.empty()) {
            item.grouping.candidate_set_id = item.grouping.collection.collection_key;
        }
        if (item.grouping.candidate_set_label.empty()) {
            item.grouping.candidate_set_label = item.grouping.collection.label;
        }
        if (item.adopted) {
            return Status::invalid_argument(
                "Candidate collection entries cannot be marked adopted",
                "timeline.collection_ingress");
        }
        item.candidate_only = true;
    }

    if (item.candidate_only && item.adopted) {
        return Status::invalid_argument(
            "Candidate and adopted flags cannot be enabled together",
            "timeline.collection_ingress");
    }

    if (item.content_kind == PlacementContentKind::NestedSequence) {
        const u64 sequence_uid = referenced_sequence_uid(item);
        if (!item.nested_sequence && sequence_uid == 0) {
            return Status::invalid_argument(
                "Nested sequence entry is missing its source sequence",
                "timeline.collection_ingress");
        }
        if (item.identity.asset_key.empty() && item.nested_sequence) {
            item.identity.asset_key = default_sequence_asset_key(*item.nested_sequence);
        }
        if (item.identity.asset_key.empty() && sequence_uid != 0) {
            item.identity.asset_key = "sequence:" + std::to_string(sequence_uid);
        }
        if (item.identity.display_name.empty() && item.nested_sequence) {
            item.identity.display_name = item.nested_sequence->name();
        }
        if (item.source_out <= item.source_in
            && item.nested_sequence
            && item.nested_sequence->duration() > Rational()) {
            item.source_out = item.source_in + item.nested_sequence->duration();
        }
    } else if (item.identity.asset_id.is_nil()
               && item.identity.asset_key.empty()
               && item.identity.source_path.empty()
               && item.identity.proxy_path.empty()) {
        return Status::invalid_argument(
            "Collection entry is missing asset identity",
            "timeline.collection_ingress");
    }

    if (item.identity.asset_key.empty() && !item.identity.asset_id.is_nil()) {
        item.identity.asset_key = item.identity.asset_id.to_string();
    }
    if (item.identity.display_name.empty()) {
        item.identity.display_name = fallback_display_name(item.identity);
    }

    auto collection_binding = validate_collection_binding(item);
    if (!collection_binding.ok()) {
        return collection_binding.error();
    }

    return item;
}

bool is_reimportable_media_path(std::string_view path) {
    return !path.empty()
        && !path.starts_with("offline://")
        && !path.starts_with("sequence://");
}

u64 parse_sequence_reference_uid(std::string_view value,
                                 std::string_view prefix) {
    if (!value.starts_with(prefix)) {
        return 0;
    }

    value.remove_prefix(prefix.size());
    if (value.empty()) {
        return 0;
    }

    std::string token(value);
    char* end = nullptr;
    const auto parsed = std::strtoull(token.c_str(), &end, 10);
    if (end != token.c_str() + token.size()) {
        return 0;
    }
    return static_cast<u64>(parsed);
}

u64 referenced_sequence_uid(std::string_view source_path,
                            std::string_view resolved_media_path,
                            std::string_view asset_key) {
    const u64 source_path_uid =
        parse_sequence_reference_uid(source_path, "sequence://");
    if (source_path_uid != 0) {
        return source_path_uid;
    }

    const u64 resolved_path_uid =
        parse_sequence_reference_uid(resolved_media_path, "sequence://");
    if (resolved_path_uid != 0) {
        return resolved_path_uid;
    }

    return parse_sequence_reference_uid(asset_key, "sequence:");
}

u64 referenced_sequence_uid(const AssetReferenceSite& site) {
    return referenced_sequence_uid(site.source_path,
                                   site.resolved_media_path,
                                   {});
}

u64 referenced_sequence_uid(const PlacementItem& item) {
    if (item.nested_sequence) {
        return item.nested_sequence->uid();
    }
    return referenced_sequence_uid(item.identity.source_path,
                                   item.identity.source_path,
                                   item.identity.asset_key);
}

bool is_candidate_site(const AssetReferenceSite& site) {
    return site.candidate || site.lane == TimelineLane::Candidate;
}

bool is_adopted_site(const AssetReferenceSite& site) {
    return site.adopted || site.lane == TimelineLane::Adopted;
}

bool is_reimportable_site(const AssetReferenceSite& site) {
    return site.content_kind != PlacementContentKind::NestedSequence
        || referenced_sequence_uid(site) != 0;
}

bool selection_policy_accepts_site(
    const AssetReferenceSite& site,
    CollectionReferenceSelectionPolicy policy) {
    switch (policy) {
    case CollectionReferenceSelectionPolicy::StrictAdoptedHighestVersion:
        return is_adopted_site(site);
    case CollectionReferenceSelectionPolicy::StrictCandidateHighestVersion:
        return is_candidate_site(site);
    case CollectionReferenceSelectionPolicy::PreferAdoptedHighestVersion:
    case CollectionReferenceSelectionPolicy::PreferCandidateHighestVersion:
    case CollectionReferenceSelectionPolicy::HighestVersion:
    case CollectionReferenceSelectionPolicy::FirstReferenced:
        return true;
    }
    return true;
}

i64 reference_site_score(const AssetReferenceSite& site,
                         CollectionReferenceSelectionPolicy policy) {
    i64 score = static_cast<i64>(site.version_order) * 1000;
    if (!site.offline_placeholder) {
        score += 100;
    }
    if (!site.used_proxy) {
        score += 10;
    }
    if (!site.source_path.empty()) {
        score += 5;
    }
    if (!site.proxy_path.empty()) {
        score += 2;
    }
    if (!site.review_round_id.empty()) {
        score += 1;
    }

    switch (policy) {
    case CollectionReferenceSelectionPolicy::PreferAdoptedHighestVersion:
    case CollectionReferenceSelectionPolicy::StrictAdoptedHighestVersion:
        if (is_adopted_site(site)) {
            score += 1000000;
        }
        break;
    case CollectionReferenceSelectionPolicy::PreferCandidateHighestVersion:
    case CollectionReferenceSelectionPolicy::StrictCandidateHighestVersion:
        if (is_candidate_site(site)) {
            score += 1000000;
        }
        break;
    case CollectionReferenceSelectionPolicy::HighestVersion:
    case CollectionReferenceSelectionPolicy::FirstReferenced:
        break;
    }

    return score;
}

const AssetReferenceSite* select_reference_site(
    const CollectionAssetReferenceSummary& summary,
    const CollectionReferenceImportOptions& options) {
    if (options.selection_policy == CollectionReferenceSelectionPolicy::FirstReferenced) {
        for (const auto& site : summary.sites) {
            if (is_reimportable_site(site)
                && selection_policy_accepts_site(site, options.selection_policy)) {
                return &site;
            }
        }
        return nullptr;
    }

    const AssetReferenceSite* best_site = nullptr;
    i64 best_score = std::numeric_limits<i64>::min();
    for (const auto& site : summary.sites) {
        if (!is_reimportable_site(site)
            || !selection_policy_accepts_site(site, options.selection_policy)) {
            continue;
        }

        const i64 score = reference_site_score(site, options.selection_policy);
        if (!best_site || score > best_score) {
            best_site = &site;
            best_score = score;
        }
    }

    return best_site;
}

MaterialIdentity make_summary_identity(const CollectionAssetReferenceSummary& summary,
                                       const AssetReferenceSite& site) {
    MaterialIdentity identity;
    identity.asset_id = summary.asset_id;
    identity.asset_key = summary.asset_key;
    identity.display_name = summary.display_name;
    identity.source_path = site.source_path;
    identity.proxy_path = site.proxy_path;

    if (identity.source_path.empty()
        && !site.used_proxy
        && is_reimportable_media_path(site.resolved_media_path)) {
        identity.source_path = site.resolved_media_path;
    }
    if (identity.proxy_path.empty()
        && site.used_proxy
        && is_reimportable_media_path(site.resolved_media_path)) {
        identity.proxy_path = site.resolved_media_path;
    }
    if (identity.source_path.empty()) {
        identity.source_path = summary.source_path;
    }
    if (identity.proxy_path.empty()) {
        identity.proxy_path = summary.proxy_path;
    }

    return identity;
}

std::string imported_version_binding(const AssetReferenceSite& site,
                                     const CollectionReferenceImportOptions& options) {
    if (site.collection_kind == CollectionKind::VersionSet) {
        return first_non_empty(
            {site.version_id, site.collection_key, site.sequence_version_id});
    }
    if (!options.preserve_version_binding) {
        return {};
    }
    return first_non_empty({site.version_id, site.sequence_version_id});
}

i32 imported_version_order(const AssetReferenceSite& site,
                           const CollectionReferenceImportOptions& options) {
    if (site.collection_kind == CollectionKind::VersionSet) {
        return site.version_order;
    }
    return options.preserve_version_binding ? site.version_order : 0;
}

std::string imported_review_round_binding(
    const AssetReferenceSite& site,
    const CollectionReferenceImportOptions& options) {
    if (site.collection_kind == CollectionKind::ReviewRound) {
        return first_non_empty({site.review_round_id, site.collection_key});
    }
    if (!options.preserve_review_round) {
        return {};
    }
    return site.review_round_id;
}

Result<PlacementItem> make_selected_summary_item(
    const CollectionAssetReferenceSummary& summary,
    const AssetReferenceSite& site,
    const CollectionReferenceImportOptions& options) {
    PlacementItem item;
    item.identity = make_summary_identity(summary, site);
    item.grouping.collection.collection_id = site.collection_id;
    item.grouping.collection.kind = site.collection_kind;
    item.grouping.collection.collection_key = site.collection_key;
    item.grouping.collection.label = site.collection_label;
    item.grouping.collection.source_bin_id = site.source_bin_id;
    item.grouping.origin_group_id = site.origin_group_id;
    item.grouping.origin_group_label = site.origin_group_label;
    item.grouping.candidate_set_id = site.candidate_set_id;
    item.grouping.candidate_set_label = site.candidate_set_label;
    item.grouping.shooting_day_id = site.shooting_day_id;
    item.grouping.camera_angle_id = site.camera_angle_id;
    item.grouping.character_id = site.character_id;
    item.grouping.version_id = imported_version_binding(site, options);
    item.grouping.version_order = imported_version_order(site, options);
    item.grouping.review_round_id =
        imported_review_round_binding(site, options);
    item.grouping.tags = site.tags;
    if (site.collection_kind == CollectionKind::CandidateSet) {
        if (item.grouping.candidate_set_id.empty()) {
            item.grouping.candidate_set_id = site.collection_key;
        }
        if (item.grouping.candidate_set_label.empty()) {
            item.grouping.candidate_set_label = site.collection_label;
        }
    }
    item.spec = site.editability_spec;
    item.source_in = site.source_in;
    item.source_out = site.source_out;
    item.preferred_duration = site.preferred_duration;
    item.content_kind = site.content_kind;
    item.candidate_only = options.preserve_lane_flags && is_candidate_site(site);
    item.adopted = options.preserve_lane_flags && is_adopted_site(site);
    item.is_reflux = site.is_reflux;
    return item;
}

} // namespace

Result<CollectionAssetImportSelection> select_collection_asset_import(
    const CollectionAssetReferenceSummary& summary,
    CollectionReferenceImportOptions options) {
    const AssetReferenceSite* site = select_reference_site(summary, options);
    if (!site) {
        return Status::invalid_argument(
            "Collection asset summary does not contain a reimportable media reference",
            "timeline.collection_ingress");
    }

    auto item = make_selected_summary_item(summary, *site, options);
    if (!item.ok()) {
        return item.error();
    }

    CollectionAssetImportSelection selection;
    selection.item = std::move(item.value());
    selection.resolved_media_path = site->resolved_media_path;
    selection.sequence_version_id = site->sequence_version_id;
    selection.ingress_route = site->ingress_route;
    return selection;
}

CollectionReferenceQuery exact_collection_query(CollectionKind kind,
                                                std::string collection_key,
                                                std::string source_bin_id) {
    return make_exact_collection_query(kind,
                                       std::move(collection_key),
                                       std::move(source_bin_id));
}

CollectionReferenceQuery exact_tag_collection_query(
    std::vector<std::string> tags,
    std::string source_bin_id) {
    tags = canonicalize_tags(std::move(tags));
    CollectionReferenceQuery query =
        make_exact_collection_query(CollectionKind::TagSet,
                                    canonical_tag_collection_key_value(tags),
                                    std::move(source_bin_id));
    query.tags = std::move(tags);
    return query;
}

CollectionReferenceQuery dimension_collection_query(
    CollectionKind kind,
    std::string source_bin_id,
    std::string origin_group_id,
    std::string shooting_day_id,
    std::string camera_angle_id,
    std::string character_id,
    std::string version_id,
    std::string review_round_id,
    std::string tag) {
    return make_dimension_query(kind,
                                std::move(source_bin_id),
                                std::move(origin_group_id),
                                std::move(shooting_day_id),
                                std::move(camera_angle_id),
                                std::move(character_id),
                                std::move(version_id),
                               std::move(review_round_id),
                               std::move(tag));
}

CollectionReferenceQuery tag_filter_query(std::vector<std::string> tags,
                                          std::string source_bin_id,
                                          CollectionLaneScope lane_scope) {
    CollectionReferenceQuery query;
    query.kind = CollectionKind::TagSet;
    query.source_bin_id = std::move(source_bin_id);
    query.tags = canonicalize_tags(std::move(tags));
    query.lane_scope = lane_scope;
    return query;
}

CollectionPlacementBuilder::CollectionPlacementBuilder(CollectionRef collection) {
    set_collection(std::move(collection));
}

void CollectionPlacementBuilder::clear() {
    items_.clear();
}

void CollectionPlacementBuilder::set_collection(CollectionRef collection) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = std::move(collection);
    seed_grouping_defaults_from_collection(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_bin_collection(std::string source_bin_id,
                                                    std::string label,
                                                    StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::Bin,
        source_bin_id,
        std::move(label),
        source_bin_id,
        collection_id);
}

void CollectionPlacementBuilder::set_bin_group_collection(std::string group_id,
                                                          std::string label,
                                                          std::string source_bin_id,
                                                          StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::BinGroup,
        group_id,
        label,
        source_bin_id,
        collection_id);
    defaults_.grouping.origin_group_id = std::move(group_id);
    if (!label.empty()) {
        defaults_.grouping.origin_group_label = std::move(label);
    }
}

void CollectionPlacementBuilder::set_candidate_collection(std::string candidate_set_id,
                                                          std::string label,
                                                          std::string source_bin_id,
                                                          StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::CandidateSet,
        std::move(candidate_set_id),
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.candidate_set_id = defaults_.grouping.collection.collection_key;
    defaults_.grouping.candidate_set_label = defaults_.grouping.collection.label;
    seed_grouping_defaults_from_collection(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_shooting_day_collection(std::string shooting_day_id,
                                                             std::string label,
                                                             std::string source_bin_id,
                                                             StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::ShootingDay,
        shooting_day_id,
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.shooting_day_id = std::move(shooting_day_id);
}

void CollectionPlacementBuilder::set_camera_angle_collection(std::string camera_angle_id,
                                                             std::string label,
                                                             std::string source_bin_id,
                                                             StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::CameraAngle,
        camera_angle_id,
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.camera_angle_id = std::move(camera_angle_id);
}

void CollectionPlacementBuilder::set_character_collection(std::string character_id,
                                                          std::string label,
                                                          std::string source_bin_id,
                                                          StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::Character,
        character_id,
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.character_id = std::move(character_id);
}

void CollectionPlacementBuilder::set_version_collection(std::string version_id,
                                                        i32 version_order,
                                                        std::string label,
                                                        std::string source_bin_id,
                                                        StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::VersionSet,
        version_id,
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.version_id = std::move(version_id);
    defaults_.grouping.version_order = version_order;
}

void CollectionPlacementBuilder::set_tag_collection(std::vector<std::string> tags,
                                                    std::string label,
                                                    std::string source_bin_id,
                                                    StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    tags = canonicalize_tags(std::move(tags));
    std::string collection_key = canonical_tag_collection_key_value(tags);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::TagSet,
        std::move(collection_key),
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.tags = std::move(tags);
}

void CollectionPlacementBuilder::set_review_round_collection(std::string review_round_id,
                                                             std::string label,
                                                             std::string source_bin_id,
                                                             StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::ReviewRound,
        review_round_id,
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.grouping.review_round_id = std::move(review_round_id);
}

void CollectionPlacementBuilder::set_reflux_collection(std::string collection_key,
                                                       std::string label,
                                                       std::string source_bin_id,
                                                       StableId collection_id) {
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping.collection = make_collection_ref(
        CollectionKind::Reflux,
        std::move(collection_key),
        std::move(label),
        std::move(source_bin_id),
        collection_id);
    defaults_.is_reflux = true;
}

void CollectionPlacementBuilder::set_grouping_defaults(MaterialGrouping grouping) {
    grouping.tags = canonicalize_tags(std::move(grouping.tags));
    reset_collection_defaults(defaults_.grouping,
                              defaults_.candidate_only,
                              defaults_.adopted,
                              defaults_.is_reflux);
    defaults_.grouping = std::move(grouping);
    seed_grouping_defaults_from_collection(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_origin_group(std::string origin_group_id,
                                                  std::string origin_group_label) {
    defaults_.grouping.origin_group_id = std::move(origin_group_id);
    defaults_.grouping.origin_group_label = std::move(origin_group_label);
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_shooting_day(std::string shooting_day_id) {
    defaults_.grouping.shooting_day_id = std::move(shooting_day_id);
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_camera_angle(std::string camera_angle_id) {
    defaults_.grouping.camera_angle_id = std::move(camera_angle_id);
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_character(std::string character_id) {
    defaults_.grouping.character_id = std::move(character_id);
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_version(std::string version_id,
                                             i32 version_order) {
    defaults_.grouping.version_id = std::move(version_id);
    defaults_.grouping.version_order = version_order;
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_review_round(std::string review_round_id) {
    defaults_.grouping.review_round_id = std::move(review_round_id);
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_tags(std::vector<std::string> tags) {
    defaults_.grouping.tags = canonicalize_tags(std::move(tags));
    sync_collection_defaults_from_grouping(defaults_.grouping,
                                           defaults_.candidate_only,
                                           defaults_.adopted,
                                           defaults_.is_reflux);
}

void CollectionPlacementBuilder::set_spec_defaults(EditabilitySpec spec) {
    defaults_.spec = std::move(spec);
}

void CollectionPlacementBuilder::set_source_range(Rational source_in,
                                                  Rational source_out) {
    defaults_.source_in = source_in;
    defaults_.source_out = source_out;
}

void CollectionPlacementBuilder::set_preferred_duration(
    Rational preferred_duration) {
    defaults_.preferred_duration = preferred_duration;
}

void CollectionPlacementBuilder::set_content_kind(PlacementContentKind kind) {
    defaults_.content_kind = kind;
}

void CollectionPlacementBuilder::set_candidate_only(bool candidate_only) {
    defaults_.candidate_only = candidate_only;
    if (candidate_only) {
        defaults_.adopted = false;
    }
}

void CollectionPlacementBuilder::set_adopted(bool adopted) {
    defaults_.adopted = adopted;
    if (adopted) {
        defaults_.candidate_only = false;
    }
}

void CollectionPlacementBuilder::set_reflux(bool is_reflux) {
    defaults_.is_reflux = is_reflux;
}

Result<size_t> CollectionPlacementBuilder::append_item(PlacementItem item) {
    auto normalized = normalize_item(std::move(item));
    if (!normalized.ok()) {
        return normalized.error();
    }
    items_.push_back(std::move(normalized.value()));
    return items_.size();
}

Result<PlacementItem> CollectionPlacementBuilder::make_asset_item(
    const AssetInfo& asset) const {
    PlacementItem item;
    item.identity.asset_id = asset.id;
    item.identity.asset_key = asset.id.is_nil()
        ? std::string{}
        : asset.id.to_string();
    item.identity.display_name = asset.name.empty()
        ? path_stem_or_filename(asset.source_path.empty()
              ? std::string_view(asset.proxy_path)
              : std::string_view(asset.source_path))
        : asset.name;
    item.identity.source_path = asset.source_path;
    item.identity.proxy_path = asset.proxy_path;
    item.identity.checksum = asset.checksum;

    item.grouping = defaults_.grouping;
    item.spec = defaults_.spec;
    item.source_in = defaults_.source_in;
    item.source_out = defaults_.source_out;
    item.preferred_duration = defaults_.preferred_duration;
    item.content_kind = infer_content_kind(asset);
    if (defaults_.content_kind != PlacementContentKind::VideoClip) {
        item.content_kind = defaults_.content_kind;
    }
    item.candidate_only = defaults_.candidate_only;
    item.adopted = defaults_.adopted;
    item.is_reflux = defaults_.is_reflux;

    if (item.spec.width == 0) {
        item.spec.width = asset.width;
    }
    if (item.spec.height == 0) {
        item.spec.height = asset.height;
    }
    if (item.spec.frame_rate.is_zero() && asset.frame_rate > 0.0) {
        item.spec.frame_rate = Rational::from_double(asset.frame_rate);
    }
    if (item.spec.spec_name.empty()) {
        item.spec.spec_name = infer_spec_name(asset, item.content_kind);
    }
    if (item.source_out <= item.source_in && asset.duration_seconds > 0.0) {
        item.source_out = item.source_in + Rational::from_double(asset.duration_seconds);
    }

    return item;
}

Result<size_t> CollectionPlacementBuilder::add_asset(const AssetInfo& asset) {
    auto item = make_asset_item(asset);
    if (!item.ok()) {
        return item.error();
    }
    return append_item(std::move(item.value()));
}

Result<size_t> CollectionPlacementBuilder::add_assets(
    const std::vector<AssetInfo>& assets) {
    std::vector<PlacementItem> staged;
    staged.reserve(assets.size());

    for (const auto& asset : assets) {
        auto item = make_asset_item(asset);
        if (!item.ok()) {
            return item.error();
        }
        auto normalized = normalize_item(std::move(item.value()));
        if (!normalized.ok()) {
            return normalized.error();
        }
        staged.push_back(std::move(normalized.value()));
    }

    items_.insert(items_.end(),
                  std::make_move_iterator(staged.begin()),
                  std::make_move_iterator(staged.end()));
    return items_.size();
}

Result<size_t> CollectionPlacementBuilder::add_assets(
    const AssetRegistry& registry,
    const std::vector<StableId>& asset_ids) {
    std::vector<PlacementItem> staged;
    staged.reserve(asset_ids.size());

    for (const auto& asset_id : asset_ids) {
        const AssetInfo* asset = registry.find(asset_id);
        if (!asset) {
            return Status::not_found("Asset was not found in registry: "
                                         + asset_id.to_string(),
                                     "timeline.collection_ingress");
        }

        auto item = make_asset_item(*asset);
        if (!item.ok()) {
            return item.error();
        }
        auto normalized = normalize_item(std::move(item.value()));
        if (!normalized.ok()) {
            return normalized.error();
        }
        staged.push_back(std::move(normalized.value()));
    }

    items_.insert(items_.end(),
                  std::make_move_iterator(staged.begin()),
                  std::make_move_iterator(staged.end()));
    return items_.size();
}

Result<size_t> CollectionPlacementBuilder::add_collection_asset_summary(
    const CollectionAssetReferenceSummary& summary,
    CollectionReferenceImportOptions options) {
    auto imported = select_collection_asset_import(summary, options);
    if (!imported.ok()) {
        return imported.error();
    }
    auto normalized = normalize_imported_item(std::move(imported.value().item));
    if (!normalized.ok()) {
        return normalized.error();
    }

    PlacementItem normalized_item = std::move(normalized.value());
    seed_collection_defaults_from_imported_item(defaults_.grouping,
                                                defaults_.candidate_only,
                                                defaults_.adopted,
                                                defaults_.is_reflux,
                                                normalized_item);
    seed_followup_defaults_from_imported_item(defaults_.spec,
                                              defaults_.source_in,
                                              defaults_.source_out,
                                              defaults_.preferred_duration,
                                              defaults_.candidate_only,
                                              defaults_.adopted,
                                              defaults_.is_reflux,
                                              normalized_item);
    items_.push_back(std::move(normalized_item));
    return items_.size();
}

Result<size_t> CollectionPlacementBuilder::add_collection_asset_summaries(
    const std::vector<CollectionAssetReferenceSummary>& summaries,
    CollectionReferenceImportOptions options) {
    std::vector<PlacementItem> staged;
    staged.reserve(summaries.size());

    for (const auto& summary : summaries) {
        auto imported = select_collection_asset_import(summary, options);
        if (!imported.ok()) {
            return imported.error();
        }
        auto normalized =
            normalize_imported_item(std::move(imported.value().item));
        if (!normalized.ok()) {
            return normalized.error();
        }
        staged.push_back(std::move(normalized.value()));
    }

    seed_collection_defaults_from_imported_items(defaults_.grouping,
                                                 defaults_.candidate_only,
                                                 defaults_.adopted,
                                                 defaults_.is_reflux,
                                                 staged);
    seed_followup_defaults_from_imported_items(defaults_.spec,
                                               defaults_.source_in,
                                               defaults_.source_out,
                                               defaults_.preferred_duration,
                                               defaults_.candidate_only,
                                               defaults_.adopted,
                                               defaults_.is_reflux,
                                               staged);
    items_.insert(items_.end(),
                  std::make_move_iterator(staged.begin()),
                  std::make_move_iterator(staged.end()));
    return items_.size();
}

Result<size_t> CollectionPlacementBuilder::add_collection_report(
    const CollectionPlacementReport& report,
    CollectionReferenceImportOptions options) {
    CollectionRef collection = make_collection_ref(report.collection.kind,
                                                   report.collection.collection_key,
                                                   report.collection.collection_label,
                                                   report.collection.source_bin_id,
                                                   report.collection.collection_id);
    if (!collection_ref_is_empty(collection)) {
        reset_collection_defaults(defaults_.grouping,
                                  defaults_.candidate_only,
                                  defaults_.adopted,
                                  defaults_.is_reflux);
        defaults_.grouping.collection = std::move(collection);
        if (report.collection.kind == CollectionKind::VersionSet) {
            defaults_.grouping.version_order = report.collection.version_order;
        }
        seed_grouping_defaults_from_collection(defaults_.grouping,
                                               defaults_.candidate_only,
                                               defaults_.adopted,
                                               defaults_.is_reflux);
    }
    return add_collection_asset_summaries(report.assets, options);
}

Result<size_t> CollectionPlacementBuilder::add_nested_sequence(
    ::hola::Sequence& sequence,
    MaterialIdentity identity) {
    PlacementItem item;
    item.identity = std::move(identity);
    item.grouping = defaults_.grouping;
    item.spec = defaults_.spec;
    item.source_in = defaults_.source_in;
    item.source_out = defaults_.source_out;
    item.preferred_duration = defaults_.preferred_duration;
    item.content_kind = PlacementContentKind::NestedSequence;
    item.nested_sequence = &sequence;
    item.candidate_only = defaults_.candidate_only;
    item.adopted = defaults_.adopted;
    item.is_reflux = defaults_.is_reflux;

    if (item.identity.display_name.empty()) {
        item.identity.display_name = sequence.name();
    }
    if (item.identity.asset_key.empty()) {
        item.identity.asset_key = default_sequence_asset_key(sequence);
    }
    if (item.source_out <= item.source_in && sequence.duration() > Rational()) {
        item.source_out = item.source_in + sequence.duration();
    }
    if (item.spec.spec_name.empty()) {
        item.spec.spec_name = "nested_sequence";
    }

    return append_item(std::move(item));
}

Result<PlacementItem> CollectionPlacementBuilder::normalize_item(
    PlacementItem item) const {
    merge_grouping(item.grouping, defaults_.grouping);
    merge_spec(item.spec, defaults_.spec);

    if (item.source_in.is_zero() && !defaults_.source_in.is_zero()) {
        item.source_in = defaults_.source_in;
    }
    if (item.source_out.is_zero() && !defaults_.source_out.is_zero()) {
        item.source_out = defaults_.source_out;
    }
    if (item.preferred_duration.is_zero()
        && !defaults_.preferred_duration.is_zero()) {
        item.preferred_duration = defaults_.preferred_duration;
    }
    if (item.content_kind == PlacementContentKind::VideoClip
        && defaults_.content_kind != PlacementContentKind::VideoClip) {
        item.content_kind = defaults_.content_kind;
    }
    if (!item.candidate_only && !item.adopted) {
        item.candidate_only = defaults_.candidate_only;
        item.adopted = defaults_.adopted;
    }
    if (!item.is_reflux && defaults_.is_reflux) {
        item.is_reflux = true;
    }

    return finalize_normalized_item(std::move(item));
}

Result<PlacementItem> CollectionPlacementBuilder::normalize_imported_item(
    PlacementItem item) const {
    return finalize_normalized_item(std::move(item));
}

Result<BatchPlacementRequest> CollectionPlacementBuilder::build(
    const CollectionPlacementBuildOptions& options) const {
    if (!options.sequence) {
        return Status::invalid_argument("Sequence is required",
                                        "timeline.collection_ingress");
    }
    if (items_.empty()) {
        return Status::invalid_argument(
            "Collection placement builder has no items",
            "timeline.collection_ingress");
    }

    BatchPlacementRequest request;
    request.sequence = options.sequence;
    request.mode = options.mode;
    request.target = options.target;
    request.name_conflicts = options.name_conflicts;
    request.version_conflicts = options.version_conflicts;
    request.duplicate_assets = options.duplicate_assets;
    request.broken_links = options.broken_links;
    request.prefer_proxy = options.prefer_proxy;
    request.keep_lane_separation = options.keep_lane_separation;
    request.sequence_version_id = options.sequence_version_id;
    request.review_round_id = options.review_round_id;
    request.items = items_;

    if (defaults_.candidate_only
        || defaults_.grouping.collection.kind == CollectionKind::CandidateSet) {
        request.target.preferred_lane = TimelineLane::Candidate;
    }

    return request;
}

CollectionPlacementReport CollectionReferenceView::inspect_collection(
    const CollectionReferenceQuery& query,
    bool include_journal) const {
    CollectionPlacementReport report;
    report.collection.collection_id = query.collection_id;
    report.collection.kind = query.kind;
    report.collection.collection_key = query.collection_key;
    report.collection.source_bin_id = query.source_bin_id;

    if (!ingress_) {
        return report;
    }

    report.collection = ingress_->collection_reference_summary(query);
    report.assets = ingress_->collection_asset_reference_summaries(query);

    auto journal = ingress_->collection_log(query);
    accumulate_report_log_counts(report, journal);
    if (include_journal) {
        report.journal = std::move(journal);
    }
    return report;
}

CollectionPlacementReport CollectionReferenceView::exact_collection_report(
    CollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_exact_collection_query(kind,
                                                          std::move(collection_key),
                                                          std::move(source_bin_id)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::collection_asset_report(
    const CollectionReferenceQuery& collection_query,
    const AssetReferenceQuery& asset_query) const {
    const auto report = inspect_collection(collection_query, false);
    const auto it = std::find_if(
        report.assets.begin(), report.assets.end(),
        [&](const CollectionAssetReferenceSummary& summary) {
            return matches_asset_query(asset_query, summary);
        });
    if (it != report.assets.end()) {
        return *it;
    }
    return make_empty_collection_asset_summary(asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::exact_collection_asset_report(
    CollectionKind kind,
    std::string collection_key,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(make_exact_collection_query(kind,
                                                               std::move(collection_key),
                                                               std::move(source_bin_id)),
                                   asset_query);
}

CollectionPlacementReport CollectionReferenceView::bin_report(
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::Bin,
                                                   std::move(source_bin_id)),
                              include_journal);
}

BinUsageReport
CollectionReferenceView::bin_usage_report(std::string source_bin_id) const {
    return bin_usage_report(std::move(source_bin_id), CollectionLaneScope::All);
}

BinUsageReport CollectionReferenceView::bin_usage_report(
    std::string source_bin_id,
    CollectionLaneScope lane_scope) const {
    auto query = make_dimension_query(CollectionKind::Bin, std::move(source_bin_id));
    query.lane_scope = lane_scope;
    const auto report = inspect_collection(query, false);

    BinUsageReport usage;
    usage.bin = report.collection;
    usage.collections = build_collection_usage_breakdown(report.collection.sites);
    usage.assets = report.assets;
    return usage;
}

CollectionAssetReferenceSummary CollectionReferenceView::bin_asset_report(
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(make_dimension_query(CollectionKind::Bin,
                                                        std::move(source_bin_id)),
                                   asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::bin_collection_asset_report(
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::Bin,
                                         source_bin_id,
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::bin_collection_report(
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::Bin,
                                   source_bin_id,
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::bin_group_report(
    std::string origin_group_id,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::BinGroup,
                                                   std::move(source_bin_id),
                                                   std::move(origin_group_id)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::bin_group_asset_report(
    std::string origin_group_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(make_dimension_query(CollectionKind::BinGroup,
                                                        std::move(source_bin_id),
                                                        std::move(origin_group_id)),
                                   asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::bin_group_collection_asset_report(
    std::string origin_group_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::BinGroup,
                                         std::move(origin_group_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::bin_group_collection_report(
    std::string origin_group_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::BinGroup,
                                   std::move(origin_group_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::candidate_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    bool include_journal) const {
    return candidate_collection_report(std::move(candidate_set_id),
                                       std::move(source_bin_id),
                                       include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::candidate_asset_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return candidate_collection_asset_report(std::move(candidate_set_id),
                                             std::move(source_bin_id),
                                             asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::candidate_collection_asset_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::CandidateSet,
                                         std::move(candidate_set_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::candidate_collection_report(
    std::string candidate_set_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::CandidateSet,
                                   std::move(candidate_set_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::shooting_day_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::ShootingDay,
                                                   std::move(source_bin_id),
                                                   {},
                                                   std::move(shooting_day_id)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::shooting_day_asset_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(
        make_dimension_query(CollectionKind::ShootingDay,
                             std::move(source_bin_id),
                             {},
                             std::move(shooting_day_id)),
        asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::shooting_day_collection_asset_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::ShootingDay,
                                         std::move(shooting_day_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::shooting_day_collection_report(
    std::string shooting_day_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::ShootingDay,
                                   std::move(shooting_day_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::camera_angle_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::CameraAngle,
                                                   std::move(source_bin_id),
                                                   {},
                                                   {},
                                                   std::move(camera_angle_id)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::camera_angle_asset_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(
        make_dimension_query(CollectionKind::CameraAngle,
                             std::move(source_bin_id),
                             {},
                             {},
                             std::move(camera_angle_id)),
        asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::camera_angle_collection_asset_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::CameraAngle,
                                         std::move(camera_angle_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::camera_angle_collection_report(
    std::string camera_angle_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::CameraAngle,
                                   std::move(camera_angle_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::character_report(
    std::string character_id,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::Character,
                                                   std::move(source_bin_id),
                                                   {},
                                                   {},
                                                   {},
                                                   std::move(character_id)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::character_asset_report(
    std::string character_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(
        make_dimension_query(CollectionKind::Character,
                             std::move(source_bin_id),
                             {},
                             {},
                             {},
                             std::move(character_id)),
        asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::character_collection_asset_report(
    std::string character_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::Character,
                                         std::move(character_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::character_collection_report(
    std::string character_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::Character,
                                   std::move(character_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::version_report(
    std::string version_id,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::VersionSet,
                                                   std::move(source_bin_id),
                                                   {},
                                                   {},
                                                   {},
                                                   {},
                                                   std::move(version_id)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::version_asset_report(
    std::string version_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(
        make_dimension_query(CollectionKind::VersionSet,
                             std::move(source_bin_id),
                             {},
                             {},
                             {},
                             {},
                             std::move(version_id)),
        asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::version_collection_asset_report(
    std::string version_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::VersionSet,
                                         std::move(version_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::version_collection_report(
    std::string version_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::VersionSet,
                                   std::move(version_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::tag_report(
    std::string tag,
    std::string source_bin_id,
    bool include_journal) const {
    return inspect_collection(make_dimension_query(CollectionKind::TagSet,
                                                   std::move(source_bin_id),
                                                   {},
                                                   {},
                                                   {},
                                                   {},
                                                   {},
                                                   {},
                                                   std::move(tag)),
                              include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::tag_asset_report(
    std::string tag,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return collection_asset_report(
        make_dimension_query(CollectionKind::TagSet,
                             std::move(source_bin_id),
                             {},
                             {},
                             {},
                             {},
                             {},
                             {},
                             std::move(tag)),
        asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::tag_collection_asset_report(
    std::vector<std::string> tags,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    tags = canonicalize_tags(std::move(tags));
    return exact_collection_asset_report(CollectionKind::TagSet,
                                         join_non_empty(tags, ","),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::tag_collection_report(
    std::vector<std::string> tags,
    std::string source_bin_id,
    bool include_journal) const {
    tags = canonicalize_tags(std::move(tags));
    return exact_collection_report(CollectionKind::TagSet,
                                   join_non_empty(tags, ","),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::review_round_report(
    std::string review_round_id,
    std::string source_bin_id,
    bool include_journal) const {
    return review_round_collection_report(std::move(review_round_id),
                                          std::move(source_bin_id),
                                          include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::review_round_asset_report(
    std::string review_round_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return review_round_collection_asset_report(std::move(review_round_id),
                                                std::move(source_bin_id),
                                                asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::review_round_collection_asset_report(
    std::string review_round_id,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::ReviewRound,
                                         std::move(review_round_id),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::review_round_collection_report(
    std::string review_round_id,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::ReviewRound,
                                   std::move(review_round_id),
                                   std::move(source_bin_id),
                                   include_journal);
}

CollectionPlacementReport CollectionReferenceView::reflux_report(
    std::string collection_key,
    std::string source_bin_id,
    bool include_journal) const {
    return reflux_collection_report(std::move(collection_key),
                                    std::move(source_bin_id),
                                    include_journal);
}

CollectionAssetReferenceSummary CollectionReferenceView::reflux_asset_report(
    std::string collection_key,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return reflux_collection_asset_report(std::move(collection_key),
                                          std::move(source_bin_id),
                                          asset_query);
}

CollectionAssetReferenceSummary
CollectionReferenceView::reflux_collection_asset_report(
    std::string collection_key,
    std::string source_bin_id,
    const AssetReferenceQuery& asset_query) const {
    return exact_collection_asset_report(CollectionKind::Reflux,
                                         std::move(collection_key),
                                         std::move(source_bin_id),
                                         asset_query);
}

CollectionPlacementReport CollectionReferenceView::reflux_collection_report(
    std::string collection_key,
    std::string source_bin_id,
    bool include_journal) const {
    return exact_collection_report(CollectionKind::Reflux,
                                   std::move(collection_key),
                                   std::move(source_bin_id),
                                   include_journal);
}

std::vector<PlacementLogEntry> CollectionReferenceView::clip_log(
    const StableId& clip_id) const {
    if (!ingress_) {
        return {};
    }
    return ingress_->clip_log(clip_id);
}

std::vector<PlacementLogEntry> CollectionReferenceView::batch_log(
    const StableId& batch_id) const {
    if (!ingress_) {
        return {};
    }
    return ingress_->batch_log(batch_id);
}

std::vector<PlacementLogEntry> CollectionReferenceView::asset_log(
    const AssetReferenceQuery& query) const {
    if (!ingress_) {
        return {};
    }
    return ingress_->asset_log(query);
}

std::vector<PlacementLogEntry> CollectionReferenceView::collection_log(
    const CollectionReferenceQuery& query) const {
    if (!ingress_) {
        return {};
    }
    return ingress_->collection_log(query);
}

std::vector<PlacementLogEntry> CollectionReferenceView::exact_collection_log(
    CollectionKind kind,
    std::string collection_key,
    std::string source_bin_id) const {
    return collection_log(make_exact_collection_query(kind,
                                                      std::move(collection_key),
                                                      std::move(source_bin_id)));
}

std::vector<PlacementLogEntry> CollectionReferenceView::bin_collection_log(
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::Bin,
                                source_bin_id,
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::bin_group_collection_log(
    std::string origin_group_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::BinGroup,
                                std::move(origin_group_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::candidate_collection_log(
    std::string candidate_set_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::CandidateSet,
                                std::move(candidate_set_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::shooting_day_collection_log(
    std::string shooting_day_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::ShootingDay,
                                std::move(shooting_day_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::camera_angle_collection_log(
    std::string camera_angle_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::CameraAngle,
                                std::move(camera_angle_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::character_collection_log(
    std::string character_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::Character,
                                std::move(character_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::version_collection_log(
    std::string version_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::VersionSet,
                                std::move(version_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::tag_collection_log(
    std::vector<std::string> tags,
    std::string source_bin_id) const {
    tags = canonicalize_collection_tags(std::move(tags));
    return exact_collection_log(CollectionKind::TagSet,
                                canonical_tag_collection_key(tags),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::review_round_collection_log(
    std::string review_round_id,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::ReviewRound,
                                std::move(review_round_id),
                                std::move(source_bin_id));
}

std::vector<PlacementLogEntry> CollectionReferenceView::reflux_collection_log(
    std::string collection_key,
    std::string source_bin_id) const {
    return exact_collection_log(CollectionKind::Reflux,
                                std::move(collection_key),
                                std::move(source_bin_id));
}

AssetReferenceSummary CollectionReferenceView::inspect_asset(
    const AssetReferenceQuery& query) const {
    AssetReferenceSummary summary;
    summary.asset_id = query.asset_id;
    summary.asset_key = query.asset_key;
    summary.source_path = query.source_path;

    if (!ingress_) {
        return summary;
    }

    return ingress_->reference_summary(query);
}

const std::vector<PlacementLogEntry>& CollectionReferenceView::journal() const {
    static const std::vector<PlacementLogEntry> k_empty_journal;
    if (!ingress_) {
        return k_empty_journal;
    }
    return ingress_->journal();
}

} // namespace hola::timeline
