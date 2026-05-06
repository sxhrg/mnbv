"""
HaLa 信号处理模块

提供滤波器设计、频谱分析、小波变换、时频分析等功能。
对标 MATLAB Signal Processing Toolbox。
"""

from dataclasses import dataclass as _dataclass, fields as _dataclass_fields
from functools import lru_cache as _lru_cache
from os import fspath
from pathlib import Path as _Path
import os as _os
import sys as _sys
import ctypes as _ctypes

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    available_native_backends as _available_native_backends,
    get_c_library as _get_c_lib,
)
from hala.signal import _foundation as _signal_foundation_mod
from hala.signal.filters import (
    # IIR 滤波器设计
    butter, cheby1, cheby2, ellip, bessel,
    iirfilter, iirdesign,
    # FIR 滤波器设计
    firwin, firwin2, firls, remez,
    # 滤波器应用
    lfilter, filtfilt, sosfilt,
    # 滤波器分析
    freqz, freqs, sosfreqz,
    group_delay, phase_delay,
)
from hala.signal.spectral import (
    # 频谱分析
    periodogram, welch, csd,
    coherence, spectrogram,
    stft, istft,
    # 窗函数
    get_window, windows,
)
from hala.signal.wavelets import (
    # 小波变换
    cwt, dwt, idwt,
    wavedec, waverec,
    # 小波函数
    morlet, ricker, mexican_hat,
    # 小波包
    WaveletPacket,
)
from hala.signal.adaptive import (
    AdaptiveFilterResult,
    KalmanResult,
    adaptive_filter,
    affine_projection,
    extended_kalman_filter,
    fast_transversal_rls,
    fastica,
    frequency_domain_lms,
    kalman_filter,
    lms,
    nlms,
    partitioned_block_fdaf,
    qr_rls,
    rls,
    sign_lms,
    unscented_kalman_filter,
    variable_step_lms,
)
from hala.signal.filters_core import (
    FilterAnalysis,
    FilterCoefficients,
    SOSCoefficients,
    ZPKCoefficients,
)
from hala.signal.wavelets_core import (
    CWTResult,
    DWTResult,
    WaveletDecomposition,
    WaveletPacketNode,
)
from hala.signal.waveforms import (
    # 波形生成
    chirp, sweep_poly, gausspulse,
    square, sawtooth, unit_impulse,
)
from hala.signal.correlation import (
    # 相关分析
    correlate, convolve,
    xcorr, autocorr,
)
from hala.signal.resample import (
    # 重采样
    resample, resample_poly,
    decimate, upfirdn,
)
from hala.signal.peak import (
    # 峰值检测
    find_peaks, peak_prominences,
    peak_widths,
)
from hala.signal.modwt import (
    # MODWT 小波变换
    modwt, imodwt,
    modwt_mra,
    modwt_variance,
    modwt_wcov, modwt_wcor,
    modwt_denoise,
    modwt_energy,
)
from hala.signal.emd import (
    # 经验模态分解
    EMD, EEMD, CEEMDAN,
    vmd,
    hilbert_spectrum,
    instantaneous_frequency,
    instantaneous_amplitude,
    hht,
)
from hala.signal.streaming import (
    # 流式处理
    RingBuffer,
    StreamFilter,
    StreamFFT,
    OverlapAdd, OverlapSave,
    StreamResampler,
    StreamDetector,
    StreamStats,
)
from hala.signal.multirate import (
    # 多速率处理
    decimate as multirate_decimate,
    interpolate as multirate_interpolate,
    resample_rational,
    resample_poly as multirate_resample_poly,
    PolyphaseFilterBank,
    CICFilter,
    halfband_filter, halfband_decimate, halfband_interpolate,
    multistage_decimate, multistage_interpolate,
)
from hala.signal.windows import (
    # 窗函数
    hann, hamming, blackman, bartlett, triangular,
    blackman_harris, blackman_nuttall, nuttall, flat_top,
    kaiser, gaussian, chebyshev,
    tukey, planck_taper, lanczos, bohman, cosine, exponential,
    dpss,
    get_window as get_window_func,
    window_bandwidth,
    kaiser_beta_from_atten, kaiser_order,
)
from hala.signal._foundation import (
    HALA_SIGNAL_FOUNDATION_PACKET,
    HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
    HALA_SIGNAL_OBJECT_VERSION_TAG,
    SignalAcceptanceCase,
    SignalAcceptanceCaseReport,
    SignalAcceptanceGate,
    SignalAcceptanceReport,
    SignalAcceptanceThresholdProfile,
    SignalNativeFoundationParityReport,
    SignalNativeRoundtripCaseReport,
    SignalNativeRoundtripReport,
    SignalThresholdEvaluation,
    SignalCapabilityCommitment,
    SignalCapabilityDisposition,
    SignalCommitmentLevel,
    SignalDeliveryCoverage,
    SignalDeliveryCategory,
    SignalDeliveryChecklistItem,
    SignalExternalBridgePlan,
    SignalNativeAssetRouteSurface,
    SignalNativeContractSurface,
    SignalNativePromotionHelperSurface,
    SignalFirstUsableReadinessReport,
    SignalFoundationPacket,
    SignalFoundationIntegrityReport,
    SignalFormalObject,
    SignalGateDimension,
    SignalGateEvaluation,
    SignalIntegrationRecord,
    SignalObject,
    SignalResultObjectPack,
    SignalRelationshipContract,
    SignalRelationshipType,
    SignalSamplingSpecTable,
    SignalSampleAssetRoute,
    SignalSerializationPerformanceProfile,
    SignalSharedFoundationAlignment,
    SignalSpectrumCachePack,
    SignalStageDeliverable,
    SignalStage,
    SignalTemplateAsset,
    SignalTimeAxisArchive,
    SignalUnitExplanationCard,
    SignalUserRoleMode,
    SignalUserRoleProfile,
    SignalWorkspaceEntry,
    SignalWorkflowBundle,
    SignalWorkflowContract,
    signal_acceptance_case_by_id,
    signal_acceptance_case_for_asset,
    signal_acceptance_case_report,
    signal_acceptance_gates,
    signal_acceptance_report,
    signal_acceptance_threshold_profile,
    signal_acceptance_suite,
    signal_algorithm_workflow_bundle,
    signal_asset_paths,
    signal_audio_regression_report,
    signal_capability_commitment,
    signal_capability_commitments,
    signal_compare_generated_to_shipped_assets,
    signal_delivery_coverage,
    signal_delivery_checklist,
    signal_delivery_checklist_item,
    signal_external_bridge_plan,
    signal_fft_reproduction_report,
    signal_formal_object_routes,
    signal_formal_objects,
    signal_foundation_manifest,
    signal_foundation_integrity_report,
    signal_foundation_is_consistent,
    signal_foundation_packet,
    signal_first_usable_readiness_report,
    signal_generated_assets,
    signal_hardware_evaluation_lanes,
    signal_ingestion_workflow_bundle,
    signal_integration_records,
    signal_integration_records_for_asset,
    signal_integration_records_from_stream_file,
    signal_integration_records_from_wav_file,
    signal_integration_records_from_wav_memory,
    signal_internal_validation_capabilities,
    signal_load_acceptance_asset,
    signal_load_formal_object,
    signal_load_formal_object_from_stream_file,
    signal_load_formal_object_from_wav_file,
    signal_load_formal_object_from_wav_memory,
    signal_load_formal_asset,
    signal_load_wav_file,
    signal_load_wav_memory,
    signal_modeling_workflow_bundle,
    signal_modeling_workflow_bundle_from_stream_file,
    signal_modeling_workflow_bundle_from_wav_file,
    signal_modeling_workflow_bundle_from_wav_memory,
    signal_native_asset_route_surface,
    signal_native_contract_surface,
    signal_native_promotion_helper_surface,
    signal_native_source_contract_snapshot as _signal_foundation_native_source_contract_snapshot,
    signal_object,
    signal_pack_to_json,
    signal_public_capabilities,
    signal_public_sample_integration_record_batches,
    signal_public_sample_workspace_record_batches,
    signal_public_sample_ids,
    signal_sample_asset_registry,
    signal_sample_asset_route_find,
    signal_reference_profiles,
    signal_relationship_contract,
    signal_relationship_contracts,
    signal_resource_root,
    signal_result_object_pack_for_asset,
    signal_result_object_pack_from_stream_file,
    signal_result_object_pack_from_wav_file,
    signal_result_object_pack_from_wav_memory,
    signal_result_object_pack,
    signal_stream_load_file,
    signal_workspace_records,
    signal_workspace_records_from_stream_file,
    signal_workspace_records_from_wav_file,
    signal_workspace_records_from_wav_memory,
    signal_workspace_records_for_asset,
    signal_sampling_spec_table,
    signal_sampling_boundary_confirmation_report,
    signal_shared_foundation_alignment,
    signal_serialization_performance_profile,
    signal_spectrum_cache_pack,
    signal_stage_deliverable,
    signal_stage_deliverables,
    signal_teaching_sample_report,
    signal_template_assets,
    signal_time_axis_archive,
    signal_unit_explanation_card,
    signal_user_role_profile,
    signal_user_role_profiles,
    signal_modeling_workflow_bundle_for_asset,
    signal_ingestion_workflow_bundle_for_asset,
    signal_algorithm_workflow_bundle_for_asset,
    signal_algorithm_workflow_bundle_from_stream_file,
    signal_algorithm_workflow_bundle_from_wav_file,
    signal_algorithm_workflow_bundle_from_wav_memory,
    signal_ingestion_workflow_bundle_from_stream_file,
    signal_ingestion_workflow_bundle_from_wav_file,
    signal_ingestion_workflow_bundle_from_wav_memory,
    signal_write_asset,
    signal_write_foundation_assets,
    signal_workspace_entry,
    signal_workflow_bundle,
    signal_workflow_bundle_for_asset,
    signal_workflow_bundle_from_stream_file,
    signal_workflow_bundle_from_wav_file,
    signal_workflow_bundle_from_wav_memory,
    signal_workflow_contracts,
)
from hala.signal.assets import (
    SIGNAL_ACCEPTANCE_REPORT,
    SIGNAL_AUDIO_REGRESSION_SAMPLE,
    SIGNAL_FOUNDATION_FREEZE_ASSET,
    SIGNAL_FOUNDATION_FREEZE,
    SIGNAL_PERFORMANCE_PROFILE,
    SIGNAL_RESEARCH_SAMPLE,
    SIGNAL_SAMPLING_BOUNDARY_SAMPLE,
    SIGNAL_STAGE_MANIFEST,
    SIGNAL_TEACHING_SAMPLE,
    SIGNAL_WORKSPACE_ENTRY,
    signal_archive_assets,
    signal_asset,
    signal_asset_digest,
    signal_asset_names,
    signal_asset_path,
    signal_asset_text,
    signal_assets,
    signal_compare_assets,
)


_SIGNAL_NATIVE_OPERATIONS = (
    "stft",
    "hilbert_spectrum",
    "peak_detection",
    "resample",
    "emd",
    "adaptive_filters",
    "native_stream_loader",
)

_SIGNAL_NATIVE_OBJECT_EXPORTS = (
    "hala_signal_acceptance_case_build",
    "hala_signal_destroy",
    "hala_signal_serialize",
    "hala_signal_deserialize",
    "hala_array_get_f64",
    "hala_free",
)

_SIGNAL_NATIVE_DLL_DIRECTORIES = []


class _SignalCombinedCDLL:
    def __init__(self, *libraries):
        self._libraries = tuple(lib for lib in libraries if lib is not None)
        self._name = " | ".join(
            str(getattr(lib, "_name", ""))
            for lib in self._libraries
            if getattr(lib, "_name", None)
        )

    def __getattr__(self, name):
        for lib in self._libraries:
            try:
                return getattr(lib, name)
            except AttributeError:
                continue
        raise AttributeError(name)


@_dataclass(frozen=True)
class _SignalNativeLibraryAssessment:
    lib: object
    path: str
    missing_object_exports: tuple[str, ...]
    missing_contract_exports: tuple[str, ...]


@_dataclass(frozen=True)
class SignalNativeBridgeProbe:
    library_loaded: bool
    object_bridge_ready: bool
    contract_bridge_ready: bool
    generic_ctypes_loaded: bool
    library_path: str | None
    missing_object_exports: tuple[str, ...]
    missing_contract_exports: tuple[str, ...]
    candidate_paths: tuple[str, ...]

    def to_dict(self) -> dict[str, object]:
        return {
            field.name: getattr(self, field.name)
            for field in _dataclass_fields(self)
        }


def _signal_project_root() -> _Path:
    return _Path(__file__).resolve().parents[3]


def _signal_surface_library_names() -> tuple[str, ...]:
    if _sys.platform == "win32":
        return ("hala_c.dll", "libhala_c.dll")
    if _sys.platform == "darwin":
        return ("libhala_c.dylib", "libhala.dylib")
    return ("libhala_c.so", "libhala.so")


def _signal_core_library_names() -> tuple[str, ...]:
    if _sys.platform == "win32":
        return ("hala_core.dll", "libhala_core.dll")
    if _sys.platform == "darwin":
        return ("libhala_core.dylib",)
    return ("libhala_core.so",)


def _signal_register_dll_directory(directory: _Path) -> None:
    if _os.name != "nt" or not hasattr(_os, "add_dll_directory"):
        return
    try:
        handle = _os.add_dll_directory(str(directory))
    except (FileNotFoundError, OSError):
        return
    _SIGNAL_NATIVE_DLL_DIRECTORIES.append(handle)


def _signal_generic_library_path(lib) -> str | None:
    candidates = [getattr(item, "_name", None) for item in getattr(lib, "_libraries", ())]
    if not candidates:
        candidates = [getattr(lib, "_name", None)]
    values = [str(candidate) for candidate in candidates if candidate]
    if not values:
        return None
    return " | ".join(values)


def _signal_missing_exports(lib, export_names: tuple[str, ...]) -> tuple[str, ...]:
    return tuple(name for name in export_names if not hasattr(lib, name))


def _signal_required_contract_exports() -> tuple[str, ...]:
    return tuple(signal_native_contract_surface().required_exports)


def _signal_foundation_parity_sections() -> tuple[str, ...]:
    return tuple(signal_native_contract_surface().parity_sections)


def _signal_source_defined_contract_exports(
    export_names: tuple[str, ...],
) -> tuple[str, ...]:
    required = set(_signal_required_contract_exports())
    return tuple(name for name in export_names if name in required)


def _signal_source_contract_files(
    export_names: tuple[str, ...],
) -> tuple[str, ...]:
    if not export_names:
        return ()
    return tuple(signal_native_contract_surface().source_contract_files)


def _signal_source_contract_path(relative_path: str) -> _Path:
    return _signal_project_root() / relative_path


@_lru_cache(maxsize=None)
def _signal_source_contract_text(relative_path: str) -> str:
    return _signal_source_contract_path(relative_path).read_text(encoding="utf-8", errors="ignore")


def signal_native_source_contract_snapshot() -> dict[str, tuple[str, ...]]:
    """Parse the frozen native source tables that mirror the shipped signal foundation packet."""
    return {
        section: tuple(values)
        for section, values in _signal_foundation_native_source_contract_snapshot().items()
    }


def _signal_assess_library(lib, path: str) -> _SignalNativeLibraryAssessment:
    return _SignalNativeLibraryAssessment(
        lib=lib,
        path=str(path),
        missing_object_exports=_signal_missing_exports(lib, _SIGNAL_NATIVE_OBJECT_EXPORTS),
        missing_contract_exports=_signal_missing_exports(lib, _signal_required_contract_exports()),
    )


def _signal_add_candidate_directory(candidates, seen, directory: _Path) -> None:
    if not directory.exists():
        return
    surface_path = next(
        (directory / name for name in _signal_surface_library_names() if (directory / name).exists()),
        None,
    )
    if surface_path is None:
        return
    core_paths = tuple(
        directory / name
        for name in _signal_core_library_names()
        if (directory / name).exists()
    )
    key = str(surface_path.resolve())
    if key in seen:
        return
    seen.add(key)
    candidates.append((surface_path, core_paths))


@_lru_cache(maxsize=1)
def _signal_candidate_library_specs() -> tuple[tuple[_Path, tuple[_Path, ...]], ...]:
    root = _signal_project_root()
    candidates = []
    seen = set()

    env_path = _os.environ.get("HALA_SIGNAL_LIB_PATH")
    if env_path:
        env_candidate = _Path(env_path)
        if env_candidate.suffix:
            key = str(env_candidate.resolve()) if env_candidate.exists() else str(env_candidate)
            if key not in seen:
                seen.add(key)
                candidates.append(
                    (
                        env_candidate,
                        tuple(
                            env_candidate.parent / name
                            for name in _signal_core_library_names()
                            if (env_candidate.parent / name).exists()
                        ),
                    )
                )
        else:
            _signal_add_candidate_directory(candidates, seen, env_candidate)

    build_dirs = [path for path in root.iterdir() if path.is_dir() and path.name.startswith("build")]
    for directory in build_dirs:
        _signal_add_candidate_directory(candidates, seen, directory)
        _signal_add_candidate_directory(candidates, seen, directory / "Release")
        _signal_add_candidate_directory(candidates, seen, directory / "Debug")

    package_build_root = root / "build"
    if package_build_root.exists():
        for child in package_build_root.iterdir():
            if child.is_dir() and child.name.startswith("lib."):
                _signal_add_candidate_directory(candidates, seen, child / "hala")

    return tuple(candidates)


def _signal_load_candidate_library(
    surface_path: _Path,
    core_paths: tuple[_Path, ...],
) -> tuple[object, str] | None:
    if not surface_path.exists():
        return None

    _signal_register_dll_directory(surface_path.parent)
    core_lib = None
    core_name = None
    for core_path in core_paths:
        _signal_register_dll_directory(core_path.parent)
        try:
            core_lib = _ctypes.CDLL(str(core_path))
            core_name = str(core_path)
            break
        except OSError:
            continue

    try:
        surface_lib = _ctypes.CDLL(str(surface_path))
    except OSError:
        return None

    if core_lib is None:
        return surface_lib, str(surface_path)
    return _SignalCombinedCDLL(surface_lib, core_lib), f"{surface_path} | {core_name}"


@_lru_cache(maxsize=1)
def _signal_dedicated_library_assessments() -> tuple[_SignalNativeLibraryAssessment, ...]:
    assessments = []
    seen_paths = set()
    for surface_path, core_paths in _signal_candidate_library_specs():
        loaded = _signal_load_candidate_library(surface_path, core_paths)
        if loaded is None:
            continue
        lib, path = loaded
        if path in seen_paths:
            continue
        seen_paths.add(path)
        assessments.append(_signal_assess_library(lib, path))
    return tuple(assessments)


@_lru_cache(maxsize=1)
def _signal_generic_library_assessment() -> _SignalNativeLibraryAssessment | None:
    lib = _get_c_lib()
    if lib is None:
        return None
    return _signal_assess_library(lib, _signal_generic_library_path(lib) or "hala._c_bridge")


@_lru_cache(maxsize=1)
def _signal_library_assessments() -> tuple[_SignalNativeLibraryAssessment, ...]:
    assessments = []
    seen_paths = set()
    for assessment in _signal_dedicated_library_assessments():
        if assessment.path in seen_paths:
            continue
        seen_paths.add(assessment.path)
        assessments.append(assessment)
    generic = _signal_generic_library_assessment()
    if generic is not None and generic.path not in seen_paths:
        assessments.append(generic)
    return tuple(assessments)


def _select_signal_native_assessment(kind: str) -> _SignalNativeLibraryAssessment | None:
    assessments = _signal_library_assessments()
    if kind == "object":
        return next((item for item in assessments if not item.missing_object_exports), None)
    if kind == "contract":
        return next((item for item in assessments if not item.missing_contract_exports), None)
    raise ValueError(f"unknown signal native assessment kind: {kind}")


