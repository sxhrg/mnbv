"""HaLa 图像处理 - 视频处理

提供基于帧序列的视频读取、写入和处理功能的纯 NumPy 实现，
包括运动检测、光流估计、背景减除、视频稳定和关键帧提取等。
"""
import ctypes as _ctypes

import numpy as np
from typing import Any, Optional, Tuple, List, Callable

from hala.image._surface import get_c_library


_HALA_MAX_NDIM = 32
_HALA_F64 = 1
_HALA_I32 = 4
_HALA_U8 = 6

_HALA_NATIVE_VIDEO_API_CONFIGURED = False

_HALA_NUMPY_DTYPE_FROM_CODE = {
    _HALA_F64: np.dtype(np.float64),
    _HALA_I32: np.dtype(np.int32),
    _HALA_U8: np.dtype(np.uint8),
}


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


_HalaArrayPtr = _ctypes.POINTER(_HalaArray)


def _configure_native_video_api(lib: Any) -> Any:
    global _HALA_NATIVE_VIDEO_API_CONFIGURED
    if _HALA_NATIVE_VIDEO_API_CONFIGURED:
        return lib

    required = ("hala_array_from_data", "hala_array_decref")
    if any(not hasattr(lib, name) for name in required):
        return None

    lib.hala_array_from_data.argtypes = [
        _ctypes.c_void_p,
        _ctypes.c_int32,
        _ctypes.POINTER(_ctypes.c_int64),
        _ctypes.c_int32,
    ]
    lib.hala_array_from_data.restype = _HalaArrayPtr

    lib.hala_array_decref.argtypes = [_HalaArrayPtr]
    lib.hala_array_decref.restype = None

    if hasattr(lib, "hala_video_frame_interpolation"):
        lib.hala_video_frame_interpolation.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_double,
        ]
        lib.hala_video_frame_interpolation.restype = _HalaArrayPtr

    if hasattr(lib, "hala_video_temporal_median"):
        lib.hala_video_temporal_median.argtypes = [_HalaArrayPtr]
        lib.hala_video_temporal_median.restype = _HalaArrayPtr

    if hasattr(lib, "hala_video_motion_energy"):
        lib.hala_video_motion_energy.argtypes = [_HalaArrayPtr]
        lib.hala_video_motion_energy.restype = _HalaArrayPtr

    if hasattr(lib, "hala_video_summary_keyframes"):
        lib.hala_video_summary_keyframes.argtypes = [_HalaArrayPtr, _ctypes.c_int32]
        lib.hala_video_summary_keyframes.restype = _HalaArrayPtr

    _HALA_NATIVE_VIDEO_API_CONFIGURED = True
    return lib


def _get_native_video_lib():
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_video_api(lib)
    except Exception:
        return None


def _native_array_handle(lib: Any, array: np.ndarray) -> Tuple[_HalaArrayPtr, np.ndarray]:
    native = np.ascontiguousarray(np.asarray(array, dtype=np.float64))
    shape = (_ctypes.c_int64 * native.ndim)(*(int(dim) for dim in native.shape))
    handle = lib.hala_array_from_data(
        native.ctypes.data_as(_ctypes.c_void_p),
        _ctypes.c_int32(native.ndim),
        shape,
        _ctypes.c_int32(_HALA_F64),
    )
    if not handle:
        raise RuntimeError("failed to create hala_array_t handle")
    return handle, native


def _native_array_to_numpy(handle: _HalaArrayPtr) -> np.ndarray:
    if not handle:
        raise ValueError("null hala_array_t handle")

    view = handle.contents
    np_dtype = _HALA_NUMPY_DTYPE_FROM_CODE.get(int(view.dtype))
    if np_dtype is None:
        raise TypeError(f"unsupported HaLa dtype code: {view.dtype}")

    size = int(view.size)
    raw = _ctypes.string_at(view.data, size * np_dtype.itemsize)
    dense = np.frombuffer(raw, dtype=np_dtype, count=size).copy()
    shape = tuple(int(view.shape[index]) for index in range(int(view.ndim)))
    return dense.reshape(shape) if shape else dense.reshape(())


