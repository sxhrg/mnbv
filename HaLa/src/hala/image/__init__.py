"""
HaLa 图像处理模块

提供图像读写、滤波、变换、分割、形态学操作等功能。
对标 MATLAB Image Processing Toolbox。
"""

from hala.image._surface import (
    PythonSurfaceBackendPacket,
    get_c_library as _get_c_lib,
    python_surface_backend_packet,
)
from hala.image.io import (
    imread, imwrite, imshow,
    imsave, iminfo, build_image_io_metadata_package,
)
from hala.image.transform import (
    resize, rescale, rotate,
    warp, warp_affine, warp_perspective,
    crop, pad, flip, mirror,
)
from hala.image.filters import (
    convolve2d,
    gaussian, median, bilateral,
    sobel, prewitt, laplacian, canny,
    sharpen, unsharp_mask,
    wiener, denoise_tv, denoise_nl_means,
)
from hala.image.morphology import (
    erosion, dilation, opening, closing,
    gradient, tophat, blackhat,
    skeletonize, thin,
    disk, square, rectangle, diamond, cross,
)
from hala.image.segmentation import (
    threshold_otsu, threshold_adaptive,
    watershed, felzenszwalb, slic,
    find_contours, label, regionprops as _segmentation_regionprops,
)
from hala.image.color import (
    rgb2gray, gray2rgb,
    rgb2hsv, hsv2rgb,
    rgb2lab, lab2rgb,
    rgb2ycbcr, ycbcr2rgb,
    adjust_brightness, adjust_contrast, adjust_gamma,
    histogram, histeq, clahe,
    ColorSpaceRecord, ColorSpaceTable, PixelObject, ColorConversionTraceStep, ColorConversionTrace, PrecisionCard,
    ConversionTrajectoryRecord, build_color_space_table,
    list_color_spaces, describe_color_space, make_pixel_object,
    convert_pixel_object, compute_precision_card,
    convert_image_colorspace, image_to_gray,
    split_image_channels, merge_image_channels, delta_e_map,
)
from hala.image.foundation import (
    HALA_IMAGE_FOUNDATION_PACKET,
    HALA_IMAGE_WORKSPACE_ENTRY_ID,
    ImageAcceptanceCase,
    ImageAcceptanceEvaluation,
    ImageAcceptanceGate,
    ImageAcceptanceReport,
    ImageCapabilityContract,
    ImageCapabilityCommitmentMatrix,
    ImageCommitmentLevel,
    ImageAssetDriftCheck,
    ImageAssetDriftAuditReport,
    ImageAssetSyncStatus,
    ImageAssetSyncAuditReport,
    ImageWorkspaceRecordSyncStatus,
    ImageWorkspaceRecordSyncAuditReport,
    ImageDatasetSamplePackage,
    ImageExternalBridgePlan,
    ImageFreezeAuditCheck,
    ImageFreezeAuditReport,
    ImageFoundationReadinessSnapshot,
    ImageFormalAssetPack,
    ImageFoundationQuartet,
    ImageFoundationQuartetAudit,
    ImageFormalObject,
    ImageFormalObjectSemantics,
    ImageFoundationPacket,
    ImageGateEvaluation,
    ImageGateDimension,
    ImageHardwareEvaluationLane,
    ImageHardwarePromotionEvaluation,
    ImageProcessingCachePackage,
    ImagePerformanceBaseline,
    ImageRelationContract,
    ImageSharedFoundationRecyclePoint,
    ImageStage,
    ImageStageDeliverable,
    ImageTaskSheetEntry,
    ImageTemplateAsset,
    ImageVisualResultObjectPackage,
    ImageWorkflowServiceBinding,
    ImageWorkspaceEntry,
    ImageWorkflowContract,
    build_image_capability_commitment_matrix,
    build_image_algorithm_chain_sample,
    build_image_internal_wide_gamut_bridge_sample,
    build_image_io_metadata_reproducibility_sample,
    build_image_processing_cache_package,
    build_image_regression_sample_package,
    build_image_teaching_sample,
    build_image_visual_result_object_package,
    visual_object_modeling_and_capture_boundary_confirmation,
    data_ingress_and_annotation_asset_loading,
    algorithm_selection_and_processing_chain_configuration,
    frozen_image_color_space_table,
    frozen_image_conversion_trajectory_record,
    frozen_image_foundation_quartet,
    audit_image_foundation_quartet,
    frozen_image_foundation_packet,
    frozen_image_pixel_object,
    frozen_image_processing_cache_package,
    frozen_image_precision_card,
    frozen_image_visual_result_object_package,
    hala_image_archive_assets,
    hala_image_asset,
    hala_image_capability_commitment_matrix,
    hala_image_color_space_table,
    hala_image_conversion_trajectory_record,
    hala_image_foundation_asset_document,
    hala_image_foundation_asset_document_read,
    hala_image_foundation_asset_documents,
    hala_image_foundation_asset_sync_audit,
    hala_image_foundation_asset_status,
    hala_image_foundation_quartet,
    hala_image_write_foundation_asset_document,
    hala_image_write_foundation_asset_documents,
    hala_image_write_foundation_assets,
    hala_image_workspace_record,
    hala_image_workspace_record_file,
    hala_image_workspace_record_names,
    hala_image_workspace_record_status,
    hala_image_workspace_record_sync_audit,
    hala_image_workspace_record_text,
    hala_image_workspace_records,
    hala_image_generated_workspace_records,
    hala_image_workspace_record_manifest,
    hala_image_write_workspace_record,
    hala_image_write_workspace_records,
    hala_image_asset_file,
    hala_image_asset_digest,
    hala_image_asset_logical_path,
    hala_image_asset_manifest,
    hala_image_asset_names,
    hala_image_asset_text,
    hala_image_asset_version,
    hala_image_algorithm_chain_sample,
    hala_image_assets,
    hala_image_generated_assets,
    hala_image_compare_assets,
    hala_image_foundation_drift_audit,
    hala_image_foundation_freeze_audit,
    hala_image_foundation_readiness_snapshot,
    hala_image_hardware_promotion_evaluation,
    hala_image_internal_wide_gamut_bridge_sample,
    hala_image_io_metadata_reproducibility_sample,
    hala_image_performance_baseline,
    hala_image_pixel_object,
    hala_image_processing_cache_package,
    hala_image_precision_card,
    hala_image_teaching_sample,
    hala_image_visual_result_object_package,
    image_foundation_packet,
    image_foundation_quartet,
    image_foundation_drift_audit,
    image_foundation_freeze_audit,
    image_foundation_readiness_snapshot,
    image_workspace_entry,
    hala_image_workspace_entry,
    image_acceptance_report,
    hala_image_foundation_packet,
    image_foundation_manifest,
    image_regression_sample_package,
    image_regression_sample_packages,
)
from hala.image.feature import (
    corner_harris, corner_shi_tomasi,
    blob_dog, blob_log, blob_doh,
    hog, lbp,
)
from hala.image.registration import (
    RegistrationResult,
    match_template,
    match_template_ssd,
    ransac_homography,
    register_phase_correlation,
    register_features,
    blend_alpha,
    blend_linear,
    blend_multiband,
    blend_feather,
    stitch_pair,
)
from hala.image.video import (
    VideoReader, VideoWriter, VideoProcessor,
    frame_interpolation, temporal_median, motion_energy, video_summary,
)
from hala.image.regionprops import (
    RegionProperties, regionprops as regionprops_detailed,
    label_image, find_contours as find_contours_detailed,
    contour_area, contour_perimeter, convex_hull_area, filter_by_area, match_shapes,
)
from hala.image.medical import (
    window_level, hounsfield_to_density, dicom_normalize,
    region_growing, watershed_simple, active_contour,
    otsu_threshold, adaptive_threshold,
    histogram_equalization, clahe as clahe_medical,
    gaussian_filter_2d, median_filter_2d, unsharp_mask as unsharp_mask_medical,
    frangi_filter, distance_transform, skeleton, fill_holes,
)
from hala.image.measure import (
    moments, centroid, inertia_tensor,
    perimeter, area, circularity,
    psnr, ssim, mse,
)