def signal_native_bridge_probe() -> SignalNativeBridgeProbe:
    """Summarize signal-specific ctypes bridge readiness and missing ABI exports."""
    assessments = _signal_library_assessments()
    generic = _signal_generic_library_assessment()
    object_assessment = _select_signal_native_assessment("object")
    contract_assessment = _select_signal_native_assessment("contract")
    selected = (
        object_assessment
        or contract_assessment
        or generic
        or (assessments[0] if assessments else None)
    )
    return SignalNativeBridgeProbe(
        library_loaded=selected is not None,
        object_bridge_ready=object_assessment is not None,
        contract_bridge_ready=contract_assessment is not None,
        generic_ctypes_loaded=generic is not None,
        library_path=None if selected is None else selected.path,
        missing_object_exports=() if object_assessment is not None or selected is None else selected.missing_object_exports,
        missing_contract_exports=() if contract_assessment is not None or selected is None else selected.missing_contract_exports,
        candidate_paths=tuple(item.path for item in assessments),
    )


def _signal_native_unavailable_message(kind: str) -> str:
    probe = signal_native_bridge_probe()
    if not probe.library_loaded:
        return f"HaLa signal native {kind} is unavailable in the current process"
    missing = probe.missing_object_exports if kind == "bridge" else probe.missing_contract_exports
    if not missing:
        return f"HaLa signal native {kind} is unavailable in the current process"
    preview = ", ".join(missing[:4])
    if len(missing) > 4:
        preview = f"{preview}, ..."
    return (
        f"HaLa signal native {kind} is unavailable in the current process; "
        f"{probe.library_path} is missing {preview}"
    )


def signal_surface_packet() -> PythonSurfaceBackendPacket:
    """返回 signal facade 的 backend/fallback 编排视图。"""
    probe = signal_native_bridge_probe()
    backends = dict(_available_native_backends())
    backends["c_ctypes"] = probe.object_bridge_ready

    if probe.object_bridge_ready:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SIGNAL_CTYPES_ACTIVE",
                severity=DiagnosticSeverity.INFO,
                message="signal surface is dispatching through the ctypes native bridge",
                context={"library_path": probe.library_path},
            ),
        )
    elif probe.library_loaded:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SIGNAL_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="signal surface is using the Python fallback because the loaded native library does not export the full signal ABI",
                context={
                    "library_path": probe.library_path,
                    "missing_object_exports": list(probe.missing_object_exports),
                    "generic_ctypes_loaded": probe.generic_ctypes_loaded,
                },
            ),
        )
    elif any(backends.values()):
        enabled = sorted(name for name, is_enabled in backends.items() if is_enabled)
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SIGNAL_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.INFO,
                message="signal surface is using the Python fallback because the signal ctypes bridge is unavailable",
                context={"available_native_backends": enabled},
            ),
        )
    else:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SIGNAL_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="signal surface is using the Python fallback because no signal-native backend is currently available",
                context={"candidate_library_paths": list(probe.candidate_paths)},
            ),
        )

    return PythonSurfaceBackendPacket(
        surface="signal",
        selected_backend="c_ctypes" if probe.object_bridge_ready else "python",
        fallback_backend="python",
        native_library_loaded=probe.object_bridge_ready,
        available_backends=backends,
        operations=_SIGNAL_NATIVE_OPERATIONS,
        diagnostics=diagnostics,
    )

__all__ = [
    # IIR 滤波器
    "butter", "cheby1", "cheby2", "ellip", "bessel",
    "iirfilter", "iirdesign",
    # FIR 滤波器
    "firwin", "firwin2", "firls", "remez",
    # 滤波器应用
    "lfilter", "filtfilt", "sosfilt",
    # 滤波器分析
    "freqz", "freqs", "sosfreqz",
    "group_delay", "phase_delay",
    # 频谱分析
    "periodogram", "welch", "csd",
    "coherence", "spectrogram",
    "stft", "istft",
    # 窗函数
    "get_window", "windows",
    # 小波变换
    "cwt", "dwt", "idwt",
    "wavedec", "waverec",
    "morlet", "ricker", "mexican_hat",
    "WaveletPacket",
    "lms", "nlms", "sign_lms", "variable_step_lms",
    "rls", "qr_rls", "fast_transversal_rls",
    "affine_projection",
    "frequency_domain_lms", "partitioned_block_fdaf",
    "kalman_filter", "extended_kalman_filter", "unscented_kalman_filter",
    "fastica",
    "adaptive_filter",
    "AdaptiveFilterResult",
    "KalmanResult",
    "FilterCoefficients",
    "ZPKCoefficients",
    "SOSCoefficients",
    "FilterAnalysis",
    "CWTResult",
    "DWTResult",
    "WaveletDecomposition",
    "WaveletPacketNode",
    # 波形生成
    "chirp", "sweep_poly", "gausspulse",
    "square", "sawtooth", "unit_impulse",
    # 相关分析
    "correlate", "convolve",
    "xcorr", "autocorr",
    # 重采样
    "resample", "resample_poly",
    "decimate", "upfirdn",
    # 峰值检测
    "find_peaks", "peak_prominences",
    "peak_widths",
    # MODWT
    "modwt", "imodwt",
    "modwt_mra", "modwt_variance",
    "modwt_wcov", "modwt_wcor",
    "modwt_denoise", "modwt_energy",
    # EMD
    "EMD", "EEMD", "CEEMDAN",
    "vmd",
    "hilbert_spectrum",
    "instantaneous_frequency", "instantaneous_amplitude",
    "hht",
    # 流式处理
    "RingBuffer",
    "StreamFilter", "StreamFFT",
    "OverlapAdd", "OverlapSave",
    "StreamResampler", "StreamDetector", "StreamStats",
    # 多速率
    "multirate_decimate", "multirate_interpolate",
    "resample_rational", "multirate_resample_poly",
    "PolyphaseFilterBank", "CICFilter",
    "halfband_filter", "halfband_decimate", "halfband_interpolate",
    "multistage_decimate", "multistage_interpolate",
    # 窗函数
    "hann", "hamming", "blackman", "bartlett", "triangular",
    "blackman_harris", "blackman_nuttall", "nuttall", "flat_top",
    "kaiser", "gaussian", "chebyshev",
    "tukey", "planck_taper", "lanczos", "bohman", "cosine", "exponential",
    "dpss",
    "get_window_func", "window_bandwidth",
    "kaiser_beta_from_atten", "kaiser_order",
    "HALA_SIGNAL_FOUNDATION_PACKET",
    "HALA_SIGNAL_OBJECT_SCHEMA_VERSION",
    "HALA_SIGNAL_OBJECT_VERSION_TAG",
    "SignalAcceptanceCase",
    "SignalAcceptanceCaseReport",
    "SignalAcceptanceGate",
    "SignalAcceptanceReport",
    "SignalAcceptanceThresholdProfile",
    "SignalNativeFoundationParityReport",
    "SignalNativeRoundtripCaseReport",
    "SignalNativeRoundtripReport",
    "SignalThresholdEvaluation",
    "SignalCapabilityCommitment",
    "SignalCapabilityDisposition",
    "SignalCommitmentLevel",
    "SignalDeliveryCoverage",
    "SignalDeliveryCategory",
    "SignalDeliveryChecklistItem",
    "SignalExternalBridgePlan",
    "SignalNativeAssetRouteSurface",
    "SignalNativeContractSurface",
    "SignalNativePromotionHelperSurface",
    "SignalFirstUsableReadinessReport",
    "SignalFoundationPacket",
    "SignalFoundationIntegrityReport",
    "SignalFormalObject",
    "SignalGateDimension",
    "SignalGateEvaluation",
    "SignalIntegrationRecord",
    "SignalObject",
    "SignalResultObjectPack",
    "SignalRelationshipContract",
    "SignalRelationshipType",
    "SignalSamplingSpecTable",
    "SignalSampleAssetRoute",
    "SignalSerializationPerformanceProfile",
    "SignalSharedFoundationAlignment",
    "SignalSpectrumCachePack",
    "SignalStageDeliverable",
    "SignalStage",
    "SignalTemplateAsset",
    "SignalTimeAxisArchive",
    "SignalUnitExplanationCard",
    "SignalUserRoleMode",
    "SignalUserRoleProfile",
    "SignalWorkspaceEntry",
    "SignalWorkflowBundle",
    "SignalWorkflowContract",
    "signal_acceptance_case_by_id",
    "signal_acceptance_case_for_asset",
    "signal_acceptance_case_report",
    "signal_acceptance_gates",
    "signal_acceptance_report",
    "signal_acceptance_threshold_profile",
    "signal_acceptance_suite",
    "signal_algorithm_workflow_bundle",
    "signal_asset_paths",
    "signal_audio_regression_report",
    "signal_capability_commitment",
    "signal_compare_generated_to_shipped_assets",
    "signal_compare_assets",
    "signal_capability_commitments",
    "signal_delivery_coverage",
    "signal_delivery_checklist",
    "signal_delivery_checklist_item",
    "signal_external_bridge_plan",
    "signal_fft_reproduction_report",
    "signal_formal_object_routes",
    "signal_formal_objects",
    "signal_foundation_manifest",
    "signal_foundation_integrity_report",
    "signal_foundation_is_consistent",
    "signal_foundation_packet",
    "signal_first_usable_readiness_report",
    "signal_generated_assets",
    "signal_hardware_evaluation_lanes",
    "signal_ingestion_workflow_bundle",
    "signal_integration_records",
    "signal_integration_records_for_asset",
    "signal_integration_records_from_stream_file",
    "signal_integration_records_from_wav_file",
    "signal_integration_records_from_wav_memory",
    "signal_internal_validation_capabilities",
    "signal_load_acceptance_asset",
    "signal_load_formal_object",
    "signal_load_formal_asset",
    "signal_modeling_workflow_bundle",
    "signal_native_asset_route_surface",
    "signal_native_contract_surface",
    "signal_native_promotion_helper_surface",
    "signal_native_acceptance_gates_from_abi",
    "signal_native_acceptance_cases_from_abi",
    "signal_native_acceptance_threshold_profile_from_abi",
    "signal_native_asset_route_surface_from_abi",
    "signal_native_acceptance_case_by_id_from_abi",
    "signal_native_capability_commitment_from_abi",
    "signal_native_capability_commitments_from_abi",
    "signal_native_contract_surface_from_abi",
    "signal_native_delivery_checklist_item_from_abi",
    "signal_native_delivery_checklist_from_abi",
    "signal_native_external_bridge_plan_from_abi",
    "signal_native_foundation_integrity_report_from_abi",
    "signal_native_foundation_parity_report",
    "signal_native_foundation_snapshot",
    "signal_native_formal_object_from_abi",
    "signal_native_formal_objects_from_abi",
    "signal_native_first_usable_readiness_report_from_abi",
    "signal_native_acceptance_gate_from_abi",
    "signal_native_relationship_contract_from_abi",
    "signal_native_relationship_contracts_from_abi",
    "signal_native_shared_foundation_alignment_from_abi",
    "signal_native_source_contract_snapshot",
    "signal_native_stage_deliverable_from_abi",
    "signal_native_stage_deliverables_from_abi",
    "signal_native_template_asset_from_abi",
    "signal_native_template_assets_from_abi",
    "signal_native_user_role_profile_from_abi",
    "signal_native_user_role_profiles_from_abi",
    "signal_native_workflow_contract_from_abi",
    "signal_native_workflow_contracts_from_abi",
    "signal_native_load_acceptance_asset",
    "signal_native_load_acceptance_case",
    "signal_native_load_formal_object",
    "signal_native_load_formal_object_from_stream_file",
    "signal_native_load_formal_object_from_wav_file",
    "signal_native_load_formal_object_from_wav_memory",
    "signal_native_result_object_pack_for_asset",
    "signal_native_result_object_pack_from_stream_file",
    "signal_native_result_object_pack_from_wav_file",
    "signal_native_result_object_pack_from_wav_memory",
    "signal_native_workspace_records_for_asset",
    "signal_native_workspace_records_from_stream_file",
    "signal_native_workspace_records_from_wav_file",
    "signal_native_workspace_records_from_wav_memory",
    "signal_native_public_sample_workspace_record_batches",
    "signal_native_workflow_bundle_for_asset",
    "signal_native_workflow_bundle_from_stream_file",
    "signal_native_workflow_bundle_from_wav_file",
    "signal_native_workflow_bundle_from_wav_memory",
    "signal_native_modeling_workflow_bundle_for_asset",
    "signal_native_modeling_workflow_bundle_from_stream_file",
    "signal_native_modeling_workflow_bundle_from_wav_file",
    "signal_native_modeling_workflow_bundle_from_wav_memory",
    "signal_native_ingestion_workflow_bundle_for_asset",
    "signal_native_ingestion_workflow_bundle_from_stream_file",
    "signal_native_ingestion_workflow_bundle_from_wav_file",
    "signal_native_ingestion_workflow_bundle_from_wav_memory",
    "signal_native_algorithm_workflow_bundle_for_asset",
    "signal_native_algorithm_workflow_bundle_from_stream_file",
    "signal_native_algorithm_workflow_bundle_from_wav_file",
    "signal_native_algorithm_workflow_bundle_from_wav_memory",
    "signal_native_load_wav_file",
    "signal_native_load_wav_memory",
    "signal_native_public_roundtrip_report",
    "signal_native_roundtrip_acceptance_asset",
    "signal_native_roundtrip_acceptance_case",
    "signal_native_stream_load_file",
    "signal_object",
    "signal_pack_to_json",
    "signal_public_capabilities",
    "signal_public_sample_integration_record_batches",
    "signal_public_sample_workspace_record_batches",
    "signal_public_sample_ids",
    "signal_sample_asset_registry",
    "signal_sample_asset_route_find",
    "signal_reference_profiles",
    "signal_relationship_contract",
    "signal_relationship_contracts",
    "signal_resource_root",
    "signal_result_object_pack_for_asset",
    "signal_result_object_pack",
    "signal_workspace_records",
    "signal_workspace_records_for_asset",
    "signal_sampling_spec_table",
    "signal_sampling_boundary_confirmation_report",
    "signal_shared_foundation_alignment",
    "signal_serialization_performance_profile",
    "signal_spectrum_cache_pack",
    "signal_stage_deliverable",
    "signal_stage_deliverables",
    "signal_teaching_sample_report",
    "signal_template_assets",
    "signal_time_axis_archive",
    "signal_unit_explanation_card",
    "signal_user_role_profile",
    "signal_user_role_profiles",
    "signal_modeling_workflow_bundle_for_asset",
    "signal_ingestion_workflow_bundle_for_asset",
    "signal_algorithm_workflow_bundle_for_asset",
    "signal_archive_assets",
    "signal_asset",
    "signal_asset_digest",
    "signal_asset_names",
    "signal_asset_path",
    "signal_asset_text",
    "signal_assets",
    "signal_write_asset",
    "signal_write_foundation_assets",
    "signal_workspace_entry",
    "signal_workflow_bundle",
    "signal_workflow_bundle_for_asset",
    "signal_workflow_contracts",
    "SIGNAL_ACCEPTANCE_REPORT",
    "SIGNAL_AUDIO_REGRESSION_SAMPLE",
    "SIGNAL_FOUNDATION_FREEZE_ASSET",
    "SIGNAL_FOUNDATION_FREEZE",
    "SIGNAL_PERFORMANCE_PROFILE",
    "SIGNAL_RESEARCH_SAMPLE",
    "SIGNAL_SAMPLING_BOUNDARY_SAMPLE",
    "SIGNAL_STAGE_MANIFEST",
    "SIGNAL_TEACHING_SAMPLE",
    "SIGNAL_WORKSPACE_ENTRY",
    "PythonSurfaceBackendPacket",
    "SignalNativeBridgeProbe",
    "signal_native_bridge_probe",
    "signal_surface_packet",
]


# ============================================================================
# C-accelerated forwarding layer (ctypes → libhala_c, Python fallback)
# ============================================================================
#
# For functions that have C implementations in the shared library, we provide
# thin wrappers that attempt the C fast-path first and fall back to the pure
# Python implementation on any failure (library missing, wrong signature, etc.).
#
# The C library is loaded lazily via hala._c_bridge so there is zero overhead
# when the native library is not present.
# ============================================================================

import numpy as _np

# ── helpers ────────────────────────────────────────────────────────────────

_c_double_p = _ctypes.POINTER(_ctypes.c_double)
_c_int_p = _ctypes.POINTER(_ctypes.c_int)
_c_u8_p = _ctypes.POINTER(_ctypes.c_uint8)

_HALA_MAX_NDIM = 32
_HALA_SIGNAL_NAME_MAX = 128

_HALA_DTYPE_NAMES = {
    0: "float32",
    1: "float64",
    2: "complex64",
    3: "complex128",
    4: "int32",
    5: "int64",
    6: "uint8",
    7: "bool",
}
_HALA_DOMAIN_NAMES = {
    0: "time",
    1: "frequency",
    2: "cepstral",
    3: "wavelet",
    255: "unknown",
}
_HALA_LAYOUT_NAMES = {
    0: "mono",
    1: "stereo",
    2: "2.1",
    3: "quad",
    4: "5.1",
    5: "7.1",
    6: "custom",
    7: "planar",
    8: "interleaved",
}
_HALA_ENDIAN_NAMES = {
    0: "little",
    1: "big",
    2: "native",
}
_HALA_TIMEBASE_NAMES = {
    0: "relative",
    1: "absolute",
    2: "custom",
}
_HALA_AMP_UNIT_NAMES = {
    0: "normalized",
    1: "volt",
    2: "pascal",
    3: "db",
    4: "dbfs",
    5: "dbspl",
    6: "ampere",
    7: "custom",
}
_HALA_TIME_UNIT_NAMES = {
    0: "second",
    1: "millisecond",
    2: "microsecond",
    3: "sample",
}
_HALA_FREQ_UNIT_NAMES = {
    0: "hz",
    1: "khz",
    2: "mhz",
    3: "rads",
}
_HALA_SIGNAL_STAGE_NAMES = {
    0: SignalStage.FOUNDATION_FREEZE.value,
    1: SignalStage.FIRST_USABLE.value,
    2: SignalStage.CROSS_MODULE.value,
    3: SignalStage.PERFORMANCE_CLOSURE.value,
}
_HALA_SIGNAL_COMMITMENT_NAMES = {
    0: SignalCommitmentLevel.PUBLIC_MAINLINE.value,
    1: SignalCommitmentLevel.INTERNAL_VALIDATION.value,
}
_HALA_SIGNAL_GATE_DIMENSION_NAMES = {
    0: SignalGateDimension.FUNCTIONAL_COMPLETENESS.value,
    1: SignalGateDimension.NUMERICAL_STABILITY.value,
    2: SignalGateDimension.PERFORMANCE_CEILING.value,
}
_HALA_SIGNAL_RELATIONSHIP_NAMES = {
    0: SignalRelationshipType.DIRECT_WORKFLOW_SERVICE.value,
    1: SignalRelationshipType.REFERENCE_ONLY.value,
    2: SignalRelationshipType.SHARED_FOUNDATION_DEPENDENCY.value,
}
_HALA_SIGNAL_DELIVERY_NAMES = {
    0: SignalDeliveryCategory.FUNCTIONALITY.value,
    1: SignalDeliveryCategory.PERFORMANCE.value,
    2: SignalDeliveryCategory.DIAGNOSTICS.value,
    3: SignalDeliveryCategory.DOCUMENTATION.value,
    4: SignalDeliveryCategory.TEMPLATES.value,
    5: SignalDeliveryCategory.PUBLIC_SAMPLES.value,
}
_HALA_SIGNAL_DISPOSITION_NAMES = {
    0: SignalCapabilityDisposition.FROZEN_PUBLIC.value,
    1: SignalCapabilityDisposition.REVIEW_FOR_PUBLIC_MAINLINE.value,
    2: SignalCapabilityDisposition.VALIDATION_ONLY_REPLACE_OR_RETIRE.value,
}
_HALA_SIGNAL_USER_ROLE_MODE_NAMES = {
    0: SignalUserRoleMode.CONTRACT_AUTHORING.value,
    1: SignalUserRoleMode.WORKFLOW_ORIENTED.value,
}

