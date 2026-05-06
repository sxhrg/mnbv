"""
HaLa PyTorch Compatibility Layer
提供与PyTorch API兼容的接口

PyTorch Compatibility Layer for HaLa
Provides PyTorch-compatible API interface
"""

import hala as hl
from typing import Optional, Union, Tuple, List


class Tensor:
    """PyTorch Tensor compatible wrapper for HaLa arrays"""

    def __init__(self, data, dtype=None, device=None, requires_grad=False):
        if isinstance(data, Tensor):
            self._array = data._array
        else:
            self._array = hl.array(data, dtype=dtype)
        self.requires_grad = requires_grad
        self.grad = None
        self._device = device or 'cpu'

    @property
    def shape(self):
        return self._array.shape

    @property
    def dtype(self):
        return self._array.dtype

    @property
    def device(self):
        return self._device

    @property
    def ndim(self):
        return len(self._array.shape)

    @property
    def numel(self):
        return self._array.size

    @property
    def T(self):
        return Tensor(self._array.transpose())

    def __getitem__(self, key):
        return Tensor(self._array[key])

    def __setitem__(self, key, value):
        self._array[key] = value

    def __add__(self, other):
        return Tensor(self._array + (other._array if isinstance(other, Tensor) else other))

    def __sub__(self, other):
        return Tensor(self._array - (other._array if isinstance(other, Tensor) else other))

    def __mul__(self, other):
        return Tensor(self._array * (other._array if isinstance(other, Tensor) else other))

    def __truediv__(self, other):
        return Tensor(self._array / (other._array if isinstance(other, Tensor) else other))

    def __matmul__(self, other):
        return Tensor(hl.matmul(self._array, other._array if isinstance(other, Tensor) else other))

    def __repr__(self):
        return f"tensor({self._array})"

    # Tensor methods
    def size(self, dim=None):
        if dim is None:
            return self.shape
        return self.shape[dim]

    def dim(self):
        return self.ndim

    def reshape(self, *shape):
        return Tensor(self._array.reshape(shape))

    def view(self, *shape):
        return Tensor(self._array.reshape(shape))

    def transpose(self, dim0, dim1):
        return Tensor(hl.swapaxes(self._array, dim0, dim1))

    def permute(self, *dims):
        return Tensor(self._array.transpose(dims))

    def squeeze(self, dim=None):
        return Tensor(hl.squeeze(self._array, axis=dim))

    def unsqueeze(self, dim):
        return Tensor(hl.expand_dims(self._array, axis=dim))

    def contiguous(self):
        return Tensor(hl.ascontiguousarray(self._array))

    def clone(self):
        return Tensor(self._array.copy())

    def detach(self):
        result = Tensor(self._array.copy())
        result.requires_grad = False
        return result

    def cpu(self):
        self._device = 'cpu'
        return self

    def cuda(self, device=None):
        self._device = f'cuda:{device}' if device is not None else 'cuda:0'
        return self

    def to(self, device=None, dtype=None):
        result = self.clone()
        if device is not None:
            result._device = device
        if dtype is not None:
            result._array = result._array.astype(dtype)
        return result

    def numpy(self):
        return self._array.to_numpy()

    def item(self):
        return self._array.item()

    def tolist(self):
        return self._array.tolist()

    # Reduction operations
    def sum(self, dim=None, keepdim=False):
        result = hl.sum(self._array, axis=dim, keepdims=keepdim)
        return Tensor(result) if isinstance(result, hl.Array) else result

    def mean(self, dim=None, keepdim=False):
        result = hl.mean(self._array, axis=dim, keepdims=keepdim)
        return Tensor(result) if isinstance(result, hl.Array) else result

    def std(self, dim=None, keepdim=False, unbiased=True):
        ddof = 1 if unbiased else 0
        result = hl.std(self._array, axis=dim, keepdims=keepdim, ddof=ddof)
        return Tensor(result) if isinstance(result, hl.Array) else result

    def var(self, dim=None, keepdim=False, unbiased=True):
        ddof = 1 if unbiased else 0
        result = hl.var(self._array, axis=dim, keepdims=keepdim, ddof=ddof)
        return Tensor(result) if isinstance(result, hl.Array) else result

    def max(self, dim=None, keepdim=False):
        if dim is None:
            return hl.max(self._array)
        result = hl.max(self._array, axis=dim, keepdims=keepdim)
        indices = hl.argmax(self._array, axis=dim, keepdims=keepdim)
        return Tensor(result), Tensor(indices)

    def min(self, dim=None, keepdim=False):
        if dim is None:
            return hl.min(self._array)
        result = hl.min(self._array, axis=dim, keepdims=keepdim)
        indices = hl.argmin(self._array, axis=dim, keepdims=keepdim)
        return Tensor(result), Tensor(indices)

    def argmax(self, dim=None, keepdim=False):
        return Tensor(hl.argmax(self._array, axis=dim, keepdims=keepdim))

    def argmin(self, dim=None, keepdim=False):
        return Tensor(hl.argmin(self._array, axis=dim, keepdims=keepdim))

    # Backward pass (placeholder)
    def backward(self, gradient=None):
        if not self.requires_grad:
            raise RuntimeError("Tensor does not require grad")
        # Placeholder for autograd functionality
        pass