def _call_native_array_op(
    name: str,
    arrays: Tuple[np.ndarray, ...],
    *extra_args: object,
) -> Optional[np.ndarray]:
    lib = _get_native_video_lib()
    if lib is None or not hasattr(lib, name):
        return None

    handles = []
    out_handle = None
    try:
        for array in arrays:
            handle, _ = _native_array_handle(lib, array)
            handles.append(handle)
        out_handle = getattr(lib, name)(*handles, *extra_args)
        if not out_handle:
            return None
        return _native_array_to_numpy(out_handle)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _validate_positive_fps(fps: float) -> float:
    fps = float(fps)
    if not np.isfinite(fps) or fps <= 0.0:
        raise ValueError("fps must be a positive finite number")
    return fps


def _as_video_frames(
    frames: Any,
    *,
    allow_empty: bool,
    name: str,
) -> np.ndarray:
    frames_arr = np.asarray(frames)
    if frames_arr.ndim not in (3, 4):
        raise ValueError(f"{name} must be a 3D or 4D array of frames")
    if not allow_empty and frames_arr.shape[0] == 0:
        raise ValueError(f"{name} must contain at least one frame")
    if frames_arr.shape[1] <= 0 or frames_arr.shape[2] <= 0:
        raise ValueError(f"{name} frames must have positive height and width")
    if frames_arr.ndim == 4 and frames_arr.shape[3] <= 0:
        raise ValueError(f"{name} frames must have at least one channel")
    return frames_arr


def _as_video_frame(frame: Any, *, name: str) -> np.ndarray:
    frame_arr = np.asarray(frame)
    if frame_arr.ndim not in (2, 3):
        raise ValueError(f"{name} must be a 2D or 3D frame array")
    if frame_arr.shape[0] <= 0 or frame_arr.shape[1] <= 0:
        raise ValueError(f"{name} must have positive height and width")
    if frame_arr.ndim == 3 and frame_arr.shape[2] <= 0:
        raise ValueError(f"{name} must have at least one channel")
    return frame_arr


def _to_gray_frame(frame: Any, *, name: str = "frame") -> np.ndarray:
    frame_arr = _as_video_frame(frame, name=name).astype(np.float64, copy=False)
    if frame_arr.ndim == 2:
        return frame_arr

    channels = frame_arr.shape[2]
    if channels == 1:
        return frame_arr[..., 0]
    if channels >= 3:
        return (
            0.299 * frame_arr[..., 0]
            + 0.587 * frame_arr[..., 1]
            + 0.114 * frame_arr[..., 2]
        )
    return np.mean(frame_arr, axis=2)


def _to_gray_video(frames: Any, *, allow_empty: bool = False) -> np.ndarray:
    frames_arr = _as_video_frames(frames, allow_empty=allow_empty, name="frames").astype(
        np.float64,
        copy=False,
    )
    if frames_arr.ndim == 3:
        return frames_arr

    channels = frames_arr.shape[3]
    if channels == 1:
        return frames_arr[..., 0]
    if channels >= 3:
        return (
            0.299 * frames_arr[..., 0]
            + 0.587 * frames_arr[..., 1]
            + 0.114 * frames_arr[..., 2]
        )
    return np.mean(frames_arr, axis=3)


def _cast_like_video_input(values: np.ndarray, reference: np.ndarray) -> np.ndarray:
    ref_dtype = np.asarray(reference).dtype
    result = np.asarray(values)

    if np.issubdtype(ref_dtype, np.bool_):
        return result > 0.5
    if np.issubdtype(ref_dtype, np.integer):
        info = np.iinfo(ref_dtype)
        return np.clip(np.rint(result), info.min, info.max).astype(ref_dtype, copy=False)
    if np.issubdtype(ref_dtype, np.floating):
        return result.astype(ref_dtype, copy=False)
    return result.astype(ref_dtype, copy=False)


# ============================================================
# 视频读取器
# ============================================================

