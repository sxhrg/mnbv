import json

import pytest

from hala.notebook import (
    freeze_ipynb_to_sample_pack,
    hala_notebook_archive_workspace,
    hala_notebook_execution_recovery_cache_pack,
    hala_notebook_load_formal_asset,
    hala_notebook_load_typed_formal_asset,
    hala_notebook_validate_sample_pack,
    hala_notebook_workspace_session_result_object_pack,
    ipynb_to_sample_pack,
    load_ipynb_file,
    load_ipynb_sample_pack,
    sample_pack_to_ipynb,
    save_ipynb_file,
    save_regression_sample_pack_ipynb_files,
    save_sample_pack_ipynb_file,
)


def _sample_notebook():
    return {
        "metadata": {
            "name": "bridge-smoke",
            "kernel": {"name": "hala", "display_name": "HaLa"},
            "language_info": {"name": "python", "version": "3.11"},
        },
        "cells": [
            {
                "cell_type": "markdown",
                "source": ["# Frozen Notebook Bridge"],
                "metadata": {},
            },
            {
                "cell_type": "code",
                "source": ["value = 1\n", "value"],
                "outputs": [
                    {
                        "output_type": "execute_result",
                        "execution_count": 1,
                        "data": {"text/plain": ["1"]},
                        "metadata": {},
                    }
                ],
                "execution_count": 1,
                "metadata": {},
            },
        ],
        "nbformat": 4,
        "nbformat_minor": 5,
    }


def test_save_and_load_ipynb_file_roundtrip(tmp_path):
    notebook = _sample_notebook()
    path = tmp_path / "bridge.ipynb"

    written = save_ipynb_file(notebook, path)
    loaded = load_ipynb_file(path)

    assert written == path
    assert loaded == notebook
    assert json.loads(path.read_text(encoding="utf-8")) == notebook


def test_bridge_accepts_existing_notebook_json_strings(tmp_path):
    notebook = _sample_notebook()
    path = tmp_path / "bridge-from-json.ipynb"

    save_ipynb_file(json.dumps(notebook, ensure_ascii=False), path)
    loaded_json = load_ipynb_file(path, as_json=True)

    assert isinstance(loaded_json, str)
    assert json.loads(loaded_json) == notebook


def test_load_ipynb_file_rejects_invalid_notebook_shape(tmp_path):
    path = tmp_path / "invalid-shape.ipynb"
    path.write_text(json.dumps({"cells": [], "nbformat": 4, "nbformat_minor": 5}), encoding="utf-8")

    with pytest.raises(ValueError, match="missing required field"):
        load_ipynb_file(path)


def test_save_ipynb_file_rejects_invalid_notebook_json_string(tmp_path):
    path = tmp_path / "invalid-json.ipynb"

    with pytest.raises(ValueError, match="valid JSON"):
        save_ipynb_file("{ invalid notebook json", path)


def test_sample_pack_to_ipynb_projects_frozen_cells_and_metadata():
    notebook = sample_pack_to_ipynb("notebook_kernel_teaching_sample")

    assert notebook["metadata"]["name"] == "notebook_kernel_teaching_sample"
    hala_metadata = notebook["metadata"]["hala"]
    assert hala_metadata["sample_pack_id"] == "notebook-kernel-teaching-sample"
    assert hala_metadata["bridge_kind"] == "formal_sample_pack_reference"
    assert hala_metadata["workspace_result_pack_asset_id"] == (
        "workspace_session_result_object_pack:notebook-kernel-teaching-sample"
    )
    assert hala_metadata["recovery_cache_pack_asset_id"] == (
        "execution_recovery_cache_pack:notebook-kernel-teaching-sample"
    )
    assert hala_metadata["session_object_asset_id"] == (
        "notebook_session_object:notebook-kernel-teaching-sample"
    )
    assert hala_metadata["recovery_record_asset_id"] == (
        "recovery_record:notebook-kernel-teaching-sample"
    )
    assert [cell["metadata"]["hala"]["cell_id"] for cell in notebook["cells"]] == [
        "cell-001",
        "cell-002",
        "cell-003",
    ]
    assert notebook["cells"][0]["source"] == ["load_teaching_bundle()"]
    assert notebook["cells"][0]["metadata"]["hala"]["trace_asset_id"] == (
        "cell_execution_trace:notebook-kernel-teaching-sample:cell-001#1"
    )
    assert notebook["cells"][1]["outputs"][0]["data"]["text/plain"][-2:] == [
        "state_grid [float64; 2x2] = [1.0, 2.0, 3.0, 4.0]\n",
        "error_norm [float64; scalar] = 1e-10\n",
    ]
    assert notebook["cells"][1]["metadata"]["hala"]["referenced_snapshot_asset_ids"] == [
        "variable_snapshot:notebook-kernel-teaching-sample:snap-teaching-grid",
        "variable_snapshot:notebook-kernel-teaching-sample:snap-teaching-error",
    ]
    assert notebook["cells"][2]["metadata"]["hala"]["active_cell"] is True


