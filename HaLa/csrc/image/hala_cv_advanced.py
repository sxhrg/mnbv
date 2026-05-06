"""
hala_cv_advanced.py - Python bindings for advanced computer vision functions

Part of HaLa Image/CV/Video subsystem
"""

import ctypes
import numpy as np
from typing import Tuple, List, Optional
import os

# Load HaLa library
_lib = None
try:
    _lib = ctypes.CDLL("libhala.so")
except:
    try:
        _lib = ctypes.CDLL("hala.dll")
    except:
        raise ImportError("Could not load HaLa library")

# Define structures
class HalaArray(ctypes.Structure):
    _fields_ = [
        ("data", ctypes.c_void_p),
        ("shape", ctypes.POINTER(ctypes.c_int64)),
        ("ndim", ctypes.c_int32),
        ("size", ctypes.c_int64),
        ("dtype", ctypes.c_int32),
    ]

class HalaDetection(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_int32),
        ("y", ctypes.c_int32),
        ("width", ctypes.c_int32),
        ("height", ctypes.c_int32),
        ("score", ctypes.c_double),
    ]

class HalaDetectionList(ctypes.Structure):
    _fields_ = [
        ("num_detections", ctypes.c_int32),
        ("detections", ctypes.POINTER(HalaDetection)),
    ]

class HalaPoseKeypoint(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_double),
        ("y", ctypes.c_double),
        ("confidence", ctypes.c_double),
        ("type", ctypes.c_int32),
    ]

class HalaPose(ctypes.Structure):
    _fields_ = [
        ("keypoints", HalaPoseKeypoint * 18),
        ("overall_confidence", ctypes.c_double),
    ]

class HalaPoseResult(ctypes.Structure):
    _fields_ = [
        ("num_poses", ctypes.c_int32),
        ("poses", ctypes.POINTER(HalaPose)),
    ]

class HalaFaceBBox(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_int32),
        ("y", ctypes.c_int32),
        ("width", ctypes.c_int32),
        ("height", ctypes.c_int32),
        ("confidence", ctypes.c_double),
    ]

class HalaFaceLandmark(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_double),
        ("y", ctypes.c_double),
    ]

class HalaFace(ctypes.Structure):
    _fields_ = [
        ("bbox", HalaFaceBBox),
        ("landmarks", HalaFaceLandmark * 5),
        ("embedding", ctypes.POINTER(ctypes.c_double)),
        ("embedding_dim", ctypes.c_int32),
    ]

class HalaFaceResult(ctypes.Structure):
    _fields_ = [
        ("num_faces", ctypes.c_int32),
        ("faces", ctypes.POINTER(HalaFace)),
    ]

# Helper functions
def numpy_to_hala(arr: np.ndarray) -> ctypes.POINTER(HalaArray):
    """Convert numpy array to HaLa array"""
    # This is a simplified version - actual implementation would need proper conversion
    hala_arr = HalaArray()
    hala_arr.data = arr.ctypes.data_as(ctypes.c_void_p)
    hala_arr.ndim = arr.ndim
    hala_arr.size = arr.size
    return ctypes.pointer(hala_arr)

def hala_to_numpy(hala_arr: ctypes.POINTER(HalaArray)) -> np.ndarray:
    """Convert HaLa array to numpy array"""
    # Simplified version
    if not hala_arr:
        return None
    shape = tuple(hala_arr.contents.shape[i] for i in range(hala_arr.contents.ndim))
    return np.ctypeslib.as_array(
        ctypes.cast(hala_arr.contents.data, ctypes.POINTER(ctypes.c_double)),
        shape=shape
    )

# ══════════════════════════════════════════════════════════════════
#  Optical Flow
# ══════════════════════════════════════════════════════════════════

_lib.hala_optical_flow_lk.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(ctypes.POINTER(HalaArray)),
    ctypes.c_int32
]
_lib.hala_optical_flow_lk.restype = ctypes.c_int32

def optical_flow_lk(img1: np.ndarray, img2: np.ndarray,
                    points: np.ndarray, window_size: int = 15) -> np.ndarray:
    """
    Compute Lucas-Kanade optical flow.

    Args:
        img1: First image (H, W)
        img2: Second image (H, W)
        points: Points to track (N, 2)
        window_size: Window size for flow computation

    Returns:
        Flow vectors (N, 2)
    """
    h_img1 = numpy_to_hala(img1)
    h_img2 = numpy_to_hala(img2)
    h_points = numpy_to_hala(points)
    h_flow = ctypes.POINTER(HalaArray)()

    status = _lib.hala_optical_flow_lk(h_img1, h_img2, h_points,
                                       ctypes.byref(h_flow), window_size)

    if status == 0:
        return hala_to_numpy(h_flow)
    return None

