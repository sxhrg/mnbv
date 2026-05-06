"""Public `.ipynb` file bridge helpers for the HaLa notebook package."""

from __future__ import annotations

import json
import re
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import Any

_TOP_LEVEL_FIELDS = ("metadata", "cells", "nbformat", "nbformat_minor")
_CELL_TYPES = frozenset({"code", "markdown", "raw"})
_CELL_IDENTIFIER_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
_ASSIGNMENT_IDENTIFIER_RE = re.compile(r"^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=")
_REFERENCE_IDENTITY_FIELDS = (
    "sample_pack_id",
    "session_id",
    "notebook_path",
    "execution_profile_id",
    "debug_profile_id",
)
_FORMAL_REFERENCE_ASSET_FIELDS = (
    "workspace_result_pack_asset_id",
    "recovery_cache_pack_asset_id",
    "session_object_asset_id",
    "recovery_record_asset_id",
)


def _is_int_value(value: Any) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def _require_text_sequence(value: Any, *, field_name: str) -> None:
    if not isinstance(value, Sequence) or isinstance(value, (str, bytes, bytearray)):
        raise ValueError(f"{field_name} must be a list of strings")
    if not all(isinstance(item, str) for item in value):
        raise ValueError(f"{field_name} must be a list of strings")


def _validate_notebook_metadata(metadata: Mapping[str, Any]) -> None:
    if "name" not in metadata or not isinstance(metadata["name"], str):
        raise ValueError("metadata.name must be a string")
    kernel = metadata.get("kernel")
    if not isinstance(kernel, Mapping):
        raise ValueError("metadata.kernel must be a mapping")
    if not isinstance(kernel.get("name"), str):
        raise ValueError("metadata.kernel.name must be a string")
    if not isinstance(kernel.get("display_name"), str):
        raise ValueError("metadata.kernel.display_name must be a string")
    language_info = metadata.get("language_info")
    if not isinstance(language_info, Mapping):
        raise ValueError("metadata.language_info must be a mapping")
    if not isinstance(language_info.get("name"), str):
        raise ValueError("metadata.language_info.name must be a string")
    if not isinstance(language_info.get("version"), str):
        raise ValueError("metadata.language_info.version must be a string")


def _validate_code_cell(cell: Mapping[str, Any], *, index: int) -> None:
    outputs = cell.get("outputs")
    if not isinstance(outputs, list):
        raise ValueError(f"cells[{index}].outputs must be a list")
    execution_count = cell.get("execution_count")
    if execution_count is not None and not _is_int_value(execution_count):
        raise ValueError(f"cells[{index}].execution_count must be an integer or null")


def _validate_cell(cell: Any, *, index: int) -> None:
    if not isinstance(cell, Mapping):
        raise ValueError(f"cells[{index}] must be a mapping")
    cell_type = cell.get("cell_type")
    if cell_type not in _CELL_TYPES:
        raise ValueError(f"cells[{index}].cell_type must be one of {_CELL_TYPES}")
    metadata = cell.get("metadata")
    if not isinstance(metadata, Mapping):
        raise ValueError(f"cells[{index}].metadata must be a mapping")
    if "source" not in cell:
        raise ValueError(f"cells[{index}].source is required")
    _require_text_sequence(cell["source"], field_name=f"cells[{index}].source")
    if cell_type == "code":
        _validate_code_cell(cell, index=index)


def _validate_ipynb_document(document: Any) -> None:
    if not isinstance(document, Mapping):
        raise ValueError("notebook must decode to a JSON object")
    missing_fields = [field for field in _TOP_LEVEL_FIELDS if field not in document]
    if missing_fields:
        missing = ", ".join(missing_fields)
        raise ValueError(f"notebook is missing required field(s): {missing}")
    metadata = document["metadata"]
    if not isinstance(metadata, Mapping):
        raise ValueError("metadata must be a mapping")
    _validate_notebook_metadata(metadata)
    cells = document["cells"]
    if not isinstance(cells, list):
        raise ValueError("cells must be a list")
    for index, cell in enumerate(cells):
        _validate_cell(cell, index=index)
    if not _is_int_value(document["nbformat"]):
        raise ValueError("nbformat must be an integer")
    if not _is_int_value(document["nbformat_minor"]):
        raise ValueError("nbformat_minor must be an integer")


def _notebook_payload_from_value(notebook: Mapping[str, Any] | str) -> dict[str, Any]:
    if isinstance(notebook, str):
        try:
            notebook = json.loads(notebook)
        except json.JSONDecodeError as exc:
            raise ValueError("notebook JSON must be valid JSON") from exc
    _validate_ipynb_document(notebook)
    return json.loads(json.dumps(notebook, ensure_ascii=False))


def _hala_reference_metadata(document: Mapping[str, Any]) -> Mapping[str, Any] | None:
    metadata = document.get("metadata")
    if not isinstance(metadata, Mapping):
        return None
    hala_metadata = metadata.get("hala")
    if not isinstance(hala_metadata, Mapping):
        return None
    return hala_metadata


def _hala_cell_sample_pack_ids(document: Mapping[str, Any]) -> tuple[str, ...]:
    cells = document.get("cells")
    if not isinstance(cells, Sequence) or isinstance(cells, (str, bytes, bytearray)):
        return ()

    sample_pack_ids = []
    for cell in cells:
        if not isinstance(cell, Mapping):
            continue
        metadata = cell.get("metadata")
        if not isinstance(metadata, Mapping):
            continue
        hala_metadata = metadata.get("hala")
        if not isinstance(hala_metadata, Mapping):
            continue
        sample_pack_id = hala_metadata.get("sample_pack_id")
        if isinstance(sample_pack_id, str) and sample_pack_id and sample_pack_id not in sample_pack_ids:
            sample_pack_ids.append(sample_pack_id)
    return tuple(sample_pack_ids)


def _optional_reference_asset_field(
    metadata: Mapping[str, Any] | None,
    field_name: str,
) -> str | None:
    if metadata is None or field_name not in metadata:
        return None
    value = metadata[field_name]
    if not isinstance(value, str) or not value.strip():
        raise ValueError(f"notebook metadata.hala.{field_name} must be a non-empty string")
    return value