def test_ipynb_to_sample_pack_roundtrips_exported_reference_mapping():
    notebook = sample_pack_to_ipynb("workspace_bundle:notebook-kernel-teaching-sample")

    sample_pack = ipynb_to_sample_pack(notebook)

    assert sample_pack.sample_pack_id == "notebook-kernel-teaching-sample"
    assert sample_pack.workspace_result_pack.session_object.session_id == "notebook-teaching-session"


def test_ipynb_to_sample_pack_accepts_reference_notebook_json_strings():
    notebook_json = sample_pack_to_ipynb(
        "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
        as_json=True,
    )

    sample_pack = ipynb_to_sample_pack(notebook_json)

    assert sample_pack.sample_pack_id == "notebook-kernel-teaching-sample"


def test_ipynb_to_sample_pack_falls_back_to_cell_metadata_when_top_level_identity_is_missing():
    notebook = sample_pack_to_ipynb("notebook-kernel-teaching-sample")
    hala_metadata = notebook["metadata"]["hala"]
    for field in (
        "sample_pack_id",
        "session_id",
        "notebook_path",
        "execution_profile_id",
        "debug_profile_id",
    ):
        hala_metadata.pop(field, None)

    sample_pack = ipynb_to_sample_pack(notebook)

    assert sample_pack.sample_pack_id == "notebook-kernel-teaching-sample"


def test_ipynb_to_sample_pack_resolves_formal_asset_references_without_identity_fields():
    notebook = sample_pack_to_ipynb("notebook-kernel-teaching-sample")
    hala_metadata = notebook["metadata"]["hala"]
    for field in (
        "sample_pack_id",
        "session_id",
        "notebook_path",
        "execution_profile_id",
        "debug_profile_id",
    ):
        hala_metadata.pop(field, None)
    for cell in notebook["cells"]:
        cell["metadata"]["hala"].pop("sample_pack_id", None)

    sample_pack = ipynb_to_sample_pack(notebook)

    assert sample_pack.sample_pack_id == "notebook-kernel-teaching-sample"


def test_ipynb_to_sample_pack_rejects_drift_between_identity_and_formal_asset_references():
    notebook = sample_pack_to_ipynb("notebook-kernel-teaching-sample")
    notebook["metadata"]["hala"]["workspace_result_pack_asset_id"] = (
        "workspace_session_result_object_pack:interactive-usability-regression-pack"
    )

    with pytest.raises(
        ValueError,
        match="formal asset references resolve to multiple frozen sample packs",
    ):
        ipynb_to_sample_pack(notebook)


def test_freeze_ipynb_to_sample_pack_converts_plain_notebook_into_formal_objects():
    sample_pack = freeze_ipynb_to_sample_pack(_sample_notebook())

    session_object = sample_pack.workspace_result_pack.session_object
    traces = sample_pack.workspace_result_pack.execution_traces
    snapshots = sample_pack.workspace_result_pack.variable_snapshots
    recovery_record = sample_pack.recovery_cache_pack.recovery_record
    validation = hala_notebook_validate_sample_pack(sample_pack)

    assert sample_pack.sample_pack_id == "bridge-smoke"
    assert session_object.session_id == "bridge-smoke-session"
    assert session_object.notebook_path == "workspace/notebooks/bridge_smoke.ipynb"
    assert session_object.cell_order == ("cell-001", "cell-002")
    assert session_object.active_cell_id == "cell-002"
    assert [trace.engine_profile for trace in traces] == [
        "ipynb_markdown_cell",
        "ipynb_code_cell",
    ]
    assert len(snapshots) == 1
    assert snapshots[0].variable_name == "value"
    assert snapshots[0].preview == 1
    assert recovery_record.clean_shutdown is True
    assert recovery_record.snapshot_ids == (snapshots[0].snapshot_id,)
    assert validation.valid is True