# Importing the ``hala.image.regionprops`` submodule updates the package attribute
# named ``regionprops`` to point at that module. Restore the documented top-level
# callable from ``hala.image.segmentation`` after the submodule import completes.
regionprops = _segmentation_regionprops


_IMAGE_SURFACE_OPERATIONS = (
    "pixel_object",
    "color_space_table",
    "conversion_trajectory_record",
    "precision_card",
    "capability_commitment_matrix",
    "visual_object_modeling_and_capture_boundary_confirmation",
    "data_ingress_and_annotation_asset_loading",
    "algorithm_selection_and_processing_chain_configuration",
    "workspace_entry",
    "filters",
    "segmentation",
    "morphology",
    "transforms",
    "features",
    "registration",
    "template_matching",
    "blending",
    "stitching",
    "measurement",
    "video",
)


def image_surface_packet() -> PythonSurfaceBackendPacket:
    """返回 image facade 的 backend/fallback 编排视图。"""
    return python_surface_backend_packet("image", _IMAGE_SURFACE_OPERATIONS)

def foundation_manifest():
    return image_foundation_manifest()


__all__ = [
    # I/O
    "imread", "imwrite", "imshow", "imsave", "iminfo", "build_image_io_metadata_package",

    # 变换
    "resize", "rescale", "rotate",
    "warp", "warp_affine", "warp_perspective",
    "crop", "pad", "flip", "mirror",

    # 滤波
    "convolve2d",
    "gaussian", "median", "bilateral",
    "sobel", "prewitt", "laplacian", "canny",
    "sharpen", "unsharp_mask",
    "wiener", "denoise_tv", "denoise_nl_means",

    # 形态学
    "erosion", "dilation", "opening", "closing",
    "gradient", "tophat", "blackhat",
    "skeletonize", "thin",
    "disk", "square", "rectangle", "diamond", "cross",

    # 分割
    "threshold_otsu", "threshold_adaptive",
    "watershed", "felzenszwalb", "slic",
    "find_contours", "label", "regionprops",

    # 颜色
    "rgb2gray", "gray2rgb",
    "rgb2hsv", "hsv2rgb",
    "rgb2lab", "lab2rgb",
    "rgb2ycbcr", "ycbcr2rgb",
    "adjust_brightness", "adjust_contrast", "adjust_gamma",
    "histogram", "histeq", "clahe",
    "ColorSpaceRecord", "ColorSpaceTable", "PixelObject", "ColorConversionTraceStep", "ColorConversionTrace", "PrecisionCard",
    "ConversionTrajectoryRecord", "build_color_space_table",
    "list_color_spaces", "describe_color_space", "make_pixel_object",
    "convert_pixel_object", "compute_precision_card",
    "convert_image_colorspace", "image_to_gray",
    "split_image_channels", "merge_image_channels", "delta_e_map",
    "HALA_IMAGE_FOUNDATION_PACKET",
    "HALA_IMAGE_WORKSPACE_ENTRY_ID",
    "ImageAcceptanceCase",
    "ImageAcceptanceEvaluation",
    "ImageAcceptanceGate",
    "ImageAcceptanceReport",
    "ImageCapabilityContract",
    "ImageCapabilityCommitmentMatrix",
    "ImageCommitmentLevel",
    "ImageAssetDriftCheck",
    "ImageAssetDriftAuditReport",
    "ImageAssetSyncStatus",
    "ImageAssetSyncAuditReport",
    "ImageWorkspaceRecordSyncStatus",
    "ImageWorkspaceRecordSyncAuditReport",
    "ImageDatasetSamplePackage",
    "ImageExternalBridgePlan",
    "ImageFreezeAuditCheck",
    "ImageFreezeAuditReport",
    "ImageFoundationReadinessSnapshot",
    "ImageFormalAssetPack",
    "ImageFoundationQuartet",
    "ImageFoundationQuartetAudit",
    "ImageFormalObject",
    "ImageFormalObjectSemantics",
    "ImageFoundationPacket",
    "ImageGateEvaluation",
    "ImageGateDimension",
    "ImageHardwareEvaluationLane",
    "ImageHardwarePromotionEvaluation",
    "ImageProcessingCachePackage",
    "ImagePerformanceBaseline",
    "ImageRelationContract",
    "ImageSharedFoundationRecyclePoint",
    "ImageStage",
    "ImageStageDeliverable",
    "ImageTaskSheetEntry",
    "ImageTemplateAsset",
    "ImageVisualResultObjectPackage",
    "ImageWorkspaceEntry",
    "ImageWorkflowServiceBinding",
    "ImageWorkflowContract",
    "build_image_capability_commitment_matrix",
    "build_image_algorithm_chain_sample",
    "build_image_internal_wide_gamut_bridge_sample",
    "build_image_io_metadata_reproducibility_sample",
    "build_image_processing_cache_package",
    "build_image_regression_sample_package",
    "build_image_teaching_sample",
    "build_image_visual_result_object_package",
    "visual_object_modeling_and_capture_boundary_confirmation",
    "data_ingress_and_annotation_asset_loading",
    "algorithm_selection_and_processing_chain_configuration",
    "frozen_image_color_space_table",
    "frozen_image_conversion_trajectory_record",
    "frozen_image_foundation_quartet",
    "audit_image_foundation_quartet",
    "frozen_image_foundation_packet",
    "frozen_image_pixel_object",
    "frozen_image_processing_cache_package",
    "frozen_image_precision_card",
    "frozen_image_visual_result_object_package",
    "hala_image_archive_assets",
    "hala_image_asset",
    "hala_image_capability_commitment_matrix",
    "hala_image_color_space_table",
    "hala_image_conversion_trajectory_record",
    "hala_image_foundation_asset_document",
    "hala_image_foundation_asset_document_read",
    "hala_image_foundation_asset_documents",
    "hala_image_foundation_asset_sync_audit",
    "hala_image_foundation_asset_status",
    "hala_image_foundation_quartet",
    "hala_image_write_foundation_asset_document",
    "hala_image_write_foundation_asset_documents",
    "hala_image_write_foundation_assets",
    "hala_image_workspace_record",
    "hala_image_workspace_record_file",
    "hala_image_workspace_record_names",
    "hala_image_workspace_record_status",
    "hala_image_workspace_record_sync_audit",
    "hala_image_workspace_record_text",
    "hala_image_workspace_records",
    "hala_image_generated_workspace_records",
    "hala_image_workspace_record_manifest",
    "hala_image_write_workspace_record",
    "hala_image_write_workspace_records",
    "hala_image_asset_file",
    "hala_image_asset_digest",
    "hala_image_asset_logical_path",
    "hala_image_asset_manifest",
    "hala_image_asset_names",
    "hala_image_asset_text",
    "hala_image_asset_version",
    "hala_image_algorithm_chain_sample",
    "hala_image_assets",
    "hala_image_generated_assets",
    "hala_image_compare_assets",
    "hala_image_foundation_drift_audit",
    "hala_image_foundation_freeze_audit",
    "hala_image_foundation_readiness_snapshot",
    "hala_image_hardware_promotion_evaluation",
    "hala_image_internal_wide_gamut_bridge_sample",
    "hala_image_io_metadata_reproducibility_sample",
    "hala_image_performance_baseline",
    "hala_image_pixel_object",
    "hala_image_processing_cache_package",
    "hala_image_precision_card",
    "hala_image_teaching_sample",
    "hala_image_visual_result_object_package",
    "image_foundation_packet",
    "image_foundation_quartet",
    "image_foundation_drift_audit",
    "image_foundation_freeze_audit",
    "image_foundation_readiness_snapshot",
    "image_workspace_entry",
    "hala_image_workspace_entry",
    "image_acceptance_report",
    "hala_image_foundation_packet",
    "image_foundation_manifest",
    "image_regression_sample_package",
    "image_regression_sample_packages",

    # 特征
    "corner_harris", "corner_shi_tomasi",
    "blob_dog", "blob_log", "blob_doh",
    "hog", "lbp",
    "match_template",
    "match_template_ssd",
    "RegistrationResult",
    "ransac_homography",
    "register_phase_correlation",
    "register_features",
    "blend_alpha",
    "blend_linear",
    "blend_multiband",
    "blend_feather",
    "stitch_pair",

    # 测量
    "moments", "centroid", "inertia_tensor",
    "perimeter", "area", "circularity",
    "psnr", "ssim", "mse",

    # 视频处理
    "VideoReader", "VideoWriter", "VideoProcessor",
    "frame_interpolation", "temporal_median", "motion_energy", "video_summary",

    # 区域属性
    "RegionProperties", "regionprops_detailed",
    "label_image", "find_contours_detailed", "filter_by_area",
    "contour_area", "contour_perimeter", "convex_hull_area", "match_shapes",

    # 医学图像
    "window_level", "hounsfield_to_density", "dicom_normalize",
    "region_growing", "watershed_simple", "active_contour",
    "otsu_threshold", "adaptive_threshold",
    "histogram_equalization", "clahe_medical",
    "gaussian_filter_2d", "median_filter_2d", "unsharp_mask_medical",
    "frangi_filter", "distance_transform", "skeleton", "fill_holes",
    "PythonSurfaceBackendPacket",
    "image_surface_packet",
    "foundation_manifest",
]