_lib.hala_optical_flow_farneback.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray),
    ctypes.c_double,
    ctypes.c_int32,
    ctypes.c_int32,
    ctypes.c_int32
]
_lib.hala_optical_flow_farneback.restype = ctypes.POINTER(HalaArray)

def optical_flow_farneback(img1: np.ndarray, img2: np.ndarray,
                          pyr_scale: float = 0.5, levels: int = 3,
                          winsize: int = 15, iterations: int = 3) -> np.ndarray:
    """
    Compute dense optical flow using Farneback method.

    Args:
        img1: First image (H, W)
        img2: Second image (H, W)
        pyr_scale: Pyramid scale factor
        levels: Number of pyramid levels
        winsize: Window size
        iterations: Number of iterations

    Returns:
        Dense flow field (H, W, 2)
    """
    h_img1 = numpy_to_hala(img1)
    h_img2 = numpy_to_hala(img2)

    h_flow = _lib.hala_optical_flow_farneback(h_img1, h_img2, pyr_scale,
                                              levels, winsize, iterations)
    return hala_to_numpy(h_flow)

# ══════════════════════════════════════════════════════════════════
#  Stereo Vision
# ══════════════════════════════════════════════════════════════════

_lib.hala_stereo_block_matching.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray),
    ctypes.c_int32,
    ctypes.c_int32
]
_lib.hala_stereo_block_matching.restype = ctypes.POINTER(HalaArray)

def stereo_block_matching(left: np.ndarray, right: np.ndarray,
                         block_size: int = 15, max_disparity: int = 64) -> np.ndarray:
    """
    Compute disparity map using block matching.

    Args:
        left: Left stereo image (H, W)
        right: Right stereo image (H, W)
        block_size: Block size for matching
        max_disparity: Maximum disparity to search

    Returns:
        Disparity map (H, W)
    """
    h_left = numpy_to_hala(left)
    h_right = numpy_to_hala(right)

    h_disp = _lib.hala_stereo_block_matching(h_left, h_right,
                                             block_size, max_disparity)
    return hala_to_numpy(h_disp)

_lib.hala_disparity_to_depth.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.c_double,
    ctypes.c_double
]
_lib.hala_disparity_to_depth.restype = ctypes.POINTER(HalaArray)

def disparity_to_depth(disparity: np.ndarray, focal_length: float,
                       baseline: float) -> np.ndarray:
    """
    Convert disparity map to depth map.

    Args:
        disparity: Disparity map (H, W)
        focal_length: Camera focal length
        baseline: Stereo baseline distance

    Returns:
        Depth map (H, W)
    """
    h_disp = numpy_to_hala(disparity)
    h_depth = _lib.hala_disparity_to_depth(h_disp, focal_length, baseline)
    return hala_to_numpy(h_depth)

# ══════════════════════════════════════════════════════════════════
#  Object Detection
# ══════════════════════════════════════════════════════════════════

_lib.hala_integral_image.argtypes = [ctypes.POINTER(HalaArray)]
_lib.hala_integral_image.restype = ctypes.POINTER(HalaArray)

def integral_image(img: np.ndarray) -> np.ndarray:
    """Compute integral image for fast rectangle sum."""
    h_img = numpy_to_hala(img)
    h_integral = _lib.hala_integral_image(h_img)
    return hala_to_numpy(h_integral)

_lib.hala_nms.argtypes = [
    ctypes.POINTER(HalaDetectionList),
    ctypes.c_double
]
_lib.hala_nms.restype = ctypes.POINTER(HalaDetectionList)

def non_max_suppression(detections: List[dict], iou_threshold: float = 0.5) -> List[dict]:
    """
    Apply non-maximum suppression to detections.

    Args:
        detections: List of detection dicts with keys: x, y, width, height, score
        iou_threshold: IoU threshold for suppression

    Returns:
        Filtered list of detections
    """
    # Convert to C structure
    det_list = HalaDetectionList()
    det_list.num_detections = len(detections)
    det_array = (HalaDetection * len(detections))()

    for i, det in enumerate(detections):
        det_array[i].x = det['x']
        det_array[i].y = det['y']
        det_array[i].width = det['width']
        det_array[i].height = det['height']
        det_array[i].score = det['score']

    det_list.detections = det_array

    result = _lib.hala_nms(ctypes.byref(det_list), iou_threshold)

    # Convert back to Python list
    output = []
    for i in range(result.contents.num_detections):
        det = result.contents.detections[i]
        output.append({
            'x': det.x,
            'y': det.y,
            'width': det.width,
            'height': det.height,
            'score': det.score
        })

    return output