_HALA_SIGNAL_CONTRACT_ID_MAX = 96
_HALA_SIGNAL_CONTRACT_NAME_MAX = 128
_HALA_SIGNAL_CONTRACT_PATH_MAX = 160
_HALA_SIGNAL_CONTRACT_UNIT_MAX = 32
_HALA_SIGNAL_CONTRACT_SCOPE_MAX = 3
_HALA_SIGNAL_CONTRACT_EVIDENCE_MAX = 4
_HALA_SIGNAL_CONTRACT_WORKFLOW_MAX = 3
_HALA_SIGNAL_CONTRACT_OBJECT_MAX = 4
_HALA_SIGNAL_CONTRACT_OUTPUT_MAX = 3
_HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX = 4
_HALA_SIGNAL_CONTRACT_AUDIENCE_MAX = 2
_HALA_SIGNAL_CONTRACT_ALIGNMENT_MAX = 4
_HALA_SIGNAL_CONTRACT_EXPORT_MAX = 64
_HALA_SIGNAL_CONTRACT_SECTION_MAX = 24
_HALA_SIGNAL_CONTRACT_SOURCE_FILE_MAX = 4
_HALA_SIGNAL_CONTRACT_ASSET_ROUTE_MAX = 12
_HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX = 8
_HALA_SIGNAL_CONTRACT_BLOCKING_REASON_MAX = 8
_HALA_SIGNAL_CONTRACT_RELATIONSHIP_MAX = 4
_HALA_SIGNAL_CONTRACT_SUMMARY_MAX = 192
_HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX = 32

_HalaContractIdArray = _ctypes.c_char * _HALA_SIGNAL_CONTRACT_ID_MAX
_HalaContractNameArray = _ctypes.c_char * _HALA_SIGNAL_CONTRACT_NAME_MAX
_HalaContractPathArray = _ctypes.c_char * _HALA_SIGNAL_CONTRACT_PATH_MAX
_HalaContractUnitArray = _ctypes.c_char * _HALA_SIGNAL_CONTRACT_UNIT_MAX
_HalaContractSummaryArray = _ctypes.c_char * _HALA_SIGNAL_CONTRACT_SUMMARY_MAX


class _HalaSignalSharedFoundationAlignment(_ctypes.Structure):
    _fields_ = [
        ("alignment_key", _HalaContractIdArray),
        ("alignment_value", _HalaContractPathArray),
    ]


class _HalaSignalFormalObjectContract(_ctypes.Structure):
    _fields_ = [
        ("object_id", _HalaContractIdArray),
        ("display_name", _HalaContractNameArray),
        ("asset_path", _HalaContractPathArray),
        ("commitment", _ctypes.c_int32),
        ("required_workflow_count", _ctypes.c_int32),
        ("required_workflows", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_WORKFLOW_MAX),
        ("integration_target_count", _ctypes.c_int32),
        ("integration_targets", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
    ]


class _HalaSignalWorkflowContract(_ctypes.Structure):
    _fields_ = [
        ("workflow_id", _HalaContractIdArray),
        ("display_name", _HalaContractNameArray),
        ("required_object_count", _ctypes.c_int32),
        ("required_objects", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_OBJECT_MAX),
        ("output_count", _ctypes.c_int32),
        ("outputs", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_OUTPUT_MAX),
        ("commitment", _ctypes.c_int32),
        ("reference_profile", _HalaContractIdArray),
    ]


class _HalaSignalAcceptanceGateContract(_ctypes.Structure):
    _fields_ = [
        ("gate_id", _HalaContractIdArray),
        ("dimension", _ctypes.c_int32),
        ("metric_id", _HalaContractIdArray),
        ("comparator", _ctypes.c_char * 4),
        ("threshold", _ctypes.c_double),
        ("unit", _HalaContractUnitArray),
        ("evidence_asset_count", _ctypes.c_int32),
        ("evidence_assets", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
    ]


class _HalaSignalAcceptanceCaseContract(_ctypes.Structure):
    _fields_ = [
        ("case_id", _HalaContractIdArray),
        ("scenario", _HalaContractNameArray),
        ("sample_rate", _ctypes.c_double),
        ("sample_count", _ctypes.c_int32),
        ("samples", _ctypes.c_double * _HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX),
        ("timestamp_count", _ctypes.c_int32),
        ("timestamps", _ctypes.c_double * _HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX),
        ("domain", _HalaContractUnitArray),
        ("channel_layout", _HalaContractUnitArray),
        ("num_channels", _ctypes.c_int32),
        ("amplitude_unit", _HalaContractUnitArray),
        ("timebase", _HalaContractUnitArray),
        ("expected_tag_count", _ctypes.c_int32),
        ("expected_tags", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
        ("workflow_lane_count", _ctypes.c_int32),
        ("workflow_lanes", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_WORKFLOW_MAX),
        ("roundtrip_relative_error_threshold", _ctypes.c_double),
        ("time_axis_duration_error_threshold", _ctypes.c_double),
        ("public_case", _ctypes.c_bool),
    ]


class _HalaSignalTemplateAssetContract(_ctypes.Structure):
    _fields_ = [
        ("template_id", _HalaContractIdArray),
        ("scenario", _HalaContractNameArray),
        ("workflow_id", _HalaContractIdArray),
        ("asset_path", _HalaContractPathArray),
        ("commitment", _ctypes.c_int32),
        ("reference_profile", _HalaContractIdArray),
    ]


class _HalaSignalExternalBridgePlan(_ctypes.Structure):
    _fields_ = [
        ("bridge_id", _HalaContractIdArray),
        ("active_bridge", _HalaContractPathArray),
        ("scope_count", _ctypes.c_int32),
        ("scope", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
        ("blocks_first_usable", _ctypes.c_bool),
        ("replacement_stage", _ctypes.c_int32),
        ("replacement_plan", _HalaContractPathArray),
        ("exit_condition", _HalaContractPathArray),
        ("commitment", _ctypes.c_int32),
    ]


class _HalaSignalCapabilityContract(_ctypes.Structure):
    _fields_ = [
        ("capability_id", _HalaContractIdArray),
        ("display_name", _HalaContractNameArray),
        ("commitment", _ctypes.c_int32),
        ("current_stage", _ctypes.c_int32),
        ("mainline_decision_stage", _ctypes.c_int32),
        ("disposition", _ctypes.c_int32),
        ("workflow_count", _ctypes.c_int32),
        ("workflows", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_WORKFLOW_MAX),
        ("evidence_asset_count", _ctypes.c_int32),
        ("evidence_assets", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
        ("integration_target_count", _ctypes.c_int32),
        ("integration_targets", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
    ]


class _HalaSignalRelationshipContract(_ctypes.Structure):
    _fields_ = [
        ("relationship_id", _HalaContractIdArray),
        ("counterpart_id", _HalaContractIdArray),
        ("relationship_type", _ctypes.c_int32),
        ("summary", _HalaContractSummaryArray),
        ("evidence_asset_count", _ctypes.c_int32),
        ("evidence_assets", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
    ]


class _HalaSignalDeliveryContract(_ctypes.Structure):
    _fields_ = [
        ("delivery_id", _HalaContractIdArray),
        ("category", _ctypes.c_int32),
        ("commitment", _ctypes.c_int32),
        ("asset_count", _ctypes.c_int32),
        ("asset_paths", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
        ("acceptance_gate_count", _ctypes.c_int32),
        ("acceptance_gates", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
        ("ready", _ctypes.c_bool),
        ("summary", _HalaContractSummaryArray),
    ]


class _HalaSignalUserRoleContract(_ctypes.Structure):
    _fields_ = [
        ("role_id", _HalaContractIdArray),
        ("display_name", _HalaContractNameArray),
        ("working_mode", _ctypes.c_int32),
        ("workflow_count", _ctypes.c_int32),
        ("workflows", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_WORKFLOW_MAX),
        ("capability_count", _ctypes.c_int32),
        ("required_capabilities", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX),
        ("evidence_asset_count", _ctypes.c_int32),
        ("evidence_assets", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
        ("summary", _HalaContractSummaryArray),
    ]


class _HalaSignalStageDeliverableContract(_ctypes.Structure):
    _fields_ = [
        ("deliverable_id", _HalaContractIdArray),
        ("category", _ctypes.c_int32),
        ("asset_path", _HalaContractPathArray),
        ("stage", _ctypes.c_int32),
        ("commitment", _ctypes.c_int32),
        ("audience_count", _ctypes.c_int32),
        ("audience", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_AUDIENCE_MAX),
    ]


class _HalaSignalAcceptanceThresholdProfile(_ctypes.Structure):
    _fields_ = [
        ("required_formal_objects", _ctypes.c_int32),
        ("required_workflows", _ctypes.c_int32),
        ("required_asset_routes", _ctypes.c_int32),
        ("roundtrip_relative_error", _ctypes.c_double),
        ("time_axis_duration_error_seconds", _ctypes.c_double),
        ("unit_scale_error", _ctypes.c_double),
        ("serialization_throughput_mb_s", _ctypes.c_double),
        ("metadata_build_ns", _ctypes.c_double),
        ("max_serialized_metadata_bytes", _ctypes.c_double),
        ("hardware_evaluation_lane_count", _ctypes.c_int32),
        ("hardware_evaluation_lanes", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
    ]


class _HalaSignalNativeContractSurface(_ctypes.Structure):
    _fields_ = [
        ("contract_id", _HalaContractIdArray),
        ("required_export_count", _ctypes.c_int32),
        ("required_exports", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_EXPORT_MAX),
        ("parity_section_count", _ctypes.c_int32),
        ("parity_sections", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SECTION_MAX),
        ("source_contract_file_count", _ctypes.c_int32),
        ("source_contract_files", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_SOURCE_FILE_MAX),
        ("rebuild_required_when_missing", _ctypes.c_bool),
        ("version_tag", _HalaContractIdArray),
    ]


class _HalaSignalFoundationIntegrityReport(_ctypes.Structure):
    _fields_ = [
        ("report_id", _HalaContractIdArray),
        ("passes", _ctypes.c_bool),
        ("checked_workflow_count", _ctypes.c_int32),
        ("checked_workflows", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_WORKFLOW_MAX),
        ("checked_native_contract_export_count", _ctypes.c_int32),
        ("checked_native_contract_exports", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_EXPORT_MAX),
        ("checked_native_parity_section_count", _ctypes.c_int32),
        ("checked_native_parity_sections", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SECTION_MAX),
        ("checked_shared_foundation_alignment_key_count", _ctypes.c_int32),
        ("checked_shared_foundation_alignment_keys", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_ALIGNMENT_MAX),
        ("checked_relationship_count", _ctypes.c_int32),
        ("checked_relationship_ids", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_RELATIONSHIP_MAX),
        ("checked_reference_profile_count", _ctypes.c_int32),
        ("checked_reference_profiles", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
        ("checked_delivery_category_count", _ctypes.c_int32),
        ("checked_delivery_categories", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX),
        ("checked_external_bridge_scope_count", _ctypes.c_int32),
        ("checked_external_bridge_scope", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
        ("checked_external_bridge_exit_condition_count", _ctypes.c_int32),
        ("checked_external_bridge_exit_conditions", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_WORKFLOW_MAX),
        ("checked_template_count", _ctypes.c_int32),
        ("required_formal_object_id_count", _ctypes.c_int32),
        ("required_formal_object_ids", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_OBJECT_MAX),
        ("required_asset_route_count", _ctypes.c_int32),
        ("required_asset_routes", _HalaContractPathArray * _HALA_SIGNAL_CONTRACT_ASSET_ROUTE_MAX),
        ("public_sample_case_id_count", _ctypes.c_int32),
        ("public_sample_case_ids", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_EVIDENCE_MAX),
        ("delivery_count", _ctypes.c_int32),
        ("stage_deliverable_count", _ctypes.c_int32),
        ("reference_profile_count", _ctypes.c_int32),
        ("integration_target_count", _ctypes.c_int32),
        ("version_tag", _HalaContractIdArray),
    ]


class _HalaSignalFirstUsableReadinessReport(_ctypes.Structure):
    _fields_ = [
        ("report_id", _HalaContractIdArray),
        ("current_stage", _ctypes.c_int32),
        ("target_stage", _ctypes.c_int32),
        ("target_stage_focus", _HalaContractPathArray),
        ("status", _HalaContractNameArray),
        ("foundation_integrity_passes", _ctypes.c_bool),
        ("acceptance_all_passed", _ctypes.c_bool),
        ("public_capability_count", _ctypes.c_int32),
        ("internal_validation_capability_count", _ctypes.c_int32),
        ("deliverable_count", _ctypes.c_int32),
        ("integration_target_count", _ctypes.c_int32),
        ("reference_profile_count", _ctypes.c_int32),
        ("hardware_evaluation_lane_count", _ctypes.c_int32),
        ("pending_promotion_capability_id_count", _ctypes.c_int32),
        ("pending_promotion_capability_ids", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX),
        ("blocking_bridge_id_count", _ctypes.c_int32),
        ("blocking_bridge_ids", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_SCOPE_MAX),
        ("missing_delivery_category_count", _ctypes.c_int32),
        ("missing_delivery_categories", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX),
        ("blocking_reason_count", _ctypes.c_int32),
        ("blocking_reasons", _HalaContractIdArray * _HALA_SIGNAL_CONTRACT_BLOCKING_REASON_MAX),
        ("version_tag", _HalaContractIdArray),
    ]


class _HalaArray(_ctypes.Structure):
    _fields_ = [
        ("data", _ctypes.c_void_p),
        ("shape", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("strides", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("ndim", _ctypes.c_int32),
        ("size", _ctypes.c_int64),
        ("dtype", _ctypes.c_int32),
        ("refcount", _ctypes.c_int32),
        ("flags", _ctypes.c_uint32),
        ("base", _ctypes.c_void_p),
    ]


class _HalaSampleSpec(_ctypes.Structure):
    _fields_ = [
        ("sample_rate", _ctypes.c_double),
        ("bit_depth", _ctypes.c_int32),
        ("dtype", _ctypes.c_int32),
        ("num_channels", _ctypes.c_int32),
        ("channel_layout", _ctypes.c_int32),
        ("endian", _ctypes.c_int32),
        ("nyquist_freq", _ctypes.c_double),
        ("sample_period", _ctypes.c_double),
    ]


class _HalaTimeAxis(_ctypes.Structure):
    _fields_ = [
        ("start_time", _ctypes.c_double),
        ("duration", _ctypes.c_double),
        ("num_samples", _ctypes.c_int64),
        ("timebase", _ctypes.c_int32),
        ("timestamp_precision", _ctypes.c_double),
        ("is_nonuniform", _ctypes.c_bool),
        ("nonuniform_timestamps", _c_double_p),
    ]


class _HalaUnitCard(_ctypes.Structure):
    _fields_ = [
        ("amp_unit", _ctypes.c_int32),
        ("time_unit", _ctypes.c_int32),
        ("freq_unit", _ctypes.c_int32),
        ("amp_scale", _ctypes.c_double),
        ("amp_offset", _ctypes.c_double),
        ("time_scale", _ctypes.c_double),
        ("freq_scale", _ctypes.c_double),
        ("custom_amp_label", _ctypes.c_char * 32),
        ("custom_time_label", _ctypes.c_char * 32),
        ("custom_freq_label", _ctypes.c_char * 32),
    ]


class _HalaSignal(_ctypes.Structure):
    _fields_ = [
        ("data", _ctypes.POINTER(_HalaArray)),
        ("spec", _HalaSampleSpec),
        ("time_axis", _HalaTimeAxis),
        ("units", _HalaUnitCard),
        ("domain", _ctypes.c_int32),
        ("name", _ctypes.c_char * _HALA_SIGNAL_NAME_MAX),
        ("created_at", _ctypes.c_int64),
        ("version", _ctypes.c_uint32),
        ("owned_timestamps", _c_double_p),
        ("refcount", _ctypes.c_int32),
    ]


_HalaSignalPtr = _ctypes.POINTER(_HalaSignal)


def _to_dptr(arr):
    """Ensure *arr* is a contiguous float64 array and return (c_double*, arr)."""
    arr = _np.ascontiguousarray(arr, dtype=_np.float64)
    return arr.ctypes.data_as(_c_double_p), arr


def _signal_native_lib():
    assessment = _select_signal_native_assessment("object")
    if assessment is None:
        return None
    lib = assessment.lib
    if getattr(lib, "_hala_signal_native_bridge_ready", False):
        return lib
    try:
        lib.hala_signal_acceptance_case_build.argtypes = [_ctypes.c_int32]
        lib.hala_signal_acceptance_case_build.restype = _HalaSignalPtr
        try:
            lib.hala_signal_acceptance_case_build_by_id.argtypes = [_ctypes.c_char_p]
            lib.hala_signal_acceptance_case_build_by_id.restype = _HalaSignalPtr
            lib._hala_signal_acceptance_case_build_by_id_ready = True
        except AttributeError:
            lib._hala_signal_acceptance_case_build_by_id_ready = False
        try:
            lib.hala_signal_load_wav_memory.argtypes = [_c_u8_p, _ctypes.c_size_t]
            lib.hala_signal_load_wav_memory.restype = _HalaSignalPtr
            lib._hala_signal_native_load_wav_memory_ready = True
        except AttributeError:
            lib._hala_signal_native_load_wav_memory_ready = False
        try:
            lib.hala_signal_load_wav_file.argtypes = [_ctypes.c_char_p]
            lib.hala_signal_load_wav_file.restype = _HalaSignalPtr
            lib._hala_signal_native_load_wav_file_ready = True
        except AttributeError:
            lib._hala_signal_native_load_wav_file_ready = False
        try:
            lib.hala_signal_stream_load_file.argtypes = [_ctypes.c_char_p]
            lib.hala_signal_stream_load_file.restype = _HalaSignalPtr
            lib._hala_signal_native_stream_load_file_ready = True
        except AttributeError:
            lib._hala_signal_native_stream_load_file_ready = False
        lib.hala_signal_destroy.argtypes = [_HalaSignalPtr]
        lib.hala_signal_destroy.restype = None
        lib.hala_signal_serialize.argtypes = [
            _HalaSignalPtr,
            _ctypes.POINTER(_c_u8_p),
            _ctypes.POINTER(_ctypes.c_size_t),
        ]
        lib.hala_signal_serialize.restype = _ctypes.c_int32
        lib.hala_signal_deserialize.argtypes = [_c_u8_p, _ctypes.c_size_t]
        lib.hala_signal_deserialize.restype = _HalaSignalPtr
        lib.hala_array_get_f64.argtypes = [_ctypes.POINTER(_HalaArray), _ctypes.c_int64]
        lib.hala_array_get_f64.restype = _ctypes.c_double
        lib.hala_free.argtypes = [_ctypes.c_void_p]
        lib.hala_free.restype = None
        lib._hala_signal_native_bridge_ready = True
    except AttributeError:
        return None
    return lib


def _require_signal_native_lib():
    lib = _signal_native_lib()
    if lib is None:
        raise RuntimeError(_signal_native_unavailable_message("bridge"))
    return lib


def _native_text(value):
    if value is None:
        return ""
    raw = value if isinstance(value, (bytes, bytearray)) else bytes(value)
    return raw.split(b"\0", 1)[0].decode("utf-8", "ignore")


def _native_name(mapping, value, default):
    return mapping.get(int(value), default)


def _native_string_sequence(buffer, count):
    limit = max(0, min(int(count), len(buffer)))
    return tuple(_native_text(buffer[index]) for index in range(limit))


def _native_float_sequence(buffer, count):
    limit = max(0, min(int(count), len(buffer)))
    return tuple(float(buffer[index]) for index in range(limit))


def _native_contract_status(status, operation):
    status = int(status)
    if status < 0:
        raise RuntimeError(f"{operation} failed with status {status}")


def _native_contract_sequence(count_fn, get_fn, struct_type, decoder):
    count = int(count_fn())
    items = []
    for index in range(max(0, count)):
        item = struct_type()
        _native_contract_status(get_fn(index, _ctypes.byref(item)), f"{get_fn.__name__}({index})")
        items.append(decoder(item))
    return tuple(items)


def _native_contract_lookup(items, attr_name: str, expected: str):
    expected = str(expected)
    for item in items:
        if getattr(item, attr_name) == expected:
            return item
    return None


def _configure_optional_contract_find(lib, function_name: str, struct_type) -> None:
    try:
        find_fn = getattr(lib, function_name)
    except AttributeError:
        setattr(lib, f"_{function_name}_ready", False)
        return
    find_fn.argtypes = [_ctypes.c_char_p, _ctypes.POINTER(struct_type)]
    find_fn.restype = _ctypes.c_int32
    setattr(lib, f"_{function_name}_ready", True)


def _native_contract_find(lib, function_name: str, struct_type, decoder, expected: str):
    if not getattr(lib, f"_{function_name}_ready", False):
        return None
    item = struct_type()
    status = int(getattr(lib, function_name)(str(expected).encode("utf-8"), _ctypes.byref(item)))
    if status < 0:
        return None
    return decoder(item)


def _native_string_table(count_fn, get_fn):
    count = int(count_fn())
    return tuple(_native_text(get_fn(index)) for index in range(max(0, count)))


def _signal_native_contract_lib():
    assessment = _select_signal_native_assessment("contract")
    if assessment is None:
        return None
    lib = assessment.lib
    if getattr(lib, "_hala_signal_native_contract_bridge_ready", False):
        return lib
    try:
        lib.hala_signal_schema_version.argtypes = []
        lib.hala_signal_schema_version.restype = _ctypes.c_uint32
        lib.hala_signal_wire_version.argtypes = []
        lib.hala_signal_wire_version.restype = _ctypes.c_uint32
        lib.hala_signal_version_tag.argtypes = []
        lib.hala_signal_version_tag.restype = _ctypes.c_char_p
        lib.hala_signal_result_object_pack_route.argtypes = []
        lib.hala_signal_result_object_pack_route.restype = _ctypes.c_char_p
        lib.hala_signal_spectrum_cache_pack_route.argtypes = []
        lib.hala_signal_spectrum_cache_pack_route.restype = _ctypes.c_char_p
        lib.hala_signal_audio_regression_pack_route.argtypes = []
        lib.hala_signal_audio_regression_pack_route.restype = _ctypes.c_char_p
        lib.hala_signal_acceptance_report_route.argtypes = []
        lib.hala_signal_acceptance_report_route.restype = _ctypes.c_char_p
        lib.hala_signal_performance_profile_route.argtypes = []
        lib.hala_signal_performance_profile_route.restype = _ctypes.c_char_p
        lib.hala_signal_foundation_manifest_route.argtypes = []
        lib.hala_signal_foundation_manifest_route.restype = _ctypes.c_char_p
        lib.hala_signal_workspace_entry_route.argtypes = []
        lib.hala_signal_workspace_entry_route.restype = _ctypes.c_char_p
        lib.hala_signal_task_scheduler_route.argtypes = []
        lib.hala_signal_task_scheduler_route.restype = _ctypes.c_char_p
        lib.hala_signal_project_space_route.argtypes = []
        lib.hala_signal_project_space_route.restype = _ctypes.c_char_p
        lib.hala_signal_foundation_stage.argtypes = []
        lib.hala_signal_foundation_stage.restype = _ctypes.c_int32

        lib.hala_signal_public_capability_count.argtypes = []
        lib.hala_signal_public_capability_count.restype = _ctypes.c_int32
        lib.hala_signal_public_capability.argtypes = [_ctypes.c_int32]
        lib.hala_signal_public_capability.restype = _ctypes.c_char_p

        lib.hala_signal_internal_validation_capability_count.argtypes = []
        lib.hala_signal_internal_validation_capability_count.restype = _ctypes.c_int32
        lib.hala_signal_internal_validation_capability.argtypes = [_ctypes.c_int32]
        lib.hala_signal_internal_validation_capability.restype = _ctypes.c_char_p

        lib.hala_signal_integration_target_count.argtypes = []
        lib.hala_signal_integration_target_count.restype = _ctypes.c_int32
        lib.hala_signal_integration_target.argtypes = [_ctypes.c_int32]
        lib.hala_signal_integration_target.restype = _ctypes.c_char_p

        lib.hala_signal_hardware_lane_count.argtypes = []
        lib.hala_signal_hardware_lane_count.restype = _ctypes.c_int32
        lib.hala_signal_hardware_lane.argtypes = [_ctypes.c_int32]
        lib.hala_signal_hardware_lane.restype = _ctypes.c_char_p

        lib.hala_signal_asset_path_count.argtypes = []
        lib.hala_signal_asset_path_count.restype = _ctypes.c_int32
        lib.hala_signal_asset_path.argtypes = [_ctypes.c_int32]
        lib.hala_signal_asset_path.restype = _ctypes.c_char_p

        lib.hala_signal_reference_profile_count.argtypes = []
        lib.hala_signal_reference_profile_count.restype = _ctypes.c_int32
        lib.hala_signal_reference_profile.argtypes = [_ctypes.c_int32]
        lib.hala_signal_reference_profile.restype = _ctypes.c_char_p

        lib.hala_signal_shared_foundation_alignment_count.argtypes = []
        lib.hala_signal_shared_foundation_alignment_count.restype = _ctypes.c_int32
        lib.hala_signal_shared_foundation_alignment_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalSharedFoundationAlignment),
        ]
        lib.hala_signal_shared_foundation_alignment_get.restype = _ctypes.c_int32

        lib.hala_signal_formal_object_count.argtypes = []
        lib.hala_signal_formal_object_count.restype = _ctypes.c_int32
        lib.hala_signal_formal_object_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalFormalObjectContract),
        ]
        lib.hala_signal_formal_object_get.restype = _ctypes.c_int32

        lib.hala_signal_workflow_contract_count.argtypes = []
        lib.hala_signal_workflow_contract_count.restype = _ctypes.c_int32
        lib.hala_signal_workflow_contract_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalWorkflowContract),
        ]
        lib.hala_signal_workflow_contract_get.restype = _ctypes.c_int32

        lib.hala_signal_acceptance_gate_count.argtypes = []
        lib.hala_signal_acceptance_gate_count.restype = _ctypes.c_int32
        lib.hala_signal_acceptance_gate_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalAcceptanceGateContract),
        ]
        lib.hala_signal_acceptance_gate_get.restype = _ctypes.c_int32

        lib.hala_signal_acceptance_case_count.argtypes = []
        lib.hala_signal_acceptance_case_count.restype = _ctypes.c_int32
        lib.hala_signal_acceptance_case_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalAcceptanceCaseContract),
        ]
        lib.hala_signal_acceptance_case_get.restype = _ctypes.c_int32

        lib.hala_signal_template_asset_count.argtypes = []
        lib.hala_signal_template_asset_count.restype = _ctypes.c_int32
        lib.hala_signal_template_asset_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalTemplateAssetContract),
        ]
        lib.hala_signal_template_asset_get.restype = _ctypes.c_int32

        lib.hala_signal_stage_deliverable_count.argtypes = []
        lib.hala_signal_stage_deliverable_count.restype = _ctypes.c_int32
        lib.hala_signal_stage_deliverable_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalStageDeliverableContract),
        ]
        lib.hala_signal_stage_deliverable_get.restype = _ctypes.c_int32

        lib.hala_signal_capability_contract_count.argtypes = []
        lib.hala_signal_capability_contract_count.restype = _ctypes.c_int32
        lib.hala_signal_capability_contract_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalCapabilityContract),
        ]
        lib.hala_signal_capability_contract_get.restype = _ctypes.c_int32
        _configure_optional_contract_find(
            lib,
            "hala_signal_capability_contract_find",
            _HalaSignalCapabilityContract,
        )

        lib.hala_signal_relationship_contract_count.argtypes = []
        lib.hala_signal_relationship_contract_count.restype = _ctypes.c_int32
        lib.hala_signal_relationship_contract_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalRelationshipContract),
        ]
        lib.hala_signal_relationship_contract_get.restype = _ctypes.c_int32
        _configure_optional_contract_find(
            lib,
            "hala_signal_relationship_contract_find",
            _HalaSignalRelationshipContract,
        )

        lib.hala_signal_delivery_contract_count.argtypes = []
        lib.hala_signal_delivery_contract_count.restype = _ctypes.c_int32
        lib.hala_signal_delivery_contract_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalDeliveryContract),
        ]
        lib.hala_signal_delivery_contract_get.restype = _ctypes.c_int32
        _configure_optional_contract_find(
            lib,
            "hala_signal_delivery_contract_find",
            _HalaSignalDeliveryContract,
        )

        lib.hala_signal_user_role_contract_count.argtypes = []
        lib.hala_signal_user_role_contract_count.restype = _ctypes.c_int32
        lib.hala_signal_user_role_contract_get.argtypes = [
            _ctypes.c_int32,
            _ctypes.POINTER(_HalaSignalUserRoleContract),
        ]
        lib.hala_signal_user_role_contract_get.restype = _ctypes.c_int32
        _configure_optional_contract_find(
            lib,
            "hala_signal_user_role_contract_find",
            _HalaSignalUserRoleContract,
        )

        lib.hala_signal_acceptance_threshold_profile_get.argtypes = [
            _ctypes.POINTER(_HalaSignalAcceptanceThresholdProfile),
        ]
        lib.hala_signal_acceptance_threshold_profile_get.restype = _ctypes.c_int32

        lib.hala_signal_external_bridge_plan_get.argtypes = [
            _ctypes.POINTER(_HalaSignalExternalBridgePlan),
        ]
        lib.hala_signal_external_bridge_plan_get.restype = _ctypes.c_int32

        lib.hala_signal_native_contract_surface_get.argtypes = [
            _ctypes.POINTER(_HalaSignalNativeContractSurface),
        ]
        lib.hala_signal_native_contract_surface_get.restype = _ctypes.c_int32

        lib.hala_signal_foundation_integrity_report_get.argtypes = [
            _ctypes.POINTER(_HalaSignalFoundationIntegrityReport),
        ]
        lib.hala_signal_foundation_integrity_report_get.restype = _ctypes.c_int32

        lib.hala_signal_first_usable_readiness_report_get.argtypes = [
            _ctypes.POINTER(_HalaSignalFirstUsableReadinessReport),
        ]
        lib.hala_signal_first_usable_readiness_report_get.restype = _ctypes.c_int32

        lib._hala_signal_native_contract_bridge_ready = True
    except AttributeError:
        return None
    return lib