# ============================================================================
# C-accelerated forwarding layer (ctypes -> libhala_c, Python fallback)
# ============================================================================
#
# For functions that have C implementations in the shared library we provide
# thin wrappers that attempt the C fast-path first and fall back to the pure
# Python implementation on any failure (library missing, wrong signature, etc.).
#
# The C library is loaded lazily via hala._c_bridge so there is zero overhead
# when the native library is not present.
# ============================================================================

import ctypes as _ctypes
import numpy as _np


_c_double_p = _ctypes.POINTER(_ctypes.c_double)
_c_int_p = _ctypes.POINTER(_ctypes.c_int)
_c_uint8_p = _ctypes.POINTER(_ctypes.c_uint8)


def _to_dptr(arr):
    """Contiguous float64 array -> (c_double*, arr)."""
    arr = _np.ascontiguousarray(arr, dtype=_np.float64)
    return arr.ctypes.data_as(_c_double_p), arr


def _to_u8ptr(arr):
    """Contiguous uint8 array -> (c_uint8*, arr)."""
    arr = _np.ascontiguousarray(arr, dtype=_np.uint8)
    return arr.ctypes.data_as(_c_uint8_p), arr


# ── Filters ────────────────────────────────────────────────────────────────

_py_gaussian = gaussian

def _c_gaussian(image, sigma=1.0, truncate=4.0):
    try:
        from hala._c_bridge import c_gaussian_blur
        r = c_gaussian_blur(image, sigma)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_gaussian(image, sigma=sigma, truncate=truncate)

