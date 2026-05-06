"""
HaLa CUDA 计算核心

提供自定义 CUDA kernel、GPU 内存管理、流处理等底层 GPU 功能。
支持 CuPy 后端，无 CuPy 时回退到 NumPy 模拟。
"""

import numpy as np
from typing import Union, Optional, List, Callable, Any, Tuple, Dict
from functools import wraps
import threading


# ==================== CUDA 后端检测 ====================

try:
    import cupy as cp
    from cupy import RawKernel, RawModule
    HAS_CUDA = True
except ImportError:
    cp = None
    RawKernel = None
    RawModule = None
    HAS_CUDA = False


def require_cuda(func):
    """装饰器：需要 CUDA 支持"""
    @wraps(func)
    def wrapper(*args, **kwargs):
        if not HAS_CUDA:
            raise RuntimeError(
                f"{func.__name__} requires CUDA. Install CuPy: pip install cupy-cuda11x"
            )
        return func(*args, **kwargs)
    return wrapper


# ==================== GPU 设备管理 ====================

class GPUDevice:
    """
    GPU 设备管理器

    Examples:
        >>> device = GPUDevice(0)
        >>> with device:
        ...     # 在 GPU 0 上执行
        ...     result = gpu_operation()
    """

    def __init__(self, device_id: int = 0):
        self.device_id = device_id
        self._previous_device = None

    @require_cuda
    def __enter__(self):
        self._previous_device = cp.cuda.Device().id
        cp.cuda.Device(self.device_id).use()
        return self

    @require_cuda
    def __exit__(self, *args):
        if self._previous_device is not None:
            cp.cuda.Device(self._previous_device).use()

    @staticmethod
    @require_cuda
    def count() -> int:
        """获取 GPU 数量"""
        return cp.cuda.runtime.getDeviceCount()

    @require_cuda
    def memory_info(self) -> Dict[str, int]:
        """获取内存信息"""
        with self:
            mem = cp.cuda.Device(self.device_id).mem_info
            return {
                'free': mem[0],
                'total': mem[1],
                'used': mem[1] - mem[0]
            }

    @require_cuda
    def properties(self) -> Dict[str, Any]:
        """获取设备属性"""
        props = cp.cuda.runtime.getDeviceProperties(self.device_id)
        return {
            'name': props['name'].decode() if isinstance(props['name'], bytes) else props['name'],
            'compute_capability': (props['major'], props['minor']),
            'total_memory': props['totalGlobalMem'],
            'multiprocessor_count': props['multiProcessorCount'],
            'max_threads_per_block': props['maxThreadsPerBlock'],
            'max_block_dim': (props['maxThreadsDim'][0],
                             props['maxThreadsDim'][1],
                             props['maxThreadsDim'][2]),
            'max_grid_dim': (props['maxGridSize'][0],
                            props['maxGridSize'][1],
                            props['maxGridSize'][2]),
            'warp_size': props['warpSize'],
            'shared_memory_per_block': props['sharedMemPerBlock'],
        }

    @require_cuda
    def synchronize(self):
        """同步设备"""
        with self:
            cp.cuda.Device(self.device_id).synchronize()


# ==================== CUDA 流管理 ====================

class CUDAStream:
    """
    CUDA 流

    用于异步执行和并发操作。

    Examples:
        >>> stream = CUDAStream()
        >>> with stream:
        ...     # 在此流中异步执行
        ...     result = async_operation()
        >>> stream.synchronize()
    """

    @require_cuda
    def __init__(self, non_blocking: bool = True):
        self._stream = cp.cuda.Stream(non_blocking=non_blocking)

    @require_cuda
    def __enter__(self):
        self._stream.use()
        return self

    @require_cuda
    def __exit__(self, *args):
        pass

    @require_cuda
    def synchronize(self):
        """同步流"""
        self._stream.synchronize()

    @require_cuda
    def wait_event(self, event: 'CUDAEvent'):
        """等待事件"""
        self._stream.wait_event(event._event)

    @property
    def ptr(self):
        """获取流指针"""
        return self._stream.ptr if HAS_CUDA else None