# Tensor creation functions
def tensor(data, dtype=None, device=None, requires_grad=False):
    """Create tensor from data"""
    return Tensor(data, dtype=dtype, device=device, requires_grad=requires_grad)


def zeros(*size, dtype=None, device=None, requires_grad=False):
    """Create tensor of zeros"""
    return Tensor(hl.zeros(size, dtype=dtype), device=device, requires_grad=requires_grad)


def ones(*size, dtype=None, device=None, requires_grad=False):
    """Create tensor of ones"""
    return Tensor(hl.ones(size, dtype=dtype), device=device, requires_grad=requires_grad)


def empty(*size, dtype=None, device=None, requires_grad=False):
    """Create uninitialized tensor"""
    return Tensor(hl.empty(size, dtype=dtype), device=device, requires_grad=requires_grad)


def full(size, fill_value, dtype=None, device=None, requires_grad=False):
    """Create tensor filled with value"""
    return Tensor(hl.full(size, fill_value, dtype=dtype), device=device, requires_grad=requires_grad)


def arange(start, end=None, step=1, dtype=None, device=None, requires_grad=False):
    """Create tensor with evenly spaced values"""
    return Tensor(hl.arange(start, end, step, dtype=dtype), device=device, requires_grad=requires_grad)


def linspace(start, end, steps, dtype=None, device=None, requires_grad=False):
    """Create tensor with linearly spaced values"""
    return Tensor(hl.linspace(start, end, steps, dtype=dtype), device=device, requires_grad=requires_grad)


def eye(n, m=None, dtype=None, device=None, requires_grad=False):
    """Create identity matrix"""
    return Tensor(hl.eye(n, m, dtype=dtype), device=device, requires_grad=requires_grad)


def rand(*size, dtype=None, device=None, requires_grad=False):
    """Create tensor with random values from uniform [0, 1)"""
    return Tensor(hl.random.uniform(0, 1, size), dtype=dtype, device=device, requires_grad=requires_grad)


def randn(*size, dtype=None, device=None, requires_grad=False):
    """Create tensor with random values from standard normal"""
    return Tensor(hl.random.normal(0, 1, size), dtype=dtype, device=device, requires_grad=requires_grad)


def randint(low, high, size, dtype=None, device=None, requires_grad=False):
    """Create tensor with random integers"""
    return Tensor(hl.random.randint(low, high, size), dtype=dtype, device=device, requires_grad=requires_grad)


def zeros_like(input, dtype=None, device=None, requires_grad=False):
    """Create tensor of zeros with same shape as input"""
    shape = input.shape if isinstance(input, Tensor) else input.shape
    return zeros(*shape, dtype=dtype, device=device, requires_grad=requires_grad)


def ones_like(input, dtype=None, device=None, requires_grad=False):
    """Create tensor of ones with same shape as input"""
    shape = input.shape if isinstance(input, Tensor) else input.shape
    return ones(*shape, dtype=dtype, device=device, requires_grad=requires_grad)