gaussian = _c_gaussian


_py_median = median

def _c_median(image, size=3):
    try:
        from hala._c_bridge import c_median_filter
        r = c_median_filter(image, size)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_median(image, size=size)

median = _c_median


_py_bilateral = bilateral

def _c_bilateral(image, sigma_color=0.1, sigma_space=15.0):
    try:
        from hala._c_bridge import c_bilateral_filter
        r = c_bilateral_filter(image, sigma_space, sigma_color)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_bilateral(image, sigma_color=sigma_color, sigma_space=sigma_space)

bilateral = _c_bilateral


_py_sobel = sobel

def _c_sobel(image, axis=None):
    try:
        from hala._c_bridge import c_sobel as _c_sobel_bridge
        r = _c_sobel_bridge(image)
        if r is not None:
            gx, gy, mag = r
            if axis == 0:
                return gy
            elif axis == 1:
                return gx
            return mag
    except Exception:
        pass
    return _py_sobel(image, axis=axis)

sobel = _c_sobel


_py_canny = canny

def _c_canny(image, low_threshold=0.1, high_threshold=0.2, sigma=1.0):
    try:
        from hala._c_bridge import c_canny as _c_canny_bridge
        r = _c_canny_bridge(image, low_threshold, high_threshold)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_canny(image, low_threshold=low_threshold,
                     high_threshold=high_threshold, sigma=sigma)