class CUDAEvent:
    """
    CUDA 事件

    用于流同步和计时。

    Examples:
        >>> start = CUDAEvent()
        >>> end = CUDAEvent()
        >>> start.record()
        >>> # ... GPU 操作 ...
        >>> end.record()
        >>> end.synchronize()
        >>> print(f"Time: {start.elapsed_time(end)} ms")
    """

    @require_cuda
    def __init__(self):
        self._event = cp.cuda.Event()

    @require_cuda
    def record(self, stream: CUDAStream = None):
        """记录事件"""
        if stream is not None:
            self._event.record(stream._stream)
        else:
            self._event.record()

    @require_cuda
    def synchronize(self):
        """同步事件"""
        self._event.synchronize()

    @require_cuda
    def elapsed_time(self, end_event: 'CUDAEvent') -> float:
        """计算到另一个事件的时间（毫秒）"""
        return cp.cuda.get_elapsed_time(self._event, end_event._event)


# ==================== GPU 内存池 ====================

class GPUMemoryPool:
    """
    GPU 内存池

    复用内存分配，减少分配开销。

    Examples:
        >>> pool = GPUMemoryPool()
        >>> arr = pool.allocate((1000, 1000), dtype=np.float32)
        >>> # 使用 arr
        >>> pool.free(arr)
    """

    @require_cuda
    def __init__(self, initial_size: int = 0):
        self._pool = cp.cuda.MemoryPool()
        if initial_size > 0:
            # 预分配
            ptr = self._pool.malloc(initial_size)
            self._pool.free(ptr.ptr, initial_size)

    @require_cuda
    def allocate(self, shape: tuple, dtype=np.float32) -> 'cp.ndarray':
        """分配 GPU 数组"""
        with cp.cuda.using_allocator(self._pool.malloc):
            return cp.empty(shape, dtype=dtype)

    @require_cuda
    def free(self, arr: 'cp.ndarray'):
        """释放数组（返回池中）"""
        # CuPy 自动管理，这里主要是显式标记
        del arr

    @require_cuda
    def free_all_blocks(self):
        """释放所有缓存块"""
        self._pool.free_all_blocks()

    @require_cuda
    def used_bytes(self) -> int:
        """已使用字节数"""
        return self._pool.used_bytes()

    @require_cuda
    def total_bytes(self) -> int:
        """总分配字节数"""
        return self._pool.total_bytes()


# ==================== 自定义 CUDA Kernel ====================