def _hala_cell_formal_asset_ids(
    document: Mapping[str, Any],
) -> tuple[tuple[str, str], ...]:
    cells = document.get("cells")
    if not isinstance(cells, Sequence) or isinstance(cells, (str, bytes, bytearray)):
        return ()

    asset_ids: list[tuple[str, str]] = []
    for index, cell in enumerate(cells):
        if not isinstance(cell, Mapping):
            continue
        metadata = cell.get("metadata")
        if not isinstance(metadata, Mapping):
            continue
        hala_metadata = metadata.get("hala")
        if not isinstance(hala_metadata, Mapping):
            continue

        trace_asset_id = _optional_reference_asset_field(
            hala_metadata,
            "trace_asset_id",
        )
        if trace_asset_id is not None:
            asset_ids.append(
                (f"cells[{index}].metadata.hala.trace_asset_id", trace_asset_id)
            )

        snapshot_asset_ids = hala_metadata.get("referenced_snapshot_asset_ids")
        if snapshot_asset_ids is None:
            continue
        if not isinstance(snapshot_asset_ids, Sequence) or isinstance(
            snapshot_asset_ids,
            (str, bytes, bytearray),
        ):
            raise ValueError(
                f"cells[{index}].metadata.hala.referenced_snapshot_asset_ids must be a list of non-empty strings"
            )
        for snapshot_index, snapshot_asset_id in enumerate(snapshot_asset_ids):
            if not isinstance(snapshot_asset_id, str) or not snapshot_asset_id.strip():
                raise ValueError(
                    f"cells[{index}].metadata.hala.referenced_snapshot_asset_ids must be a list of non-empty strings"
                )
            asset_ids.append(
                (
                    "cells"
                    f"[{index}].metadata.hala.referenced_snapshot_asset_ids[{snapshot_index}]",
                    snapshot_asset_id,
                )
            )
    return tuple(asset_ids)


def _notebook_declares_reference_identity(document: Mapping[str, Any]) -> bool:
    hala_metadata = _hala_reference_metadata(document)
    if hala_metadata is not None:
        if "bridge_kind" in hala_metadata:
            return True
        for field_name in _REFERENCE_IDENTITY_FIELDS:
            if field_name in hala_metadata:
                return True
        for field_name in _FORMAL_REFERENCE_ASSET_FIELDS:
            if field_name in hala_metadata:
                return True
    return bool(_hala_cell_sample_pack_ids(document) or _hala_cell_formal_asset_ids(document))


def _optional_reference_identity_field(
    metadata: Mapping[str, Any] | None,
    field_name: str,
) -> str | None:
    if metadata is None or field_name not in metadata:
        return None
    value = metadata[field_name]
    if not isinstance(value, str) or not value.strip():
        raise ValueError(f"notebook metadata.hala.{field_name} must be a non-empty string")
    return value


def _source_lines(source: str) -> list[str]:
    lines = source.splitlines(keepends=True)
    return lines or [""]


def _normalized_identifier(text: str, *, separator: str) -> str:
    normalized = []
    last_was_separator = True
    for char in text.strip().lower():
        if char.isalnum():
            normalized.append(char)
            last_was_separator = False
            continue
        if not last_was_separator:
            normalized.append(separator)
            last_was_separator = True
    value = "".join(normalized).strip(separator)
    return value or "notebook"


def _ensure_text_tuple(
    value: Any,
    *,
    field_name: str,
) -> tuple[str, ...]:
    if value is None:
        return ()
    if not isinstance(value, Sequence) or isinstance(value, (str, bytes, bytearray)):
        raise ValueError(f"{field_name} must be a list of strings")
    if not all(isinstance(item, str) and item.strip() for item in value):
        raise ValueError(f"{field_name} must be a list of non-empty strings")
    return tuple(str(item) for item in value)


def _coerce_text_snapshot_value(text: str) -> Any:
    stripped = text.strip()
    if not stripped:
        return ""
    try:
        return json.loads(stripped)
    except json.JSONDecodeError:
        return stripped


def _snapshot_value_from_mime_bundle(data: Mapping[str, Any]) -> Any | None:
    if not data:
        return None
    if "application/json" in data:
        return json.loads(json.dumps(data["application/json"], ensure_ascii=False))
    if "text/plain" in data and isinstance(data["text/plain"], Sequence):
        return _coerce_text_snapshot_value("".join(str(item) for item in data["text/plain"]))
    if "text/html" in data and isinstance(data["text/html"], Sequence):
        return {"text/html": "".join(str(item) for item in data["text/html"])}
    if "image/png" in data and isinstance(data["image/png"], str):
        return {"image/png_bytes": len(data["image/png"])}
    return json.loads(json.dumps(dict(data), ensure_ascii=False))


def _output_assets_from_cell_outputs(outputs: Sequence[Mapping[str, Any]]) -> tuple[str, ...]:
    assets = []
    for output in outputs:
        output_type = str(output.get("output_type", ""))
        if output_type in {"execute_result", "display_data"}:
            data = output.get("data")
            if isinstance(data, Mapping):
                asset_prefix = "output" if output_type == "execute_result" else "display"
                for mime_type in data:
                    asset = f"{asset_prefix}:{mime_type}"
                    if asset not in assets:
                        assets.append(asset)
        elif output_type == "stream":
            stream_name = output.get("name")
            asset = f"stream:{stream_name}" if isinstance(stream_name, str) and stream_name else "stream"
            if asset not in assets:
                assets.append(asset)
        elif output_type == "error":
            if "error" not in assets:
                assets.append("error")
    return tuple(assets)


def _snapshot_value_from_output(output: Mapping[str, Any]) -> Any | None:
    output_type = str(output.get("output_type", ""))
    if output_type in {"execute_result", "display_data"}:
        data = output.get("data")
        if not isinstance(data, Mapping):
            return None
        return _snapshot_value_from_mime_bundle(data)

    if output_type == "stream":
        text = output.get("text")
        if isinstance(text, Sequence) and not isinstance(text, (str, bytes, bytearray)):
            return "".join(str(item) for item in text)
        return None

    if output_type == "error":
        return {
            "ename": output.get("ename"),
            "evalue": output.get("evalue"),
            "traceback": list(output.get("traceback") or ()),
        }

    return None


def _infer_variable_name_from_source(source_text: str, *, fallback: str) -> str:
    lines = [
        line.strip()
        for line in source_text.splitlines()
        if line.strip() and not line.strip().startswith("#")
    ]
    for line in reversed(lines):
        if _CELL_IDENTIFIER_RE.fullmatch(line):
            return line
    for line in reversed(lines):
        match = _ASSIGNMENT_IDENTIFIER_RE.match(line)
        if match is not None:
            return match.group(1)
    return fallback