class VideoReader:
    """视频读取器，基于帧序列（NumPy 数组）。

    将视频表示为一系列帧的集合，支持索引、切片和迭代访问。

    参数:
        frames_or_path: NumPy 数组，形状 (n_frames, height, width) 或
                        (n_frames, height, width, channels)；
                        也可以是帧列表。
        fps: 帧率，默认 30

    示例:
        >>> frames = np.random.randint(0, 255, (100, 480, 640, 3), dtype=np.uint8)
        >>> reader = VideoReader(frames, fps=24)
        >>> print(len(reader))
        100
    """

    def __init__(self, frames_or_path=None, fps: float = 30.0, *, frames=None):
        if frames is not None:
            if frames_or_path is not None:
                raise TypeError("frames_or_path 和 frames 不能同时指定")
            frames_or_path = frames

        if isinstance(frames_or_path, list):
            # 将帧列表转换为 numpy 数组
            self._frames = _as_video_frames(
                np.array(frames_or_path),
                allow_empty=True,
                name="frames_or_path",
            ).copy()
        elif isinstance(frames_or_path, np.ndarray):
            self._frames = _as_video_frames(
                frames_or_path,
                allow_empty=True,
                name="frames_or_path",
            ).copy()
        else:
            raise TypeError("frames_or_path 必须是 numpy 数组或帧列表")

        self._fps = _validate_positive_fps(fps)
        self._current_idx = 0

    def __len__(self) -> int:
        """返回视频的总帧数。"""
        return self._frames.shape[0]

    def __getitem__(self, idx):
        """获取指定索引的帧或帧切片。

        参数:
            idx: 整数索引或切片对象

        返回:
            单帧或帧序列
        """
        if isinstance(idx, slice):
            return VideoReader(self._frames[idx], fps=self._fps)
        return self._frames[idx]

    def __iter__(self):
        """迭代所有帧。"""
        self._current_idx = 0
        return self

    def __next__(self) -> np.ndarray:
        """返回下一帧。"""
        if self._current_idx >= len(self):
            raise StopIteration
        frame = self._frames[self._current_idx]
        self._current_idx += 1
        return frame

    def get_fps(self) -> float:
        """获取帧率。

        返回:
            帧率（帧/秒）
        """
        return self._fps

    def get_duration(self) -> float:
        """获取视频时长（秒）。

        返回:
            视频时长
        """
        return len(self) / self._fps

    def get_frame_shape(self) -> Tuple:
        """获取单帧的形状。

        返回:
            帧的形状元组
        """
        return self._frames.shape[1:]

    @property
    def frame_count(self) -> int:
        """提供兼容 public surface 的总帧数。"""
        return len(self)

    def read_frame(self, index: int) -> np.ndarray:
        """按索引读取单帧。"""
        return self._frames[index]

    def to_grayscale(self) -> 'VideoReader':
        """将视频转换为灰度。

        返回:
            灰度视频的 VideoReader 对象
        """
        if self._frames.ndim == 3:
            # 已经是灰度
            return VideoReader(self._frames.copy(), fps=self._fps)
        gray = _to_gray_video(self._frames, allow_empty=True)
        return VideoReader(gray.astype(self._frames.dtype), fps=self._fps)


# ============================================================
# 视频写入器
# ============================================================

class VideoWriter:
    """视频写入器，将帧序列保存为原始二进制格式。

    参数:
        filename: 输出文件名
        fps: 帧率，默认 30
        codec: 编码格式，当前仅支持 'raw'

    示例:
        >>> writer = VideoWriter('output.raw', fps=24)
        >>> for frame in frames:
        ...     writer.write_frame(frame)
        >>> writer.close()
    """

    def __init__(self, filename: str, fps: float = 30.0, codec: str = 'raw'):
        if codec != 'raw':
            raise ValueError("only the 'raw' codec is currently supported")
        self._filename = filename
        self._fps = _validate_positive_fps(fps)
        self._codec = codec
        self._frames: List[np.ndarray] = []
        self._closed = False
        self._frame_shape: Optional[Tuple] = None

    def write_frame(self, frame: np.ndarray) -> None:
        """写入一帧。

        参数:
            frame: 帧数据，numpy 数组

        异常:
            RuntimeError: 如果写入器已关闭
            ValueError: 如果帧形状与之前不一致
        """
        if self._closed:
            raise RuntimeError("写入器已关闭，无法继续写入")

        frame_arr = _as_video_frame(frame, name="frame")

        if self._frame_shape is None:
            self._frame_shape = frame_arr.shape
        elif frame_arr.shape != self._frame_shape:
            raise ValueError(
                f"帧形状不一致: 期望 {self._frame_shape}，得到 {frame_arr.shape}"
            )

        self._frames.append(frame_arr.copy())

    def close(self) -> None:
        """关闭写入器并保存数据到文件。

        将所有帧以 NumPy 二进制格式保存。
        """
        if self._closed:
            return
        if self._frames:
            video_array = np.array(self._frames)
            np.save(self._filename, video_array)
            self._frames = []
        self._closed = True

    def __enter__(self):
        """支持上下文管理器。"""
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        """退出上下文时自动关闭。"""
        self.close()
        return False

    @property
    def frame_count(self) -> int:
        """已写入的帧数。"""
        return len(self._frames)