def _require_signal_native_contract_lib():
    lib = _signal_native_contract_lib()
    if lib is None:
        raise RuntimeError(_signal_native_unavailable_message("contract bridge"))
    return lib


def _signal_case_with_identity(case_id_or_index):
    cases = signal_acceptance_suite()
    if isinstance(case_id_or_index, SignalAcceptanceCase):
        for index, case in enumerate(cases):
            if case.case_id == case_id_or_index.case_id:
                return index, case.case_id, case
        raise KeyError(f"unknown signal acceptance case: {case_id_or_index.case_id}")
    if isinstance(case_id_or_index, (int, _np.integer)):
        index = int(case_id_or_index)
        if index < 0 or index >= len(cases):
            raise IndexError(f"signal acceptance case index out of range: {index}")
        return index, cases[index].case_id, cases[index]
    case = _signal_foundation_mod.signal_acceptance_case_for_asset(case_id_or_index)
    for index, candidate in enumerate(cases):
        if candidate.case_id == case.case_id:
            return index, case.case_id, case
    raise KeyError(f"unknown signal acceptance case: {case.case_id}")


def _signal_native_acceptance_case_build(lib, *, case_id, index):
    if getattr(lib, "_hala_signal_acceptance_case_build_by_id_ready", False):
        handle = lib.hala_signal_acceptance_case_build_by_id(str(case_id).encode("utf-8"))
        if bool(handle):
            return handle
    return lib.hala_signal_acceptance_case_build(int(index))


def _signal_native_require_loader(lib, readiness_flag, operation):
    if not getattr(lib, readiness_flag, False):
        raise RuntimeError(f"HaLa signal native {operation} is unavailable in the current process")


def _signal_native_path_bytes(path, *, label):
    if path is None:
        raise TypeError(f"{label} must not be None")
    resolved = fspath(path)
    if isinstance(resolved, bytes):
        raw = resolved
    else:
        raw = str(resolved).encode("utf-8")
    if not raw:
        raise ValueError(f"{label} must not be empty")
    return raw


def _signal_native_blob(blob, *, label):
    if blob is None:
        raise TypeError(f"{label} must not be None")
    try:
        raw = bytes(blob)
    except TypeError as exc:
        raise TypeError(f"{label} must be bytes-like") from exc
    if not raw:
        raise ValueError(f"{label} must not be empty")
    return raw


def _signal_native_take_object(handle, lib, *, source_kind, operation):
    if not bool(handle):
        raise RuntimeError(f"{operation} failed")
    try:
        return _signal_native_to_python_object(handle, source_kind=source_kind)
    finally:
        lib.hala_signal_destroy(handle)


def _snapshot_extent(value):
    if isinstance(value, dict):
        return len(value)
    if isinstance(value, (tuple, list)):
        return len(value)
    return 1


def _native_formal_object_contract(item):
    return {
        "object_id": _native_text(item.object_id),
        "display_name": _native_text(item.display_name),
        "asset_path": _native_text(item.asset_path),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            item.commitment,
            SignalCommitmentLevel.PUBLIC_MAINLINE.value,
        ),
        "required_by_workflows": _native_string_sequence(item.required_workflows, item.required_workflow_count),
        "integration_targets": _native_string_sequence(item.integration_targets, item.integration_target_count),
    }


def _native_workflow_contract(item):
    return {
        "workflow_id": _native_text(item.workflow_id),
        "display_name": _native_text(item.display_name),
        "required_objects": _native_string_sequence(item.required_objects, item.required_object_count),
        "outputs": _native_string_sequence(item.outputs, item.output_count),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            item.commitment,
            SignalCommitmentLevel.PUBLIC_MAINLINE.value,
        ),
        "reference_profile": _native_text(item.reference_profile),
    }


def _native_acceptance_gate_contract(item):
    return {
        "gate_id": _native_text(item.gate_id),
        "dimension": _native_name(
            _HALA_SIGNAL_GATE_DIMENSION_NAMES,
            item.dimension,
            SignalGateDimension.FUNCTIONAL_COMPLETENESS.value,
        ),
        "metric_id": _native_text(item.metric_id),
        "comparator": _native_text(item.comparator),
        "threshold": float(item.threshold),
        "unit": _native_text(item.unit),
        "evidence_assets": _native_string_sequence(item.evidence_assets, item.evidence_asset_count),
    }


def _native_acceptance_case_contract(item):
    thresholds = {"roundtrip_relative_error": float(item.roundtrip_relative_error_threshold)}
    if float(item.time_axis_duration_error_threshold) > 0.0:
        thresholds["time_axis_duration_error_seconds"] = float(item.time_axis_duration_error_threshold)
    return {
        "case_id": _native_text(item.case_id),
        "stage": SignalStage.FOUNDATION_FREEZE.value,
        "scenario": _native_text(item.scenario),
        "sample_rate": float(item.sample_rate),
        "samples": _native_float_sequence(item.samples, item.sample_count),
        "domain": _native_text(item.domain),
        "channel_layout": _native_text(item.channel_layout),
        "num_channels": int(item.num_channels),
        "amplitude_unit": _native_text(item.amplitude_unit),
        "timebase": _native_text(item.timebase),
        "expected_tags": _native_string_sequence(item.expected_tags, item.expected_tag_count),
        "thresholds": thresholds,
        "workflow_lanes": _native_string_sequence(item.workflow_lanes, item.workflow_lane_count),
        "public": bool(item.public_case),
        "timestamps": _native_float_sequence(item.timestamps, item.timestamp_count),
    }


def _native_template_asset_contract(item):
    return {
        "template_id": _native_text(item.template_id),
        "scenario": _native_text(item.scenario),
        "workflow_id": _native_text(item.workflow_id),
        "asset_path": _native_text(item.asset_path),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            item.commitment,
            SignalCommitmentLevel.PUBLIC_MAINLINE.value,
        ),
        "reference_profile": _native_text(item.reference_profile),
    }


def _native_shared_foundation_alignment(item):
    return {
        "alignment_key": _native_text(item.alignment_key),
        "alignment_value": _native_text(item.alignment_value),
    }


def _native_capability_contract(item):
    return {
        "capability_id": _native_text(item.capability_id),
        "display_name": _native_text(item.display_name),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            item.commitment,
            SignalCommitmentLevel.PUBLIC_MAINLINE.value,
        ),
        "current_stage": _native_name(
            _HALA_SIGNAL_STAGE_NAMES,
            item.current_stage,
            SignalStage.FOUNDATION_FREEZE.value,
        ),
        "mainline_decision_stage": _native_name(
            _HALA_SIGNAL_STAGE_NAMES,
            item.mainline_decision_stage,
            SignalStage.FOUNDATION_FREEZE.value,
        ),
        "disposition": _native_name(
            _HALA_SIGNAL_DISPOSITION_NAMES,
            item.disposition,
            SignalCapabilityDisposition.FROZEN_PUBLIC.value,
        ),
        "served_workflows": _native_string_sequence(item.workflows, item.workflow_count),
        "evidence_assets": _native_string_sequence(item.evidence_assets, item.evidence_asset_count),
        "integration_targets": _native_string_sequence(item.integration_targets, item.integration_target_count),
    }


def _native_relationship_contract(item):
    return {
        "relationship_id": _native_text(item.relationship_id),
        "counterpart_id": _native_text(item.counterpart_id),
        "relationship_type": _native_name(
            _HALA_SIGNAL_RELATIONSHIP_NAMES,
            item.relationship_type,
            SignalRelationshipType.DIRECT_WORKFLOW_SERVICE.value,
        ),
        "summary": _native_text(item.summary),
        "evidence_assets": _native_string_sequence(item.evidence_assets, item.evidence_asset_count),
    }


def _native_delivery_contract(item):
    return {
        "delivery_id": _native_text(item.delivery_id),
        "category": _native_name(
            _HALA_SIGNAL_DELIVERY_NAMES,
            item.category,
            SignalDeliveryCategory.FUNCTIONALITY.value,
        ),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            item.commitment,
            SignalCommitmentLevel.PUBLIC_MAINLINE.value,
        ),
        "asset_paths": _native_string_sequence(item.asset_paths, item.asset_count),
        "acceptance_gates": _native_string_sequence(item.acceptance_gates, item.acceptance_gate_count),
        "ready": bool(item.ready),
        "summary": _native_text(item.summary),
    }