def test_freeze_ipynb_to_sample_pack_preserves_display_data_outputs():
    notebook = _sample_notebook()
    code_cell = notebook["cells"][1]
    code_cell["source"] = ["plot_payload = {'series': [1, 2, 3]}\n", "plot_payload"]
    code_cell["outputs"] = [
        {
            "output_type": "display_data",
            "data": {
                "application/json": {"series": [1, 2, 3]},
                "text/plain": ["series display"],
            },
            "metadata": {},
        }
    ]

    sample_pack = freeze_ipynb_to_sample_pack(notebook)
    trace = sample_pack.workspace_result_pack.execution_traces[1]
    snapshot = sample_pack.workspace_result_pack.variable_snapshots[0]
    validation = hala_notebook_validate_sample_pack(sample_pack)

    assert trace.output_assets == ("display:application/json", "display:text/plain")
    assert snapshot.variable_name == "plot_payload"
    assert snapshot.storage_kind == "mapping"
    assert snapshot.preview == {"series": [1, 2, 3]}
    assert validation.valid is True


def test_sample_pack_to_ipynb_projects_markdown_and_code_cells_for_imported_freeze():
    sample_pack = freeze_ipynb_to_sample_pack(_sample_notebook(), clean_shutdown=False)

    notebook = sample_pack_to_ipynb(sample_pack)

    assert [cell["cell_type"] for cell in notebook["cells"]] == ["markdown", "code"]
    assert notebook["cells"][0]["source"] == ["# Frozen Notebook Bridge"]
    assert notebook["cells"][1]["execution_count"] == 1
    assert notebook["cells"][1]["metadata"]["hala"]["sample_pack_id"] == "bridge-smoke"
    assert "value [int64; scalar] = 1\n" in notebook["cells"][1]["outputs"][0]["data"]["text/plain"]


@pytest.mark.parametrize(
    "notebook_value",
    (
        _sample_notebook(),
        json.dumps(_sample_notebook(), ensure_ascii=False),
    ),
)
def test_ipynb_to_sample_pack_can_freeze_plain_notebook_on_demand(notebook_value):
    sample_pack = ipynb_to_sample_pack(
        notebook_value,
        freeze_plain_notebook=True,
        sample_pack_id="bridge-inline",
        clean_shutdown=False,
    )

    assert sample_pack.sample_pack_id == "bridge-inline"
    assert sample_pack.recovery_cache_pack.recovery_record.clean_shutdown is False
    assert sample_pack.workspace_result_pack.session_object.active_cell_id == "cell-002"


def test_load_ipynb_sample_pack_can_freeze_plain_notebook_file_on_demand(tmp_path):
    path = tmp_path / "bridge-plain.ipynb"
    save_ipynb_file(_sample_notebook(), path)

    sample_pack = load_ipynb_sample_pack(
        path,
        freeze_plain_notebook=True,
        sample_pack_id="bridge-file",
    )

    assert sample_pack.sample_pack_id == "bridge-file"
    assert sample_pack.workspace_result_pack.session_object.notebook_path == "workspace/notebooks/bridge_smoke.ipynb"


def test_ipynb_to_sample_pack_freeze_fallback_does_not_mask_invalid_reference_metadata():
    notebook = _sample_notebook()
    notebook["metadata"]["hala"] = {"bridge_kind": "plain_notebook"}

    with pytest.raises(
        ValueError,
        match="bridge_kind does not describe a frozen sample pack reference",
    ):
        ipynb_to_sample_pack(notebook, freeze_plain_notebook=True)


@pytest.mark.parametrize(
    "sample_source",
    (
        "workspace_bundle:notebook-kernel-teaching-sample",
        "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
        "execution_recovery_cache_pack:notebook-kernel-teaching-sample",
        "notebook_session_object:notebook-kernel-teaching-sample",
        "cell_execution_trace:notebook-kernel-teaching-sample:cell-002#2",
        "variable_snapshot:notebook-kernel-teaching-sample:snap-teaching-grid",
        "recovery_record:notebook-kernel-teaching-sample",
        "shell_workspace_bridge:notebook-kernel-teaching-sample",
    ),
)
def test_sample_pack_to_ipynb_supports_raw_formal_asset_mappings(sample_source):
    notebook = sample_pack_to_ipynb(hala_notebook_load_formal_asset(sample_source))

    assert notebook["metadata"]["hala"]["sample_pack_id"] == "notebook-kernel-teaching-sample"
    assert notebook["metadata"]["hala"]["session_id"] == "notebook-teaching-session"
    assert notebook["cells"][2]["metadata"]["hala"]["active_cell"] is True