def _cell_id_for_index(
    cell: Mapping[str, Any],
    *,
    index: int,
    seen_ids: set[str],
) -> str:
    metadata = cell.get("metadata")
    hala_metadata = metadata.get("hala") if isinstance(metadata, Mapping) else None
    explicit_cell_id = hala_metadata.get("cell_id") if isinstance(hala_metadata, Mapping) else None
    candidate = explicit_cell_id if isinstance(explicit_cell_id, str) and explicit_cell_id.strip() else ""
    if not candidate or candidate in seen_ids:
        candidate = f"cell-{index:03d}"
        while candidate in seen_ids:
            index += 1
            candidate = f"cell-{index:03d}"
    seen_ids.add(candidate)
    return candidate


def _freeze_runtime_status(outputs: Sequence[Mapping[str, Any]]) -> str:
    return "HALA_ERROR" if any(output.get("output_type") == "error" for output in outputs) else "HALA_OK"


def _trace_cell_type(trace: Any | None) -> str:
    if trace is None:
        return "code"
    engine_profile = str(getattr(trace, "engine_profile", ""))
    if engine_profile.startswith("ipynb_markdown_cell"):
        return "markdown"
    if engine_profile.startswith("ipynb_raw_cell"):
        return "raw"
    return "code"


def _shape_text(shape: Sequence[int]) -> str:
    if not shape:
        return "scalar"
    return "x".join(str(dimension) for dimension in shape)


def _preview_text(preview: Any) -> str:
    if isinstance(preview, str):
        return preview
    if isinstance(preview, Mapping):
        return json.dumps(dict(preview), ensure_ascii=False)
    if isinstance(preview, Sequence) and not isinstance(preview, (str, bytes, bytearray)):
        return json.dumps(list(preview), ensure_ascii=False)
    return str(preview)


def _language_version_for_session(language_name: str) -> str:
    if language_name.lower() == "python":
        return "3.11"
    return "foundation-frozen"


def _resolve_asset_manifest_collection_source(
    asset_manifest: Mapping[str, Any],
    *,
    root: Path | None = None,
) -> Any:
    from hala.notebook._foundation import (
        hala_notebook_load_typed_formal_asset,
        hala_notebook_resource_root,
    )

    candidate_paths = []
    for asset_id in ("foundation_bundle", "workspace_entry"):
        relative_path = asset_manifest.get(asset_id)
        if not isinstance(relative_path, str) or not relative_path:
            continue
        candidate_paths.append(relative_path)

    if not candidate_paths:
        raise ValueError(
            "notebook asset manifest does not declare foundation_bundle or workspace_entry assets"
        )

    candidate_roots = []
    if root is not None:
        candidate_roots.append(root)
    resource_root = hala_notebook_resource_root()
    if resource_root not in candidate_roots:
        candidate_roots.append(resource_root)

    for candidate in candidate_paths:
        candidate_path = Path(candidate)
        if candidate_path.is_absolute() and candidate_path.is_file():
            return hala_notebook_load_typed_formal_asset(candidate_path)
        for candidate_root in candidate_roots:
            resolved_path = candidate_root / candidate
            if resolved_path.is_file():
                return hala_notebook_load_typed_formal_asset(resolved_path)

    for asset_id in ("foundation_bundle", "workspace_entry"):
        try:
            return hala_notebook_load_typed_formal_asset(asset_id)
        except FileNotFoundError:
            continue

    raise ValueError(
        "notebook asset manifest does not resolve to a frozen notebook bundle or workspace entry"
    )


def _coerce_single_sample_source_asset(
    sample_pack_or_asset: Any,
    *,
    asset_id_or_path: str | Path | None = None,
) -> Any:
    if not isinstance(sample_pack_or_asset, Mapping):
        return sample_pack_or_asset

    from hala.notebook._foundation import hala_notebook_formal_asset_from_mapping

    try:
        resolved = hala_notebook_formal_asset_from_mapping(
            sample_pack_or_asset,
            asset_id_or_path=asset_id_or_path,
        )
    except (KeyError, TypeError, ValueError) as exc:
        raise TypeError(
            "sample_pack_or_asset must be a frozen sample pack, formal asset mapping, "
            "workspace bundle, asset id, or asset path"
        ) from exc

    if isinstance(resolved, Mapping):
        raise ValueError(
            "sample_pack_or_asset resolves to a multi-sample frozen asset; "
            "use save_regression_sample_pack_ipynb_files for asset manifest, bundle, or workspace-entry exports"
        )
    return resolved


def _coerce_sample_pack_collection_source(
    sample_packs_or_asset: Any,
    *,
    asset_id_or_path: str | Path | None = None,
    manifest_root: Path | None = None,
) -> Any:
    if not isinstance(sample_packs_or_asset, Mapping):
        return sample_packs_or_asset

    from hala.notebook._foundation import hala_notebook_formal_asset_from_mapping

    try:
        resolved = hala_notebook_formal_asset_from_mapping(
            sample_packs_or_asset,
            asset_id_or_path=asset_id_or_path,
        )
    except (KeyError, TypeError, ValueError) as exc:
        raise TypeError(
            "sample_packs must be frozen sample packs, formal asset mappings, asset ids, or asset paths"
        ) from exc

    if isinstance(resolved, Mapping):
        return _resolve_asset_manifest_collection_source(resolved, root=manifest_root)
    return resolved


def _resolve_sample_pack_from_identity(
    *,
    sample_pack_id: str | None = None,
    session_id: str | None = None,
    notebook_path: str | None = None,
    execution_profile_id: str | None = None,
    debug_profile_id: str | None = None,
) -> Any:
    from hala.notebook._foundation import hala_notebook_regression_sample_packs

    matches = []
    for sample_pack in hala_notebook_regression_sample_packs():
        session_object = sample_pack.workspace_result_pack.session_object
        if sample_pack_id is not None and sample_pack.sample_pack_id != sample_pack_id:
            continue
        if session_id is not None and session_object.session_id != session_id:
            continue
        if notebook_path is not None and session_object.notebook_path != notebook_path:
            continue
        if execution_profile_id is not None and session_object.execution_profile_id != execution_profile_id:
            continue
        if debug_profile_id is not None and sample_pack.recovery_cache_pack.debug_profile_id != debug_profile_id:
            continue
        matches.append(sample_pack)

    if len(matches) == 1:
        return matches[0]
    if matches:
        match_ids = ", ".join(sample.sample_pack_id for sample in matches)
        raise ValueError(
            f"frozen notebook asset resolves ambiguously to multiple sample packs: {match_ids}"
        )

    identity = []
    if sample_pack_id is not None:
        identity.append(f"sample_pack_id={sample_pack_id}")
    if session_id is not None:
        identity.append(f"session_id={session_id}")
    if notebook_path is not None:
        identity.append(f"notebook_path={notebook_path}")
    if execution_profile_id is not None:
        identity.append(f"execution_profile_id={execution_profile_id}")
    if debug_profile_id is not None:
        identity.append(f"debug_profile_id={debug_profile_id}")
    suffix = f" ({', '.join(identity)})" if identity else ""
    raise ValueError(f"frozen notebook asset does not resolve to a frozen notebook sample pack{suffix}")