def _native_user_role_contract(item):
    return {
        "role_id": _native_text(item.role_id),
        "display_name": _native_text(item.display_name),
        "working_mode": _native_name(
            _HALA_SIGNAL_USER_ROLE_MODE_NAMES,
            item.working_mode,
            SignalUserRoleMode.CONTRACT_AUTHORING.value,
        ),
        "served_workflows": _native_string_sequence(item.workflows, item.workflow_count),
        "required_capabilities": _native_string_sequence(item.required_capabilities, item.capability_count),
        "evidence_assets": _native_string_sequence(item.evidence_assets, item.evidence_asset_count),
        "summary": _native_text(item.summary),
    }


def _native_stage_deliverable_contract(item):
    return {
        "deliverable_id": _native_text(item.deliverable_id),
        "category": _native_name(
            _HALA_SIGNAL_DELIVERY_NAMES,
            item.category,
            SignalDeliveryCategory.FUNCTIONALITY.value,
        ),
        "asset_path": _native_text(item.asset_path),
        "stage": _native_name(
            _HALA_SIGNAL_STAGE_NAMES,
            item.stage,
            SignalStage.FOUNDATION_FREEZE.value,
        ),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            item.commitment,
            SignalCommitmentLevel.PUBLIC_MAINLINE.value,
        ),
        "audience": _native_string_sequence(item.audience, item.audience_count),
    }


def _native_acceptance_threshold_profile(profile):
    return {
        "required_formal_objects": int(profile.required_formal_objects),
        "required_workflows": int(profile.required_workflows),
        "required_asset_routes": int(profile.required_asset_routes),
        "roundtrip_relative_error": float(profile.roundtrip_relative_error),
        "time_axis_duration_error_seconds": float(profile.time_axis_duration_error_seconds),
        "unit_scale_error": float(profile.unit_scale_error),
        "serialization_throughput_mb_s": float(profile.serialization_throughput_mb_s),
        "metadata_build_ns": float(profile.metadata_build_ns),
        "max_serialized_metadata_bytes": float(profile.max_serialized_metadata_bytes),
        "hardware_evaluation_lanes": _native_string_sequence(
            profile.hardware_evaluation_lanes,
            profile.hardware_evaluation_lane_count,
        ),
    }


def _native_external_bridge_plan(plan):
    return {
        "bridge_id": _native_text(plan.bridge_id),
        "active_bridge": _native_text(plan.active_bridge),
        "scope": _native_string_sequence(plan.scope, plan.scope_count),
        "blocks_first_usable": bool(plan.blocks_first_usable),
        "replacement_stage": _native_name(
            _HALA_SIGNAL_STAGE_NAMES,
            plan.replacement_stage,
            SignalStage.FIRST_USABLE.value,
        ),
        "replacement_plan": _native_text(plan.replacement_plan),
        "exit_conditions": (
            _native_text(plan.exit_condition),
            "native_signal_result_object_pack_roundtrip",
        ),
        "commitment": _native_name(
            _HALA_SIGNAL_COMMITMENT_NAMES,
            plan.commitment,
            SignalCommitmentLevel.INTERNAL_VALIDATION.value,
        ),
    }


def _native_acceptance_threshold_profile_typed(profile) -> SignalAcceptanceThresholdProfile:
    return SignalAcceptanceThresholdProfile(**_native_acceptance_threshold_profile(profile))


def _native_shared_foundation_alignment_typed(item) -> SignalSharedFoundationAlignment:
    return SignalSharedFoundationAlignment(**_native_shared_foundation_alignment(item))


def _native_formal_object_contract_typed(item) -> SignalFormalObject:
    data = _native_formal_object_contract(item)
    return SignalFormalObject(
        object_id=data["object_id"],
        display_name=data["display_name"],
        asset_path=data["asset_path"],
        commitment=SignalCommitmentLevel(data["commitment"]),
        required_by_workflows=tuple(data["required_by_workflows"]),
        integration_targets=tuple(data["integration_targets"]),
    )


def _native_workflow_contract_typed(item) -> SignalWorkflowContract:
    data = _native_workflow_contract(item)
    return SignalWorkflowContract(
        workflow_id=data["workflow_id"],
        display_name=data["display_name"],
        required_objects=tuple(data["required_objects"]),
        outputs=tuple(data["outputs"]),
        commitment=SignalCommitmentLevel(data["commitment"]),
        reference_profile=data["reference_profile"],
    )


def _native_acceptance_gate_contract_typed(item) -> SignalAcceptanceGate:
    data = _native_acceptance_gate_contract(item)
    return SignalAcceptanceGate(
        gate_id=data["gate_id"],
        dimension=SignalGateDimension(data["dimension"]),
        metric_id=data["metric_id"],
        comparator=data["comparator"],
        threshold=float(data["threshold"]),
        unit=data["unit"],
        evidence_assets=tuple(data["evidence_assets"]),
    )


def _native_acceptance_case_contract_typed(item) -> SignalAcceptanceCase:
    data = _native_acceptance_case_contract(item)
    return SignalAcceptanceCase(
        case_id=data["case_id"],
        stage=data["stage"],
        scenario=data["scenario"],
        sample_rate=float(data["sample_rate"]),
        samples=tuple(data["samples"]),
        domain=data["domain"],
        channel_layout=data["channel_layout"],
        num_channels=int(data["num_channels"]),
        amplitude_unit=data["amplitude_unit"],
        timebase=data["timebase"],
        expected_tags=tuple(data["expected_tags"]),
        thresholds=dict(data["thresholds"]),
        workflow_lanes=tuple(data["workflow_lanes"]),
        public=bool(data["public"]),
        timestamps=tuple(data["timestamps"]),
    )


def _native_template_asset_contract_typed(item) -> SignalTemplateAsset:
    data = _native_template_asset_contract(item)
    return SignalTemplateAsset(
        template_id=data["template_id"],
        scenario=data["scenario"],
        workflow_id=data["workflow_id"],
        asset_path=data["asset_path"],
        commitment=SignalCommitmentLevel(data["commitment"]),
        reference_profile=data["reference_profile"],
    )


def _native_capability_contract_typed(item) -> SignalCapabilityCommitment:
    data = _native_capability_contract(item)
    return SignalCapabilityCommitment(
        capability_id=data["capability_id"],
        display_name=data["display_name"],
        commitment=SignalCommitmentLevel(data["commitment"]),
        current_stage=SignalStage(data["current_stage"]),
        mainline_decision_stage=SignalStage(data["mainline_decision_stage"]),
        disposition=SignalCapabilityDisposition(data["disposition"]),
        served_workflows=tuple(data["served_workflows"]),
        evidence_assets=tuple(data["evidence_assets"]),
        integration_targets=tuple(data["integration_targets"]),
    )


def _native_relationship_contract_typed(item) -> SignalRelationshipContract:
    data = _native_relationship_contract(item)
    return SignalRelationshipContract(
        relationship_id=data["relationship_id"],
        counterpart_id=data["counterpart_id"],
        relationship_type=SignalRelationshipType(data["relationship_type"]),
        summary=data["summary"],
        evidence_assets=tuple(data["evidence_assets"]),
    )


def _native_delivery_contract_typed(item) -> SignalDeliveryChecklistItem:
    data = _native_delivery_contract(item)
    return SignalDeliveryChecklistItem(
        delivery_id=data["delivery_id"],
        category=SignalDeliveryCategory(data["category"]),
        commitment=SignalCommitmentLevel(data["commitment"]),
        asset_paths=tuple(data["asset_paths"]),
        acceptance_gates=tuple(data["acceptance_gates"]),
        ready=bool(data["ready"]),
        summary=data["summary"],
    )


def _native_user_role_contract_typed(item) -> SignalUserRoleProfile:
    data = _native_user_role_contract(item)
    return SignalUserRoleProfile(
        role_id=data["role_id"],
        display_name=data["display_name"],
        working_mode=SignalUserRoleMode(data["working_mode"]),
        served_workflows=tuple(data["served_workflows"]),
        required_capabilities=tuple(data["required_capabilities"]),
        evidence_assets=tuple(data["evidence_assets"]),
        summary=data["summary"],
    )


def _native_stage_deliverable_contract_typed(item) -> SignalStageDeliverable:
    data = _native_stage_deliverable_contract(item)
    return SignalStageDeliverable(
        deliverable_id=data["deliverable_id"],
        category=SignalDeliveryCategory(data["category"]),
        asset_path=data["asset_path"],
        stage=SignalStage(data["stage"]),
        commitment=SignalCommitmentLevel(data["commitment"]),
        audience=tuple(data["audience"]),
    )


def _native_external_bridge_plan_typed(plan) -> SignalExternalBridgePlan:
    data = _native_external_bridge_plan(plan)
    return SignalExternalBridgePlan(
        bridge_id=data["bridge_id"],
        active_bridge=data["active_bridge"],
        scope=tuple(data["scope"]),
        blocks_first_usable=bool(data["blocks_first_usable"]),
        replacement_stage=SignalStage(data["replacement_stage"]),
        replacement_plan=data["replacement_plan"],
        exit_conditions=tuple(data["exit_conditions"]),
        commitment=SignalCommitmentLevel(data["commitment"]),
        diagnostics=signal_external_bridge_plan().diagnostics,
    )


def _native_asset_route_surface(lib) -> SignalNativeAssetRouteSurface:
    frozen_surface = signal_native_asset_route_surface()
    formal_object_routes = {
        item.object_id: item.asset_path
        for item in signal_native_formal_objects_from_abi()
    }
    return SignalNativeAssetRouteSurface(
        surface_id=frozen_surface.surface_id,
        wire_version=int(lib.hala_signal_wire_version()),
        result_object_pack_route=_native_text(lib.hala_signal_result_object_pack_route()),
        spectrum_cache_pack_route=_native_text(lib.hala_signal_spectrum_cache_pack_route()),
        audio_regression_pack_route=_native_text(lib.hala_signal_audio_regression_pack_route()),
        acceptance_report_route=_native_text(lib.hala_signal_acceptance_report_route()),
        performance_profile_route=_native_text(lib.hala_signal_performance_profile_route()),
        foundation_manifest_route=_native_text(lib.hala_signal_foundation_manifest_route()),
        workspace_entry_route=_native_text(lib.hala_signal_workspace_entry_route()),
        task_scheduler_route=_native_text(lib.hala_signal_task_scheduler_route()),
        project_space_route=_native_text(lib.hala_signal_project_space_route()),
        formal_object_routes=formal_object_routes,
        diagnostics=frozen_surface.diagnostics,
        version_tag=_native_text(lib.hala_signal_version_tag()) or HALA_SIGNAL_OBJECT_VERSION_TAG,
    )


def _native_contract_surface(surface):
    return SignalNativeContractSurface(
        contract_id=_native_text(surface.contract_id),
        required_exports=_native_string_sequence(surface.required_exports, surface.required_export_count),
        parity_sections=_native_string_sequence(surface.parity_sections, surface.parity_section_count),
        source_contract_files=_native_string_sequence(
            surface.source_contract_files,
            surface.source_contract_file_count,
        ),
        rebuild_required_when_missing=bool(surface.rebuild_required_when_missing),
        diagnostics=signal_native_contract_surface().diagnostics,
        version_tag=_native_text(surface.version_tag) or HALA_SIGNAL_OBJECT_VERSION_TAG,
    )


def _native_foundation_integrity_report(report):
    native_snapshot = _signal_foundation_mod._plain_value(signal_native_foundation_snapshot())
    shipped_snapshot = _signal_foundation_mod._plain_value(_shipped_signal_foundation_snapshot())
    source_snapshot = _signal_foundation_mod._plain_value(signal_native_source_contract_snapshot())
    native_surface = signal_native_contract_surface_from_abi()
    issues = ()
    if not bool(report.passes):
        issues = (
            DiagnosticRecord(
                code="HALA_SIGNAL_NATIVE_FOUNDATION_INTEGRITY_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="native signal foundation integrity report marked the frozen foundation packet as inconsistent",
                context={},
            ),
        )
    shared_alignment_keys = tuple(
        sorted(item["alignment_key"] for item in native_snapshot.get("shared_foundation_alignment", ()))
    )
    relationship_ids = tuple(
        item["relationship_id"] for item in native_snapshot.get("relationship_contracts", ())
    )
    delivery_categories = tuple(
        dict.fromkeys(item["category"] for item in native_snapshot.get("delivery_checklist", ()))
    )
    public_sample_case_ids = tuple(
        item["case_id"]
        for item in native_snapshot.get("acceptance_cases", ())
        if item.get("public", False)
    )
    native_source_mismatched_sections = tuple(
        section
        for section in source_snapshot
        if shipped_snapshot.get(section) != source_snapshot.get(section)
    )
    return SignalFoundationIntegrityReport(
        report_id=_native_text(report.report_id),
        passes=bool(report.passes),
        issues=issues,
        checked_workflows=_native_string_sequence(report.checked_workflows, report.checked_workflow_count),
        checked_native_contract_exports=native_surface.required_exports,
        checked_native_parity_sections=native_surface.parity_sections,
        checked_native_source_contract_files=native_surface.source_contract_files,
        checked_native_source_snapshot_sections=tuple(source_snapshot),
        native_source_mismatched_sections=native_source_mismatched_sections,
        checked_shared_foundation_alignment_keys=shared_alignment_keys,
        checked_relationship_ids=relationship_ids,
        checked_reference_profiles=tuple(native_snapshot.get("reference_profiles", ())),
        checked_delivery_categories=delivery_categories,
        checked_external_bridge_scope=tuple(
            native_snapshot.get("external_bridge_plan", {}).get("scope", ())
        ),
        checked_external_bridge_exit_conditions=tuple(
            native_snapshot.get("external_bridge_plan", {}).get("exit_conditions", ())
        ),
        checked_template_count=int(report.checked_template_count),
        required_formal_object_ids=tuple(
            item["object_id"] for item in native_snapshot.get("formal_objects", ())
        ),
        required_asset_routes=tuple(native_snapshot.get("asset_paths", ())),
        public_sample_case_ids=public_sample_case_ids,
        delivery_count=int(report.delivery_count),
        stage_deliverable_count=int(report.stage_deliverable_count),
        reference_profile_count=int(report.reference_profile_count),
        integration_target_count=int(report.integration_target_count),
        version_tag=_native_text(report.version_tag) or HALA_SIGNAL_OBJECT_VERSION_TAG,
    )


def _native_first_usable_readiness_report(report):
    return SignalFirstUsableReadinessReport(
        report_id=_native_text(report.report_id),
        current_stage=SignalStage(
            _native_name(
                _HALA_SIGNAL_STAGE_NAMES,
                report.current_stage,
                SignalStage.FOUNDATION_FREEZE.value,
            )
        ),
        target_stage=SignalStage(
            _native_name(
                _HALA_SIGNAL_STAGE_NAMES,
                report.target_stage,
                SignalStage.FIRST_USABLE.value,
            )
        ),
        target_stage_focus=_native_text(report.target_stage_focus),
        status=_native_text(report.status),
        foundation_integrity_passes=bool(report.foundation_integrity_passes),
        acceptance_all_passed=bool(report.acceptance_all_passed),
        public_capability_count=int(report.public_capability_count),
        internal_validation_capability_count=int(report.internal_validation_capability_count),
        deliverable_count=int(report.deliverable_count),
        integration_target_count=int(report.integration_target_count),
        reference_profile_count=int(report.reference_profile_count),
        hardware_evaluation_lane_count=int(report.hardware_evaluation_lane_count),
        pending_promotion_capability_ids=_native_string_sequence(
            report.pending_promotion_capability_ids,
            report.pending_promotion_capability_id_count,
        ),
        blocking_bridge_ids=_native_string_sequence(
            report.blocking_bridge_ids,
            report.blocking_bridge_id_count,
        ),
        missing_delivery_categories=_native_string_sequence(
            report.missing_delivery_categories,
            report.missing_delivery_category_count,
        ),
        blocking_reasons=_native_string_sequence(
            report.blocking_reasons,
            report.blocking_reason_count,
        ),
        version_tag=_native_text(report.version_tag) or HALA_SIGNAL_OBJECT_VERSION_TAG,
    )


def _shipped_signal_foundation_snapshot():
    packet = signal_foundation_packet()
    return {
        "schema_version": HALA_SIGNAL_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_SIGNAL_OBJECT_VERSION_TAG,
        "stage": packet.stage.value,
        "native_asset_route_surface": _signal_foundation_mod._plain_value(signal_native_asset_route_surface()),
        "public_capabilities": tuple(packet.public_capabilities),
        "internal_validation_capabilities": tuple(packet.internal_validation_capabilities),
        "integration_targets": tuple(packet.integration_targets),
        "hardware_evaluation_lanes": tuple(packet.hardware_evaluation_lanes),
        "asset_paths": tuple(packet.asset_paths),
        "reference_profiles": tuple(packet.reference_profiles),
        "formal_objects": tuple(
            {
                "object_id": item.object_id,
                "display_name": item.display_name,
                "asset_path": item.asset_path,
                "commitment": item.commitment.value,
                "required_by_workflows": tuple(item.required_by_workflows),
                "integration_targets": tuple(item.integration_targets),
            }
            for item in packet.formal_objects
        ),
        "workflows": tuple(item.to_dict() for item in packet.workflows),
        "acceptance_gates": tuple(item.to_dict() for item in packet.acceptance_gates),
        "acceptance_cases": tuple(item.to_dict() for item in packet.acceptance_cases),
        "template_assets": tuple(item.to_dict() for item in packet.template_assets),
        "stage_deliverables": tuple(item.to_dict() for item in packet.stage_deliverables),
        "shared_foundation_alignment": tuple(item.to_dict() for item in signal_shared_foundation_alignment()),
        "capability_commitments": tuple(item.to_dict() for item in packet.capability_commitments),
        "relationship_contracts": tuple(item.to_dict() for item in packet.relationship_contracts),
        "delivery_checklist": tuple(item.to_dict() for item in packet.delivery_checklist),
        "user_role_profiles": tuple(item.to_dict() for item in packet.user_role_profiles),
        "acceptance_thresholds": dict(packet.acceptance_thresholds),
        "external_bridge_plan": {
            "bridge_id": packet.external_bridge_plan.bridge_id,
            "active_bridge": packet.external_bridge_plan.active_bridge,
            "scope": tuple(packet.external_bridge_plan.scope),
            "blocks_first_usable": bool(packet.external_bridge_plan.blocks_first_usable),
            "replacement_stage": packet.external_bridge_plan.replacement_stage.value,
            "replacement_plan": packet.external_bridge_plan.replacement_plan,
            "exit_conditions": tuple(packet.external_bridge_plan.exit_conditions),
            "commitment": packet.external_bridge_plan.commitment.value,
        },
    }