canny = _c_canny


_py_unsharp_mask = unsharp_mask

def _c_unsharp_mask(image, radius=1.0, amount=1.0, threshold=0.0):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            src_p, src = _to_dptr(image.ravel())
            dst = _np.empty(w * h, dtype=_np.float64)
            dst_p = dst.ctypes.data_as(_c_double_p)
            lib.hala_image_filter_unsharp(src_p, dst_p, w, h,
                                          _ctypes.c_double(radius),
                                          _ctypes.c_double(amount))
            return dst.reshape(h, w)
        except Exception:
            pass
    return _py_unsharp_mask(image, radius=radius, amount=amount,
                            threshold=threshold)

unsharp_mask = _c_unsharp_mask


_py_denoise_tv = denoise_tv

def _c_denoise_tv(image, weight=0.1, max_iter=200, eps=1e-3):
    try:
        from hala._c_bridge import c_tv_denoise
        r = c_tv_denoise(image, weight, max_iter)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_denoise_tv(image, weight=weight, max_iter=max_iter, eps=eps)

denoise_tv = _c_denoise_tv


_py_denoise_nl_means = denoise_nl_means

def _c_denoise_nl_means(image, patch_size=7, patch_distance=11, h=0.1):
    try:
        from hala._c_bridge import c_nlmeans
        r = c_nlmeans(image, patch_size, patch_distance, h)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_denoise_nl_means(image, patch_size=patch_size,
                                patch_distance=patch_distance, h=h)