@pytest.mark.parametrize(
    "sample_source",
    (
        "workspace_bundle:notebook-kernel-teaching-sample",
        "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
        "execution_recovery_cache_pack:notebook-kernel-teaching-sample",
        "notebook_session_object:notebook-kernel-teaching-sample",
        "cell_execution_trace:notebook-kernel-teaching-sample:cell-002#2",
        "variable_snapshot:notebook-kernel-teaching-sample:snap-teaching-grid",
        "recovery_record:notebook-kernel-teaching-sample",
        "shell_workspace_bridge:notebook-kernel-teaching-sample",
        "workspace_session_result_packs/notebook-kernel-teaching-sample.json",
        "execution_recovery_cache_packs/notebook-kernel-teaching-sample.json",
    ),
)
def test_sample_pack_to_ipynb_supports_frozen_formal_asset_references(sample_source):
    notebook = sample_pack_to_ipynb(sample_source)

    assert notebook["metadata"]["hala"]["sample_pack_id"] == "notebook-kernel-teaching-sample"
    assert notebook["metadata"]["hala"]["session_id"] == "notebook-teaching-session"
    assert notebook["cells"][1]["metadata"]["hala"]["cell_id"] == "cell-002"


@pytest.mark.parametrize(
    "sample_source_factory",
    (
        lambda: hala_notebook_workspace_session_result_object_pack("notebook-kernel-teaching-sample"),
        lambda: hala_notebook_execution_recovery_cache_pack("notebook-kernel-teaching-sample"),
        lambda: hala_notebook_load_typed_formal_asset(
            "notebook_session_object:notebook-kernel-teaching-sample"
        ),
        lambda: hala_notebook_load_typed_formal_asset(
            "cell_execution_trace:notebook-kernel-teaching-sample:cell-002#2"
        ),
        lambda: hala_notebook_load_typed_formal_asset(
            "variable_snapshot:notebook-kernel-teaching-sample:snap-teaching-grid"
        ),
        lambda: hala_notebook_load_typed_formal_asset(
            "recovery_record:notebook-kernel-teaching-sample"
        ),
    ),
)
def test_sample_pack_to_ipynb_supports_frozen_formal_asset_objects(sample_source_factory):
    notebook = sample_pack_to_ipynb(sample_source_factory())

    assert notebook["metadata"]["hala"]["sample_pack_id"] == "notebook-kernel-teaching-sample"
    assert notebook["cells"][2]["metadata"]["hala"]["active_cell"] is True


@pytest.mark.parametrize(
    "sample_source",
    (
        "workspace_bundle:notebook-kernel-teaching-sample",
        "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
        "execution_recovery_cache_pack:notebook-kernel-teaching-sample",
    ),
)
def test_save_sample_pack_ipynb_file_supports_formal_asset_ids(tmp_path, sample_source):
    path = tmp_path / "teaching-reference.ipynb"

    written = save_sample_pack_ipynb_file(sample_source, path)
    loaded = load_ipynb_file(path)

    assert written == path
    assert loaded["metadata"]["hala"]["sample_pack_id"] == "notebook-kernel-teaching-sample"
    assert loaded["cells"][2]["source"][0] == "# Frozen reference placeholder cell\n"


def test_load_ipynb_sample_pack_roundtrips_saved_reference_file(tmp_path):
    path = tmp_path / "teaching-reference.ipynb"
    save_sample_pack_ipynb_file("shell_workspace_bridge:notebook-kernel-teaching-sample", path)

    sample_pack = load_ipynb_sample_pack(path)

    assert sample_pack.sample_pack_id == "notebook-kernel-teaching-sample"


def test_reference_ipynb_assets_are_registered_and_loadable():
    manifest = hala_notebook_load_formal_asset("asset_manifest")

    assert manifest["reference_ipynb:notebook-kernel-teaching-sample"] == (
        "reference_ipynb/notebook_kernel_teaching_sample.ipynb"
    )

    notebook = hala_notebook_load_typed_formal_asset(
        "reference_ipynb:notebook-kernel-teaching-sample"
    )

    assert notebook["metadata"]["hala"]["bridge_kind"] == "formal_sample_pack_reference"
    assert notebook["metadata"]["hala"]["sample_pack_id"] == "notebook-kernel-teaching-sample"


def test_archive_workspace_writes_reference_ipynb_assets(tmp_path):
    written = hala_notebook_archive_workspace(tmp_path)
    path = tmp_path / "reference_ipynb/notebook_kernel_teaching_sample.ipynb"

    assert written["reference_ipynb:notebook-kernel-teaching-sample"] == str(path)

    sample_pack = load_ipynb_sample_pack(path)

    assert sample_pack.sample_pack_id == "notebook-kernel-teaching-sample"