# ============================================================
# 视频处理器
# ============================================================

class VideoProcessor:
    """视频处理器，提供多种视频分析和处理功能。

    参数:
        video: VideoReader 对象或帧数组
               形状 (n_frames, height, width) 或 (n_frames, height, width, channels)

    示例:
        >>> processor = VideoProcessor(video_reader)
        >>> motion = processor.frame_difference(threshold=25)
    """

    def __init__(self, video):
        if isinstance(video, VideoReader):
            frames = video._frames
        elif isinstance(video, np.ndarray):
            frames = video
        else:
            raise TypeError("video 必须是 VideoReader 或 numpy 数组")
        self._frames = _as_video_frames(frames, allow_empty=True, name="video").copy()

    def _to_gray(self, frame: np.ndarray) -> np.ndarray:
        """将单帧转换为灰度图。"""
        return _to_gray_frame(frame)

    def apply_filter(self, filter_func: Callable[[np.ndarray], np.ndarray]) -> np.ndarray:
        """对每一帧应用自定义滤波器函数。

        参数:
            filter_func: 接受单帧并返回处理后帧的函数

        返回:
            处理后的帧序列
        """
        result = []
        for i in range(self._frames.shape[0]):
            filtered = filter_func(self._frames[i])
            result.append(filtered)
        return np.array(result)

    def temporal_filter(self, kernel_size: int = 3) -> np.ndarray:
        """时域均值滤波，对连续帧进行平滑。

        在时间维度上使用滑动窗口均值滤波，减少时域噪声。

        参数:
            kernel_size: 滤波窗口大小（帧数），默认 3

        返回:
            滤波后的帧序列
        """
        n_frames = self._frames.shape[0]
        if kernel_size <= 0:
            raise ValueError("kernel_size must be positive")
        result = np.empty_like(self._frames, dtype=np.float64)
        half = kernel_size // 2

        for i in range(n_frames):
            # 确定窗口范围
            start = max(0, i - half)
            end = min(n_frames, i + half + 1)
            # 对窗口内的帧取均值
            result[i] = np.mean(self._frames[start:end].astype(np.float64), axis=0)

        return result.astype(self._frames.dtype)

    def frame_difference(self, threshold: float = 30.0) -> np.ndarray:
        """帧差法运动检测。

        计算相邻帧之间的差异，超过阈值的像素被标记为运动区域。

        参数:
            threshold: 差异阈值，默认 30

        返回:
            运动掩码序列，形状 (n_frames-1, height, width)，二值图像
        """
        n_frames = self._frames.shape[0]
        if n_frames <= 1:
            return np.zeros((0,) + self._frames.shape[1:3], dtype=np.uint8)
        gray_frames = _to_gray_video(self._frames, allow_empty=True)

        # 计算相邻帧差
        diffs = np.abs(gray_frames[1:] - gray_frames[:-1])

        # 阈值化得到运动掩码
        motion_masks = (diffs > threshold).astype(np.uint8) * 255
        return motion_masks

    def optical_flow_lk(self, prev: np.ndarray, curr: np.ndarray,
                        window_size: int = 15) -> Tuple[np.ndarray, np.ndarray]:
        """Lucas-Kanade 光流估计。

        使用局部窗口内的亮度恒定假设估计像素级运动。

        参数:
            prev: 前一帧（灰度），形状 (height, width)
            curr: 当前帧（灰度），形状 (height, width)
            window_size: 局部窗口大小，默认 15

        返回:
            flow_x: 水平方向光流，形状 (height, width)
            flow_y: 垂直方向光流，形状 (height, width)
        """
        prev_f = _to_gray_frame(prev, name="prev")
        curr_f = _to_gray_frame(curr, name="curr")
        if prev_f.shape != curr_f.shape:
            raise ValueError("prev and curr must have the same shape")
        if window_size <= 0:
            raise ValueError("window_size must be positive")
        h, w = prev_f.shape

        # 计算图像梯度（使用 Sobel 算子）
        # 水平梯度 Ix
        kernel_x = np.array([[-1, 0, 1],
                              [-2, 0, 2],
                              [-1, 0, 1]], dtype=np.float64) / 8.0
        # 垂直梯度 Iy
        kernel_y = np.array([[-1, -2, -1],
                              [0,  0,  0],
                              [1,  2,  1]], dtype=np.float64) / 8.0

        # 简单卷积实现
        def convolve2d(img, kernel):
            kh, kw = kernel.shape
            ph, pw = kh // 2, kw // 2
            padded = np.pad(img, ((ph, ph), (pw, pw)), mode='reflect')
            out = np.zeros_like(img)
            for i in range(kh):
                for j in range(kw):
                    out += kernel[i, j] * padded[i:i + h, j:j + w]
            return out

        Ix = convolve2d(prev_f, kernel_x)
        Iy = convolve2d(prev_f, kernel_y)
        # 时间梯度
        It = curr_f - prev_f

        # 初始化光流场
        flow_x = np.zeros((h, w))
        flow_y = np.zeros((h, w))
        half_w = window_size // 2

        # 对每个像素求解局部线性系统
        # 为了效率，使用滑动窗口求和
        Ix2 = Ix * Ix
        Iy2 = Iy * Iy
        IxIy = Ix * Iy
        IxIt = Ix * It
        IyIt = Iy * It

        # 使用积分图加速窗口求和
        def window_sum(img, half):
            """使用累积和计算窗口求和。"""
            # 垂直方向累积
            cum = np.cumsum(img, axis=0)
            result = np.zeros_like(img)
            for i in range(h):
                top = max(0, i - half) - 1
                bottom = min(h - 1, i + half)
                if top >= 0:
                    result[i] = cum[bottom] - cum[top]
                else:
                    result[i] = cum[bottom]
            # 水平方向累积
            cum2 = np.cumsum(result, axis=1)
            result2 = np.zeros_like(img)
            for j in range(w):
                left = max(0, j - half) - 1
                right = min(w - 1, j + half)
                if left >= 0:
                    result2[:, j] = cum2[:, right] - cum2[:, left]
                else:
                    result2[:, j] = cum2[:, right]
            return result2

        S_Ix2 = window_sum(Ix2, half_w)
        S_Iy2 = window_sum(Iy2, half_w)
        S_IxIy = window_sum(IxIy, half_w)
        S_IxIt = window_sum(IxIt, half_w)
        S_IyIt = window_sum(IyIt, half_w)

        # 求解 2x2 线性系统: A * [u, v]^T = b
        det = S_Ix2 * S_Iy2 - S_IxIy * S_IxIy
        # 避免除以零
        valid = np.abs(det) > 1e-10

        flow_x[valid] = (S_Iy2[valid] * (-S_IxIt[valid])
                         - S_IxIy[valid] * (-S_IyIt[valid])) / det[valid]
        flow_y[valid] = (S_Ix2[valid] * (-S_IyIt[valid])
                         - S_IxIy[valid] * (-S_IxIt[valid])) / det[valid]

        return flow_x, flow_y

    def background_subtraction(self, method: str = 'mean',
                               n_frames: int = 30) -> np.ndarray:
        """背景减除。

        使用统计方法建立背景模型，检测前景物体。

        参数:
            method: 背景建模方法，'mean' 或 'median'，默认 'mean'
            n_frames: 用于建立背景模型的帧数，默认 30

        返回:
            前景掩码序列，形状 (n_total_frames, height, width)
        """
        total = self._frames.shape[0]
        if total == 0:
            return np.zeros((0,) + self._frames.shape[1:3], dtype=np.uint8)
        n_bg = min(n_frames, total)

        # 转换为灰度
        gray_frames = _to_gray_video(self._frames, allow_empty=True)

        # 建立背景模型
        bg_frames = gray_frames[:n_bg]
        if method == 'mean':
            background = np.mean(bg_frames, axis=0)
        elif method == 'median':
            background = np.median(bg_frames, axis=0)
        else:
            raise ValueError(f"未知方法: {method}，请使用 'mean' 或 'median'")

        # 计算背景标准差用于自适应阈值
        bg_std = np.std(bg_frames, axis=0)
        threshold = np.maximum(bg_std * 2.5, 20.0)

        # 对每帧进行前景检测
        foreground = np.zeros((total, gray_frames.shape[1], gray_frames.shape[2]),
                              dtype=np.uint8)
        for i in range(total):
            diff = np.abs(gray_frames[i] - background)
            foreground[i] = (diff > threshold).astype(np.uint8) * 255

        return foreground

    def stabilize(self, smoothing: int = 10) -> np.ndarray:
        """视频稳定，基于帧间运动估计和平滑。

        通过估计相邻帧之间的全局平移量，然后平滑运动轨迹来稳定视频。

        参数:
            smoothing: 平滑窗口大小，默认 10

        返回:
            稳定后的帧序列
        """
        n_frames = self._frames.shape[0]
        if smoothing <= 0:
            raise ValueError("smoothing must be positive")
        if n_frames <= 1:
            return self._frames.copy()
        gray_frames = _to_gray_video(self._frames, allow_empty=True)

        # 估计帧间平移量（使用相位相关法）
        dx_list = [0.0]
        dy_list = [0.0]

        for i in range(1, n_frames):
            prev = gray_frames[i - 1]
            curr = gray_frames[i]

            # 相位相关法估计平移
            f_prev = np.fft.fft2(prev)
            f_curr = np.fft.fft2(curr)
            cross_power = (f_curr * np.conj(f_prev))
            cross_power /= (np.abs(cross_power) + 1e-10)
            correlation = np.fft.ifft2(cross_power).real

            # 找到峰值位置
            peak = np.unravel_index(np.argmax(correlation), correlation.shape)
            dy = peak[0] if peak[0] < prev.shape[0] // 2 else peak[0] - prev.shape[0]
            dx = peak[1] if peak[1] < prev.shape[1] // 2 else peak[1] - prev.shape[1]

            dx_list.append(float(dx))
            dy_list.append(float(dy))

        # 累积运动轨迹
        cum_dx = np.cumsum(dx_list)
        cum_dy = np.cumsum(dy_list)

        # 平滑轨迹（移动平均）
        window = min(int(smoothing), n_frames)
        kernel = np.ones(window, dtype=np.float64) / float(window)
        smooth_dx = np.convolve(cum_dx, kernel, mode='same')
        smooth_dy = np.convolve(cum_dy, kernel, mode='same')

        # 计算校正量
        correct_dx = smooth_dx - cum_dx
        correct_dy = smooth_dy - cum_dy

        # 应用校正（平移变换）
        stabilized = np.empty_like(self._frames)
        for i in range(n_frames):
            shift_x = int(round(correct_dx[i]))
            shift_y = int(round(correct_dy[i]))
            stabilized[i] = np.roll(
                np.roll(self._frames[i], shift_x, axis=-1 if self._frames[i].ndim == 3 else 1),
                shift_y, axis=0
            )

        return stabilized

    def extract_keyframes(self, threshold: float = 0.3) -> List[int]:
        """关键帧提取。

        基于帧间差异的直方图比较，提取内容变化显著的帧作为关键帧。

        参数:
            threshold: 差异阈值，范围 [0, 1]，默认 0.3

        返回:
            关键帧的索引列表
        """
        n_frames = self._frames.shape[0]
        if n_frames == 0:
            return []

        gray_frames = _to_gray_video(self._frames, allow_empty=True)

        # 计算每帧的直方图
        def compute_histogram(frame, n_bins=64):
            """计算归一化直方图。"""
            hist, _ = np.histogram(frame.ravel(), bins=n_bins, range=(0, 256))
            hist = hist.astype(np.float64)
            total = hist.sum()
            if total > 0:
                hist /= total
            return hist

        histograms = [compute_histogram(gray_frames[i]) for i in range(n_frames)]

        # 第一帧始终是关键帧
        keyframes = [0]

        for i in range(1, n_frames):
            # 使用卡方距离比较直方图
            h1 = histograms[keyframes[-1]]
            h2 = histograms[i]
            chi2 = np.sum((h1 - h2) ** 2 / (h1 + h2 + 1e-10)) / 2.0

            if chi2 > threshold:
                keyframes.append(i)

        return keyframes