denoise_nl_means = _c_denoise_nl_means


# ── Color / Histogram ─────────────────────────────────────────────────────

_py_histeq = histeq

def _c_histeq(image, bins=256):
    try:
        from hala._c_bridge import c_histogram_eq
        r = c_histogram_eq(image)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_histeq(image, bins=bins)

histeq = _c_histeq


_py_clahe = clahe

def _c_clahe(image, clip_limit=0.01, grid_size=None, bins=256):
    try:
        from hala._c_bridge import c_clahe as _c_clahe_bridge
        tw = grid_size[1] if grid_size else 8
        th = grid_size[0] if grid_size else 8
        r = _c_clahe_bridge(image, tw, th, clip_limit)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_clahe(image, clip_limit=clip_limit, grid_size=grid_size,
                     bins=bins)

clahe = _c_clahe


_py_rgb2gray = rgb2gray

def _c_rgb2gray(image):
    try:
        from hala._c_bridge import c_rgb2gray as _c_rgb2gray_bridge
        r = _c_rgb2gray_bridge(image)
        if r is not None:
            return r
    except Exception:
        pass
    return _py_rgb2gray(image)

rgb2gray = _c_rgb2gray


_py_rgb2hsv = rgb2hsv

def _c_rgb2hsv(image):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            src_p, src = _to_dptr(image.ravel())
            dst = _np.empty(w * h * 3, dtype=_np.float64)
            dst_p = dst.ctypes.data_as(_c_double_p)
            lib.hala_image_transform_rgb2hsv(src_p, dst_p, w, h)
            return dst.reshape(h, w, 3)
        except Exception:
            pass
    return _py_rgb2hsv(image)

rgb2hsv = _c_rgb2hsv


_py_rgb2lab = rgb2lab

def _c_rgb2lab(image):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            src_p, src = _to_dptr(image.ravel())
            dst = _np.empty(w * h * 3, dtype=_np.float64)
            dst_p = dst.ctypes.data_as(_c_double_p)
            lib.hala_image_transform_rgb2lab(src_p, dst_p, w, h)
            return dst.reshape(h, w, 3)
        except Exception:
            pass
    return _py_rgb2lab(image)

rgb2lab = _c_rgb2lab


# ── Segmentation ──────────────────────────────────────────────────────────

_py_threshold_otsu = threshold_otsu

def _c_threshold_otsu(image):
    return _py_threshold_otsu(image)

threshold_otsu = _c_threshold_otsu


_py_threshold_adaptive = threshold_adaptive

def _c_threshold_adaptive(image, block_size=35, method='gaussian', offset=0):
    return _py_threshold_adaptive(image, block_size=block_size,
                                  method=method, offset=offset)