def _resolve_sample_pack_from_formal_asset_references(
    asset_references: Sequence[tuple[str, str]],
) -> Any:
    from hala.notebook._foundation import hala_notebook_load_typed_formal_asset

    resolved_sample_pack = None
    seen_asset_ids: set[str] = set()
    for field_name, asset_id in asset_references:
        if asset_id in seen_asset_ids:
            continue
        seen_asset_ids.add(asset_id)

        try:
            loaded_asset = hala_notebook_load_typed_formal_asset(asset_id)
        except (FileNotFoundError, KeyError) as exc:
            raise ValueError(
                f"{field_name} does not resolve to a frozen notebook formal asset: {asset_id}"
            ) from exc

        try:
            sample_pack = _resolve_loaded_asset_to_sample_pack(loaded_asset)
        except ValueError as exc:
            raise ValueError(
                f"{field_name} does not resolve to a frozen notebook sample pack: {asset_id}"
            ) from exc

        if resolved_sample_pack is None:
            resolved_sample_pack = sample_pack
            continue
        if sample_pack.sample_pack_id != resolved_sample_pack.sample_pack_id:
            raise ValueError(
                "notebook formal asset references resolve to multiple frozen sample packs"
            )

    if resolved_sample_pack is None:
        raise ValueError("no frozen notebook formal asset references were provided")
    return resolved_sample_pack


def _resolve_loaded_asset_to_sample_pack(loaded_asset: Any) -> Any:
    from hala.notebook._foundation import (
        NotebookFoundationBundle,
        NotebookCellExecutionTrace,
        NotebookExecutionRecoveryCachePack,
        NotebookRecoveryRecord,
        NotebookSessionObject,
        NotebookShellWorkspaceBridge,
        NotebookUsabilityInteractionRegressionSamplePack,
        NotebookVariableSnapshot,
        NotebookWorkspaceBundle,
        NotebookWorkspaceEntry,
        NotebookWorkspaceSessionResultObjectPack,
    )

    if isinstance(loaded_asset, NotebookUsabilityInteractionRegressionSamplePack):
        return loaded_asset
    if isinstance(loaded_asset, NotebookWorkspaceBundle):
        return loaded_asset.workspace_bundle
    if isinstance(loaded_asset, NotebookWorkspaceSessionResultObjectPack):
        session_object = loaded_asset.session_object
        return _resolve_sample_pack_from_identity(
            session_id=session_object.session_id,
            notebook_path=session_object.notebook_path,
            execution_profile_id=session_object.execution_profile_id,
            debug_profile_id=session_object.debug_profile_id,
        )
    if isinstance(loaded_asset, NotebookExecutionRecoveryCachePack):
        return _resolve_sample_pack_from_identity(
            session_id=loaded_asset.session_id,
            debug_profile_id=loaded_asset.debug_profile_id,
        )
    if isinstance(loaded_asset, NotebookSessionObject):
        return _resolve_sample_pack_from_identity(
            session_id=loaded_asset.session_id,
            notebook_path=loaded_asset.notebook_path,
            execution_profile_id=loaded_asset.execution_profile_id,
            debug_profile_id=loaded_asset.debug_profile_id,
        )
    if isinstance(loaded_asset, NotebookShellWorkspaceBridge):
        return _resolve_sample_pack_from_identity(
            sample_pack_id=loaded_asset.sample_pack_id,
            session_id=loaded_asset.session_id,
        )
    if isinstance(loaded_asset, (NotebookFoundationBundle, NotebookWorkspaceEntry)):
        raise ValueError(
            "sample_pack_or_asset resolves to a multi-sample frozen asset; "
            "use save_regression_sample_pack_ipynb_files for bundle or workspace-entry exports"
        )
    if isinstance(loaded_asset, (NotebookCellExecutionTrace, NotebookVariableSnapshot, NotebookRecoveryRecord)):
        return _resolve_sample_pack_from_identity(session_id=loaded_asset.session_id)

    raise ValueError(
        "sample_pack_or_asset must resolve to a frozen notebook sample pack, workspace bundle, "
        "workspace result pack, recovery cache pack, shell workspace bridge, or notebook formal object"
    )


def _resolve_sample_pack(sample_pack_or_asset: Any) -> Any:
    from hala.notebook._foundation import (
        hala_notebook_load_typed_formal_asset,
        hala_notebook_regression_sample_packs,
    )

    sample_pack_or_asset = _coerce_single_sample_source_asset(sample_pack_or_asset)

    try:
        return _resolve_loaded_asset_to_sample_pack(sample_pack_or_asset)
    except ValueError:
        pass

    requested: str | None = None
    if isinstance(sample_pack_or_asset, Path):
        requested = str(sample_pack_or_asset)
    elif isinstance(sample_pack_or_asset, str):
        requested = sample_pack_or_asset.strip()

    if not requested:
        raise TypeError(
            "sample_pack_or_asset must be a frozen sample pack, workspace bundle, asset id, or asset path"
        )

    for sample_pack in hala_notebook_regression_sample_packs():
        if requested in {
            sample_pack.sample_pack_id,
            sample_pack.sample_pack_id.replace("-", "_"),
            Path(sample_pack.workspace_result_pack.session_object.notebook_path).stem,
        }:
            return sample_pack

    try:
        resolved = hala_notebook_load_typed_formal_asset(requested)
    except FileNotFoundError as exc:
        raise ValueError(f"{requested} does not resolve to a frozen notebook sample pack") from exc

    resolved = _coerce_single_sample_source_asset(resolved, asset_id_or_path=requested)

    try:
        return _resolve_loaded_asset_to_sample_pack(resolved)
    except ValueError as exc:
        raise ValueError(f"{requested} does not resolve to a frozen notebook sample pack") from exc


def _load_archive_collection_source(requested: str) -> Any | None:
    root = Path(requested)
    if not root.exists() or not root.is_dir():
        return None
    manifest_path = root / "asset_manifest.json"
    if not manifest_path.is_file():
        return None

    from hala.notebook._foundation import hala_notebook_load_typed_formal_asset

    asset_manifest = hala_notebook_load_typed_formal_asset(manifest_path)
    return _resolve_asset_manifest_collection_source(asset_manifest, root=root)