# 预定义的 CUDA kernel 代码
CUDA_KERNELS = {
    'vector_add': '''
    extern "C" __global__
    void vector_add(const float* a, const float* b, float* c, int n) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n) {
            c[i] = a[i] + b[i];
        }
    }
    ''',

    'vector_mul': '''
    extern "C" __global__
    void vector_mul(const float* a, const float* b, float* c, int n) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n) {
            c[i] = a[i] * b[i];
        }
    }
    ''',

    'matrix_transpose': '''
    extern "C" __global__
    void matrix_transpose(const float* in, float* out, int rows, int cols) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        int j = blockIdx.y * blockDim.y + threadIdx.y;
        if (i < rows && j < cols) {
            out[j * rows + i] = in[i * cols + j];
        }
    }
    ''',

    'reduce_sum': '''
    extern "C" __global__
    void reduce_sum(const float* input, float* output, int n) {
        extern __shared__ float sdata[];

        unsigned int tid = threadIdx.x;
        unsigned int i = blockIdx.x * blockDim.x * 2 + threadIdx.x;

        float sum = 0;
        if (i < n) sum += input[i];
        if (i + blockDim.x < n) sum += input[i + blockDim.x];
        sdata[tid] = sum;
        __syncthreads();

        for (unsigned int s = blockDim.x / 2; s > 0; s >>= 1) {
            if (tid < s) {
                sdata[tid] += sdata[tid + s];
            }
            __syncthreads();
        }

        if (tid == 0) output[blockIdx.x] = sdata[0];
    }
    ''',

    'saxpy': '''
    extern "C" __global__
    void saxpy(float a, const float* x, float* y, int n) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n) {
            y[i] = a * x[i] + y[i];
        }
    }
    ''',

    'relu': '''
    extern "C" __global__
    void relu(const float* input, float* output, int n) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n) {
            output[i] = input[i] > 0 ? input[i] : 0;
        }
    }
    ''',

    'sigmoid': '''
    extern "C" __global__
    void sigmoid(const float* input, float* output, int n) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n) {
            output[i] = 1.0f / (1.0f + expf(-input[i]));
        }
    }
    ''',

    'softmax_exp': '''
    extern "C" __global__
    void softmax_exp(const float* input, float* output, float max_val, int n) {
        int i = blockIdx.x * blockDim.x + threadIdx.x;
        if (i < n) {
            output[i] = expf(input[i] - max_val);
        }
    }
    ''',

    'batch_norm': '''
    extern "C" __global__
    void batch_norm(const float* input, float* output,
                    const float* mean, const float* var,
                    const float* gamma, const float* beta,
                    float eps, int batch_size, int features) {
        int idx = blockIdx.x * blockDim.x + threadIdx.x;
        if (idx < batch_size * features) {
            int f = idx % features;
            float x_norm = (input[idx] - mean[f]) / sqrtf(var[f] + eps);
            output[idx] = gamma[f] * x_norm + beta[f];
        }
    }
    ''',

    'conv2d_naive': '''
    extern "C" __global__
    void conv2d_naive(const float* input, const float* kernel, float* output,
                      int in_h, int in_w, int k_h, int k_w, int out_h, int out_w) {
        int out_x = blockIdx.x * blockDim.x + threadIdx.x;
        int out_y = blockIdx.y * blockDim.y + threadIdx.y;

        if (out_x < out_w && out_y < out_h) {
            float sum = 0.0f;
            for (int ky = 0; ky < k_h; ky++) {
                for (int kx = 0; kx < k_w; kx++) {
                    int in_x = out_x + kx;
                    int in_y = out_y + ky;
                    sum += input[in_y * in_w + in_x] * kernel[ky * k_w + kx];
                }
            }
            output[out_y * out_w + out_x] = sum;
        }
    }
    ''',

    'max_pool2d': '''
    extern "C" __global__
    void max_pool2d(const float* input, float* output,
                    int in_h, int in_w, int pool_h, int pool_w,
                    int out_h, int out_w) {
        int out_x = blockIdx.x * blockDim.x + threadIdx.x;
        int out_y = blockIdx.y * blockDim.y + threadIdx.y;

        if (out_x < out_w && out_y < out_h) {
            float max_val = -1e38f;
            for (int py = 0; py < pool_h; py++) {
                for (int px = 0; px < pool_w; px++) {
                    int in_x = out_x * pool_w + px;
                    int in_y = out_y * pool_h + py;
                    if (in_x < in_w && in_y < in_h) {
                        float val = input[in_y * in_w + in_x];
                        if (val > max_val) max_val = val;
                    }
                }
            }
            output[out_y * out_w + out_x] = max_val;
        }
    }
    '''
}


class CUDAKernel:
    """
    CUDA Kernel 封装

    Examples:
        >>> kernel = CUDAKernel('vector_add', CUDA_KERNELS['vector_add'])
        >>> kernel.configure(grid=(n//256 + 1,), block=(256,))
        >>> kernel(a_gpu, b_gpu, c_gpu, n)
    """

    @require_cuda
    def __init__(self, name: str, code: str):
        self.name = name
        self.code = code
        self._kernel = RawKernel(code, name)
        self._grid = (1,)
        self._block = (256,)
        self._shared_mem = 0
        self._stream = None

    def configure(self, grid: tuple, block: tuple,
                  shared_mem: int = 0, stream: CUDAStream = None) -> 'CUDAKernel':
        """配置执行参数"""
        self._grid = grid
        self._block = block
        self._shared_mem = shared_mem
        self._stream = stream._stream if stream else None
        return self

    @require_cuda
    def __call__(self, *args):
        """执行 kernel"""
        self._kernel(self._grid, self._block, args,
                    shared_mem=self._shared_mem,
                    stream=self._stream)
        return self