# Mathematical operations
def add(input, other, alpha=1):
    """Element-wise addition"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = other._array if isinstance(other, Tensor) else other
    return Tensor(arr1 + alpha * arr2)


def sub(input, other, alpha=1):
    """Element-wise subtraction"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = other._array if isinstance(other, Tensor) else other
    return Tensor(arr1 - alpha * arr2)


def mul(input, other):
    """Element-wise multiplication"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = other._array if isinstance(other, Tensor) else other
    return Tensor(arr1 * arr2)


def div(input, other):
    """Element-wise division"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = other._array if isinstance(other, Tensor) else other
    return Tensor(arr1 / arr2)


def matmul(input, other):
    """Matrix multiplication"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = other._array if isinstance(other, Tensor) else other
    return Tensor(hl.matmul(arr1, arr2))


def mm(input, mat2):
    """Matrix multiplication (2D only)"""
    return matmul(input, mat2)


def bmm(input, mat2):
    """Batch matrix multiplication"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = mat2._array if isinstance(mat2, Tensor) else mat2
    return Tensor(hl.matmul(arr1, arr2))


def dot(input, other):
    """Dot product"""
    arr1 = input._array if isinstance(input, Tensor) else input
    arr2 = other._array if isinstance(other, Tensor) else other
    return Tensor(hl.dot(arr1, arr2))


def sqrt(input):
    """Element-wise square root"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.sqrt(arr))


def exp(input):
    """Element-wise exponential"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.exp(arr))


def log(input):
    """Element-wise natural logarithm"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.log(arr))


def sin(input):
    """Element-wise sine"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.sin(arr))


def cos(input):
    """Element-wise cosine"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.cos(arr))


def tanh(input):
    """Element-wise hyperbolic tangent"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.tanh(arr))


def sigmoid(input):
    """Element-wise sigmoid"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.sigmoid(arr))


def relu(input):
    """Element-wise ReLU"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.maximum(arr, 0))


# Tensor manipulation
def cat(tensors, dim=0):
    """Concatenate tensors"""
    arrays = [t._array if isinstance(t, Tensor) else t for t in tensors]
    return Tensor(hl.concatenate(arrays, axis=dim))


def stack(tensors, dim=0):
    """Stack tensors"""
    arrays = [t._array if isinstance(t, Tensor) else t for t in tensors]
    return Tensor(hl.stack(arrays, axis=dim))


def split(tensor, split_size_or_sections, dim=0):
    """Split tensor"""
    arr = tensor._array if isinstance(tensor, Tensor) else tensor
    result = hl.split(arr, split_size_or_sections, axis=dim)
    return [Tensor(r) for r in result]


def chunk(input, chunks, dim=0):
    """Split tensor into chunks"""
    arr = input._array if isinstance(input, Tensor) else input
    result = hl.array_split(arr, chunks, axis=dim)
    return [Tensor(r) for r in result]


def reshape(input, shape):
    """Reshape tensor"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.reshape(arr, shape))


def transpose(input, dim0, dim1):
    """Transpose dimensions"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.swapaxes(arr, dim0, dim1))


def squeeze(input, dim=None):
    """Remove dimensions of size 1"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.squeeze(arr, axis=dim))


def unsqueeze(input, dim):
    """Add dimension of size 1"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.expand_dims(arr, axis=dim))


# Reduction operations
def sum(input, dim=None, keepdim=False):
    """Sum of tensor elements"""
    arr = input._array if isinstance(input, Tensor) else input
    result = hl.sum(arr, axis=dim, keepdims=keepdim)
    return Tensor(result) if isinstance(result, hl.Array) else result


def mean(input, dim=None, keepdim=False):
    """Mean of tensor elements"""
    arr = input._array if isinstance(input, Tensor) else input
    result = hl.mean(arr, axis=dim, keepdims=keepdim)
    return Tensor(result) if isinstance(result, hl.Array) else result


def max(input, dim=None, keepdim=False):
    """Maximum of tensor elements"""
    arr = input._array if isinstance(input, Tensor) else input
    if dim is None:
        return hl.max(arr)
    result = hl.max(arr, axis=dim, keepdims=keepdim)
    indices = hl.argmax(arr, axis=dim, keepdims=keepdim)
    return Tensor(result), Tensor(indices)