# ══════════════════════════════════════════════════════════════════
#  Image Enhancement
# ══════════════════════════════════════════════════════════════════

_lib.hala_clahe.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.c_int32,
    ctypes.c_double
]
_lib.hala_clahe.restype = ctypes.POINTER(HalaArray)

def clahe(img: np.ndarray, tile_size: int = 8, clip_limit: float = 2.0) -> np.ndarray:
    """
    Apply CLAHE (Contrast Limited Adaptive Histogram Equalization).

    Args:
        img: Input image (H, W)
        tile_size: Size of tiles for local equalization
        clip_limit: Contrast clipping limit

    Returns:
        Enhanced image (H, W)
    """
    h_img = numpy_to_hala(img)
    h_result = _lib.hala_clahe(h_img, tile_size, clip_limit)
    return hala_to_numpy(h_result)

_lib.hala_super_resolution_bicubic.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.c_int32
]
_lib.hala_super_resolution_bicubic.restype = ctypes.POINTER(HalaArray)

def super_resolution(img: np.ndarray, scale_factor: int = 2) -> np.ndarray:
    """
    Upscale image using bicubic interpolation.

    Args:
        img: Input image (H, W)
        scale_factor: Upscaling factor

    Returns:
        Upscaled image (H*scale, W*scale)
    """
    h_img = numpy_to_hala(img)
    h_result = _lib.hala_super_resolution_bicubic(h_img, scale_factor)
    return hala_to_numpy(h_result)

_lib.hala_inpaint.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray),
    ctypes.c_int32
]
_lib.hala_inpaint.restype = ctypes.POINTER(HalaArray)

def inpaint(img: np.ndarray, mask: np.ndarray, radius: int = 5) -> np.ndarray:
    """
    Inpaint missing regions in image.

    Args:
        img: Input image (H, W)
        mask: Binary mask (H, W) - 1 for regions to inpaint
        radius: Inpainting radius

    Returns:
        Inpainted image (H, W)
    """
    h_img = numpy_to_hala(img)
    h_mask = numpy_to_hala(mask)
    h_result = _lib.hala_inpaint(h_img, h_mask, radius)
    return hala_to_numpy(h_result)

# ══════════════════════════════════════════════════════════════════
#  Deep Learning Layers
# ══════════════════════════════════════════════════════════════════

_lib.hala_relu.argtypes = [ctypes.POINTER(HalaArray)]
_lib.hala_relu.restype = ctypes.POINTER(HalaArray)

def relu(x: np.ndarray) -> np.ndarray:
    """Apply ReLU activation."""
    h_x = numpy_to_hala(x)
    h_result = _lib.hala_relu(h_x)
    return hala_to_numpy(h_result)

_lib.hala_max_pool2d.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.c_int32,
    ctypes.c_int32
]
_lib.hala_max_pool2d.restype = ctypes.POINTER(HalaArray)

def max_pool2d(x: np.ndarray, kernel_size: int = 2, stride: int = 2) -> np.ndarray:
    """
    Apply 2D max pooling.

    Args:
        x: Input tensor (N, C, H, W)
        kernel_size: Pooling kernel size
        stride: Pooling stride

    Returns:
        Pooled tensor (N, C, H', W')
    """
    h_x = numpy_to_hala(x)
    h_result = _lib.hala_max_pool2d(h_x, kernel_size, stride)
    return hala_to_numpy(h_result)

# ══════════════════════════════════════════════════════════════════
#  Pose Estimation
# ══════════════════════════════════════════════════════════════════

_lib.hala_detect_poses_from_heatmaps.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray),
    ctypes.c_double,
    ctypes.c_double
]
_lib.hala_detect_poses_from_heatmaps.restype = ctypes.POINTER(HalaPoseResult)