# ============================================================
# 独立函数
# ============================================================

def frame_interpolation(frame1: np.ndarray, frame2: np.ndarray,
                        alpha: float = 0.5) -> np.ndarray:
    """帧插值，生成两帧之间的中间帧。

    使用线性混合方法进行帧插值。

    参数:
        frame1: 第一帧
        frame2: 第二帧
        alpha: 插值系数，0.0 为 frame1，1.0 为 frame2，默认 0.5

    返回:
        插值后的帧
    """
    frame1_arr = _as_video_frame(frame1, name="frame1")
    frame2_arr = _as_video_frame(frame2, name="frame2")

    if frame1_arr.shape != frame2_arr.shape:
        raise ValueError("frame1 and frame2 must have the same shape")

    alpha = np.clip(alpha, 0.0, 1.0)
    if frame1_arr.ndim in (2, 3):
        native = _call_native_array_op(
            "hala_video_frame_interpolation",
            (frame1_arr, frame2_arr),
            _ctypes.c_double(float(alpha)),
        )
        if native is not None:
            return _cast_like_video_input(native, frame1_arr)

    result = (1.0 - alpha) * frame1_arr.astype(np.float64) + alpha * frame2_arr.astype(np.float64)
    return _cast_like_video_input(result, frame1_arr)