def signal_native_foundation_snapshot():
    """Load the frozen signal foundation contracts through the native C ABI."""
    lib = _require_signal_native_contract_lib()
    threshold_profile = _HalaSignalAcceptanceThresholdProfile()
    bridge_plan = _HalaSignalExternalBridgePlan()
    _native_contract_status(
        lib.hala_signal_acceptance_threshold_profile_get(_ctypes.byref(threshold_profile)),
        "hala_signal_acceptance_threshold_profile_get",
    )
    _native_contract_status(
        lib.hala_signal_external_bridge_plan_get(_ctypes.byref(bridge_plan)),
        "hala_signal_external_bridge_plan_get",
    )
    typed_threshold_profile = _native_acceptance_threshold_profile_typed(threshold_profile)
    typed_bridge_plan = _native_external_bridge_plan_typed(bridge_plan)
    snapshot = {
        "schema_version": int(lib.hala_signal_schema_version()),
        "version_tag": _native_text(lib.hala_signal_version_tag()),
        "stage": _native_name(
            _HALA_SIGNAL_STAGE_NAMES,
            lib.hala_signal_foundation_stage(),
            SignalStage.FOUNDATION_FREEZE.value,
        ),
        "native_asset_route_surface": _signal_foundation_mod._plain_value(
            signal_native_asset_route_surface_from_abi()
        ),
        "public_capabilities": _native_string_table(
            lib.hala_signal_public_capability_count,
            lib.hala_signal_public_capability,
        ),
        "internal_validation_capabilities": _native_string_table(
            lib.hala_signal_internal_validation_capability_count,
            lib.hala_signal_internal_validation_capability,
        ),
        "integration_targets": _native_string_table(
            lib.hala_signal_integration_target_count,
            lib.hala_signal_integration_target,
        ),
        "hardware_evaluation_lanes": _native_string_table(
            lib.hala_signal_hardware_lane_count,
            lib.hala_signal_hardware_lane,
        ),
        "asset_paths": _native_string_table(
            lib.hala_signal_asset_path_count,
            lib.hala_signal_asset_path,
        ),
        "reference_profiles": _native_string_table(
            lib.hala_signal_reference_profile_count,
            lib.hala_signal_reference_profile,
        ),
        "formal_objects": _native_contract_sequence(
            lib.hala_signal_formal_object_count,
            lib.hala_signal_formal_object_get,
            _HalaSignalFormalObjectContract,
            _native_formal_object_contract,
        ),
        "workflows": _native_contract_sequence(
            lib.hala_signal_workflow_contract_count,
            lib.hala_signal_workflow_contract_get,
            _HalaSignalWorkflowContract,
            _native_workflow_contract,
        ),
        "acceptance_gates": _native_contract_sequence(
            lib.hala_signal_acceptance_gate_count,
            lib.hala_signal_acceptance_gate_get,
            _HalaSignalAcceptanceGateContract,
            _native_acceptance_gate_contract,
        ),
        "acceptance_cases": _native_contract_sequence(
            lib.hala_signal_acceptance_case_count,
            lib.hala_signal_acceptance_case_get,
            _HalaSignalAcceptanceCaseContract,
            _native_acceptance_case_contract,
        ),
        "template_assets": _native_contract_sequence(
            lib.hala_signal_template_asset_count,
            lib.hala_signal_template_asset_get,
            _HalaSignalTemplateAssetContract,
            _native_template_asset_contract,
        ),
        "stage_deliverables": _native_contract_sequence(
            lib.hala_signal_stage_deliverable_count,
            lib.hala_signal_stage_deliverable_get,
            _HalaSignalStageDeliverableContract,
            lambda item: _native_stage_deliverable_contract_typed(item).to_dict(),
        ),
        "shared_foundation_alignment": _native_contract_sequence(
            lib.hala_signal_shared_foundation_alignment_count,
            lib.hala_signal_shared_foundation_alignment_get,
            _HalaSignalSharedFoundationAlignment,
            lambda item: _native_shared_foundation_alignment_typed(item).to_dict(),
        ),
        "capability_commitments": _native_contract_sequence(
            lib.hala_signal_capability_contract_count,
            lib.hala_signal_capability_contract_get,
            _HalaSignalCapabilityContract,
            _native_capability_contract,
        ),
        "relationship_contracts": _native_contract_sequence(
            lib.hala_signal_relationship_contract_count,
            lib.hala_signal_relationship_contract_get,
            _HalaSignalRelationshipContract,
            _native_relationship_contract,
        ),
        "delivery_checklist": _native_contract_sequence(
            lib.hala_signal_delivery_contract_count,
            lib.hala_signal_delivery_contract_get,
            _HalaSignalDeliveryContract,
            _native_delivery_contract,
        ),
        "user_role_profiles": _native_contract_sequence(
            lib.hala_signal_user_role_contract_count,
            lib.hala_signal_user_role_contract_get,
            _HalaSignalUserRoleContract,
            _native_user_role_contract,
        ),
        "acceptance_thresholds": typed_threshold_profile.to_dict(),
        "external_bridge_plan": {
            "bridge_id": typed_bridge_plan.bridge_id,
            "active_bridge": typed_bridge_plan.active_bridge,
            "scope": tuple(typed_bridge_plan.scope),
            "blocks_first_usable": bool(typed_bridge_plan.blocks_first_usable),
            "replacement_stage": typed_bridge_plan.replacement_stage.value,
            "replacement_plan": typed_bridge_plan.replacement_plan,
            "exit_conditions": tuple(typed_bridge_plan.exit_conditions),
            "commitment": typed_bridge_plan.commitment.value,
        },
    }
    return _signal_foundation_mod._plain_value(snapshot)


def signal_native_acceptance_threshold_profile_from_abi() -> SignalAcceptanceThresholdProfile:
    """Load the frozen signal acceptance thresholds through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    profile = _HalaSignalAcceptanceThresholdProfile()
    _native_contract_status(
        lib.hala_signal_acceptance_threshold_profile_get(_ctypes.byref(profile)),
        "hala_signal_acceptance_threshold_profile_get",
    )
    return _native_acceptance_threshold_profile_typed(profile)


def signal_native_asset_route_surface_from_abi() -> SignalNativeAssetRouteSurface:
    """Load the frozen native signal asset-route surface through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_asset_route_surface(lib)


def signal_native_external_bridge_plan_from_abi() -> SignalExternalBridgePlan:
    """Load the frozen signal external bridge plan through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    plan = _HalaSignalExternalBridgePlan()
    _native_contract_status(
        lib.hala_signal_external_bridge_plan_get(_ctypes.byref(plan)),
        "hala_signal_external_bridge_plan_get",
    )
    return _native_external_bridge_plan_typed(plan)


def signal_native_shared_foundation_alignment_from_abi() -> tuple[SignalSharedFoundationAlignment, ...]:
    """Load the frozen signal shared-foundation alignment entries through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_shared_foundation_alignment_count,
        lib.hala_signal_shared_foundation_alignment_get,
        _HalaSignalSharedFoundationAlignment,
        _native_shared_foundation_alignment_typed,
    )


def signal_native_formal_objects_from_abi() -> tuple[SignalFormalObject, ...]:
    """Load the frozen signal formal objects through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_formal_object_count,
        lib.hala_signal_formal_object_get,
        _HalaSignalFormalObjectContract,
        _native_formal_object_contract_typed,
    )


def signal_native_formal_object_from_abi(
    object_id: str,
) -> SignalFormalObject | None:
    """Look up one frozen signal formal object through the contract ABI."""
    return _native_contract_lookup(
        signal_native_formal_objects_from_abi(),
        "object_id",
        object_id,
    )


def signal_native_workflow_contracts_from_abi() -> tuple[SignalWorkflowContract, ...]:
    """Load the frozen signal workflow contracts through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_workflow_contract_count,
        lib.hala_signal_workflow_contract_get,
        _HalaSignalWorkflowContract,
        _native_workflow_contract_typed,
    )


def signal_native_workflow_contract_from_abi(
    workflow_id: str,
) -> SignalWorkflowContract | None:
    """Look up one frozen signal workflow contract through the contract ABI."""
    return _native_contract_lookup(
        signal_native_workflow_contracts_from_abi(),
        "workflow_id",
        workflow_id,
    )


def signal_native_acceptance_gates_from_abi() -> tuple[SignalAcceptanceGate, ...]:
    """Load the frozen signal acceptance gates through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_acceptance_gate_count,
        lib.hala_signal_acceptance_gate_get,
        _HalaSignalAcceptanceGateContract,
        _native_acceptance_gate_contract_typed,
    )


def signal_native_acceptance_gate_from_abi(
    gate_id: str,
) -> SignalAcceptanceGate | None:
    """Look up one frozen signal acceptance gate through the contract ABI."""
    return _native_contract_lookup(
        signal_native_acceptance_gates_from_abi(),
        "gate_id",
        gate_id,
    )


def signal_native_acceptance_cases_from_abi() -> tuple[SignalAcceptanceCase, ...]:
    """Load the frozen signal acceptance cases through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_acceptance_case_count,
        lib.hala_signal_acceptance_case_get,
        _HalaSignalAcceptanceCaseContract,
        _native_acceptance_case_contract_typed,
    )


def signal_native_acceptance_case_by_id_from_abi(
    case_id: str,
) -> SignalAcceptanceCase | None:
    """Look up one frozen signal acceptance case through the contract ABI."""
    return _native_contract_lookup(
        signal_native_acceptance_cases_from_abi(),
        "case_id",
        case_id,
    )


def signal_native_template_assets_from_abi() -> tuple[SignalTemplateAsset, ...]:
    """Load the frozen signal template assets through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_template_asset_count,
        lib.hala_signal_template_asset_get,
        _HalaSignalTemplateAssetContract,
        _native_template_asset_contract_typed,
    )


def signal_native_template_asset_from_abi(
    template_id: str,
) -> SignalTemplateAsset | None:
    """Look up one frozen signal template asset through the contract ABI."""
    return _native_contract_lookup(
        signal_native_template_assets_from_abi(),
        "template_id",
        template_id,
    )


def signal_native_stage_deliverables_from_abi() -> tuple[SignalStageDeliverable, ...]:
    """Load the frozen signal stage deliverables through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_stage_deliverable_count,
        lib.hala_signal_stage_deliverable_get,
        _HalaSignalStageDeliverableContract,
        _native_stage_deliverable_contract_typed,
    )


def signal_native_stage_deliverable_from_abi(
    deliverable_id: str,
) -> SignalStageDeliverable | None:
    """Look up one frozen signal stage deliverable through the contract ABI."""
    return _native_contract_lookup(
        signal_native_stage_deliverables_from_abi(),
        "deliverable_id",
        deliverable_id,
    )


def signal_native_capability_commitments_from_abi() -> tuple[SignalCapabilityCommitment, ...]:
    """Load the frozen signal capability commitments through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_capability_contract_count,
        lib.hala_signal_capability_contract_get,
        _HalaSignalCapabilityContract,
        _native_capability_contract_typed,
    )


def signal_native_capability_commitment_from_abi(
    capability_id: str,
) -> SignalCapabilityCommitment | None:
    """Look up one frozen signal capability commitment through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    item = _native_contract_find(
        lib,
        "hala_signal_capability_contract_find",
        _HalaSignalCapabilityContract,
        _native_capability_contract_typed,
        capability_id,
    )
    if item is not None:
        return item
    return _native_contract_lookup(
        signal_native_capability_commitments_from_abi(),
        "capability_id",
        capability_id,
    )


def signal_native_relationship_contracts_from_abi() -> tuple[SignalRelationshipContract, ...]:
    """Load the frozen signal relationship contracts through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_relationship_contract_count,
        lib.hala_signal_relationship_contract_get,
        _HalaSignalRelationshipContract,
        _native_relationship_contract_typed,
    )


def signal_native_relationship_contract_from_abi(
    relationship_id: str,
) -> SignalRelationshipContract | None:
    """Look up one frozen signal relationship contract through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    item = _native_contract_find(
        lib,
        "hala_signal_relationship_contract_find",
        _HalaSignalRelationshipContract,
        _native_relationship_contract_typed,
        relationship_id,
    )
    if item is not None:
        return item
    return _native_contract_lookup(
        signal_native_relationship_contracts_from_abi(),
        "relationship_id",
        relationship_id,
    )


def signal_native_delivery_checklist_from_abi() -> tuple[SignalDeliveryChecklistItem, ...]:
    """Load the frozen signal delivery checklist through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_delivery_contract_count,
        lib.hala_signal_delivery_contract_get,
        _HalaSignalDeliveryContract,
        _native_delivery_contract_typed,
    )


def signal_native_delivery_checklist_item_from_abi(
    delivery_id: str,
) -> SignalDeliveryChecklistItem | None:
    """Look up one frozen signal delivery checklist item through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    item = _native_contract_find(
        lib,
        "hala_signal_delivery_contract_find",
        _HalaSignalDeliveryContract,
        _native_delivery_contract_typed,
        delivery_id,
    )
    if item is not None:
        return item
    return _native_contract_lookup(
        signal_native_delivery_checklist_from_abi(),
        "delivery_id",
        delivery_id,
    )


def signal_native_user_role_profiles_from_abi() -> tuple[SignalUserRoleProfile, ...]:
    """Load the frozen signal user-role profiles through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    return _native_contract_sequence(
        lib.hala_signal_user_role_contract_count,
        lib.hala_signal_user_role_contract_get,
        _HalaSignalUserRoleContract,
        _native_user_role_contract_typed,
    )


def signal_native_user_role_profile_from_abi(
    role_id: str,
) -> SignalUserRoleProfile | None:
    """Look up one frozen signal user-role profile through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    item = _native_contract_find(
        lib,
        "hala_signal_user_role_contract_find",
        _HalaSignalUserRoleContract,
        _native_user_role_contract_typed,
        role_id,
    )
    if item is not None:
        return item
    return _native_contract_lookup(
        signal_native_user_role_profiles_from_abi(),
        "role_id",
        role_id,
    )


def signal_native_contract_surface_from_abi() -> SignalNativeContractSurface:
    """Load the frozen signal native contract surface through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    surface = _HalaSignalNativeContractSurface()
    _native_contract_status(
        lib.hala_signal_native_contract_surface_get(_ctypes.byref(surface)),
        "hala_signal_native_contract_surface_get",
    )
    return _native_contract_surface(surface)


def signal_native_foundation_integrity_report_from_abi() -> SignalFoundationIntegrityReport:
    """Load the frozen signal integrity report through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    report = _HalaSignalFoundationIntegrityReport()
    _native_contract_status(
        lib.hala_signal_foundation_integrity_report_get(_ctypes.byref(report)),
        "hala_signal_foundation_integrity_report_get",
    )
    return _native_foundation_integrity_report(report)


def signal_native_first_usable_readiness_report_from_abi() -> SignalFirstUsableReadinessReport:
    """Load the frozen signal first-usable readiness report through the contract ABI."""
    lib = _require_signal_native_contract_lib()
    report = _HalaSignalFirstUsableReadinessReport()
    _native_contract_status(
        lib.hala_signal_first_usable_readiness_report_get(_ctypes.byref(report)),
        "hala_signal_first_usable_readiness_report_get",
    )
    return _native_first_usable_readiness_report(report)


def signal_native_foundation_parity_report():
    """Compare the native signal foundation contracts against the shipped foundation freeze."""
    probe = signal_native_bridge_probe()
    shipped_snapshot = _signal_foundation_mod._plain_value(_shipped_signal_foundation_snapshot())
    source_snapshot = _signal_foundation_mod._plain_value(signal_native_source_contract_snapshot())
    source_mismatched_sections = tuple(
        section
        for section in source_snapshot
        if shipped_snapshot.get(section) != source_snapshot.get(section)
    )
    parity_sections = _signal_foundation_parity_sections()
    if not probe.contract_bridge_ready:
        missing_contract_exports = tuple(probe.missing_contract_exports)
        source_defined_missing_contract_exports = _signal_source_defined_contract_exports(
            missing_contract_exports
        )
        source_contract_files = _signal_source_contract_files(source_defined_missing_contract_exports)
        rebuild_recommended = (
            bool(missing_contract_exports)
            and source_defined_missing_contract_exports == missing_contract_exports
        )
        diagnostics = [
            DiagnosticRecord(
                code="HALA_SIGNAL_NATIVE_FOUNDATION_PARITY_BLOCKED",
                severity=DiagnosticSeverity.WARNING,
                message=(
                    "native signal foundation parity is blocked because the signal contract bridge is unavailable"
                ),
                context={
                    "missing_contract_export_count": len(missing_contract_exports),
                    "library_path": probe.library_path,
                },
            ),
            DiagnosticRecord(
                code="HALA_SIGNAL_NATIVE_CONTRACT_EXPORTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="native signal foundation parity requires the missing contract exports to be rebuilt into the loaded DLL",
                context={
                    "missing_contract_exports": list(missing_contract_exports),
                },
            ),
        ]
        if source_defined_missing_contract_exports:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_SIGNAL_NATIVE_CONTRACT_REBUILD_REQUIRED",
                    severity=DiagnosticSeverity.WARNING,
                    message=(
                        "signal contract exports already exist in source but are missing from the loaded DLL; rebuild the native signal libraries"
                    ),
                    context={
                        "rebuild_recommended": rebuild_recommended,
                        "source_defined_missing_contract_exports": list(
                            source_defined_missing_contract_exports
                        ),
                        "source_contract_files": list(source_contract_files),
                        "library_path": probe.library_path,
                    },
                )
            )
        if source_mismatched_sections:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_SIGNAL_NATIVE_SOURCE_CONTRACT_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message=(
                        "native signal source contracts diverge from the shipped signal foundation freeze"
                    ),
                    context={
                        "source_mismatched_sections": list(source_mismatched_sections),
                        "source_contract_file": "csrc/signal/signal_object.cpp",
                    },
                )
            )
        return SignalNativeFoundationParityReport(
            report_id="signal_native_foundation_parity_report",
            compared_sections=(),
            mismatched_sections=(),
            shipped_snapshot=shipped_snapshot,
            native_snapshot={
                "bridge_ready": False,
                "library_path": probe.library_path,
                "missing_contract_exports": missing_contract_exports,
                "source_defined_missing_contract_exports": source_defined_missing_contract_exports,
                "source_contract_files": source_contract_files,
                "rebuild_recommended": rebuild_recommended,
                "source_snapshot": source_snapshot,
                "source_mismatched_sections": source_mismatched_sections,
            },
            passed=False,
            diagnostics=tuple(diagnostics),
            bridge_ready=False,
            missing_contract_exports=missing_contract_exports,
            source_defined_missing_contract_exports=source_defined_missing_contract_exports,
            source_contract_files=source_contract_files,
            rebuild_recommended=rebuild_recommended,
            library_path=probe.library_path,
        )
    native_snapshot = _signal_foundation_mod._plain_value(signal_native_foundation_snapshot())
    native_snapshot["source_snapshot"] = source_snapshot
    native_snapshot["source_mismatched_sections"] = source_mismatched_sections
    mismatched_sections = tuple(
        section
        for section in parity_sections
        if shipped_snapshot.get(section) != native_snapshot.get(section)
    )
    diagnostics = [
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_FOUNDATION_PARITY",
            severity=DiagnosticSeverity.INFO if not mismatched_sections else DiagnosticSeverity.WARNING,
            message=(
                "native signal foundation contracts match the shipped signal foundation freeze"
                if not mismatched_sections
                else "native signal foundation contracts diverge from the shipped signal foundation freeze"
            ),
            context={
                "compared_section_count": len(parity_sections),
                "mismatched_section_count": len(mismatched_sections),
            },
        )
    ]
    diagnostics.extend(
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_FOUNDATION_SECTION_MISMATCH",
            severity=DiagnosticSeverity.WARNING,
            message=f"native signal contract section mismatch: {section}",
            context={
                "section": section,
                "shipped_extent": _snapshot_extent(shipped_snapshot.get(section)),
                "native_extent": _snapshot_extent(native_snapshot.get(section)),
            },
        )
        for section in mismatched_sections
    )
    diagnostics.extend(
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_SOURCE_CONTRACT_DRIFT",
            severity=DiagnosticSeverity.WARNING,
            message=f"native signal source contract section mismatch: {section}",
            context={
                "section": section,
                "shipped_extent": _snapshot_extent(shipped_snapshot.get(section)),
                "source_extent": _snapshot_extent(source_snapshot.get(section)),
                "source_contract_file": "csrc/signal/signal_object.cpp",
            },
        )
        for section in source_mismatched_sections
    )
    return SignalNativeFoundationParityReport(
        report_id="signal_native_foundation_parity_report",
        compared_sections=parity_sections,
        mismatched_sections=mismatched_sections,
        shipped_snapshot=shipped_snapshot,
        native_snapshot=native_snapshot,
        passed=not mismatched_sections,
        diagnostics=tuple(diagnostics),
        bridge_ready=True,
        missing_contract_exports=(),
        source_defined_missing_contract_exports=(),
        source_contract_files=(),
        rebuild_recommended=False,
        library_path=probe.library_path,
    )