threshold_adaptive = _c_threshold_adaptive


_py_watershed = watershed

def _c_watershed(image, markers):
    return _py_watershed(image, markers)

watershed = _c_watershed


_py_slic = slic

def _c_slic(image, n_segments=100, compactness=10.0, max_iter=10):
    return _py_slic(image, n_segments=n_segments, compactness=compactness,
                    max_iter=max_iter)

slic = _c_slic


_py_label = label

def _c_label(binary_image, connectivity=None):
    return _py_label(binary_image, connectivity=connectivity)

label = _c_label


# ── Transforms ────────────────────────────────────────────────────────────

_py_resize = resize

def _c_resize(image, output_shape, order=1, mode='reflect',
              preserve_range=False, anti_aliasing=True):
    lib = _get_c_lib()
    if lib is not None:
        try:
            new_h, new_w = output_shape[:2]
            h, w = image.shape[:2]
            src_p, src = _to_dptr(image.ravel())
            dst = _np.empty(new_w * new_h, dtype=_np.float64)
            dst_p = dst.ctypes.data_as(_c_double_p)
            if order >= 3:
                lib.hala_image_transform_resize_bicubic(
                    src_p, dst_p, w, h, new_w, new_h)
            else:
                lib.hala_image_transform_resize_bilinear(
                    src_p, dst_p, w, h, new_w, new_h)
            return dst.reshape(new_h, new_w)
        except Exception:
            pass
    return _py_resize(image, output_shape, order=order, mode=mode,
                      preserve_range=preserve_range,
                      anti_aliasing=anti_aliasing)

resize = _c_resize


_py_rotate = rotate

def _c_rotate(image, angle, center=None, order=1, mode='constant', cval=0):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            src_p, src = _to_dptr(image.ravel())
            dst = _np.empty(w * h, dtype=_np.float64)
            dst_p = dst.ctypes.data_as(_c_double_p)
            cx = center[1] if center else w / 2.0
            cy = center[0] if center else h / 2.0
            lib.hala_image_transform_rotate(
                src_p, dst_p, w, h,
                _ctypes.c_double(angle), _ctypes.c_double(cx),
                _ctypes.c_double(cy))
            return dst.reshape(h, w)
        except Exception:
            pass
    return _py_rotate(image, angle, center=center, order=order,
                      mode=mode, cval=cval)

rotate = _c_rotate


# ── Morphology ────────────────────────────────────────────────────────────

_py_erosion = erosion

def _c_erosion(image, selem=None, iterations=1):
    try:
        from hala._c_bridge import c_erode
        if selem is None:
            selem = _np.ones((3, 3), dtype=_np.uint8)
        r = c_erode(image.astype(_np.uint8), selem.astype(_np.uint8))
        if r is not None:
            for _ in range(iterations - 1):
                r = c_erode(r, selem.astype(_np.uint8))
            return r
    except Exception:
        pass
    return _py_erosion(image, selem=selem, iterations=iterations)

erosion = _c_erosion


_py_dilation = dilation

def _c_dilation(image, selem=None, iterations=1):
    try:
        from hala._c_bridge import c_dilate
        if selem is None:
            selem = _np.ones((3, 3), dtype=_np.uint8)
        r = c_dilate(image.astype(_np.uint8), selem.astype(_np.uint8))
        if r is not None:
            for _ in range(iterations - 1):
                r = c_dilate(r, selem.astype(_np.uint8))
            return r
    except Exception:
        pass
    return _py_dilation(image, selem=selem, iterations=iterations)

dilation = _c_dilation


_py_opening = opening

def _c_opening(image, selem=None):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            se = selem if selem is not None else _np.ones((3, 3), dtype=_np.uint8)
            sh, sw = se.shape[:2]
            src_p, src = _to_u8ptr(image.ravel())
            se_p, se_arr = _to_u8ptr(se.ravel())
            dst = _np.empty(w * h, dtype=_np.uint8)
            dst_p = dst.ctypes.data_as(_c_uint8_p)
            lib.hala_image_morph_open(src_p, dst_p, w, h, se_p, sw, sh)
            return dst.reshape(h, w)
        except Exception:
            pass
    return _py_opening(image, selem=selem)