def _dedupe_sample_packs(sample_packs: Sequence[Any]) -> tuple[Any, ...]:
    deduped = []
    seen_sample_pack_ids: set[str] = set()
    for sample_pack in sample_packs:
        sample_pack_id = sample_pack.sample_pack_id
        if sample_pack_id in seen_sample_pack_ids:
            continue
        deduped.append(sample_pack)
        seen_sample_pack_ids.add(sample_pack_id)
    return tuple(deduped)


def _resolve_sample_pack_collection(sample_packs_or_asset: Any = None) -> tuple[Any, ...]:
    from hala.notebook._foundation import (
        NotebookFoundationBundle,
        NotebookWorkspaceEntry,
        hala_notebook_load_typed_formal_asset,
        hala_notebook_regression_sample_packs,
    )

    if sample_packs_or_asset is None:
        return tuple(hala_notebook_regression_sample_packs())

    if isinstance(sample_packs_or_asset, Mapping):
        return _resolve_sample_pack_collection(
            _coerce_sample_pack_collection_source(sample_packs_or_asset)
        )

    if isinstance(sample_packs_or_asset, (NotebookFoundationBundle, NotebookWorkspaceEntry)):
        return _dedupe_sample_packs(sample_packs_or_asset.regression_samples)

    if isinstance(sample_packs_or_asset, Sequence) and not isinstance(
        sample_packs_or_asset, (str, bytes, bytearray, Path)
    ):
        resolved_packs = []
        for sample_pack_or_asset in sample_packs_or_asset:
            resolved_packs.extend(_resolve_sample_pack_collection(sample_pack_or_asset))
        return _dedupe_sample_packs(tuple(resolved_packs))

    archive_source = None
    if isinstance(sample_packs_or_asset, (str, Path)):
        requested = str(sample_packs_or_asset).strip()
        requested_path = Path(requested)
        archive_source = _load_archive_collection_source(requested)
        if archive_source is None and requested:
            try:
                archive_source = hala_notebook_load_typed_formal_asset(requested)
            except FileNotFoundError:
                archive_source = None
        if archive_source is not None:
            manifest_root = (
                requested_path.parent
                if requested_path.name == "asset_manifest.json"
                else None
            )
            return _resolve_sample_pack_collection(
                _coerce_sample_pack_collection_source(
                    archive_source,
                    asset_id_or_path=requested,
                    manifest_root=manifest_root,
                )
            )

    return (_resolve_sample_pack(sample_packs_or_asset),)


def _resolve_reference_notebook_sample_pack(notebook: Mapping[str, Any]) -> Any:
    hala_metadata = _hala_reference_metadata(notebook)
    cell_sample_pack_ids = _hala_cell_sample_pack_ids(notebook)
    cell_formal_asset_ids = _hala_cell_formal_asset_ids(notebook)
    if len(cell_sample_pack_ids) > 1:
        raise ValueError(
            "notebook cell metadata references multiple frozen sample packs"
        )

    if hala_metadata is not None:
        bridge_kind = hala_metadata.get("bridge_kind")
        if bridge_kind is not None and bridge_kind != "formal_sample_pack_reference":
            raise ValueError(
                "notebook metadata.hala.bridge_kind does not describe a frozen sample pack reference"
            )

    formal_asset_references = list(cell_formal_asset_ids)
    for field_name in _FORMAL_REFERENCE_ASSET_FIELDS:
        asset_id = _optional_reference_asset_field(hala_metadata, field_name)
        if asset_id is not None:
            formal_asset_references.insert(0, (f"metadata.hala.{field_name}", asset_id))

    formal_sample_pack = (
        _resolve_sample_pack_from_formal_asset_references(formal_asset_references)
        if formal_asset_references
        else None
    )

    sample_pack_id = _optional_reference_identity_field(hala_metadata, "sample_pack_id")
    session_id = _optional_reference_identity_field(hala_metadata, "session_id")
    notebook_path = _optional_reference_identity_field(hala_metadata, "notebook_path")
    execution_profile_id = _optional_reference_identity_field(
        hala_metadata,
        "execution_profile_id",
    )
    debug_profile_id = _optional_reference_identity_field(hala_metadata, "debug_profile_id")

    if sample_pack_id is None and cell_sample_pack_ids:
        sample_pack_id = cell_sample_pack_ids[0]
    elif cell_sample_pack_ids and sample_pack_id != cell_sample_pack_ids[0]:
        raise ValueError(
            "notebook cell metadata sample pack id does not match notebook metadata.hala.sample_pack_id"
        )

    if not any(
        value is not None
        for value in (
            sample_pack_id,
            session_id,
            notebook_path,
            execution_profile_id,
            debug_profile_id,
        )
    ):
        if formal_sample_pack is not None:
            return formal_sample_pack
        raise ValueError(
            "notebook does not contain frozen HaLa sample-pack reference metadata"
        )

    resolved_by_identity = _resolve_sample_pack_from_identity(
        sample_pack_id=sample_pack_id,
        session_id=session_id,
        notebook_path=notebook_path,
        execution_profile_id=execution_profile_id,
        debug_profile_id=debug_profile_id,
    )
    if (
        formal_sample_pack is not None
        and formal_sample_pack.sample_pack_id != resolved_by_identity.sample_pack_id
    ):
        raise ValueError(
            "notebook formal asset references do not match frozen sample-pack identity metadata"
        )
    return formal_sample_pack or resolved_by_identity


def _sample_pack_metadata(sample_pack: Any) -> dict[str, Any]:
    session_object = sample_pack.workspace_result_pack.session_object
    recovery_record = sample_pack.recovery_cache_pack.recovery_record
    notebook_name = Path(session_object.notebook_path).stem or sample_pack.sample_pack_id
    return {
        "name": notebook_name,
        "kernel": {
            "name": session_object.kernel_name,
            "display_name": "HaLa"
            if session_object.kernel_name == "hala"
            else session_object.kernel_name,
        },
        "language_info": {
            "name": session_object.kernel_language,
            "version": _language_version_for_session(session_object.kernel_language),
        },
        "hala": {
            "bridge_kind": "formal_sample_pack_reference",
            "sample_pack_id": sample_pack.sample_pack_id,
            "scenario": sample_pack.scenario,
            "workflow_id": sample_pack.workflow_id,
            "reference_profile": sample_pack.reference_profile,
            "required_gate_ids": list(sample_pack.required_gate_ids),
            "asset_path": sample_pack.asset_path,
            "workspace_result_pack_asset_id": (
                f"workspace_session_result_object_pack:{sample_pack.sample_pack_id}"
            ),
            "recovery_cache_pack_asset_id": (
                f"execution_recovery_cache_pack:{sample_pack.sample_pack_id}"
            ),
            "session_object_asset_id": (
                f"notebook_session_object:{sample_pack.sample_pack_id}"
            ),
            "recovery_record_asset_id": (
                f"recovery_record:{sample_pack.sample_pack_id}"
            ),
            "session_id": session_object.session_id,
            "notebook_path": session_object.notebook_path,
            "attached_documents": list(session_object.attached_documents),
            "workspace_targets": list(session_object.workspace_targets),
            "execution_profile_id": session_object.execution_profile_id,
            "debug_profile_id": session_object.debug_profile_id,
            "active_cell_id": session_object.active_cell_id,
            "workflow_outputs": list(sample_pack.workspace_result_pack.workflow_outputs),
            "schema_version": session_object.schema_version,
            "version_tag": session_object.version_tag,
            "recovery": {
                "trigger": recovery_record.trigger,
                "restored_cell_ids": list(recovery_record.restored_cell_ids),
                "snapshot_ids": list(recovery_record.snapshot_ids),
                "clean_shutdown": recovery_record.clean_shutdown,
            },
        },
    }