def _native_signal_samples(handle, lib):
    native = handle.contents
    if not bool(native.data):
        raise RuntimeError("native signal handle does not carry a data array")
    array = native.data.contents
    flat = _np.empty(int(array.size), dtype=_np.float64)
    for index in range(flat.size):
        flat[index] = float(lib.hala_array_get_f64(native.data, index))
    shape = tuple(int(array.shape[i]) for i in range(int(array.ndim)))
    return flat.reshape(shape) if shape else flat


def _native_signal_timestamps(handle):
    axis = handle.contents.time_axis
    sample_count = int(axis.num_samples)
    if not bool(axis.is_nonuniform) or sample_count <= 0 or not bool(axis.nonuniform_timestamps):
        return None
    preview = _np.ctypeslib.as_array(axis.nonuniform_timestamps, shape=(sample_count,))
    return preview.astype(_np.float64, copy=True)


def _signal_native_to_python_object(handle, *, source_kind):
    lib = _require_signal_native_lib()
    native = handle.contents
    samples = _native_signal_samples(handle, lib)
    timestamps = _native_signal_timestamps(handle)
    sampling_spec = signal_sampling_spec_table(
        sample_rate=float(native.spec.sample_rate),
        dtype=_native_name(_HALA_DTYPE_NAMES, native.spec.dtype, "float64"),
        num_channels=int(native.spec.num_channels),
        channel_layout=_native_name(_HALA_LAYOUT_NAMES, native.spec.channel_layout, "mono"),
        bit_depth=int(native.spec.bit_depth),
        endian=_native_name(_HALA_ENDIAN_NAMES, native.spec.endian, "native"),
    )
    time_axis = signal_time_axis_archive(
        sample_count=int(native.time_axis.num_samples),
        sample_rate=float(native.spec.sample_rate),
        start_time=float(native.time_axis.start_time),
        duration_seconds=float(native.time_axis.duration),
        timebase=_native_name(_HALA_TIMEBASE_NAMES, native.time_axis.timebase, "relative"),
        timestamp_precision=float(native.time_axis.timestamp_precision),
        timestamps=timestamps,
    )
    units = signal_unit_explanation_card(
        amplitude_unit=_native_name(_HALA_AMP_UNIT_NAMES, native.units.amp_unit, "normalized"),
        time_unit=_native_name(_HALA_TIME_UNIT_NAMES, native.units.time_unit, "second"),
        frequency_unit=_native_name(_HALA_FREQ_UNIT_NAMES, native.units.freq_unit, "hz"),
        amplitude_label=_native_text(native.units.custom_amp_label) or None,
        time_label=_native_text(native.units.custom_time_label) or None,
        frequency_label=_native_text(native.units.custom_freq_label) or None,
        amplitude_scale=float(native.units.amp_scale),
        amplitude_offset=float(native.units.amp_offset),
        time_scale=float(native.units.time_scale),
        frequency_scale=float(native.units.freq_scale),
    )
    signal_name = _native_text(native.name) or "native_signal_object"
    return signal_object(
        samples,
        signal_id=signal_name,
        name=signal_name,
        domain=_native_name(_HALA_DOMAIN_NAMES, native.domain, "time"),
        source_kind=source_kind,
        sampling_spec=sampling_spec,
        time_axis=time_axis,
        units=units,
    )


def _signal_native_serialize(handle, lib):
    out_buf = _c_u8_p()
    out_size = _ctypes.c_size_t(0)
    status = int(lib.hala_signal_serialize(handle, _ctypes.byref(out_buf), _ctypes.byref(out_size)))
    if status < 0 or not bool(out_buf):
        raise RuntimeError(f"native signal serialization failed with status {status}")
    try:
        return _ctypes.string_at(out_buf, out_size.value)
    finally:
        lib.hala_free(_ctypes.cast(out_buf, _ctypes.c_void_p))


def _signal_native_deserialize(blob, lib):
    if not blob:
        raise ValueError("native signal blob must not be empty")
    buffer = (_ctypes.c_uint8 * len(blob)).from_buffer_copy(blob)
    handle = lib.hala_signal_deserialize(buffer, len(blob))
    if not bool(handle):
        raise RuntimeError("native signal deserialization failed")
    return handle


def _signal_native_relative_error(reference, candidate):
    ref = _np.asarray(reference, dtype=_np.float64)
    other = _np.asarray(candidate, dtype=_np.float64)
    if ref.shape != other.shape:
        return float("inf")
    scale = float(_np.max(_np.abs(ref))) if ref.size else 0.0
    denom = max(1.0, scale)
    return float(_np.max(_np.abs(ref - other)) / denom) if ref.size else 0.0


def _signal_native_close(left, right):
    left_value = float(left)
    right_value = float(right)
    return abs(left_value - right_value) <= 1e-12 * max(1.0, abs(left_value), abs(right_value))


def _signal_native_metadata_stable(left, right):
    return (
        left.domain == right.domain
        and left.shape == right.shape
        and left.sampling_spec.dtype == right.sampling_spec.dtype
        and left.sampling_spec.num_channels == right.sampling_spec.num_channels
        and left.sampling_spec.channel_layout == right.sampling_spec.channel_layout
        and left.sampling_spec.endian == right.sampling_spec.endian
        and _signal_native_close(left.sampling_spec.sample_rate, right.sampling_spec.sample_rate)
        and _signal_native_close(left.sampling_spec.sample_period, right.sampling_spec.sample_period)
        and left.time_axis.sample_count == right.time_axis.sample_count
        and left.time_axis.timebase == right.time_axis.timebase
        and left.time_axis.nonuniform == right.time_axis.nonuniform
        and _signal_native_close(left.time_axis.start_time, right.time_axis.start_time)
        and _signal_native_close(left.time_axis.duration_seconds, right.time_axis.duration_seconds)
        and _signal_native_close(left.time_axis.timestamp_precision, right.time_axis.timestamp_precision)
        and _np.allclose(left.time_axis.axis_preview, right.time_axis.axis_preview, rtol=0.0, atol=1e-12)
        and _np.allclose(left.time_axis.timestamps, right.time_axis.timestamps, rtol=0.0, atol=1e-12)
        and left.units.amplitude_unit == right.units.amplitude_unit
        and left.units.time_unit == right.units.time_unit
        and left.units.frequency_unit == right.units.frequency_unit
        and left.units.amplitude_label == right.units.amplitude_label
        and left.units.time_label == right.units.time_label
        and left.units.frequency_label == right.units.frequency_label
        and _signal_native_close(left.units.amplitude_scale, right.units.amplitude_scale)
        and _signal_native_close(left.units.amplitude_offset, right.units.amplitude_offset)
        and _signal_native_close(left.units.time_scale, right.units.time_scale)
        and _signal_native_close(left.units.frequency_scale, right.units.frequency_scale)
    )


def signal_native_load_acceptance_case(case_id_or_index, *, source_kind="native_stream_loader"):
    """Load a frozen acceptance case by case id, index, or sample-asset key/path."""
    lib = _require_signal_native_lib()
    index, case_id, _case = _signal_case_with_identity(case_id_or_index)
    handle = _signal_native_acceptance_case_build(lib, case_id=case_id, index=index)
    return _signal_native_take_object(
        handle,
        lib,
        source_kind=source_kind,
        operation=f"native signal acceptance case build for {case_id!r} (index {index})",
    )


def signal_native_load_acceptance_asset(asset_id_or_path, *, source_kind="native_stream_loader"):
    """Load a frozen signal sample asset through the native file-based stream loader."""
    _case, asset_path = _signal_native_acceptance_asset_case_and_path(asset_id_or_path)
    return signal_native_stream_load_file(asset_path, source_kind=source_kind)


def _signal_native_formal_object_from_signal(signal, object_id_or_route):
    object_id = _signal_foundation_mod._signal_formal_object_id(object_id_or_route)
    if object_id == "signal_object":
        return signal
    if object_id == "sampling_spec_table":
        return signal.sampling_spec
    if object_id == "time_axis_archive":
        return signal.time_axis
    if object_id == "unit_explanation_card":
        return signal.units
    raise KeyError(f"unsupported signal formal object: {object_id_or_route!r}")


def signal_native_load_formal_object(
    asset_id_or_path,
    object_id_or_route,
    *,
    source_kind="native_formal_asset",
):
    """Load one frozen formal discrete-signal object through the native stream-loader path."""
    signal = signal_native_load_acceptance_asset(asset_id_or_path, source_kind=source_kind)
    return _signal_native_formal_object_from_signal(signal, object_id_or_route)


def signal_native_load_formal_object_from_stream_file(
    path,
    object_id_or_route,
    *,
    source_kind="native_formal_asset",
):
    """Load one frozen formal discrete-signal object directly from a native stream file."""
    signal = signal_native_stream_load_file(path, source_kind=source_kind)
    return _signal_native_formal_object_from_signal(signal, object_id_or_route)


def signal_native_load_formal_object_from_wav_file(
    path,
    object_id_or_route,
    *,
    source_kind="native_formal_asset",
):
    """Load one frozen formal discrete-signal object directly from a native WAV file."""
    signal = signal_native_load_wav_file(path, source_kind=source_kind)
    return _signal_native_formal_object_from_signal(signal, object_id_or_route)


def signal_native_load_formal_object_from_wav_memory(
    wav_bytes,
    object_id_or_route,
    *,
    source_kind="native_formal_asset",
):
    """Load one frozen formal discrete-signal object directly from native WAV bytes."""
    signal = signal_native_load_wav_memory(wav_bytes, source_kind=source_kind)
    return _signal_native_formal_object_from_signal(signal, object_id_or_route)


def signal_native_result_object_pack_for_asset(asset_id_or_path, *, source_kind="native_stream_loader"):
    """Build the frozen signal result-object pack from a native-loaded sample asset."""
    signal = signal_native_load_acceptance_asset(asset_id_or_path, source_kind=source_kind)
    return signal_result_object_pack(signal)


def signal_native_result_object_pack_from_stream_file(path, *, source_kind="native_stream_loader"):
    """Build the frozen signal result-object pack directly from a native stream file."""
    signal = signal_native_stream_load_file(path, source_kind=source_kind)
    return signal_result_object_pack(signal)


def signal_native_result_object_pack_from_wav_file(path, *, source_kind="native_stream_loader"):
    """Build the frozen signal result-object pack directly from a native WAV file."""
    signal = signal_native_load_wav_file(path, source_kind=source_kind)
    return signal_result_object_pack(signal)


def signal_native_result_object_pack_from_wav_memory(
    wav_bytes,
    *,
    source_kind="native_stream_loader",
):
    """Build the frozen signal result-object pack directly from native WAV bytes."""
    signal = signal_native_load_wav_memory(wav_bytes, source_kind=source_kind)
    return signal_result_object_pack(signal)


def signal_native_workspace_records_for_asset(
    asset_id_or_path,
    *,
    include_result_object_pack=True,
    source_kind="native_stream_loader",
):
    """Build the canonical workspace-record batch from a native-loaded frozen sample asset."""
    signal = signal_native_load_acceptance_asset(asset_id_or_path, source_kind=source_kind)
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_native_workspace_records_from_stream_file(
    path,
    *,
    include_result_object_pack=True,
    source_kind="native_stream_loader",
):
    """Build the canonical workspace-record batch directly from a native stream file."""
    signal = signal_native_stream_load_file(path, source_kind=source_kind)
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_native_workspace_records_from_wav_file(
    path,
    *,
    include_result_object_pack=True,
    source_kind="native_stream_loader",
):
    """Build the canonical workspace-record batch directly from a native WAV file."""
    signal = signal_native_load_wav_file(path, source_kind=source_kind)
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_native_workspace_records_from_wav_memory(
    wav_bytes,
    *,
    include_result_object_pack=True,
    source_kind="native_stream_loader",
):
    """Build the canonical workspace-record batch directly from native WAV bytes."""
    signal = signal_native_load_wav_memory(wav_bytes, source_kind=source_kind)
    return signal_workspace_records(
        signal,
        include_result_object_pack=bool(include_result_object_pack),
    )


def signal_native_public_sample_workspace_record_batches(*, source_kind="native_stream_loader"):
    """Build native-loaded workspace-record batches for the frozen public sample inventory."""
    return tuple(
        {
            "asset_id": route.asset_id,
            "case_id": route.case_id,
            "asset_path": route.asset_path,
            "records": list(
                signal_native_workspace_records_for_asset(
                    route.asset_id,
                    source_kind=source_kind,
                )
            ),
        }
        for route in signal_sample_asset_registry(public_only=True)
    )


def signal_native_workflow_bundle_for_asset(
    asset_id_or_path,
    workflow_id,
    *,
    source_kind="native_stream_loader",
):
    """Build any frozen signal workflow bundle from a native-loaded sample asset."""
    signal = signal_native_load_acceptance_asset(asset_id_or_path, source_kind=source_kind)
    return signal_workflow_bundle(workflow_id, signal)


def signal_native_workflow_bundle_from_stream_file(
    path,
    workflow_id,
    *,
    source_kind="native_stream_loader",
):
    """Build any frozen signal workflow bundle directly from a native stream file."""
    signal = signal_native_stream_load_file(path, source_kind=source_kind)
    return signal_workflow_bundle(workflow_id, signal)


def signal_native_workflow_bundle_from_wav_file(
    path,
    workflow_id,
    *,
    source_kind="native_stream_loader",
):
    """Build any frozen signal workflow bundle directly from a native WAV file."""
    signal = signal_native_load_wav_file(path, source_kind=source_kind)
    return signal_workflow_bundle(workflow_id, signal)


def signal_native_workflow_bundle_from_wav_memory(
    wav_bytes,
    workflow_id,
    *,
    source_kind="native_stream_loader",
):
    """Build any frozen signal workflow bundle directly from native WAV bytes."""
    signal = signal_native_load_wav_memory(wav_bytes, source_kind=source_kind)
    return signal_workflow_bundle(workflow_id, signal)