def temporal_median(frames: np.ndarray) -> np.ndarray:
    """时域中值滤波。

    对帧序列在时间维度上取中值，常用于去除运动物体获得静态背景。

    参数:
        frames: 帧序列，形状 (n_frames, height, width[, channels])

    返回:
        中值帧，形状 (height, width[, channels])
    """
    frames_arr = _as_video_frames(frames, allow_empty=False, name="frames")
    if frames_arr.shape[0] > 0:
        native = _call_native_array_op("hala_video_temporal_median", (frames_arr,))
        if native is not None:
            return _cast_like_video_input(native, frames_arr)

    return _cast_like_video_input(np.median(frames_arr, axis=0), frames_arr)


def motion_energy(frames: np.ndarray) -> np.ndarray:
    """计算运动能量图。

    累积所有相邻帧差的绝对值，反映视频中各位置的运动强度。

    参数:
        frames: 帧序列，形状 (n_frames, height, width)
                如果是彩色图像会先转为灰度

    返回:
        运动能量图，形状 (height, width)，值越大表示运动越剧烈
    """
    frames_arr = _as_video_frames(frames, allow_empty=False, name="frames")
    if frames_arr.shape[0] > 0:
        native = _call_native_array_op("hala_video_motion_energy", (frames_arr,))
        if native is not None:
            return np.asarray(native, dtype=np.uint8)

    gray = _to_gray_video(frames_arr)
    if gray.shape[0] <= 1:
        return np.zeros(gray.shape[1:], dtype=np.uint8)

    # 累积帧差
    energy = np.zeros(gray.shape[1:], dtype=np.float64)
    for i in range(1, gray.shape[0]):
        energy += np.abs(gray[i] - gray[i - 1])

    # 归一化到 [0, 255]
    max_val = energy.max()
    if max_val > 0:
        energy = (energy / max_val) * 255.0

    return energy.astype(np.uint8)


