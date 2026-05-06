from __future__ import annotations

import numpy as np

from hala.image import io as image_io


def test_build_image_io_metadata_package_preserves_native_lab_center_sample(
    monkeypatch,
) -> None:
    lab = np.asarray(
        [[[20.0, -10.0, 5.0], [55.0, 18.0, -22.0]]],
        dtype=np.float64,
    )

    monkeypatch.setattr(
        image_io,
        "iminfo",
        lambda path: {
            "dtype": "float64",
            "format": "stub",
            "shape": lab.shape[:2],
            "channels": 3,
            "colorspace": "lab",
        },
    )
    monkeypatch.setattr(image_io, "imread", lambda path, dtype=np.float64: lab.astype(dtype, copy=True))

    package = image_io.build_image_io_metadata_package(
        "virtual_lab_sample.dat",
        source_colorspace="lab",
        destination_colorspace="lab",
        representative_strategy="center",
        sample_count=8,
    )

    assert package.pixel_object.colorspace.identifier == "lab"
    assert package.pixel_object.values == (55.0, 18.0, -22.0)
    assert package.pixel_object.diagnostics == ()
    assert package.conversion_trajectory_record.path == ("lab",)


def test_build_image_io_metadata_package_preserves_inferred_hsv_mean_sample(
    monkeypatch,
) -> None:
    hsv = np.asarray(
        [[[30.0, 0.25, 0.40], [210.0, 0.75, 0.80]]],
        dtype=np.float64,
    )

    monkeypatch.setattr(
        image_io,
        "iminfo",
        lambda path: {
            "dtype": "float64",
            "format": "stub",
            "shape": hsv.shape[:2],
            "channels": 3,
            "colorspace": "hsv",
        },
    )
    monkeypatch.setattr(image_io, "imread", lambda path, dtype=np.float64: hsv.astype(dtype, copy=True))

    package = image_io.build_image_io_metadata_package(
        "virtual_hsv_sample.dat",
        destination_colorspace="hsv",
        representative_strategy="mean",
        sample_count=8,
    )

    assert package.pixel_object.colorspace.identifier == "hsv"
    np.testing.assert_allclose(
        np.asarray(package.pixel_object.values),
        np.asarray((120.0, 0.5, 0.6)),
        atol=1.0e-9,
        rtol=0.0,
    )
    assert package.pixel_object.diagnostics == ()
    assert package.conversion_trajectory_record.path == ("hsv",)


def test_build_image_io_metadata_package_preserves_native_metadata_entries_with_inferred_colorspace(
    monkeypatch,
) -> None:
    srgb = np.asarray(
        [[[0.10, 0.20, 0.30], [0.40, 0.50, 0.60]]],
        dtype=np.float64,
    )
    entries = {
        "Comment": "calibrated",
        "Author": "HaLa Lab",
    }

    monkeypatch.setattr(
        image_io,
        "iminfo",
        lambda path: {
            "dtype": "float64",
            "format": "stub",
            "shape": srgb.shape[:2],
            "channels": 3,
            "colorspace": "srgb",
            "entries": entries,
        },
    )
    monkeypatch.setattr(image_io, "imread", lambda path, dtype=np.float64: srgb.astype(dtype, copy=True))

    package = image_io.build_image_io_metadata_package(
        "virtual_srgb_entries.dat",
        destination_colorspace="srgb",
        representative_strategy="center",
        sample_count=8,
    )

    assert tuple(diag.code for diag in package.diagnostics) == (
        "HALA_IMAGE_INGRESS_COLORSPACE_INFERRED",
        "HALA_IMAGE_IO_METADATA_PACKAGE_READY",
        "HALA_IMAGE_IO_NATIVE_METADATA_CAPTURED",
    )

    captured = next(
        diag for diag in package.diagnostics if diag.code == "HALA_IMAGE_IO_NATIVE_METADATA_CAPTURED"
    )
    assert captured.context["entry_count"] == 2
    assert captured.context["keys"] == ("Author", "Comment")
    assert captured.context["entries"] == {
        "Author": "HaLa Lab",
        "Comment": "calibrated",
    }


def test_build_image_io_metadata_package_preserves_native_lab_infinity_for_pixel_clipping(
    monkeypatch,
) -> None:
    lab = np.asarray(
        [[[20.0, np.inf, -np.inf]]],
        dtype=np.float64,
    )

    monkeypatch.setattr(
        image_io,
        "iminfo",
        lambda path: {
            "dtype": "float64",
            "format": "stub",
            "shape": lab.shape[:2],
            "channels": 3,
            "colorspace": "lab",
        },
    )
    monkeypatch.setattr(image_io, "imread", lambda path, dtype=np.float64: lab.astype(dtype, copy=True))

    package = image_io.build_image_io_metadata_package(
        "virtual_lab_inf_sample.dat",
        source_colorspace="lab",
        destination_colorspace="lab",
        representative_strategy="center",
        sample_count=8,
    )

    assert package.pixel_object.colorspace.identifier == "lab"
    assert package.pixel_object.values == (20.0, 127.0, -128.0)
    assert tuple(diag.code for diag in package.pixel_object.diagnostics) == ("HALA_IMAGE_PIXEL_CLIPPED",)
    assert package.conversion_trajectory_record.path == ("lab",)


def test_build_image_io_metadata_package_reports_inferred_prophoto_adaptation_trace(
    monkeypatch,
) -> None:
    srgb = np.asarray(
        [[[0.80, 0.35, 0.15], [0.25, 0.50, 0.75]]],
        dtype=np.float64,
    )

    monkeypatch.setattr(
        image_io,
        "iminfo",
        lambda path: {
            "dtype": "float64",
            "format": "stub",
            "shape": srgb.shape[:2],
            "channels": 3,
            "colorspace": "srgb",
        },
    )
    monkeypatch.setattr(image_io, "imread", lambda path, dtype=np.float64: srgb.astype(dtype, copy=True))

    package = image_io.build_image_io_metadata_package(
        "virtual_srgb_sample.dat",
        destination_colorspace="prophoto",
        representative_strategy="mean",
        sample_count=8,
    )

    assert package.pixel_object.colorspace.identifier == "prophoto"
    assert package.conversion_trajectory_record.path == ("srgb", "rgb", "prophoto")
    adaptation = next(
        diag
        for diag in package.conversion_trajectory_record.diagnostics
        if diag.code == "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED"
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
    assert tuple(diag.code for diag in package.diagnostics) == (
        "HALA_IMAGE_INGRESS_COLORSPACE_INFERRED",
        "HALA_IMAGE_IO_METADATA_PACKAGE_READY",
    )