def _trace_output(trace: Any, snapshots_by_id: Mapping[str, Any]) -> list[dict[str, Any]]:
    lines = [f"runtime_status: {trace.runtime_status}\n"]
    if trace.output_assets:
        lines.append(f"output_assets: {', '.join(trace.output_assets)}\n")
    for snapshot_id in trace.referenced_snapshot_ids:
        snapshot = snapshots_by_id.get(snapshot_id)
        if snapshot is None:
            lines.append(f"snapshot:{snapshot_id} unavailable\n")
            continue
        lines.append(
            f"{snapshot.variable_name} [{snapshot.dtype}; {_shape_text(snapshot.shape)}] = "
            f"{_preview_text(snapshot.preview)}\n"
        )
    if len(lines) == 1 and lines[0] == f"runtime_status: {trace.runtime_status}\n":
        lines.append("formal frozen trace completed without exported snapshot previews\n")
    return [
        {
            "output_type": "execute_result",
            "execution_count": int(trace.execution_index),
            "data": {"text/plain": lines},
            "metadata": {
                "hala": {
                    "trace_asset_path": trace.asset_path,
                    "output_assets": list(trace.output_assets),
                    "referenced_snapshot_ids": list(trace.referenced_snapshot_ids),
                }
            },
        }
    ]


def _reference_cell(
    sample_pack: Any,
    *,
    cell_id: str,
    trace: Any | None,
    snapshots_by_id: Mapping[str, Any],
) -> dict[str, Any]:
    session_object = sample_pack.workspace_result_pack.session_object
    recovery_record = sample_pack.recovery_cache_pack.recovery_record
    is_active = session_object.active_cell_id == cell_id
    is_restored = cell_id in set(recovery_record.restored_cell_ids)
    cell_metadata = {
        "hala": {
            "sample_pack_id": sample_pack.sample_pack_id,
            "cell_id": cell_id,
            "active_cell": is_active,
            "restored_cell": is_restored,
        }
    }

    if trace is None:
        source = [
            "# Frozen reference placeholder cell\n",
            f"# sample_pack_id: {sample_pack.sample_pack_id}\n",
            f"# cell_id: {cell_id}\n",
        ]
        if is_active:
            source.append("# active interactive position retained by the frozen session object\n")
        if is_restored:
            source.append(f"# recovery_trigger: {recovery_record.trigger}\n")
        return {
            "cell_type": "code",
            "source": source,
            "outputs": [],
            "execution_count": None,
            "metadata": cell_metadata,
        }

    cell_type = _trace_cell_type(trace)
    trace_asset_id = (
        f"cell_execution_trace:{sample_pack.sample_pack_id}:{trace.cell_id}"
        f"#{trace.execution_index}"
    )
    cell_metadata["hala"].update(
        {
            "trace_asset_id": trace_asset_id,
            "trace_asset_path": trace.asset_path,
            "runtime_status": trace.runtime_status,
            "output_assets": list(trace.output_assets),
            "referenced_snapshot_asset_ids": [
                f"variable_snapshot:{sample_pack.sample_pack_id}:{snapshot_id}"
                for snapshot_id in trace.referenced_snapshot_ids
            ],
            "referenced_snapshot_ids": list(trace.referenced_snapshot_ids),
        }
    )
    if cell_type != "code":
        return {
            "cell_type": cell_type,
            "source": _source_lines(trace.input_summary or f"# {cell_id}"),
            "metadata": cell_metadata,
        }
    return {
        "cell_type": "code",
        "source": _source_lines(trace.input_summary or f"# {cell_id}"),
        "outputs": _trace_output(trace, snapshots_by_id),
        "execution_count": (
            None
            if str(trace.engine_profile).endswith(".unexecuted")
            else int(trace.execution_index)
        ),
        "metadata": cell_metadata,
    }


def _sample_pack_cells(sample_pack: Any) -> list[dict[str, Any]]:
    session_object = sample_pack.workspace_result_pack.session_object
    trace_by_cell_id = {
        trace.cell_id: trace for trace in sample_pack.workspace_result_pack.execution_traces
    }
    snapshots_by_id = {
        snapshot.snapshot_id: snapshot
        for snapshot in sample_pack.workspace_result_pack.variable_snapshots
    }
    snapshots_by_id.update(
        {
            snapshot.snapshot_id: snapshot
            for snapshot in sample_pack.recovery_cache_pack.variable_snapshots
        }
    )

    cells = [
        _reference_cell(
            sample_pack,
            cell_id=cell_id,
            trace=trace_by_cell_id.get(cell_id),
            snapshots_by_id=snapshots_by_id,
        )
        for cell_id in session_object.cell_order
    ]

    covered_ids = {cell_id for cell_id in session_object.cell_order}
    for cell_id, trace in trace_by_cell_id.items():
        if cell_id in covered_ids:
            continue
        cells.append(
            _reference_cell(
                sample_pack,
                cell_id=cell_id,
                trace=trace,
                snapshots_by_id=snapshots_by_id,
            )
        )
    return cells


def _reference_ipynb_filename(sample_pack: Any) -> str:
    notebook_path = Path(sample_pack.workspace_result_pack.session_object.notebook_path)
    return notebook_path.with_suffix(".ipynb").name