def video_summary(frames: np.ndarray, n_keyframes: int = 10) -> List[int]:
    """视频摘要，选取最具代表性的帧。

    使用均匀采样与内容差异相结合的策略选取关键帧，
    确保摘要帧在时间和内容上都具有代表性。

    参数:
        frames: 帧序列，形状 (n_frames, height, width[, channels])
        n_keyframes: 期望的关键帧数量，默认 10

    返回:
        关键帧索引列表
    """
    frames_arr = _as_video_frames(frames, allow_empty=True, name="frames")
    n_keyframes = int(n_keyframes)
    if n_keyframes <= 0:
        raise ValueError("n_keyframes must be positive")

    n_frames = frames_arr.shape[0]
    if n_frames == 0:
        return []
    if n_keyframes >= n_frames:
        return list(range(n_frames))

    if n_frames > 0:
        native = _call_native_array_op(
            "hala_video_summary_keyframes",
            (frames_arr,),
            _ctypes.c_int32(n_keyframes),
        )
        if native is not None:
            return [int(index) for index in np.asarray(native, dtype=np.int32).tolist()]

    # 转为灰度计算特征
    gray = _to_gray_video(frames_arr, allow_empty=True)

    # 将视频分成 n_keyframes 个段
    segment_size = n_frames / n_keyframes
    keyframes = []

    for seg in range(n_keyframes):
        start = int(seg * segment_size)
        end = int((seg + 1) * segment_size)
        end = min(end, n_frames)

        if start >= end:
            continue

        # 在每个段中选择与段均值最接近的帧
        segment = gray[start:end]
        segment_mean = np.mean(segment, axis=0)

        best_idx = start
        best_dist = np.inf
        for i in range(start, end):
            dist = np.sum((gray[i] - segment_mean) ** 2)
            if dist < best_dist:
                best_dist = dist
                best_idx = i

        keyframes.append(best_idx)

    return keyframes