def detect_poses(heatmaps: np.ndarray, pafs: np.ndarray,
                keypoint_threshold: float = 0.1,
                paf_threshold: float = 0.05) -> List[dict]:
    """
    Detect human poses from heatmaps and PAFs.

    Args:
        heatmaps: Keypoint heatmaps (num_keypoints, H, W)
        pafs: Part affinity fields (2*num_limbs, H, W)
        keypoint_threshold: Confidence threshold for keypoints
        paf_threshold: Threshold for PAF scores

    Returns:
        List of detected poses
    """
    h_heatmaps = numpy_to_hala(heatmaps)
    h_pafs = numpy_to_hala(pafs)

    result = _lib.hala_detect_poses_from_heatmaps(h_heatmaps, h_pafs,
                                                   keypoint_threshold, paf_threshold)

    poses = []
    for i in range(result.contents.num_poses):
        pose = result.contents.poses[i]
        keypoints = []
        for j in range(18):
            kp = pose.keypoints[j]
            keypoints.append({
                'x': kp.x,
                'y': kp.y,
                'confidence': kp.confidence,
                'type': kp.type
            })
        poses.append({
            'keypoints': keypoints,
            'confidence': pose.overall_confidence
        })

    return poses

# ══════════════════════════════════════════════════════════════════
#  Face Detection and Recognition
# ══════════════════════════════════════════════════════════════════

_lib.hala_detect_faces_mtcnn.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.c_double,
    ctypes.c_double,
    ctypes.POINTER(ctypes.c_double)
]
_lib.hala_detect_faces_mtcnn.restype = ctypes.POINTER(HalaFaceResult)

def detect_faces(img: np.ndarray, min_face_size: float = 20.0,
                scale_factor: float = 0.709,
                thresholds: Tuple[float, float, float] = (0.6, 0.7, 0.7)) -> List[dict]:
    """
    Detect faces using MTCNN-style detection.

    Args:
        img: Input image (H, W)
        min_face_size: Minimum face size to detect
        scale_factor: Scale factor for image pyramid
        thresholds: Thresholds for three stages (P-Net, R-Net, O-Net)

    Returns:
        List of detected faces with bounding boxes and landmarks
    """
    h_img = numpy_to_hala(img)
    thresh_array = (ctypes.c_double * 3)(*thresholds)

    result = _lib.hala_detect_faces_mtcnn(h_img, min_face_size, scale_factor, thresh_array)

    faces = []
    for i in range(result.contents.num_faces):
        face = result.contents.faces[i]
        landmarks = []
        for j in range(5):
            landmarks.append({
                'x': face.landmarks[j].x,
                'y': face.landmarks[j].y
            })

        faces.append({
            'bbox': {
                'x': face.bbox.x,
                'y': face.bbox.y,
                'width': face.bbox.width,
                'height': face.bbox.height,
                'confidence': face.bbox.confidence
            },
            'landmarks': landmarks
        })

    return faces

_lib.hala_extract_face_embedding.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.c_int32
]
_lib.hala_extract_face_embedding.restype = ctypes.POINTER(HalaArray)

def extract_face_embedding(aligned_face: np.ndarray,
                          embedding_dim: int = 128) -> np.ndarray:
    """
    Extract face embedding vector.

    Args:
        aligned_face: Aligned face image (H, W)
        embedding_dim: Dimension of embedding vector

    Returns:
        Face embedding vector (embedding_dim,)
    """
    h_face = numpy_to_hala(aligned_face)
    h_embedding = _lib.hala_extract_face_embedding(h_face, embedding_dim)
    return hala_to_numpy(h_embedding)

_lib.hala_compare_faces.argtypes = [
    ctypes.POINTER(HalaArray),
    ctypes.POINTER(HalaArray)
]
_lib.hala_compare_faces.restype = ctypes.c_double

def compare_faces(embedding1: np.ndarray, embedding2: np.ndarray) -> float:
    """
    Compare two face embeddings using cosine similarity.

    Args:
        embedding1: First face embedding
        embedding2: Second face embedding

    Returns:
        Similarity score (0-1, higher is more similar)
    """
    h_emb1 = numpy_to_hala(embedding1)
    h_emb2 = numpy_to_hala(embedding2)
    return _lib.hala_compare_faces(h_emb1, h_emb2)

__all__ = [
    'optical_flow_lk',
    'optical_flow_farneback',
    'stereo_block_matching',
    'disparity_to_depth',
    'integral_image',
    'non_max_suppression',
    'clahe',
    'super_resolution',
    'inpaint',
    'relu',
    'max_pool2d',
    'detect_poses',
    'detect_faces',
    'extract_face_embedding',
    'compare_faces',
]