def sample_pack_to_ipynb(
    sample_pack_or_asset: Any,
    *,
    as_json: bool = False,
    indent: int = 2,
) -> dict[str, Any] | str:
    """Project a frozen sample pack or workspace bundle into a reference `.ipynb` notebook."""

    sample_pack = _resolve_sample_pack(sample_pack_or_asset)
    payload = _notebook_payload_from_value(
        {
            "metadata": _sample_pack_metadata(sample_pack),
            "cells": _sample_pack_cells(sample_pack),
            "nbformat": 4,
            "nbformat_minor": 5,
        }
    )
    if as_json:
        return json.dumps(payload, indent=indent, ensure_ascii=False)
    return payload


def freeze_ipynb_to_sample_pack(
    notebook: Mapping[str, Any] | str | Path,
    *,
    sample_pack_id: str | None = None,
    scenario: str | None = None,
    workflow_id: str = "execution_configuration_and_debug_strategy",
    notebook_path: str | None = None,
    attached_documents: Sequence[str] | None = None,
    execution_profile_id: str | None = None,
    debug_profile_id: str | None = None,
    reference_profile: str = "vscode_notebook_capability_threshold",
    required_gate_ids: Sequence[str] | None = None,
    clean_shutdown: bool = True,
    recovery_trigger: str = "manual_freeze",
) -> Any:
    """Freeze a plain `.ipynb` notebook into formal HaLa notebook objects and a sample pack."""

    from hala.notebook._foundation import (
        hala_notebook_acceptance_gates,
        hala_notebook_build_execution_recovery_cache_pack,
        hala_notebook_build_usability_interaction_regression_sample_pack,
        hala_notebook_build_workspace_session_result_object_pack,
        hala_notebook_cell_execution_trace,
        hala_notebook_recovery_record,
        hala_notebook_session_object,
        hala_notebook_variable_snapshot_from_value,
        hala_notebook_workflow_contracts,
    )

    if isinstance(notebook, Path) or (
        isinstance(notebook, str)
        and Path(notebook).suffix.lower() == ".ipynb"
        and Path(notebook).is_file()
    ):
        payload = load_ipynb_file(Path(notebook))
    else:
        payload = _notebook_payload_from_value(notebook)

    hala_metadata = _hala_reference_metadata(payload)
    notebook_name = str(payload["metadata"]["name"]).strip() or "notebook"
    notebook_stem = _normalized_identifier(notebook_name, separator="_")
    resolved_sample_pack_id = _normalized_identifier(
        sample_pack_id
        or _optional_reference_identity_field(hala_metadata, "sample_pack_id")
        or notebook_name,
        separator="-",
    )
    resolved_session_id = (
        _optional_reference_identity_field(hala_metadata, "session_id")
        or f"{resolved_sample_pack_id}-session"
    )
    resolved_notebook_path = (
        notebook_path
        or _optional_reference_identity_field(hala_metadata, "notebook_path")
        or f"workspace/notebooks/{notebook_stem}.ipynb"
    )
    resolved_execution_profile_id = (
        execution_profile_id
        or _optional_reference_identity_field(hala_metadata, "execution_profile_id")
        or "imported_execution_profile"
    )
    resolved_debug_profile_id = (
        debug_profile_id
        or _optional_reference_identity_field(hala_metadata, "debug_profile_id")
        or "imported_debug_profile"
    )
    resolved_attached_documents = (
        _ensure_text_tuple(attached_documents, field_name="attached_documents")
        if attached_documents is not None
        else _ensure_text_tuple(
            hala_metadata.get("attached_documents") if hala_metadata is not None else (),
            field_name="metadata.hala.attached_documents",
        )
    )
    resolved_scenario = scenario or f"Imported notebook freeze for {notebook_name}"
    gate_ids = (
        _ensure_text_tuple(required_gate_ids, field_name="required_gate_ids")
        if required_gate_ids is not None
        else tuple(gate.gate_id for gate in hala_notebook_acceptance_gates())
    )

    workflow_contracts = {
        contract.workflow_id: contract for contract in hala_notebook_workflow_contracts()
    }
    if workflow_id not in workflow_contracts:
        raise ValueError(f"workflow_id must be one of {sorted(workflow_contracts)}")
    workflow_contract = workflow_contracts[workflow_id]

    cells = payload["cells"]
    seen_ids: set[str] = set()
    cell_order = tuple(
        _cell_id_for_index(cell, index=index, seen_ids=seen_ids)
        for index, cell in enumerate(cells, start=1)
    )
    code_like_cell_ids = [
        cell_id
        for cell, cell_id in zip(cells, cell_order)
        if cell.get("cell_type") == "code"
    ]
    resolved_active_cell_id = (
        _optional_reference_identity_field(hala_metadata, "active_cell_id")
        or (code_like_cell_ids[-1] if code_like_cell_ids else (cell_order[-1] if cell_order else None))
    )

    traces = []
    snapshots = []
    execution_index_cursor = 0
    for position, (cell, cell_id) in enumerate(zip(cells, cell_order), start=1):
        cell_type = str(cell["cell_type"])
        source_text = "".join(str(item) for item in cell.get("source", ())).rstrip("\n")
        outputs = (
            tuple(output for output in cell.get("outputs", ()) if isinstance(output, Mapping))
            if cell_type == "code"
            else ()
        )
        declared_execution_count = cell.get("execution_count")
        if _is_int_value(declared_execution_count):
            execution_index_cursor = max(execution_index_cursor + 1, int(declared_execution_count))
            execution_index = int(declared_execution_count)
        else:
            execution_index_cursor += 1
            execution_index = execution_index_cursor

        snapshot_ids = []
        for output_index, output in enumerate(outputs, start=1):
            snapshot_value = _snapshot_value_from_output(output)
            if snapshot_value is None:
                continue
            snapshot_id = f"snap-{resolved_sample_pack_id}-{cell_id}-{output_index:03d}"
            snapshots.append(
                hala_notebook_variable_snapshot_from_value(
                    session_id=resolved_session_id,
                    snapshot_id=snapshot_id,
                    variable_name=_infer_variable_name_from_source(
                        source_text,
                        fallback=f"{cell_id}_result_{output_index}",
                    ),
                    value=snapshot_value,
                    runtime_status=_freeze_runtime_status(outputs),
                )
            )
            snapshot_ids.append(snapshot_id)

        engine_profile = {
            "code": (
                "ipynb_code_cell"
                if _is_int_value(declared_execution_count)
                else "ipynb_code_cell.unexecuted"
            ),
            "markdown": "ipynb_markdown_cell",
            "raw": "ipynb_raw_cell",
        }[cell_type]
        traces.append(
            hala_notebook_cell_execution_trace(
                session_id=resolved_session_id,
                cell_id=cell_id,
                execution_index=execution_index,
                started_at_ns=position * 1_000_000_000,
                finished_at_ns=position * 1_000_000_000 + 1_000_000,
                runtime_status=_freeze_runtime_status(outputs),
                input_summary=source_text or f"# {cell_id}",
                output_assets=_output_assets_from_cell_outputs(outputs),
                referenced_snapshot_ids=tuple(snapshot_ids),
                engine_profile=engine_profile,
            )
        )

    if not snapshots:
        snapshots.append(
            hala_notebook_variable_snapshot_from_value(
                session_id=resolved_session_id,
                snapshot_id=f"snap-{resolved_sample_pack_id}-notebook-state",
                variable_name="notebook_state",
                value={
                    "notebook_name": notebook_name,
                    "cell_count": len(cells),
                    "code_cell_count": len(code_like_cell_ids),
                    "active_cell_id": resolved_active_cell_id,
                    "workflow_id": workflow_id,
                },
            )
        )

    session_object = hala_notebook_session_object(
        session_id=resolved_session_id,
        notebook_path=resolved_notebook_path,
        kernel_name=str(payload["metadata"]["kernel"]["name"]),
        kernel_language=str(payload["metadata"]["language_info"]["name"]),
        execution_profile_id=resolved_execution_profile_id,
        debug_profile_id=resolved_debug_profile_id,
        attached_documents=resolved_attached_documents,
        cell_order=cell_order,
        active_cell_id=resolved_active_cell_id,
    )
    workspace_result_pack = hala_notebook_build_workspace_session_result_object_pack(
        session_object,
        execution_traces=tuple(traces),
        variable_snapshots=tuple(snapshots),
        workflow_outputs=workflow_contract.produced_assets,
    )
    recovery_record = hala_notebook_recovery_record(
        record_id=f"{resolved_session_id}-recovery",
        session_id=resolved_session_id,
        resume_token=f"{resolved_session_id}:resume",
        trigger=recovery_trigger,
        restored_cell_ids=(
            ()
            if clean_shutdown or resolved_active_cell_id is None
            else (resolved_active_cell_id,)
        ),
        snapshot_ids=tuple(snapshot.snapshot_id for snapshot in snapshots),
        clean_shutdown=clean_shutdown,
        runtime_status=(
            "HALA_OK"
            if all(trace.runtime_status == "HALA_OK" for trace in traces)
            else "HALA_ERROR"
        ),
    )
    recovery_cache_pack = hala_notebook_build_execution_recovery_cache_pack(
        session_id=resolved_session_id,
        execution_traces=tuple(traces),
        variable_snapshots=tuple(snapshots),
        recovery_record=recovery_record,
        debug_profile_id=resolved_debug_profile_id,
    )
    return hala_notebook_build_usability_interaction_regression_sample_pack(
        sample_pack_id=resolved_sample_pack_id,
        scenario=resolved_scenario,
        workflow_id=workflow_id,
        workspace_result_pack=workspace_result_pack,
        recovery_cache_pack=recovery_cache_pack,
        reference_profile=reference_profile,
        required_gate_ids=gate_ids,
    )