def signal_native_modeling_workflow_bundle_for_asset(
    asset_id_or_path,
    *,
    source_kind="native_stream_loader",
):
    """Build the modeling workflow bundle from a frozen asset via the native loader."""
    return signal_native_workflow_bundle_for_asset(
        asset_id_or_path,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_native_modeling_workflow_bundle_from_stream_file(
    path,
    *,
    source_kind="native_stream_loader",
):
    """Build the modeling workflow bundle directly from a native stream file."""
    return signal_native_workflow_bundle_from_stream_file(
        path,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_native_modeling_workflow_bundle_from_wav_file(
    path,
    *,
    source_kind="native_stream_loader",
):
    """Build the modeling workflow bundle directly from a native WAV file."""
    return signal_native_workflow_bundle_from_wav_file(
        path,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_native_modeling_workflow_bundle_from_wav_memory(
    wav_bytes,
    *,
    source_kind="native_stream_loader",
):
    """Build the modeling workflow bundle directly from native WAV bytes."""
    return signal_native_workflow_bundle_from_wav_memory(
        wav_bytes,
        "signal_object_modeling_and_sampling_boundary_confirmation",
        source_kind=source_kind,
    )


def signal_native_ingestion_workflow_bundle_for_asset(
    asset_id_or_path,
    *,
    source_kind="native_stream_loader",
):
    """Build the ingestion workflow bundle from a frozen asset via the native loader."""
    return signal_native_workflow_bundle_for_asset(
        asset_id_or_path,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_native_ingestion_workflow_bundle_from_stream_file(
    path,
    *,
    source_kind="native_stream_loader",
):
    """Build the ingestion workflow bundle directly from a native stream file."""
    return signal_native_workflow_bundle_from_stream_file(
        path,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_native_ingestion_workflow_bundle_from_wav_file(
    path,
    *,
    source_kind="native_stream_loader",
):
    """Build the ingestion workflow bundle directly from a native WAV file."""
    return signal_native_workflow_bundle_from_wav_file(
        path,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_native_ingestion_workflow_bundle_from_wav_memory(
    wav_bytes,
    *,
    source_kind="native_stream_loader",
):
    """Build the ingestion workflow bundle directly from native WAV bytes."""
    return signal_native_workflow_bundle_from_wav_memory(
        wav_bytes,
        "data_ingestion_and_stream_format_loading",
        source_kind=source_kind,
    )


def signal_native_algorithm_workflow_bundle_for_asset(
    asset_id_or_path,
    *,
    source_kind="native_stream_loader",
):
    """Build the algorithm workflow bundle from a frozen asset via the native loader."""
    return signal_native_workflow_bundle_for_asset(
        asset_id_or_path,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_native_algorithm_workflow_bundle_from_stream_file(
    path,
    *,
    source_kind="native_stream_loader",
):
    """Build the algorithm workflow bundle directly from a native stream file."""
    return signal_native_workflow_bundle_from_stream_file(
        path,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_native_algorithm_workflow_bundle_from_wav_file(
    path,
    *,
    source_kind="native_stream_loader",
):
    """Build the algorithm workflow bundle directly from a native WAV file."""
    return signal_native_workflow_bundle_from_wav_file(
        path,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_native_algorithm_workflow_bundle_from_wav_memory(
    wav_bytes,
    *,
    source_kind="native_stream_loader",
):
    """Build the algorithm workflow bundle directly from native WAV bytes."""
    return signal_native_workflow_bundle_from_wav_memory(
        wav_bytes,
        "algorithm_selection_and_chain_configuration",
        source_kind=source_kind,
    )


def signal_native_load_wav_memory(wav_bytes, *, source_kind="native_stream_loader"):
    """Load RIFF/WAVE bytes through the native signal stream-loader ABI."""
    lib = _require_signal_native_lib()
    _signal_native_require_loader(lib, "_hala_signal_native_load_wav_memory_ready", "wav memory load")
    blob = _signal_native_blob(wav_bytes, label="wav_bytes")
    buffer = (_ctypes.c_uint8 * len(blob)).from_buffer_copy(blob)
    handle = lib.hala_signal_load_wav_memory(
        _ctypes.cast(buffer, _c_u8_p),
        _ctypes.c_size_t(len(blob)),
    )
    return _signal_native_take_object(
        handle,
        lib,
        source_kind=source_kind,
        operation="native WAV memory load",
    )


def signal_native_load_wav_file(path, *, source_kind="native_stream_loader"):
    """Load a WAV file through the native signal stream-loader ABI."""
    lib = _require_signal_native_lib()
    _signal_native_require_loader(lib, "_hala_signal_native_load_wav_file_ready", "wav file load")
    path_bytes = _signal_native_path_bytes(path, label="path")
    handle = lib.hala_signal_load_wav_file(path_bytes)
    return _signal_native_take_object(
        handle,
        lib,
        source_kind=source_kind,
        operation=f"native WAV file load for {path!r}",
    )


def signal_native_stream_load_file(path, *, source_kind="native_stream_loader"):
    """Load a supported stream file through the generic native signal loader."""
    lib = _require_signal_native_lib()
    _signal_native_require_loader(lib, "_hala_signal_native_stream_load_file_ready", "stream file load")
    path_bytes = _signal_native_path_bytes(path, label="path")
    handle = lib.hala_signal_stream_load_file(path_bytes)
    return _signal_native_take_object(
        handle,
        lib,
        source_kind=source_kind,
        operation=f"native stream file load for {path!r}",
    )


def _signal_native_acceptance_asset_case_and_path(asset_id_or_path):
    case = signal_acceptance_case_for_asset(asset_id_or_path)
    asset_path = _Path(_signal_foundation_mod._signal_case_asset_path(case.case_id))
    if not asset_path.is_absolute():
        asset_path = _signal_project_root() / asset_path
    return case, asset_path


def _signal_native_roundtrip_case_from_handle(case, initial, lib):
    if not bool(initial):
        raise RuntimeError(f"native signal load failed for {case.case_id!r}")
    roundtripped = None
    try:
        before = _signal_native_to_python_object(initial, source_kind="native_stream_loader")
        blob = _signal_native_serialize(initial, lib)
        roundtripped = _signal_native_deserialize(blob, lib)
        after = _signal_native_to_python_object(roundtripped, source_kind="native_signal_object_roundtrip")
        relative_error = _signal_native_relative_error(before.samples, after.samples)
        metadata_stable = _signal_native_metadata_stable(before, after)
        tolerance = float(case.thresholds.get("roundtrip_relative_error", 0.0))
        passed = metadata_stable and relative_error <= tolerance
        diagnostics = [
            DiagnosticRecord(
                code="HALA_SIGNAL_NATIVE_ROUNDTRIP_RESULT",
                severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
                message=(
                    "native signal roundtrip preserved the frozen acceptance case"
                    if passed
                    else "native signal roundtrip diverged from the frozen acceptance case"
                ),
                context={
                    "case_id": case.case_id,
                    "serialized_bytes": len(blob),
                    "roundtrip_relative_error": relative_error,
                    "tolerance": tolerance,
                },
            )
        ]
        if not metadata_stable:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_SIGNAL_NATIVE_METADATA_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="native signal roundtrip changed at least one frozen metadata field",
                    context={"case_id": case.case_id},
                )
            )
        return SignalNativeRoundtripCaseReport(
            case_id=case.case_id,
            asset_path=_signal_foundation_mod._signal_case_asset_path(case.case_id),
            public=bool(case.public),
            sample_rate=float(case.sample_rate),
            sample_count=int(before.time_axis.sample_count),
            num_channels=int(before.sampling_spec.num_channels),
            serialized_bytes=len(blob),
            roundtrip_relative_error=relative_error,
            metadata_stable=metadata_stable,
            passed=passed,
            diagnostics=tuple(diagnostics),
        )
    finally:
        if bool(roundtripped):
            lib.hala_signal_destroy(roundtripped)
        if bool(initial):
            lib.hala_signal_destroy(initial)


def signal_native_roundtrip_acceptance_case(case_id_or_index):
    """Roundtrip a frozen acceptance case by case id, index, or sample-asset key/path."""
    lib = _require_signal_native_lib()
    index, case_id, case = _signal_case_with_identity(case_id_or_index)
    initial = _signal_native_acceptance_case_build(lib, case_id=case_id, index=index)
    if not bool(initial):
        raise RuntimeError(f"native signal acceptance case build failed for {case_id!r} (index {index})")
    return _signal_native_roundtrip_case_from_handle(case, initial, lib)


def signal_native_roundtrip_acceptance_asset(asset_id_or_path):
    """Serialize and deserialize a frozen signal sample asset through the native file loader ABI."""
    lib = _require_signal_native_lib()
    case, asset_path = _signal_native_acceptance_asset_case_and_path(asset_id_or_path)
    _signal_native_require_loader(lib, "_hala_signal_native_stream_load_file_ready", "stream file load")
    path_bytes = _signal_native_path_bytes(asset_path, label="asset_path")
    initial = lib.hala_signal_stream_load_file(path_bytes)
    if not bool(initial):
        raise RuntimeError(f"native signal stream load failed for {str(asset_path)!r}")
    return _signal_native_roundtrip_case_from_handle(case, initial, lib)


def _signal_native_public_roundtrip_report_failure(exc, *, public_only):
    return SignalNativeRoundtripReport(
        report_id="signal_native_public_roundtrip_report",
        case_reports=(),
        max_roundtrip_relative_error=0.0,
        max_serialized_bytes=0,
        passed=False,
        diagnostics=(
            DiagnosticRecord(
                code="HALA_SIGNAL_NATIVE_PUBLIC_ROUNDTRIP_UNAVAILABLE",
                severity=DiagnosticSeverity.WARNING,
                message="native signal roundtrip evidence is unavailable in the current process",
                context={
                    "public_only": bool(public_only),
                    "error_type": type(exc).__name__,
                    "error": str(exc),
                },
            ),
        ),
    )


def signal_native_public_roundtrip_report(*, public_only=True):
    """Run native serialize/deserialize roundtrips for the frozen public signal samples."""
    cases = signal_acceptance_suite(public_only=public_only)
    if not cases:
        raise ValueError("signal native roundtrip report requires at least one acceptance case")
    try:
        case_reports = tuple(
            signal_native_roundtrip_acceptance_asset(_signal_foundation_mod._signal_case_asset_path(case.case_id))
            for case in cases
        )
    except Exception as exc:
        return _signal_native_public_roundtrip_report_failure(exc, public_only=public_only)
    max_error = max(report.roundtrip_relative_error for report in case_reports)
    max_serialized_bytes = max(report.serialized_bytes for report in case_reports)
    passed = all(report.passed for report in case_reports)
    diagnostics = (
        DiagnosticRecord(
            code="HALA_SIGNAL_NATIVE_PUBLIC_ROUNDTRIP",
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message=(
                "native signal roundtrip covers every requested frozen public sample"
                if passed
                else "native signal roundtrip still misses at least one frozen public sample contract"
            ),
            context={
                "case_count": len(case_reports),
                "max_roundtrip_relative_error": max_error,
                "max_serialized_bytes": max_serialized_bytes,
                "public_only": bool(public_only),
            },
        ),
    )
    return SignalNativeRoundtripReport(
        report_id="signal_native_public_roundtrip_report",
        case_reports=case_reports,
        max_roundtrip_relative_error=max_error,
        max_serialized_bytes=max_serialized_bytes,
        passed=passed,
        diagnostics=diagnostics,
    )


# ── C-accelerated: stft ───────────────────────────────────────────────────

# Keep a reference to the pure-Python stft so we can delegate to it.
_py_stft = stft

def _c_stft(x, fs=1.0, window='hann', nperseg=256, noverlap=None,
            nfft=None, detrend=False, return_onesided=True,
            boundary='zeros', padded=True, axis=-1):
    """STFT with optional C acceleration for the default 1-D real case."""
    lib = _get_c_lib()
    # Only attempt the C path for the simple 1-D, default-parameter case
    if (lib is not None and _np.ndim(x) == 1 and axis == -1
            and not detrend and window == 'hann'):
        try:
            x_arr = _np.ascontiguousarray(x, dtype=_np.float64)
            n = len(x_arr)
            _nfft = nfft if nfft is not None else nperseg
            _noverlap = noverlap if noverlap is not None else nperseg // 2
            hop = nperseg - _noverlap
            n_frames = 1 + (n - nperseg) // hop if n >= nperseg else 0
            n_freq = _nfft // 2 + 1 if return_onesided else _nfft
            if n_frames > 0:
                out_re = _np.empty(n_freq * n_frames, dtype=_np.float64)
                out_im = _np.empty(n_freq * n_frames, dtype=_np.float64)
                x_p, x_arr = _to_dptr(x_arr)
                lib.hala_signal_stft(
                    x_p, _ctypes.c_int(n),
                    out_re.ctypes.data_as(_c_double_p),
                    out_im.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(nperseg), _ctypes.c_int(hop),
                    _ctypes.c_int(_nfft),
                )
                Zxx = (out_re + 1j * out_im).reshape(n_frames, n_freq).T
                f = _np.fft.rfftfreq(_nfft, d=1.0 / fs) if return_onesided else _np.fft.fftfreq(_nfft, d=1.0 / fs)
                t = _np.arange(n_frames) * hop / fs
                return f, t, Zxx
        except Exception:
            pass
    return _py_stft(x, fs=fs, window=window, nperseg=nperseg,
                    noverlap=noverlap, nfft=nfft, detrend=detrend,
                    return_onesided=return_onesided, boundary=boundary,
                    padded=padded, axis=axis)

stft = _c_stft


# ── C-accelerated: hilbert_spectrum ───────────────────────────────────────

_py_hilbert_spectrum = hilbert_spectrum

def _c_hilbert_spectrum(imfs, fs=1.0):
    """Hilbert spectrum with optional C-accelerated Hilbert transform per IMF."""
    lib = _get_c_lib()
    if lib is not None:
        try:
            imfs_arr = _np.asarray(imfs, dtype=_np.float64)
            if imfs_arr.ndim == 2:
                envs = []
                phases = []
                for row in imfs_arr:
                    row = _np.ascontiguousarray(row)
                    n = len(row)
                    env = _np.empty(n, dtype=_np.float64)
                    phase = _np.empty(n, dtype=_np.float64)
                    lib.hala_signal_hilbert(
                        row.ctypes.data_as(_c_double_p),
                        env.ctypes.data_as(_c_double_p),
                        phase.ctypes.data_as(_c_double_p),
                        _ctypes.c_int(n),
                    )
                    envs.append(env)
                    phases.append(phase)
                inst_amp = _np.array(envs)
                inst_phase = _np.array(phases)
                inst_freq = _np.diff(inst_phase, axis=1) / (2.0 * _np.pi / fs)
                return inst_amp, inst_freq
        except Exception:
            pass
    return _py_hilbert_spectrum(imfs, fs=fs)

hilbert_spectrum = _c_hilbert_spectrum


# ── C-accelerated: find_peaks ─────────────────────────────────────────────

_py_find_peaks = find_peaks

def _c_find_peaks(x, height=None, threshold=None, distance=None,
                  prominence=None, width=None, wlen=None,
                  rel_height=0.5, plateau_size=None):
    """Peak detection with optional C fast-path for the simple case."""
    lib = _get_c_lib()
    # C path only handles the (height, distance) subset
    if (lib is not None and threshold is None and prominence is None
            and width is None and wlen is None and plateau_size is None):
        try:
            x_arr = _np.ascontiguousarray(x, dtype=_np.float64)
            n = len(x_arr)
            peaks_buf = _np.empty(n, dtype=_np.int32)
            n_peaks = _ctypes.c_int(0)
            min_h = float(height) if height is not None else 0.0
            min_d = int(distance) if distance is not None else 1
            lib.hala_signal_peak_detect(
                x_arr.ctypes.data_as(_c_double_p), _ctypes.c_int(n),
                peaks_buf.ctypes.data_as(_c_int_p), _ctypes.byref(n_peaks),
                _ctypes.c_double(min_h), _ctypes.c_int(min_d),
            )
            return peaks_buf[:n_peaks.value].copy()
        except Exception:
            pass
    return _py_find_peaks(x, height=height, threshold=threshold,
                          distance=distance, prominence=prominence,
                          width=width, wlen=wlen, rel_height=rel_height,
                          plateau_size=plateau_size)

find_peaks = _c_find_peaks


# ── C-accelerated: resample ───────────────────────────────────────────────

_py_resample = resample

def _c_resample(x, num, t=None, axis=0, window=None, domain='time'):
    """Resample with optional C fast-path for 1-D time-domain signals."""
    lib = _get_c_lib()
    if (lib is not None and _np.ndim(x) == 1 and axis == 0
            and t is None and window is None and domain == 'time'):
        try:
            x_arr = _np.ascontiguousarray(x, dtype=_np.float64)
            y = _np.empty(num, dtype=_np.float64)
            lib.hala_signal_resample(
                x_arr.ctypes.data_as(_c_double_p), _ctypes.c_int(len(x_arr)),
                y.ctypes.data_as(_c_double_p), _ctypes.c_int(num),
            )
            return y
        except Exception:
            pass
    return _py_resample(x, num, t=t, axis=axis, window=window, domain=domain)

resample = _c_resample


# ── C-accelerated: EMD (patch __call__) ───────────────────────────────────

_py_emd_call = EMD.__call__

def _c_emd_call(self, signal):
    """EMD decomposition with optional C fast-path."""
    lib = _get_c_lib()
    if lib is not None:
        try:
            sig = _np.ascontiguousarray(signal, dtype=_np.float64)
            n = len(sig)
            max_imfs = self.max_imfs if self.max_imfs is not None else 10
            out = _np.empty(max_imfs * n, dtype=_np.float64)
            n_imfs = _ctypes.c_int(0)
            lib.hala_signal_emd(
                sig.ctypes.data_as(_c_double_p),
                out.ctypes.data_as(_c_double_p),
                _ctypes.c_int(n), _ctypes.c_int(max_imfs),
                _ctypes.byref(n_imfs),
            )
            k = n_imfs.value
            if k > 0:
                imfs = out[:k * n].reshape(k, n)
                residue = sig - _np.sum(imfs, axis=0)
                return imfs, residue
        except Exception:
            pass
    return _py_emd_call(self, signal)

EMD.__call__ = _c_emd_call


_py_lms = lms
_py_rls = rls
_py_adaptive_filter = adaptive_filter


def _adaptive_native_pair(x, d):
    """Return contiguous float64 1-D inputs for native adaptive filters."""
    x_arr = _np.asarray(x, dtype=_np.float64)
    d_arr = _np.asarray(d, dtype=_np.float64)
    if x_arr.ndim != 1 or d_arr.ndim != 1:
        return None
    if x_arr.shape != d_arr.shape:
        return None
    return (
        _np.ascontiguousarray(x_arr, dtype=_np.float64),
        _np.ascontiguousarray(d_arr, dtype=_np.float64),
    )


def _c_lms_public(x, d, order=32, mu=0.01, w0=None, leak=0.0, return_history=False):
    """LMS with optional C acceleration for the default no-history, no-leak path."""
    lib = _get_c_lib()
    if lib is not None and w0 is None and leak == 0.0 and not return_history:
        try:
            arrays = _adaptive_native_pair(x, d)
            if arrays is not None and int(order) > 0:
                x_arr, d_arr = arrays
                y_arr = _np.empty(x_arr.shape[0], dtype=_np.float64)
                w_arr = _np.zeros(int(order), dtype=_np.float64)
                # The native LMS update uses 2 * mu, so halve the step size
                # here to preserve the public Python contract.
                lib.hala_signal_lms(
                    x_arr.ctypes.data_as(_c_double_p),
                    d_arr.ctypes.data_as(_c_double_p),
                    w_arr.ctypes.data_as(_c_double_p),
                    y_arr.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(x_arr.shape[0]),
                    _ctypes.c_int(int(order)),
                    _ctypes.c_double(float(mu) * 0.5),
                )
                return AdaptiveFilterResult(y=y_arr, e=d_arr - y_arr, w=w_arr, w_history=None)
        except Exception:
            pass
    return _py_lms(x, d, order=order, mu=mu, w0=w0, leak=leak, return_history=return_history)


def _c_rls_public(x, d, order=32, lam=0.99, delta=0.01, w0=None, return_history=False):
    """RLS with optional C acceleration when the native ABI matches Python defaults."""
    lib = _get_c_lib()
    if lib is not None and w0 is None and not return_history and float(delta) == 0.01:
        try:
            arrays = _adaptive_native_pair(x, d)
            if arrays is not None and int(order) > 0:
                x_arr, d_arr = arrays
                y_arr = _np.empty(x_arr.shape[0], dtype=_np.float64)
                w_arr = _np.zeros(int(order), dtype=_np.float64)
                lib.hala_signal_rls(
                    x_arr.ctypes.data_as(_c_double_p),
                    d_arr.ctypes.data_as(_c_double_p),
                    w_arr.ctypes.data_as(_c_double_p),
                    y_arr.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(x_arr.shape[0]),
                    _ctypes.c_int(int(order)),
                    _ctypes.c_double(float(lam)),
                )
                return AdaptiveFilterResult(y=y_arr, e=d_arr - y_arr, w=w_arr, w_history=None)
        except Exception:
            pass
    return _py_rls(x, d, order=order, lam=lam, delta=delta, w0=w0, return_history=return_history)


def _c_adaptive_filter(x, d, method='nlms', order=32, **kwargs):
    """Adaptive-filter facade that routes LMS/RLS through the native fast-path."""
    method = method.lower()

    if method == 'lms':
        return lms(x, d, order=order, **kwargs)
    if method == 'nlms':
        return nlms(x, d, order=order, **kwargs)
    if method == 'rls':
        return rls(x, d, order=order, **kwargs)
    if method == 'apa':
        return affine_projection(x, d, order=order, **kwargs)
    if method == 'fdaf':
        block_size = kwargs.pop('block_size', order)
        return frequency_domain_lms(x, d, block_size, **kwargs)
    if method.startswith('sign'):
        variant = kwargs.pop('variant', 'sign_error')
        return sign_lms(x, d, order=order, variant=variant, **kwargs)
    return _py_adaptive_filter(x, d, method=method, order=order, **kwargs)


lms = _c_lms_public
rls = _c_rls_public
adaptive_filter = _c_adaptive_filter


# ── C-only helpers exposed at module level ────────────────────────────────
# These functions have C implementations but no pure-Python counterpart in
# the signal module.  They are available only when the C library is loaded.

def c_lms(x, d, w, y, n, order, mu):
    """LMS adaptive filter (C library).  Returns None if unavailable."""
    lib = _get_c_lib()
    if lib is None:
        return None
    x_p, x_arr = _to_dptr(x)
    d_p, d_arr = _to_dptr(d)
    w_arr = _np.ascontiguousarray(w, dtype=_np.float64)
    y_arr = _np.empty(n, dtype=_np.float64)
    lib.hala_signal_lms(
        x_p, d_p,
        w_arr.ctypes.data_as(_c_double_p),
        y_arr.ctypes.data_as(_c_double_p),
        _ctypes.c_int(n), _ctypes.c_int(order), _ctypes.c_double(mu),
    )
    return w_arr, y_arr


def c_rls(x, d, w, y, n, order, lam):
    """RLS adaptive filter (C library).  Returns None if unavailable."""
    lib = _get_c_lib()
    if lib is None:
        return None
    x_p, x_arr = _to_dptr(x)
    d_p, d_arr = _to_dptr(d)
    w_arr = _np.ascontiguousarray(w, dtype=_np.float64)
    y_arr = _np.empty(n, dtype=_np.float64)
    lib.hala_signal_rls(
        x_p, d_p,
        w_arr.ctypes.data_as(_c_double_p),
        y_arr.ctypes.data_as(_c_double_p),
        _ctypes.c_int(n), _ctypes.c_int(order), _ctypes.c_double(lam),
    )
    return w_arr, y_arr


def c_mfcc(x, n, out_n_coeffs, n_filters=26, n_fft=512, hop=256, sample_rate=16000):
    """MFCC feature extraction (C library).  Returns None if unavailable."""
    lib = _get_c_lib()
    if lib is None:
        return None
    x_arr = _np.ascontiguousarray(x, dtype=_np.float64)
    out = _np.empty(out_n_coeffs, dtype=_np.float64)
    lib.hala_signal_mfcc(
        x_arr.ctypes.data_as(_c_double_p), _ctypes.c_int(n),
        out.ctypes.data_as(_c_double_p),
        _ctypes.c_int(n_filters), _ctypes.c_int(n_fft),
        _ctypes.c_int(hop), _ctypes.c_int(sample_rate),
    )
    return out


def c_hilbert(x):
    """Hilbert transform (C library).  Returns (envelope, phase) or None."""
    lib = _get_c_lib()
    if lib is None:
        return None
    x_arr = _np.ascontiguousarray(x, dtype=_np.float64)
    n = len(x_arr)
    env = _np.empty(n, dtype=_np.float64)
    phase = _np.empty(n, dtype=_np.float64)
    lib.hala_signal_hilbert(
        x_arr.ctypes.data_as(_c_double_p),
        env.ctypes.data_as(_c_double_p),
        phase.ctypes.data_as(_c_double_p),
        _ctypes.c_int(n),
    )
    return env, phase