opening = _c_opening


_py_closing = closing

def _c_closing(image, selem=None):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            se = selem if selem is not None else _np.ones((3, 3), dtype=_np.uint8)
            sh, sw = se.shape[:2]
            src_p, src = _to_u8ptr(image.ravel())
            se_p, se_arr = _to_u8ptr(se.ravel())
            dst = _np.empty(w * h, dtype=_np.uint8)
            dst_p = dst.ctypes.data_as(_c_uint8_p)
            lib.hala_image_morph_close(src_p, dst_p, w, h, se_p, sw, sh)
            return dst.reshape(h, w)
        except Exception:
            pass
    return _py_closing(image, selem=selem)

closing = _c_closing


_py_skeletonize = skeletonize

def _c_skeletonize(image):
    try:
        from hala._c_bridge import c_skeleton
        r = c_skeleton(image.astype(_np.uint8))
        if r is not None:
            return r.astype(bool)
    except Exception:
        pass
    return _py_skeletonize(image)

skeletonize = _c_skeletonize


# ── Features ──────────────────────────────────────────────────────────────

_py_corner_harris = corner_harris

def _c_corner_harris(image, k=0.05, sigma=1.0):
    try:
        from hala._c_bridge import c_harris
        r = c_harris(image, k=k, thresh=0.0, max_pts=image.shape[0] * image.shape[1])
        if r is not None:
            # Build a response map from keypoint list
            resp = _np.zeros(image.shape[:2], dtype=_np.float64)
            for x, y, response in r:
                if 0 <= y < resp.shape[0] and 0 <= x < resp.shape[1]:
                    resp[y, x] = response
            return resp
    except Exception:
        pass
    return _py_corner_harris(image, k=k, sigma=sigma)

corner_harris = _c_corner_harris


_py_hog = hog

def _c_hog(image, orientations=9, pixels_per_cell=(8, 8),
           cells_per_block=(3, 3), visualize=False, feature_vector=True):
    lib = _get_c_lib()
    if lib is not None and not visualize:
        try:
            h, w = image.shape[:2]
            cy, cx = pixels_per_cell
            n_cells_y = h // cy
            n_cells_x = w // cx
            n_feat = n_cells_y * n_cells_x * orientations
            src_p, src = _to_dptr(image.ravel())
            feat = _np.empty(n_feat, dtype=_np.float64)
            feat_p = feat.ctypes.data_as(_c_double_p)
            lib.hala_image_feature_hog(src_p, feat_p, w, h,
                                        orientations, cx, cy)
            if feature_vector:
                return feat
            return feat.reshape(n_cells_y, n_cells_x, orientations)
        except Exception:
            pass
    return _py_hog(image, orientations=orientations,
                   pixels_per_cell=pixels_per_cell,
                   cells_per_block=cells_per_block,
                   visualize=visualize, feature_vector=feature_vector)

hog = _c_hog


_py_lbp = lbp

def _c_lbp(image, P=8, R=1.0, method='default'):
    lib = _get_c_lib()
    if lib is not None:
        try:
            h, w = image.shape[:2]
            src_p, src = _to_dptr(image.ravel())
            dst = _np.empty(w * h, dtype=_np.float64)
            dst_p = dst.ctypes.data_as(_c_double_p)
            lib.hala_image_feature_lbp(src_p, dst_p, w, h, P,
                                        _ctypes.c_double(R))
            return dst.reshape(h, w)
        except Exception:
            pass
    return _py_lbp(image, P=P, R=R, method=method)

lbp = _c_lbp


# ── Measure ───────────────────────────────────────────────────────────────

_py_moments = moments

def _c_moments(image, order=3):
    try:
        from hala._c_bridge import c_hu_moments
        hu = c_hu_moments(image)
        if hu is not None:
            # Hu moments are a subset; fall through to Python for full moments
            # but expose the fast path when order <= 1 (centroid-level)
            pass
    except Exception:
        pass
    return _py_moments(image, order=order)

moments = _c_moments
