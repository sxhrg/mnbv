#include "hola/media/asset_relink.h"

#include "hola/core/path_utils.h"
#include "hola/media/media_io.h"
#include "hola/media_fmt/format_detect.h"
#include "hola/media_fmt/sha256.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

namespace hola::media {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view k_domain = "media.asset_relink";
constexpr std::size_t k_digest_block_bytes = 1024 * 1024;

struct IndexedFile {
    std::string path;
    std::string filename_key;
    std::string stem_key;
    std::string extension_key;
    i64 file_size = 0;
};

struct CandidateIndex {
    std::vector<IndexedFile> files;
    std::unordered_map<std::string, std::vector<std::size_t>> by_filename;
    std::unordered_map<std::string, std::vector<std::size_t>> by_stem;
    std::unordered_map<i64, std::vector<std::size_t>> by_size;
};

struct CandidateCaches {
    std::unordered_map<std::size_t, MediaInfo> probe_hits;
    std::unordered_set<std::size_t> probe_misses;
    std::unordered_map<std::size_t, std::string> hash_hits;
    std::unordered_set<std::size_t> hash_misses;
};

struct ResolvedEntry {
    AssetRelinkEntry entry;
    bool match_found = false;
    std::size_t matched_candidate_index = 0;
};

struct EvaluatedCandidate {
    AssetRelinkCandidate candidate;
    std::size_t candidate_index = 0;
};

enum class MediaFamily : i32 {
    Unknown = 0,
    Visual,
    Audio,
};

Result<void> check_cancelled(CancelToken* cancel) {
    if (cancel != nullptr && cancel->is_cancelled()) {
        const std::string reason = cancel->cancel_reason();
        return Status::cancelled(
            reason.empty() ? "Asset relink cancelled" : "Asset relink cancelled: " + reason,
            std::string(k_domain));
    }
    return {};
}

void emit_progress(Signal<AssetRelinkProgress>* progress,
                   const AssetRelinkProgress& state) {
    if (progress != nullptr) {
        progress->emit(state);
    }
}

std::string fold_key(std::string_view text) {
    std::string folded(text);
    std::transform(folded.begin(), folded.end(), folded.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return folded;
}

std::string to_lower_ascii(std::string_view text) {
    return fold_key(text);
}

bool contains_token(std::string_view text, std::string_view token) {
    if (text.empty() || token.empty() || token.size() > text.size()) {
        return false;
    }

    for (std::size_t offset = 0; offset + token.size() <= text.size(); ++offset) {
        bool matches = true;
        for (std::size_t index = 0; index < token.size(); ++index) {
            const auto lhs = static_cast<unsigned char>(text[offset + index]);
            const auto rhs = static_cast<unsigned char>(token[index]);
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

std::string normalize_candidate_path(const fs::path& value) {
    std::error_code ec;
    fs::path absolute = fs::absolute(value, ec);
    if (ec) {
        absolute = value.lexically_normal();
    } else {
        absolute = absolute.lexically_normal();
    }
    return path::normalize(absolute.generic_string());
}

MediaFamily media_family_of(const AssetInfo& asset) {
    if ((asset.sample_rate > 0 || asset.channels > 0)
        && asset.width == 0
        && asset.height == 0
        && asset.frame_rate <= 0.0) {
        return MediaFamily::Audio;
    }
    if (asset.width > 0 || asset.height > 0 || asset.frame_rate > 0.0) {
        return MediaFamily::Visual;
    }
    if (contains_token(asset.media_type, "audio")) {
        return MediaFamily::Audio;
    }
    if (contains_token(asset.media_type, "video")
        || contains_token(asset.media_type, "image")) {
        return MediaFamily::Visual;
    }
    return MediaFamily::Unknown;
}

std::string derive_media_type(std::string_view file_path, const MediaInfo& info) {
    const auto format = media_fmt::detect_by_extension(file_path);
    if (format.is_image) {
        return "image";
    }
    if (format.is_audio) {
        return "audio";
    }
    if (format.is_video) {
        return "video";
    }
    if (info.first_audio_stream() != nullptr && info.first_video_stream() == nullptr) {
        return "audio";
    }
    if (info.first_video_stream() != nullptr) {
        return "video";
    }
    return "media";
}

std::string derive_stored_codec(const MediaInfo& info) {
    std::string codec = info.format_name;
    if (const StreamInfo* video = info.first_video_stream();
        video != nullptr && !video->codec_name.empty()) {
        codec = video->codec_name;
    } else if (codec.empty()) {
        if (const StreamInfo* audio = info.first_audio_stream(); audio != nullptr) {
            codec = audio->codec_name;
        }
    }
    return codec;
}

bool duration_matches(f64 expected_seconds, f64 actual_seconds) {
    if (!(expected_seconds > 0.0) || !(actual_seconds > 0.0)) {
        return true;
    }

    const f64 diff = std::abs(expected_seconds - actual_seconds);
    const f64 tolerance = std::max(0.25, std::max(expected_seconds, actual_seconds) * 0.05);
    return diff <= tolerance;
}

bool rate_matches(f64 expected, f64 actual) {
    if (!(expected > 0.0) || !(actual > 0.0)) {
        return true;
    }
    return std::abs(expected - actual) <= std::max(0.1, expected * 0.01);
}

bool metadata_matches_asset(const AssetInfo& asset,
                            AssetRelinkPathKind kind,
                            const MediaInfo& candidate_info) {
    const MediaFamily family = media_family_of(asset);
    const f64 candidate_duration = candidate_info.duration.to_double();

    switch (family) {
        case MediaFamily::Audio: {
            const StreamInfo* audio = candidate_info.first_audio_stream();
            if (audio == nullptr) {
                return false;
            }
            if (asset.sample_rate > 0 && audio->sample_rate > 0 && audio->sample_rate != asset.sample_rate) {
                return false;
            }
            if (asset.channels > 0 && audio->channels > 0 && audio->channels != asset.channels) {
                return false;
            }
            return duration_matches(asset.duration_seconds, candidate_duration);
        }
        case MediaFamily::Visual: {
            const StreamInfo* video = candidate_info.first_video_stream();
            if (video == nullptr) {
                return false;
            }
            if (kind == AssetRelinkPathKind::Source) {
                if (asset.width > 0 && video->width > 0 && video->width != asset.width) {
                    return false;
                }
                if (asset.height > 0 && video->height > 0 && video->height != asset.height) {
                    return false;
                }
            } else {
                if (asset.width > 0 && video->width > 0 && video->width > asset.width) {
                    return false;
                }
                if (asset.height > 0 && video->height > 0 && video->height > asset.height) {
                    return false;
                }
            }

            if (asset.frame_rate > 0.0 && !video->frame_rate.is_null()) {
                if (!rate_matches(asset.frame_rate, video->frame_rate.to_double())) {
                    return false;
                }
            }
            return duration_matches(asset.duration_seconds, candidate_duration);
        }
        case MediaFamily::Unknown:
        default:
            return duration_matches(asset.duration_seconds, candidate_duration);
    }
}

Result<std::string> compute_file_sha256(std::string_view file_path) {
    std::ifstream input(path::to_native(file_path), std::ios::binary);
    if (!input.is_open()) {
        return Status::io_error("Failed to open file for hashing: " + std::string(file_path),
                                std::string(k_domain));
    }

    media_fmt::Sha256 sha;
    std::vector<char> buffer(k_digest_block_bytes);
    while (input.good()) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read_count = input.gcount();
        if (read_count > 0) {
            sha.update(buffer.data(), static_cast<std::size_t>(read_count));
        }
    }

    if (!input.eof()) {
        return Status::io_error("Failed while hashing file: " + std::string(file_path),
                                std::string(k_domain));
    }

    return sha.final_hex();
}

const std::string* lookup_hash(std::size_t candidate_index,
                               const CandidateIndex& index,
                               CandidateCaches& caches) {
    const auto hit = caches.hash_hits.find(candidate_index);
    if (hit != caches.hash_hits.end()) {
        return &hit->second;
    }
    if (caches.hash_misses.contains(candidate_index)) {
        return nullptr;
    }

    auto digest = compute_file_sha256(index.files[candidate_index].path);
    if (!digest.ok()) {
        caches.hash_misses.insert(candidate_index);
        return nullptr;
    }

    auto [it, _] = caches.hash_hits.emplace(candidate_index, std::move(digest.value()));
    return &it->second;
}

const MediaInfo* lookup_probe(std::size_t candidate_index,
                              const CandidateIndex& index,
                              CandidateCaches& caches) {
    const auto hit = caches.probe_hits.find(candidate_index);
    if (hit != caches.probe_hits.end()) {
        return &hit->second;
    }
    if (caches.probe_misses.contains(candidate_index)) {
        return nullptr;
    }

    if (!MediaProbe::is_supported(index.files[candidate_index].path)) {
        caches.probe_misses.insert(candidate_index);
        return nullptr;
    }

    auto probe_result = MediaProbe::probe_result(index.files[candidate_index].path);
    if (!probe_result.ok()) {
        caches.probe_misses.insert(candidate_index);
        return nullptr;
    }

    auto [it, _] = caches.probe_hits.emplace(candidate_index, std::move(probe_result.value()));
    return &it->second;
}

void append_unique_indices(std::vector<std::size_t>& target,
                           std::unordered_set<std::size_t>& seen,
                           const std::vector<std::size_t>* source,
                           std::size_t max_count) {
    if (source == nullptr) {
        return;
    }

    for (std::size_t index : *source) {
        if (seen.insert(index).second) {
            target.push_back(index);
            if (target.size() >= max_count) {
                return;
            }
        }
    }
}

std::vector<std::size_t> collect_candidate_indices(const AssetInfo& asset,
                                                   AssetRelinkPathKind kind,
                                                   std::string_view original_path,
                                                   const CandidateIndex& index,
                                                   std::size_t max_count) {
    std::vector<std::size_t> candidates;
    std::unordered_set<std::size_t> seen;
    const std::string filename_key = fold_key(fs::path(std::string(original_path)).filename().string());
    const std::string stem_key = fold_key(fs::path(std::string(original_path)).stem().string());

    if (!filename_key.empty()) {
        const auto exact = index.by_filename.find(filename_key);
        if (exact != index.by_filename.end()) {
            append_unique_indices(candidates, seen, &exact->second, max_count);
        }
    }

    if (candidates.size() < max_count && !stem_key.empty()) {
        const auto stem = index.by_stem.find(stem_key);
        if (stem != index.by_stem.end()) {
            append_unique_indices(candidates, seen, &stem->second, max_count);
        }
    }

    if (kind == AssetRelinkPathKind::Source
        && candidates.size() < max_count
        && asset.file_size > 0) {
        const auto size_match = index.by_size.find(asset.file_size);
        if (size_match != index.by_size.end()) {
            append_unique_indices(candidates, seen, &size_match->second, max_count);
        }
    }

    return candidates;
}

AssetRelinkCandidate evaluate_candidate(const AssetInfo& asset,
                                        AssetRelinkPathKind kind,
                                        std::string_view original_path,
                                        const IndexedFile& indexed_file,
                                        std::size_t candidate_index,
                                        const AssetRelinkRequest& request,
                                        const CandidateIndex& index,
                                        CandidateCaches& caches) {
    AssetRelinkCandidate candidate;
    candidate.path = indexed_file.path;
    candidate.file_size = indexed_file.file_size;

    const fs::path original_fs{std::string(original_path)};
    const std::string filename_key = fold_key(original_fs.filename().string());
    const std::string stem_key = fold_key(original_fs.stem().string());
    const std::string extension_key = fold_key(original_fs.extension().string());

    candidate.filename_match = !filename_key.empty() && indexed_file.filename_key == filename_key;
    candidate.stem_match = !stem_key.empty() && indexed_file.stem_key == stem_key;
    candidate.extension_match = !extension_key.empty() && indexed_file.extension_key == extension_key;

    if (kind == AssetRelinkPathKind::Source && asset.file_size > 0) {
        candidate.size_match = indexed_file.file_size == asset.file_size;
    }

    if (request.prefer_checksum
        && kind == AssetRelinkPathKind::Source
        && !asset.checksum.empty()
        && (candidate.filename_match || candidate.stem_match || candidate.size_match)) {
        if (const std::string* digest = lookup_hash(candidate_index, index, caches)) {
            candidate.checksum_match = fold_key(*digest) == fold_key(asset.checksum);
        }
    }

    if (request.probe_media_candidates) {
        if (const MediaInfo* info = lookup_probe(candidate_index, index, caches)) {
            candidate.metadata_match = metadata_matches_asset(asset, kind, *info);
        }
    }

    if (candidate.filename_match) {
        candidate.score += 40.0;
    }
    if (candidate.stem_match) {
        candidate.score += 15.0;
    }
    if (candidate.extension_match) {
        candidate.score += 8.0;
    }
    if (candidate.size_match) {
        candidate.score += 25.0;
    }
    if (candidate.metadata_match) {
        candidate.score += (kind == AssetRelinkPathKind::Source) ? 35.0 : 25.0;
    }
    if (candidate.checksum_match) {
        candidate.score += 120.0;
    }

    return candidate;
}

bool candidate_is_acceptable(const AssetRelinkCandidate& candidate,
                             AssetRelinkPathKind kind,
                             std::size_t exact_filename_count) {
    if (kind == AssetRelinkPathKind::Source) {
        if (candidate.checksum_match) {
            return true;
        }
        if (candidate.filename_match && candidate.size_match) {
            return true;
        }
        if (candidate.filename_match && candidate.metadata_match) {
            return true;
        }
        if (candidate.size_match && candidate.metadata_match) {
            return true;
        }
        return candidate.filename_match && exact_filename_count == 1 && candidate.extension_match;
    }

    if (candidate.filename_match && exact_filename_count == 1) {
        return true;
    }
    if (candidate.filename_match && candidate.metadata_match) {
        return true;
    }
    return candidate.stem_match && candidate.metadata_match;
}

void refresh_relinked_source_metadata(const AssetInfo& original_asset,
                                      const AssetRelinkRequest& request,
                                      const ResolvedEntry& resolved,
                                      const CandidateIndex& index,
                                      CandidateCaches& caches,
                                      AssetInfo& updated_asset) {
    if (!request.apply_source_metadata_updates || !resolved.match_found) {
        return;
    }

    const IndexedFile& indexed_file = index.files[resolved.matched_candidate_index];
    if (indexed_file.file_size >= 0) {
        updated_asset.file_size = indexed_file.file_size;
    }

    if (!original_asset.checksum.empty()) {
        if (const std::string* digest =
                lookup_hash(resolved.matched_candidate_index, index, caches);
            digest != nullptr) {
            updated_asset.checksum = *digest;
        }
    }

    if (const MediaInfo* info = lookup_probe(resolved.matched_candidate_index, index, caches);
        info != nullptr) {
        std::string actual_media_type = derive_media_type(resolved.entry.resolved_path, *info);
        if (to_lower_ascii(original_asset.media_type) == "image_sequence") {
            actual_media_type = "image_sequence";
        }
        updated_asset.media_type = actual_media_type;
        updated_asset.duration_seconds = info->duration.to_double();

        if (const StreamInfo* video = info->first_video_stream(); video != nullptr) {
            updated_asset.width = video->width;
            updated_asset.height = video->height;
            updated_asset.frame_rate = video->frame_rate.to_double();
        } else {
            updated_asset.width = 0;
            updated_asset.height = 0;
            updated_asset.frame_rate = 0.0;
        }

        if (const StreamInfo* audio = info->first_audio_stream(); audio != nullptr) {
            updated_asset.sample_rate = audio->sample_rate;
            updated_asset.channels = audio->channels;
        } else {
            updated_asset.sample_rate = 0;
            updated_asset.channels = 0;
        }

        updated_asset.codec = derive_stored_codec(*info);
    }
}

Result<std::vector<AssetInfo>> select_assets(const AssetRegistry& registry,
                                             const AssetRelinkRequest& request) {
    std::vector<AssetInfo> selected;
    if (!request.asset_ids.empty()) {
        selected.reserve(request.asset_ids.size());
        for (const StableId& asset_id : request.asset_ids) {
            const AssetInfo* asset = registry.find(asset_id);
            if (asset == nullptr) {
                return Status::not_found("Asset relink request referenced unknown asset ids",
                                         std::string(k_domain));
            }
            selected.push_back(*asset);
        }
        return selected;
    }

    const auto all_assets = registry.all_assets();
    selected.reserve(all_assets.size());
    for (const AssetInfo* asset : all_assets) {
        if (asset != nullptr) {
            selected.push_back(*asset);
        }
    }

    std::sort(selected.begin(), selected.end(), [](const AssetInfo& lhs, const AssetInfo& rhs) {
        if (lhs.source_path != rhs.source_path) {
            return lhs.source_path < rhs.source_path;
        }
        if (lhs.name != rhs.name) {
            return lhs.name < rhs.name;
        }
        return lhs.id.to_string() < rhs.id.to_string();
    });
    return selected;
}

bool asset_path_is_offline(std::string_view path_value) {
    return !path_value.empty() && !path::exists(path_value);
}

Result<void> add_indexed_file(const fs::path& file_path,
                              CandidateIndex& index,
                              std::unordered_set<std::string>& seen_paths,
                              AssetRelinkProgress& progress_state,
                              Signal<AssetRelinkProgress>* progress,
                              CancelToken* cancel) {
    HOLA_TRY(check_cancelled(cancel));

    std::error_code ec;
    if (!fs::is_regular_file(file_path, ec) || ec) {
        return {};
    }

    const std::string normalized_path = normalize_candidate_path(file_path);
    const std::string dedupe_key = fold_key(normalized_path);
    if (!seen_paths.insert(dedupe_key).second) {
        return {};
    }

    const fs::path normalized_fs{normalized_path};
    IndexedFile indexed;
    indexed.path = normalized_path;
    indexed.filename_key = fold_key(normalized_fs.filename().string());
    indexed.stem_key = fold_key(normalized_fs.stem().string());
    indexed.extension_key = fold_key(normalized_fs.extension().string());
    indexed.file_size = static_cast<i64>(fs::file_size(file_path, ec));
    if (ec) {
        indexed.file_size = -1;
        ec.clear();
    }

    const std::size_t candidate_index = index.files.size();
    index.files.push_back(std::move(indexed));
    index.by_filename[index.files[candidate_index].filename_key].push_back(candidate_index);
    index.by_stem[index.files[candidate_index].stem_key].push_back(candidate_index);
    if (index.files[candidate_index].file_size >= 0) {
        index.by_size[index.files[candidate_index].file_size].push_back(candidate_index);
    }

    progress_state.indexed_files = static_cast<i64>(index.files.size());
    progress_state.current_path = normalized_path;
    progress_state.message = "indexing_search_roots";
    emit_progress(progress, progress_state);
    return {};
}

Result<void> index_search_roots(const AssetRelinkRequest& request,
                                CandidateIndex& index,
                                Signal<AssetRelinkProgress>* progress,
                                CancelToken* cancel) {
    std::unordered_set<std::string> seen_paths;
    AssetRelinkProgress progress_state;
    progress_state.root_count = static_cast<i32>(request.search_roots.size());

    for (std::size_t root_index = 0; root_index < request.search_roots.size(); ++root_index) {
        HOLA_TRY(check_cancelled(cancel));

        const std::string& root = request.search_roots[root_index];
        if (root.empty()) {
            continue;
        }

        progress_state.root_index = static_cast<i32>(root_index);
        progress_state.current_path = path::normalize(root);
        progress_state.message = "scanning_search_root";
        emit_progress(progress, progress_state);

        const fs::path root_path{root};
        std::error_code ec;
        const bool exists = fs::exists(root_path, ec);
        if (ec || !exists) {
            if (request.require_existing_search_roots) {
                return Status::not_found("Search root does not exist: " + path::normalize(root),
                                         std::string(k_domain));
            }
            continue;
        }

        if (fs::is_regular_file(root_path, ec) && !ec) {
            HOLA_TRY(add_indexed_file(root_path, index, seen_paths, progress_state, progress, cancel));
            continue;
        }

        if (!fs::is_directory(root_path, ec) || ec) {
            continue;
        }

        if (request.recursive) {
            fs::recursive_directory_iterator iter(root_path, fs::directory_options::skip_permission_denied, ec);
            fs::recursive_directory_iterator end;
            while (!ec && iter != end) {
                HOLA_TRY(add_indexed_file(iter->path(), index, seen_paths, progress_state, progress, cancel));
                iter.increment(ec);
            }
        } else {
            fs::directory_iterator iter(root_path, fs::directory_options::skip_permission_denied, ec);
            fs::directory_iterator end;
            while (!ec && iter != end) {
                HOLA_TRY(add_indexed_file(iter->path(), index, seen_paths, progress_state, progress, cancel));
                iter.increment(ec);
            }
        }
    }

    return {};
}

ResolvedEntry resolve_offline_entry(const AssetInfo& asset,
                                    AssetRelinkPathKind kind,
                                    std::string_view original_path,
                                    const AssetRelinkRequest& request,
                                    const CandidateIndex& index,
                                    CandidateCaches& caches,
                                    AssetRelinkProgress& progress_state,
                                    Signal<AssetRelinkProgress>* progress,
                                    CancelToken* cancel,
                                    Status& status) {
    ResolvedEntry resolved;
    resolved.entry.asset_id = asset.id;
    resolved.entry.asset_name = asset.name;
    resolved.entry.path_kind = kind;
    resolved.entry.original_path = path::normalize(original_path);

    const std::size_t max_candidates =
        request.max_candidates_per_asset > 0 ? static_cast<std::size_t>(request.max_candidates_per_asset) : 8u;
    const std::vector<std::size_t> candidate_indices =
        collect_candidate_indices(asset, kind, original_path, index, max_candidates * 4u);

    progress_state.path_kind = kind;
    progress_state.asset_id = asset.id;
    progress_state.asset_name = asset.name;
    progress_state.current_path = resolved.entry.original_path;
    progress_state.message = "resolving_offline_asset";
    emit_progress(progress, progress_state);

    if (auto cancelled = check_cancelled(cancel); !cancelled.ok()) {
        status = cancelled.error();
        return resolved;
    }

    const std::string filename_key =
        fold_key(fs::path(std::string(original_path)).filename().string());
    std::size_t exact_filename_count = 0;
    if (!filename_key.empty()) {
        const auto exact = index.by_filename.find(filename_key);
        if (exact != index.by_filename.end()) {
            exact_filename_count = exact->second.size();
        }
    }

    std::vector<EvaluatedCandidate> ranked;
    ranked.reserve(candidate_indices.size());
    for (std::size_t candidate_index : candidate_indices) {
        if (auto cancelled = check_cancelled(cancel); !cancelled.ok()) {
            status = cancelled.error();
            return resolved;
        }

        EvaluatedCandidate evaluated;
        evaluated.candidate = evaluate_candidate(asset,
                                                 kind,
                                                 original_path,
                                                 index.files[candidate_index],
                                                 candidate_index,
                                                 request,
                                                 index,
                                                 caches);
        evaluated.candidate_index = candidate_index;
        ranked.push_back(std::move(evaluated));
    }

    std::stable_sort(ranked.begin(), ranked.end(), [](const EvaluatedCandidate& lhs,
                                                      const EvaluatedCandidate& rhs) {
        if (lhs.candidate.score != rhs.candidate.score) {
            return lhs.candidate.score > rhs.candidate.score;
        }
        return lhs.candidate.path < rhs.candidate.path;
    });

    if (ranked.size() > max_candidates) {
        ranked.resize(max_candidates);
    }

    resolved.entry.candidates.reserve(ranked.size());
    for (const auto& evaluated : ranked) {
        resolved.entry.candidates.push_back(evaluated.candidate);
        if (candidate_is_acceptable(evaluated.candidate, kind, exact_filename_count)) {
            resolved.entry.resolved_path = evaluated.candidate.path;
            resolved.match_found = true;
            resolved.matched_candidate_index = evaluated.candidate_index;
            break;
        }
    }

    return resolved;
}

} // namespace

std::string_view asset_relink_path_kind_name(AssetRelinkPathKind kind) {
    switch (kind) {
        case AssetRelinkPathKind::Source:
            return "source";
        case AssetRelinkPathKind::Proxy:
            return "proxy";
        default:
            return "unknown";
    }
}

Result<AssetRelinkResult> AssetRelinker::run(AssetRegistry& registry,
                                             const AssetRelinkRequest& request,
                                             Signal<AssetRelinkProgress>* progress,
                                             CancelToken* cancel) {
    if (request.search_roots.empty()) {
        return Status::invalid_argument("Asset relink requires at least one search root",
                                        std::string(k_domain));
    }

    CandidateIndex index;
    HOLA_TRY(index_search_roots(request, index, progress, cancel));

    auto assets_result = select_assets(registry, request);
    HOLA_TRY(assets_result);
    std::vector<AssetInfo> assets = std::move(assets_result.value());

    AssetRelinkResult result;
    result.assets_scanned = static_cast<i32>(assets.size());
    result.indexed_files = static_cast<i64>(index.files.size());

    CandidateCaches caches;
    AssetRelinkProgress progress_state;
    progress_state.asset_count = static_cast<i32>(assets.size());
    progress_state.indexed_files = result.indexed_files;

    for (std::size_t asset_index = 0; asset_index < assets.size(); ++asset_index) {
        HOLA_TRY(check_cancelled(cancel));

        const AssetInfo& asset = assets[asset_index];
        progress_state.asset_index = static_cast<i32>(asset_index);
        progress_state.asset_id = asset.id;
        progress_state.asset_name = asset.name;

        AssetInfo updated_asset = asset;
        bool changed = false;

        auto process_path = [&](AssetRelinkPathKind kind,
                                const std::string& original_path) -> Result<void> {
            if (!asset_path_is_offline(original_path)) {
                return {};
            }

            ++result.offline_paths_scanned;
            Status resolve_status;
            ResolvedEntry resolved = resolve_offline_entry(asset,
                                                           kind,
                                                           original_path,
                                                           request,
                                                           index,
                                                           caches,
                                                           progress_state,
                                                           progress,
                                                           cancel,
                                                           resolve_status);
            if (!resolve_status.ok()) {
                return resolve_status;
            }

            if (resolved.match_found) {
                ++result.offline_paths_matched;
                if (request.apply_updates) {
                    resolved.entry.updated = true;
                    changed = true;
                    ++result.offline_paths_updated;
                    if (kind == AssetRelinkPathKind::Source) {
                        ++result.source_paths_updated;
                        updated_asset.source_path = resolved.entry.resolved_path;
                        refresh_relinked_source_metadata(asset,
                                                         request,
                                                         resolved,
                                                         index,
                                                         caches,
                                                         updated_asset);
                    } else {
                        ++result.proxy_paths_updated;
                        updated_asset.proxy_path = resolved.entry.resolved_path;
                    }
                }
            }

            result.entries.push_back(std::move(resolved.entry));
            return {};
        };

        if (request.include_source_paths) {
            HOLA_TRY(process_path(AssetRelinkPathKind::Source, asset.source_path));
        }
        if (request.include_proxy_paths) {
            HOLA_TRY(process_path(AssetRelinkPathKind::Proxy, asset.proxy_path));
        }

        if (changed) {
            HOLA_TRY(registry.update(asset.id, updated_asset));
        }
    }

    return result;
}

} // namespace hola::media
