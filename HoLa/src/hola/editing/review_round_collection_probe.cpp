#include "hola/editing/timeline_ingress.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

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

SequenceSettings make_sequence_settings(std::string name) {
    SequenceSettings settings;
    settings.name = std::move(name);
    settings.width = 1920;
    settings.height = 1080;
    settings.frame_rate = Rational(24, 1);
    return settings;
}

void assert_review_round_view_defaults_to_exact_collection(const fs::path& root) {
    const fs::path batch_bound_source_path =
        root / "media" / "review_round_batch_bound.mov";
    write_text(batch_bound_source_path, "review-round-batch-bound");

    AssetIngress ingress;
    Sequence sequence(make_sequence_settings("Review Round Collection Probe"));
    TimelineCollectionIngressSession session(ingress);

    CollectionPlacementBuilder batch_bound_builder;
    batch_bound_builder.set_bin_collection("bin-review", "Review Bin");
    auto batch_bound_add = batch_bound_builder.add_asset(
        make_video_asset(batch_bound_source_path, "Batch Review Binding"));
    require(batch_bound_add.ok(),
            "batch-bound builder should accept the batch-bound asset");

    TimelineCollectionPlacementBuildOptions batch_bound_options;
    batch_bound_options.sequence = &sequence;
    batch_bound_options.mode = PlacementMode::Append;
    batch_bound_options.review_round_id = "review-batch-only";

    const auto batch_bound_place = require_value(
        session.place(batch_bound_builder, batch_bound_options),
        "review-round batch-bound placement");
    require(batch_bound_place.placed.size() == 1,
            "batch-bound placement should place one item");
    require(batch_bound_place.placed[0].review_round_id == "review-batch-only",
            "batch-bound placement should preserve the batch-level review round id");

    TimelineAssetReferenceQuery batch_asset_query;
    batch_asset_query.source_path = batch_bound_source_path.string();
    const auto batch_asset_report = session.asset_report(batch_asset_query);
    require(batch_asset_report.clip_count == 1,
            "batch-bound asset report should still resolve the placed clip");
    require(batch_asset_report.sites.size() == 1,
            "batch-bound asset report should expose one site");
    require(batch_asset_report.sites[0].review_round_id == "review-batch-only",
            "batch-bound asset report should keep the batch review round id");

    const auto empty_review_round_report =
        session.review_round_report("review-batch-only", "bin-review");
    require(empty_review_round_report.collection.kind == CollectionKind::ReviewRound,
            "default review-round view should preserve review-round collection kind");
    require(empty_review_round_report.collection.clip_count == 0,
            "default review-round view should not treat batch review ids as collections");
    require(empty_review_round_report.assets.empty(),
            "default review-round view should stay empty without a formal collection");
    require(empty_review_round_report.journal.empty(),
            "default review-round view should not emit journal entries without a formal collection");

    const fs::path collection_source_path =
        root / "media" / "review_round_collection.mov";
    write_text(collection_source_path, "review-round-collection");

    CollectionPlacementBuilder review_round_collection_builder;
    review_round_collection_builder.set_review_round_collection("review-batch-only",
                                                                "Review Batch",
                                                                "bin-review");
    auto review_round_collection_add =
        review_round_collection_builder.add_asset(
            make_video_asset(collection_source_path, "Formal Review Round Collection"));
    require(review_round_collection_add.ok(),
            "review-round collection builder should accept the formal collection asset");

    TimelineCollectionPlacementBuildOptions review_round_collection_options;
    review_round_collection_options.sequence = &sequence;
    review_round_collection_options.mode = PlacementMode::Append;

    const auto review_round_collection_place = require_value(
        session.place(review_round_collection_builder, review_round_collection_options),
        "review-round formal collection placement");
    require(review_round_collection_place.placed.size() == 1,
            "formal review-round collection placement should place one item");

    const auto resolved_review_round_report =
        session.review_round_report("review-batch-only", "bin-review");
    require(resolved_review_round_report.collection.asset_count == 1,
            "default review-round view should resolve the formal collection asset");
    require(resolved_review_round_report.collection.clip_count == 1,
            "default review-round view should resolve one formal collection clip");
    require(resolved_review_round_report.assets.size() == 1,
            "default review-round view should expose one asset summary");
    require(resolved_review_round_report.assets[0].sites.size() == 1,
            "default review-round view should expose one formal collection site");
    require(resolved_review_round_report.assets[0].sites[0].collection_kind
                == CollectionKind::ReviewRound,
            "default review-round view should stay bound to ReviewRound collections");
    require(resolved_review_round_report.assets[0].sites[0].source_path
                == collection_source_path.string(),
            "default review-round view should return the formal collection asset only");
}

} // namespace

int main() {
    const fs::path root =
        fs::temp_directory_path() / "hola_review_round_collection_probe";
    std::error_code ec;
    fs::remove_all(root, ec);

    try {
        assert_review_round_view_defaults_to_exact_collection(root);
        fs::remove_all(root, ec);
        std::cout << "review_round_collection_probe_ok" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        fail(std::string("unexpected exception: ") + e.what());
    }
}