def min(input, dim=None, keepdim=False):
    """Minimum of tensor elements"""
    arr = input._array if isinstance(input, Tensor) else input
    if dim is None:
        return hl.min(arr)
    result = hl.min(arr, axis=dim, keepdims=keepdim)
    indices = hl.argmin(arr, axis=dim, keepdims=keepdim)
    return Tensor(result), Tensor(indices)


# Neural network functions (nn module compatibility)
class nn:
    """PyTorch nn module compatibility"""

    class Module:
        """Base class for neural network modules"""
        def __init__(self):
            self.training = True

        def forward(self, *args, **kwargs):
            raise NotImplementedError

        def __call__(self, *args, **kwargs):
            return self.forward(*args, **kwargs)

        def train(self, mode=True):
            self.training = mode
            return self

        def eval(self):
            return self.train(False)

        def parameters(self):
            return []

    class Linear(Module):
        """Linear layer"""
        def __init__(self, in_features, out_features, bias=True):
            super().__init__()
            self.weight = Tensor(hl.random.normal(0, 0.01, (out_features, in_features)), requires_grad=True)
            self.bias = Tensor(hl.zeros(out_features), requires_grad=True) if bias else None

        def forward(self, input):
            output = matmul(input, self.weight.T)
            if self.bias is not None:
                output = add(output, self.bias)
            return output

    class Conv2d(Module):
        """2D convolution layer"""
        def __init__(self, in_channels, out_channels, kernel_size, stride=1, padding=0):
            super().__init__()
            self.in_channels = in_channels
            self.out_channels = out_channels
            self.kernel_size = kernel_size
            self.stride = stride
            self.padding = padding
            self.weight = Tensor(hl.random.normal(0, 0.01,
                (out_channels, in_channels, kernel_size, kernel_size)), requires_grad=True)
            self.bias = Tensor(hl.zeros(out_channels), requires_grad=True)

        def forward(self, input):
            return Tensor(hl.nn.conv2d(input._array, self.weight._array,
                self.bias._array, stride=self.stride, padding=self.padding))

    class ReLU(Module):
        """ReLU activation"""
        def forward(self, input):
            return relu(input)

    class Sigmoid(Module):
        """Sigmoid activation"""
        def forward(self, input):
            return sigmoid(input)

    class Tanh(Module):
        """Tanh activation"""
        def forward(self, input):
            return tanh(input)

    class Softmax(Module):
        """Softmax activation"""
        def __init__(self, dim=-1):
            super().__init__()
            self.dim = dim

        def forward(self, input):
            arr = input._array if isinstance(input, Tensor) else input
            return Tensor(hl.nn.softmax(arr, axis=self.dim))

    @staticmethod
    def functional_relu(input):
        return relu(input)

    @staticmethod
    def functional_sigmoid(input):
        return sigmoid(input)

    @staticmethod
    def functional_softmax(input, dim=-1):
        arr = input._array if isinstance(input, Tensor) else input
        return Tensor(hl.nn.softmax(arr, axis=dim))


# Autograd (placeholder)
class autograd:
    """PyTorch autograd module compatibility"""

    @staticmethod
    def grad(outputs, inputs, grad_outputs=None, retain_graph=False, create_graph=False):
        """Compute gradients (placeholder)"""
        raise NotImplementedError("Autograd not fully implemented in compatibility layer")


# Version info
__version__ = "2.0.0"  # Mimics PyTorch version for compatibility


# Export all public APIs
__all__ = [
    'Tensor', 'tensor', 'zeros', 'ones', 'empty', 'full',
    'arange', 'linspace', 'eye', 'rand', 'randn', 'randint',
    'zeros_like', 'ones_like',
    'add', 'sub', 'mul', 'div', 'matmul', 'mm', 'bmm', 'dot',
    'sqrt', 'exp', 'log', 'sin', 'cos', 'tanh', 'sigmoid', 'relu',
    'cat', 'stack', 'split', 'chunk', 'reshape', 'transpose', 'squeeze', 'unsqueeze',
    'sum', 'mean', 'max', 'min',
    'nn', 'autograd'
]
