from __future__ import annotations

import json

import hala.image


def _comparison_message(comparison: dict[str, object]) -> str:
    return json.dumps(comparison, ensure_ascii=False, indent=2, sort_keys=True)


def test_image_foundation_asset_bundle_contains_frozen_entrypoints() -> None:
    shipped_assets = hala.image.hala_image_assets()
    generated_assets = hala.image.hala_image_generated_assets()
    required_assets = {
        "image_pixel_colorspace_workspace_entry",
        "image_pixel_colorspace_acceptance_report",
    }

    assert required_assets <= shipped_assets.keys()
    assert required_assets <= generated_assets.keys()


def test_image_foundation_assets_match_generated_bundle_exactly() -> None:
    shipped_assets = hala.image.hala_image_assets()
    generated_assets = hala.image.hala_image_generated_assets()
    comparison = hala.image.hala_image_compare_assets(shipped_assets, generated_assets)
    message = _comparison_message(comparison)

    assert comparison["added"] == [], message
    assert comparison["removed"] == [], message
    assert comparison["changed"] == [], message