def test_save_regression_sample_pack_ipynb_files_exports_current_frozen_samples(tmp_path):
    written = save_regression_sample_pack_ipynb_files(tmp_path)

    assert {path.name for path in written} == {
        "interactive_usability_regression_pack.ipynb",
        "notebook_kernel_teaching_sample.ipynb",
        "script_engineering_reproduction_experiment.ipynb",
    }
    for path in written:
        payload = load_ipynb_file(path)
        assert payload["metadata"]["hala"]["bridge_kind"] == "formal_sample_pack_reference"


@pytest.mark.parametrize(
    "sample_source",
    (
        "asset_manifest",
        "asset_manifest.json",
        "foundation_bundle",
        "foundation_bundle.json",
        "workspace_entry",
        "workspace_entry/notebook_workspace_entry.json",
    ),
)
def test_save_regression_sample_pack_ipynb_files_accepts_multi_sample_formal_assets(
    tmp_path,
    sample_source,
):
    written = save_regression_sample_pack_ipynb_files(tmp_path, sample_packs=sample_source)

    assert {path.name for path in written} == {
        "interactive_usability_regression_pack.ipynb",
        "notebook_kernel_teaching_sample.ipynb",
        "script_engineering_reproduction_experiment.ipynb",
    }


@pytest.mark.parametrize(
    "sample_source",
    ("asset_manifest", "foundation_bundle", "workspace_entry"),
)
def test_save_regression_sample_pack_ipynb_files_accepts_raw_multi_sample_asset_mappings(
    tmp_path,
    sample_source,
):
    written = save_regression_sample_pack_ipynb_files(
        tmp_path,
        sample_packs=hala_notebook_load_formal_asset(sample_source),
    )

    assert {path.name for path in written} == {
        "interactive_usability_regression_pack.ipynb",
        "notebook_kernel_teaching_sample.ipynb",
        "script_engineering_reproduction_experiment.ipynb",
    }


def test_save_regression_sample_pack_ipynb_files_accepts_archived_workspace_root(tmp_path):
    archive_root = tmp_path / "archive"
    output_root = tmp_path / "ipynb"
    hala_notebook_archive_workspace(archive_root)

    written = save_regression_sample_pack_ipynb_files(output_root, sample_packs=archive_root)

    assert {path.name for path in written} == {
        "interactive_usability_regression_pack.ipynb",
        "notebook_kernel_teaching_sample.ipynb",
        "script_engineering_reproduction_experiment.ipynb",
    }


def test_save_regression_sample_pack_ipynb_files_accepts_archived_workspace_asset_manifest(tmp_path):
    archive_root = tmp_path / "archive"
    output_root = tmp_path / "ipynb"
    hala_notebook_archive_workspace(archive_root)

    written = save_regression_sample_pack_ipynb_files(
        output_root,
        sample_packs=archive_root / "asset_manifest.json",
    )

    assert {path.name for path in written} == {
        "interactive_usability_regression_pack.ipynb",
        "notebook_kernel_teaching_sample.ipynb",
        "script_engineering_reproduction_experiment.ipynb",
    }


def test_save_regression_sample_pack_ipynb_files_dedupes_mixed_bundle_and_sample_sources(tmp_path):
    written = save_regression_sample_pack_ipynb_files(
        tmp_path,
        sample_packs=("foundation_bundle", "notebook-kernel-teaching-sample"),
    )

    assert {path.name for path in written} == {
        "interactive_usability_regression_pack.ipynb",
        "notebook_kernel_teaching_sample.ipynb",
        "script_engineering_reproduction_experiment.ipynb",
    }


def test_save_sample_pack_ipynb_file_rejects_multi_sample_asset_manifest(tmp_path):
    path = tmp_path / "asset-manifest.ipynb"

    with pytest.raises(ValueError, match="multi-sample frozen asset"):
        save_sample_pack_ipynb_file("asset_manifest", path)


def test_sample_pack_to_ipynb_rejects_unknown_frozen_sample():
    with pytest.raises(ValueError, match="does not resolve to a frozen notebook sample pack"):
        sample_pack_to_ipynb("missing-notebook-sample")


def test_ipynb_to_sample_pack_rejects_plain_notebook_without_hala_reference():
    with pytest.raises(ValueError, match="does not contain frozen HaLa sample-pack reference metadata"):
        ipynb_to_sample_pack(_sample_notebook())
