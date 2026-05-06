from __future__ import annotations

import numpy as np
import pytest

import hala.image as hala_image
from hala.image import color as image_color


def _force_native_adaptation_probe_mismatch(monkeypatch: pytest.MonkeyPatch) -> dict[str, int]:
    fake_lib = object()
    probe_calls = {"count": 0}

    monkeypatch.setattr(image_color, "_HALA_NATIVE_ADAPTATION_PROBE_CACHE", {})

    def _mismatch_probe(lib, src_record, dst_record, values):
        assert lib is fake_lib
        probe_calls["count"] += 1
        return np.full(dst_record.channels, 99.0, dtype=np.float64)

    monkeypatch.setattr(image_color, "_native_probe_pixel_values", _mismatch_probe)
    monkeypatch.setattr(image_color, "_get_native_pixel_lib", lambda: fake_lib)
    monkeypatch.setattr(image_color, "_get_native_image_color_lib", lambda: fake_lib)
    return probe_calls


def test_rgb2hsv_uses_frozen_degree_hue_contract() -> None:
    rgb = np.asarray(
        [[[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]],
        dtype=np.float64,
    )

    hsv = image_color.rgb2hsv(rgb)

    np.testing.assert_allclose(hsv[0, :, 0], np.asarray([0.0, 120.0, 240.0]), atol=1.0e-9, rtol=0.0)
    np.testing.assert_allclose(hsv[0, :, 1:], np.asarray([[1.0, 1.0], [1.0, 1.0], [1.0, 1.0]]), atol=1.0e-9, rtol=0.0)


def test_hsv_roundtrip_stays_on_formal_colorspace_path() -> None:
    rgb = np.asarray(
        [[[0.25, 0.5, 0.75], [0.8, 0.2, 0.1], [0.1, 0.9, 0.3]]],
        dtype=np.float64,
    )

    hsv = image_color.rgb2hsv(rgb)
    roundtrip = image_color.hsv2rgb(hsv)

    np.testing.assert_allclose(roundtrip, rgb, atol=1.0e-9, rtol=0.0)


def test_public_rgb2hsv_facade_matches_formal_conversion_entry() -> None:
    rgb = np.asarray(
        [[[1.0, 0.5, 0.0], [0.1, 0.2, 0.3]]],
        dtype=np.float64,
    )

    expected = image_color.convert_image_colorspace(rgb, "rgb", "hsv")
    actual = hala_image.rgb2hsv(rgb)

    np.testing.assert_allclose(actual, expected, atol=1.0e-9, rtol=0.0)


def test_public_rgb2lab_facade_matches_formal_srgb_conversion_entry() -> None:
    rgb = np.asarray(
        [[[255, 128, 0], [26, 51, 76]]],
        dtype=np.uint8,
    )

    expected = image_color.convert_image_colorspace(rgb, "srgb", "lab")
    actual = hala_image.rgb2lab(rgb)

    np.testing.assert_allclose(actual, expected, atol=1.0e-9, rtol=0.0)


def test_public_lab2rgb_facade_matches_formal_srgb_conversion_entry() -> None:
    lab = np.asarray(
        [[[53.24079414, 80.0924596, 67.20319652], [55.0, -10.0, -20.0]]],
        dtype=np.float64,
    )

    expected = image_color.convert_image_colorspace(lab, "lab", "srgb")
    actual = image_color.lab2rgb(lab)

    np.testing.assert_allclose(actual, expected, atol=1.0e-9, rtol=0.0)


def test_rgb_lab_roundtrip_stays_on_formal_srgb_contract() -> None:
    rgb = np.asarray(
        [[[0.25, 0.5, 0.75], [0.8, 0.2, 0.1], [0.1, 0.9, 0.3]]],
        dtype=np.float64,
    )

    lab = image_color.rgb2lab(rgb)
    roundtrip = image_color.lab2rgb(lab)

    np.testing.assert_allclose(roundtrip, rgb, atol=1.0e-6, rtol=0.0)


def test_rgb2hsv_uint8_input_preserves_degree_hue_contract() -> None:
    rgb = np.asarray(
        [[[255, 0, 0], [0, 255, 0], [0, 0, 255]]],
        dtype=np.uint8,
    )

    hsv = image_color.rgb2hsv(rgb)

    np.testing.assert_allclose(hsv[0, :, 0], np.asarray([0.0, 120.0, 240.0]), atol=1.0e-9, rtol=0.0)
    np.testing.assert_allclose(hsv[0, :, 1:], np.asarray([[1.0, 1.0], [1.0, 1.0], [1.0, 1.0]]), atol=1.0e-9, rtol=0.0)


def test_convert_image_colorspace_normalizes_float255_unit_interval_inputs() -> None:
    rgb255 = np.asarray(
        [[[255.0, 128.0, 0.0], [26.0, 51.0, 76.5]]],
        dtype=np.float64,
    )
    unit_rgb = rgb255 / 255.0

    normalized = image_color.convert_image_colorspace(rgb255, "rgb", "hsv")
    expected = image_color.convert_image_colorspace(unit_rgb, "rgb", "hsv")

    np.testing.assert_allclose(normalized, expected, atol=1.0e-9, rtol=0.0)


def test_convert_image_colorspace_rejects_invalid_channel_count() -> None:
    image = np.zeros((1, 2, 2), dtype=np.float64)

    with pytest.raises(ValueError, match="expects 3 channels but received 2"):
        image_color.convert_image_colorspace(image, "srgb", "lab")


def test_convert_image_colorspace_rejects_invalid_image_rank() -> None:
    image = np.zeros((1, 2, 3, 1), dtype=np.float64)

    with pytest.raises(ValueError, match="expects a 2D grayscale image or a 3D channel-last image"):
        image_color.convert_image_colorspace(image, "srgb", "lab")


def test_identity_pixel_conversion_trace_uses_single_node_path_without_self_step() -> None:
    pixel = image_color.make_pixel_object((0.2, 0.3, 0.4), "srgb")

    converted, trace = image_color.convert_pixel_object(pixel, "srgb")

    assert converted == pixel
    assert trace.path == ("srgb",)
    assert trace.steps == ()
    assert trace.source_colorspace == "srgb"
    assert trace.destination_colorspace == "srgb"


def test_identity_pixel_conversion_preserves_existing_source_diagnostics() -> None:
    pixel = image_color.make_pixel_object((20.0, np.inf, -np.inf), "lab")

    converted, trace = image_color.convert_pixel_object(pixel, "lab")

    assert converted == pixel
    assert tuple(diag.code for diag in converted.diagnostics) == ("HALA_IMAGE_PIXEL_CLIPPED",)
    assert trace.path == ("lab",)


def test_identity_image_conversion_trace_uses_single_node_path_without_self_step() -> None:
    image = np.asarray([[[0.2, 0.3, 0.4], [0.7, 0.1, 0.9]]], dtype=np.float64)

    converted, trace = image_color.convert_image_colorspace(
        image,
        "srgb",
        "srgb",
        return_trace=True,
    )

    np.testing.assert_allclose(converted, image, atol=1.0e-9, rtol=0.0)
    assert trace.path == ("srgb",)
    assert trace.steps == ()
    assert trace.pixels_processed == image.shape[0] * image.shape[1]


def test_prophoto_white_converts_to_neutral_srgb_with_illuminant_adaptation_trace() -> None:
    pixel = image_color.make_pixel_object((1.0, 1.0, 1.0), "prophoto")

    converted, trace = image_color.convert_pixel_object(pixel, "srgb")

    np.testing.assert_allclose(np.asarray(converted.values), np.asarray((1.0, 1.0, 1.0)), atol=1.0e-4, rtol=0.0)
    adaptation = next(
        diag for diag in trace.diagnostics if diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
    )
    assert adaptation.context["working_illuminant"] == "D65"
    assert adaptation.context["adaptation_count"] == 1
    assert adaptation.context["adaptations"] == (
        {
            "edge": "source_to_working_rgb",
            "source_illuminant": "D50",
            "destination_illuminant": "D65",
            "colorspace": "prophoto",
        },
    )


def test_srgb_prophoto_roundtrip_preserves_color_and_reports_destination_adaptation() -> None:
    srgb = np.asarray([[[0.8, 0.35, 0.15], [0.25, 0.5, 0.75]]], dtype=np.float64)

    prophoto, forward_trace = image_color.convert_image_colorspace(
        srgb,
        "srgb",
        "prophoto",
        return_trace=True,
    )
    roundtrip = image_color.convert_image_colorspace(prophoto, "prophoto", "srgb")

    np.testing.assert_allclose(roundtrip, srgb, atol=1.0e-6, rtol=0.0)
    adaptation = next(
        diag for diag in forward_trace.diagnostics if diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
    )
    assert adaptation.context["adaptation_count"] == 1
    assert adaptation.context["adaptations"] == (
        {
            "edge": "working_rgb_to_destination",
            "source_illuminant": "D65",
            "destination_illuminant": "D50",
            "colorspace": "prophoto",
        },
    )


def test_srgb_prophoto_image_trace_exposes_two_step_path_contract() -> None:
    srgb = np.asarray([[[0.8, 0.35, 0.15], [0.25, 0.5, 0.75]]], dtype=np.float64)

    _, trace = image_color.convert_image_colorspace(
        srgb,
        "srgb",
        "prophoto",
        return_trace=True,
    )

    assert trace.path == ("srgb", "rgb", "prophoto")
    assert trace.pixels_processed == srgb.shape[0] * srgb.shape[1]
    assert len(trace.steps) == 2
    assert tuple(step.step_index for step in trace.steps) == (0, 1)
    assert tuple(step.source_colorspace for step in trace.steps) == ("srgb", "rgb")
    assert tuple(step.destination_colorspace for step in trace.steps) == ("rgb", "prophoto")
    assert trace.final_step_max_error >= 0.0
    assert trace.total_elapsed_us >= 0.0
    assert any(diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED" for diag in trace.diagnostics)

def test_prophoto_precision_card_stays_on_frozen_formal_contract() -> None:
    card = image_color.compute_precision_card("srgb", "prophoto", sample_count=8)

    assert card.contract_level == "formal_external_contract"
    assert card.interpretation_status == "bounded_loss"
    assert card.performance_path == "scalar"
    assert card.stage == "foundation_frozen"
    assert card.sample_count == 8
    assert card.diagnostics[0].context["backend"] in {"python", "c_ctypes"}


def test_prophoto_pixel_conversion_falls_back_to_python_when_native_adaptation_probe_fails(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    probe_calls = _force_native_adaptation_probe_mismatch(monkeypatch)
    pixel = image_color.make_pixel_object((1.0, 1.0, 1.0), "prophoto")

    converted, trace = image_color.convert_pixel_object(pixel, "srgb")

    np.testing.assert_allclose(np.asarray(converted.values), np.asarray((1.0, 1.0, 1.0)), atol=1.0e-4, rtol=0.0)
    assert trace.backend == "python"
    assert any(diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED" for diag in trace.diagnostics)
    assert probe_calls["count"] == 1
    assert image_color._HALA_NATIVE_ADAPTATION_PROBE_CACHE[("prophoto", "srgb")] is False


def test_srgb_prophoto_precision_and_image_share_native_disqualification_cache(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    probe_calls = _force_native_adaptation_probe_mismatch(monkeypatch)
    srgb = np.asarray([[[0.8, 0.35, 0.15], [0.25, 0.5, 0.75]]], dtype=np.float64)

    card = image_color.compute_precision_card("srgb", "prophoto", sample_count=8)
    after_card_probe_count = probe_calls["count"]
    converted, trace = image_color.convert_image_colorspace(
        srgb,
        "srgb",
        "prophoto",
        return_trace=True,
    )

    assert card.diagnostics[0].context["backend"] == "python"
    assert trace.backend == "python"
    assert trace.path == ("srgb", "rgb", "prophoto")
    assert converted.shape == srgb.shape
    assert any(diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED" for diag in trace.diagnostics)
    assert after_card_probe_count == 2
    assert probe_calls["count"] == after_card_probe_count
    assert image_color._HALA_NATIVE_ADAPTATION_PROBE_CACHE[("srgb", "prophoto")] is False
    assert image_color._HALA_NATIVE_ADAPTATION_PROBE_CACHE[("prophoto", "srgb")] is False