class KernelLibrary:
    """
    Kernel 库

    管理和缓存已编译的 CUDA kernel。

    Examples:
        >>> lib = KernelLibrary()
        >>> lib.register('my_kernel', my_kernel_code)
        >>> kernel = lib.get('vector_add')
    """

    def __init__(self):
        self._kernels: Dict[str, CUDAKernel] = {}
        self._lock = threading.Lock()

        # 注册预定义 kernel
        if HAS_CUDA:
            for name, code in CUDA_KERNELS.items():
                self.register(name, code)

    def register(self, name: str, code: str):
        """注册 kernel"""
        with self._lock:
            if HAS_CUDA:
                self._kernels[name] = CUDAKernel(name, code)

    def get(self, name: str) -> CUDAKernel:
        """获取 kernel"""
        with self._lock:
            if name not in self._kernels:
                raise KeyError(f"Kernel '{name}' not found")
            return self._kernels[name]

    def list_kernels(self) -> List[str]:
        """列出所有 kernel"""
        return list(self._kernels.keys())


# 全局 kernel 库
_kernel_library = None


def get_kernel_library() -> KernelLibrary:
    """获取全局 kernel 库"""
    global _kernel_library
    if _kernel_library is None:
        _kernel_library = KernelLibrary()
    return _kernel_library


# ==================== GPU 操作封装 ====================