def ipynb_to_sample_pack(
    notebook: Mapping[str, Any] | str | Path,
    *,
    freeze_plain_notebook: bool = False,
    **freeze_kwargs: Any,
) -> Any:
    """Resolve a frozen reference `.ipynb` notebook or optionally freeze a plain notebook."""

    if isinstance(notebook, Path) or (
        isinstance(notebook, str)
        and Path(notebook).suffix.lower() == ".ipynb"
        and Path(notebook).is_file()
    ):
        payload = load_ipynb_file(Path(notebook))
    else:
        payload = _notebook_payload_from_value(notebook)

    try:
        return _resolve_reference_notebook_sample_pack(payload)
    except ValueError:
        if not freeze_plain_notebook or _notebook_declares_reference_identity(payload):
            raise
    return freeze_ipynb_to_sample_pack(payload, **freeze_kwargs)


def save_sample_pack_ipynb_file(
    sample_pack_or_asset: Any,
    path: str | Path,
    *,
    indent: int = 2,
) -> Path:
    """Write a frozen sample pack or workspace bundle as a reference `.ipynb` file."""

    return save_ipynb_file(sample_pack_to_ipynb(sample_pack_or_asset), path, indent=indent)


def save_regression_sample_pack_ipynb_files(
    directory: str | Path,
    *,
    sample_packs: Any | Sequence[Any] | None = None,
    indent: int = 2,
) -> tuple[Path, ...]:
    """Write frozen sample packs or bundle-style notebook assets as reference `.ipynb` files."""

    resolved_packs = _resolve_sample_pack_collection(sample_packs)
    output_dir = Path(directory)
    output_dir.mkdir(parents=True, exist_ok=True)
    return tuple(
        save_sample_pack_ipynb_file(
            sample_pack,
            output_dir / _reference_ipynb_filename(sample_pack),
            indent=indent,
        )
        for sample_pack in resolved_packs
    )


def save_ipynb_file(
    notebook: Mapping[str, Any] | str,
    path: str | Path,
    *,
    indent: int = 2,
) -> Path:
    """Write a validated notebook mapping or notebook JSON string to `.ipynb`."""

    payload = _notebook_payload_from_value(notebook)
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(
        json.dumps(payload, indent=indent, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    return output_path


def load_ipynb_file(
    path: str | Path,
    *,
    as_json: bool = False,
    indent: int = 2,
) -> dict[str, Any] | str:
    """Load a validated `.ipynb` file as a mapping or notebook JSON string."""

    input_path = Path(path)
    try:
        payload = json.loads(input_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise ValueError(f"{input_path} does not contain valid notebook JSON") from exc
    _validate_ipynb_document(payload)
    if as_json:
        return json.dumps(payload, indent=indent, ensure_ascii=False)
    return json.loads(json.dumps(payload, ensure_ascii=False))


def load_ipynb_sample_pack(
    path: str | Path,
    *,
    freeze_plain_notebook: bool = False,
    **freeze_kwargs: Any,
) -> Any:
    """Load a reference `.ipynb` file or optionally freeze a plain notebook file."""

    return ipynb_to_sample_pack(
        path,
        freeze_plain_notebook=freeze_plain_notebook,
        **freeze_kwargs,
    )


__all__ = [
    "freeze_ipynb_to_sample_pack",
    "ipynb_to_sample_pack",
    "load_ipynb_file",
    "load_ipynb_sample_pack",
    "sample_pack_to_ipynb",
    "save_ipynb_file",
    "save_regression_sample_pack_ipynb_files",
    "save_sample_pack_ipynb_file",
]