@require_cuda
def gpu_vector_add(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """GPU 向量加法"""
    n = len(a)
    a_gpu = cp.asarray(a, dtype=cp.float32)
    b_gpu = cp.asarray(b, dtype=cp.float32)
    c_gpu = cp.empty_like(a_gpu)

    kernel = get_kernel_library().get('vector_add')
    block_size = 256
    grid_size = (n + block_size - 1) // block_size

    kernel.configure((grid_size,), (block_size,))(a_gpu, b_gpu, c_gpu, n)

    return cp.asnumpy(c_gpu)


@require_cuda
def gpu_reduce_sum(arr: np.ndarray) -> float:
    """GPU 并行求和"""
    n = len(arr)
    arr_gpu = cp.asarray(arr, dtype=cp.float32)

    block_size = 256
    grid_size = (n + block_size * 2 - 1) // (block_size * 2)

    output_gpu = cp.empty(grid_size, dtype=cp.float32)

    kernel = get_kernel_library().get('reduce_sum')
    shared_mem = block_size * 4  # float32

    kernel.configure((grid_size,), (block_size,), shared_mem)(
        arr_gpu, output_gpu, n
    )

    # 递归归约剩余部分
    while len(output_gpu) > 1:
        n = len(output_gpu)
        grid_size = (n + block_size * 2 - 1) // (block_size * 2)
        new_output = cp.empty(max(grid_size, 1), dtype=cp.float32)
        kernel.configure((max(grid_size, 1),), (block_size,), shared_mem)(
            output_gpu, new_output, n
        )
        output_gpu = new_output

    return float(output_gpu[0])


@require_cuda
def gpu_saxpy(a: float, x: np.ndarray, y: np.ndarray) -> np.ndarray:
    """GPU SAXPY: y = a*x + y"""
    n = len(x)
    x_gpu = cp.asarray(x, dtype=cp.float32)
    y_gpu = cp.asarray(y, dtype=cp.float32)

    kernel = get_kernel_library().get('saxpy')
    block_size = 256
    grid_size = (n + block_size - 1) // block_size

    kernel.configure((grid_size,), (block_size,))(
        cp.float32(a), x_gpu, y_gpu, n
    )

    return cp.asnumpy(y_gpu)


@require_cuda
def gpu_relu(x: np.ndarray) -> np.ndarray:
    """GPU ReLU 激活"""
    n = x.size
    x_gpu = cp.asarray(x.ravel(), dtype=cp.float32)
    y_gpu = cp.empty_like(x_gpu)

    kernel = get_kernel_library().get('relu')
    block_size = 256
    grid_size = (n + block_size - 1) // block_size

    kernel.configure((grid_size,), (block_size,))(x_gpu, y_gpu, n)

    return cp.asnumpy(y_gpu).reshape(x.shape)


@require_cuda
def gpu_sigmoid(x: np.ndarray) -> np.ndarray:
    """GPU Sigmoid 激活"""
    n = x.size
    x_gpu = cp.asarray(x.ravel(), dtype=cp.float32)
    y_gpu = cp.empty_like(x_gpu)

    kernel = get_kernel_library().get('sigmoid')
    block_size = 256
    grid_size = (n + block_size - 1) // block_size

    kernel.configure((grid_size,), (block_size,))(x_gpu, y_gpu, n)

    return cp.asnumpy(y_gpu).reshape(x.shape)


@require_cuda
def gpu_softmax(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """GPU Softmax"""
    x_gpu = cp.asarray(x, dtype=cp.float32)

    # 数值稳定性：减去最大值
    max_val = cp.max(x_gpu, axis=axis, keepdims=True)
    exp_x = cp.exp(x_gpu - max_val)
    sum_exp = cp.sum(exp_x, axis=axis, keepdims=True)

    return cp.asnumpy(exp_x / sum_exp)


@require_cuda
def gpu_batch_norm(x: np.ndarray, gamma: np.ndarray, beta: np.ndarray,
                   eps: float = 1e-5) -> np.ndarray:
    """GPU Batch Normalization"""
    x_gpu = cp.asarray(x, dtype=cp.float32)
    gamma_gpu = cp.asarray(gamma, dtype=cp.float32)
    beta_gpu = cp.asarray(beta, dtype=cp.float32)

    # 计算均值和方差
    mean = cp.mean(x_gpu, axis=0)
    var = cp.var(x_gpu, axis=0)

    batch_size, features = x.shape
    y_gpu = cp.empty_like(x_gpu)

    kernel = get_kernel_library().get('batch_norm')
    block_size = 256
    total_elements = batch_size * features
    grid_size = (total_elements + block_size - 1) // block_size

    kernel.configure((grid_size,), (block_size,))(
        x_gpu, y_gpu, mean, var, gamma_gpu, beta_gpu,
        cp.float32(eps), batch_size, features
    )

    return cp.asnumpy(y_gpu)


@require_cuda
def gpu_conv2d(input: np.ndarray, kernel: np.ndarray,
               stride: int = 1, padding: int = 0) -> np.ndarray:
    """
    GPU 2D 卷积

    Args:
        input: 输入图像 (H, W)
        kernel: 卷积核 (kH, kW)
        stride: 步长
        padding: 填充

    Returns:
        卷积结果
    """
    in_h, in_w = input.shape
    k_h, k_w = kernel.shape

    # 填充
    if padding > 0:
        input = np.pad(input, padding, mode='constant')
        in_h, in_w = input.shape

    out_h = (in_h - k_h) // stride + 1
    out_w = (in_w - k_w) // stride + 1

    input_gpu = cp.asarray(input, dtype=cp.float32)
    kernel_gpu = cp.asarray(kernel, dtype=cp.float32)
    output_gpu = cp.empty((out_h, out_w), dtype=cp.float32)

    cuda_kernel = get_kernel_library().get('conv2d_naive')
    block = (16, 16)
    grid = ((out_w + 15) // 16, (out_h + 15) // 16)

    cuda_kernel.configure(grid, block)(
        input_gpu, kernel_gpu, output_gpu,
        in_h, in_w, k_h, k_w, out_h, out_w
    )

    return cp.asnumpy(output_gpu)


@require_cuda
def gpu_max_pool2d(input: np.ndarray, pool_size: Tuple[int, int]) -> np.ndarray:
    """
    GPU 最大池化

    Args:
        input: 输入 (H, W)
        pool_size: 池化窗口 (pH, pW)

    Returns:
        池化结果
    """
    in_h, in_w = input.shape
    pool_h, pool_w = pool_size

    out_h = in_h // pool_h
    out_w = in_w // pool_w

    input_gpu = cp.asarray(input, dtype=cp.float32)
    output_gpu = cp.empty((out_h, out_w), dtype=cp.float32)

    kernel = get_kernel_library().get('max_pool2d')
    block = (16, 16)
    grid = ((out_w + 15) // 16, (out_h + 15) // 16)

    kernel.configure(grid, block)(
        input_gpu, output_gpu,
        in_h, in_w, pool_h, pool_w, out_h, out_w
    )

    return cp.asnumpy(output_gpu)


# ==================== GPU 线性代数 ====================

@require_cuda
def gpu_gemm(A: np.ndarray, B: np.ndarray,
             alpha: float = 1.0, beta: float = 0.0,
             C: np.ndarray = None) -> np.ndarray:
    """
    GPU 通用矩阵乘法: C = alpha * A @ B + beta * C

    Args:
        A: 矩阵 A (m x k)
        B: 矩阵 B (k x n)
        alpha: 缩放因子
        beta: C 的缩放因子
        C: 输出矩阵（可选）

    Returns:
        结果矩阵
    """
    A_gpu = cp.asarray(A, dtype=cp.float32)
    B_gpu = cp.asarray(B, dtype=cp.float32)

    if C is not None:
        C_gpu = cp.asarray(C, dtype=cp.float32)
        result = alpha * (A_gpu @ B_gpu) + beta * C_gpu
    else:
        result = alpha * (A_gpu @ B_gpu)

    return cp.asnumpy(result)


@require_cuda
def gpu_cholesky(A: np.ndarray) -> np.ndarray:
    """GPU Cholesky 分解"""
    A_gpu = cp.asarray(A, dtype=cp.float64)
    L_gpu = cp.linalg.cholesky(A_gpu)
    return cp.asnumpy(L_gpu)


@require_cuda
def gpu_qr(A: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """GPU QR 分解"""
    A_gpu = cp.asarray(A, dtype=cp.float64)
    Q_gpu, R_gpu = cp.linalg.qr(A_gpu)
    return cp.asnumpy(Q_gpu), cp.asnumpy(R_gpu)


@require_cuda
def gpu_eig(A: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """GPU 特征值分解"""
    A_gpu = cp.asarray(A, dtype=cp.float64)
    eigenvalues, eigenvectors = cp.linalg.eig(A_gpu)
    return cp.asnumpy(eigenvalues), cp.asnumpy(eigenvectors)


@require_cuda
def gpu_solve(A: np.ndarray, b: np.ndarray) -> np.ndarray:
    """GPU 求解线性系统 Ax = b"""
    A_gpu = cp.asarray(A, dtype=cp.float64)
    b_gpu = cp.asarray(b, dtype=cp.float64)
    x_gpu = cp.linalg.solve(A_gpu, b_gpu)
    return cp.asnumpy(x_gpu)


@require_cuda
def gpu_lstsq(A: np.ndarray, b: np.ndarray) -> np.ndarray:
    """GPU 最小二乘求解"""
    A_gpu = cp.asarray(A, dtype=cp.float64)
    b_gpu = cp.asarray(b, dtype=cp.float64)
    x_gpu, residuals, rank, s = cp.linalg.lstsq(A_gpu, b_gpu, rcond=None)
    return cp.asnumpy(x_gpu)


# ==================== GPU FFT ====================

@require_cuda
def gpu_fft(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """GPU FFT"""
    x_gpu = cp.asarray(x)
    result = cp.fft.fft(x_gpu, axis=axis)
    return cp.asnumpy(result)


@require_cuda
def gpu_ifft(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """GPU IFFT"""
    x_gpu = cp.asarray(x)
    result = cp.fft.ifft(x_gpu, axis=axis)
    return cp.asnumpy(result)


@require_cuda
def gpu_fft2(x: np.ndarray) -> np.ndarray:
    """GPU 2D FFT"""
    x_gpu = cp.asarray(x)
    result = cp.fft.fft2(x_gpu)
    return cp.asnumpy(result)


@require_cuda
def gpu_rfft(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """GPU 实数 FFT"""
    x_gpu = cp.asarray(x)
    result = cp.fft.rfft(x_gpu, axis=axis)
    return cp.asnumpy(result)


# ==================== 多 GPU 支持 ====================

class MultiGPU:
    """
    多 GPU 管理

    Examples:
        >>> mgpu = MultiGPU()
        >>> results = mgpu.parallel_map(process_chunk, data_chunks)
    """

    def __init__(self, device_ids: List[int] = None):
        if device_ids is None and HAS_CUDA:
            device_ids = list(range(GPUDevice.count()))
        self.device_ids = device_ids or []
        self.n_devices = len(self.device_ids)

    @require_cuda
    def parallel_map(self, func: Callable, data_list: List[Any]) -> List[Any]:
        """在多个 GPU 上并行执行"""
        from concurrent.futures import ThreadPoolExecutor

        def process_on_device(args):
            device_id, data = args
            with GPUDevice(device_id):
                return func(data)

        # 分配数据到设备
        assignments = [
            (self.device_ids[i % self.n_devices], data)
            for i, data in enumerate(data_list)
        ]

        with ThreadPoolExecutor(max_workers=self.n_devices) as executor:
            results = list(executor.map(process_on_device, assignments))

        return results

    @require_cuda
    def scatter(self, data: np.ndarray) -> List['cp.ndarray']:
        """分发数据到所有 GPU"""
        chunks = np.array_split(data, self.n_devices)
        result = []

        for i, chunk in enumerate(chunks):
            with GPUDevice(self.device_ids[i]):
                result.append(cp.asarray(chunk))

        return result

    @require_cuda
    def gather(self, gpu_arrays: List['cp.ndarray']) -> np.ndarray:
        """收集所有 GPU 数据"""
        chunks = []

        for i, arr in enumerate(gpu_arrays):
            with GPUDevice(self.device_ids[i]):
                chunks.append(cp.asnumpy(arr))

        return np.concatenate(chunks)


# ==================== 辅助函数 ====================

def cuda_info() -> Dict[str, Any]:
    """获取 CUDA 信息"""
    if not HAS_CUDA:
        return {'available': False, 'reason': 'CuPy not installed'}

    try:
        n_devices = GPUDevice.count()
        devices = []

        for i in range(n_devices):
            device = GPUDevice(i)
            devices.append({
                'id': i,
                **device.properties(),
                **device.memory_info()
            })

        return {
            'available': True,
            'cuda_version': cp.cuda.runtime.runtimeGetVersion(),
            'cupy_version': cp.__version__,
            'device_count': n_devices,
            'devices': devices
        }
    except Exception as e:
        return {'available': False, 'reason': str(e)}


def benchmark_gpu(func: Callable, *args,
                  n_warmup: int = 3, n_runs: int = 10) -> Dict[str, float]:
    """
    GPU 性能基准测试

    Args:
        func: 要测试的函数
        *args: 函数参数
        n_warmup: 预热次数
        n_runs: 测试次数

    Returns:
        性能统计
    """
    import time

    if not HAS_CUDA:
        # CPU 回退
        times = []
        for _ in range(n_warmup):
            func(*args)

        for _ in range(n_runs):
            start = time.time()
            func(*args)
            times.append(time.time() - start)

        return {
            'mean_ms': np.mean(times) * 1000,
            'std_ms': np.std(times) * 1000,
            'min_ms': np.min(times) * 1000,
            'max_ms': np.max(times) * 1000,
            'device': 'CPU'
        }

    # GPU 测试
    # 预热
    for _ in range(n_warmup):
        func(*args)
        cp.cuda.Stream.null.synchronize()

    times = []
    for _ in range(n_runs):
        start = CUDAEvent()
        end = CUDAEvent()

        start.record()
        func(*args)
        end.record()
        end.synchronize()

        times.append(start.elapsed_time(end))

    return {
        'mean_ms': np.mean(times),
        'std_ms': np.std(times),
        'min_ms': np.min(times),
        'max_ms': np.max(times),
        'device': 'GPU'
    }


# ==================== 导出 ====================

__all__ = [
    # 设备管理
    'GPUDevice', 'CUDAStream', 'CUDAEvent', 'GPUMemoryPool',
    # Kernel
    'CUDAKernel', 'KernelLibrary', 'get_kernel_library', 'CUDA_KERNELS',
    # GPU 操作
    'gpu_vector_add', 'gpu_reduce_sum', 'gpu_saxpy',
    'gpu_relu', 'gpu_sigmoid', 'gpu_softmax', 'gpu_batch_norm',
    'gpu_conv2d', 'gpu_max_pool2d',
    # 线性代数
    'gpu_gemm', 'gpu_cholesky', 'gpu_qr', 'gpu_eig', 'gpu_solve', 'gpu_lstsq',
    # FFT
    'gpu_fft', 'gpu_ifft', 'gpu_fft2', 'gpu_rfft',
    # 多 GPU
    'MultiGPU',
    # 工具
    'cuda_info', 'benchmark_gpu', 'require_cuda',
]
