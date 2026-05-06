"""
HaLa TensorFlow Compatibility Layer
提供与TensorFlow API兼容的接口

TensorFlow Compatibility Layer for HaLa
Provides TensorFlow-compatible API interface
"""

import hala as hl
from typing import Optional, Union, Tuple, List, Callable
import warnings


class Tensor:
    """TensorFlow Tensor compatible wrapper for HaLa arrays"""

    def __init__(self, data, dtype=None, name=None):
        if isinstance(data, Tensor):
            self._array = data._array
        else:
            self._array = hl.array(data, dtype=dtype)
        self.name = name
        self._dtype = dtype

    @property
    def shape(self):
        return self._array.shape

    @property
    def dtype(self):
        return self._dtype or self._array.dtype

    @property
    def ndim(self):
        return len(self._array.shape)

    def numpy(self):
        """Convert to NumPy array"""
        return self._array.to_numpy()

    def __repr__(self):
        return f"<tf.Tensor: shape={self.shape}, dtype={self.dtype}>"

    def __add__(self, other):
        return add(self, other)

    def __sub__(self, other):
        return subtract(self, other)

    def __mul__(self, other):
        return multiply(self, other)

    def __truediv__(self, other):
        return divide(self, other)

    def __matmul__(self, other):
        return matmul(self, other)

    def __getitem__(self, key):
        return Tensor(self._array[key])


# Tensor creation functions
def constant(value, dtype=None, shape=None, name=None):
    """Create constant tensor"""
    if shape is not None:
        value = hl.full(shape, value, dtype=dtype)
    else:
        value = hl.array(value, dtype=dtype)
    return Tensor(value, dtype=dtype, name=name)


def zeros(shape, dtype=None, name=None):
    """Create tensor of zeros"""
    return Tensor(hl.zeros(shape, dtype=dtype), dtype=dtype, name=name)


def ones(shape, dtype=None, name=None):
    """Create tensor of ones"""
    return Tensor(hl.ones(shape, dtype=dtype), dtype=dtype, name=name)


def fill(dims, value, name=None):
    """Create tensor filled with scalar value"""
    return Tensor(hl.full(dims, value), name=name)


def zeros_like(input, dtype=None, name=None):
    """Create tensor of zeros with same shape as input"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.zeros_like(arr, dtype=dtype), dtype=dtype, name=name)


def ones_like(input, dtype=None, name=None):
    """Create tensor of ones with same shape as input"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.ones_like(arr, dtype=dtype), dtype=dtype, name=name)


def eye(num_rows, num_columns=None, dtype=None, name=None):
    """Create identity matrix"""
    return Tensor(hl.eye(num_rows, num_columns, dtype=dtype), dtype=dtype, name=name)


def range(start, limit=None, delta=1, dtype=None, name=None):
    """Create sequence of numbers"""
    if limit is None:
        start, limit = 0, start
    return Tensor(hl.arange(start, limit, delta, dtype=dtype), dtype=dtype, name=name)


def linspace(start, stop, num, name=None):
    """Create linearly spaced values"""
    return Tensor(hl.linspace(start, stop, num), name=name)


# Mathematical operations
def add(x, y, name=None):
    """Element-wise addition"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(arr_x + arr_y, name=name)


def subtract(x, y, name=None):
    """Element-wise subtraction"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(arr_x - arr_y, name=name)


def multiply(x, y, name=None):
    """Element-wise multiplication"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(arr_x * arr_y, name=name)


def divide(x, y, name=None):
    """Element-wise division"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(arr_x / arr_y, name=name)


def pow(x, y, name=None):
    """Element-wise power"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(hl.power(arr_x, arr_y), name=name)


def sqrt(x, name=None):
    """Element-wise square root"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.sqrt(arr), name=name)


def exp(x, name=None):
    """Element-wise exponential"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.exp(arr), name=name)


def log(x, name=None):
    """Element-wise natural logarithm"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.log(arr), name=name)


def sin(x, name=None):
    """Element-wise sine"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.sin(arr), name=name)


def cos(x, name=None):
    """Element-wise cosine"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.cos(arr), name=name)


def tan(x, name=None):
    """Element-wise tangent"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.tan(arr), name=name)


def tanh(x, name=None):
    """Element-wise hyperbolic tangent"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.tanh(arr), name=name)


def sigmoid(x, name=None):
    """Element-wise sigmoid"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.sigmoid(arr), name=name)


def abs(x, name=None):
    """Element-wise absolute value"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.abs(arr), name=name)


def sign(x, name=None):
    """Element-wise sign"""
    arr = x._array if isinstance(x, Tensor) else x
    return Tensor(hl.sign(arr), name=name)


def maximum(x, y, name=None):
    """Element-wise maximum"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(hl.maximum(arr_x, arr_y), name=name)


def minimum(x, y, name=None):
    """Element-wise minimum"""
    arr_x = x._array if isinstance(x, Tensor) else x
    arr_y = y._array if isinstance(y, Tensor) else y
    return Tensor(hl.minimum(arr_x, arr_y), name=name)


# Linear algebra
def matmul(a, b, transpose_a=False, transpose_b=False, name=None):
    """Matrix multiplication"""
    arr_a = a._array if isinstance(a, Tensor) else a
    arr_b = b._array if isinstance(b, Tensor) else b

    if transpose_a:
        arr_a = hl.transpose(arr_a)
    if transpose_b:
        arr_b = hl.transpose(arr_b)

    return Tensor(hl.matmul(arr_a, arr_b), name=name)


def tensordot(a, b, axes, name=None):
    """Tensor contraction"""
    arr_a = a._array if isinstance(a, Tensor) else a
    arr_b = b._array if isinstance(b, Tensor) else b
    return Tensor(hl.tensordot(arr_a, arr_b, axes=axes), name=name)


def transpose(a, perm=None, name=None):
    """Transpose tensor"""
    arr = a._array if isinstance(a, Tensor) else a
    return Tensor(hl.transpose(arr, axes=perm), name=name)


# Reduction operations
def reduce_sum(input_tensor, axis=None, keepdims=False, name=None):
    """Sum reduction"""
    arr = input_tensor._array if isinstance(input_tensor, Tensor) else input_tensor
    return Tensor(hl.sum(arr, axis=axis, keepdims=keepdims), name=name)


def reduce_mean(input_tensor, axis=None, keepdims=False, name=None):
    """Mean reduction"""
    arr = input_tensor._array if isinstance(input_tensor, Tensor) else input_tensor
    return Tensor(hl.mean(arr, axis=axis, keepdims=keepdims), name=name)


def reduce_max(input_tensor, axis=None, keepdims=False, name=None):
    """Max reduction"""
    arr = input_tensor._array if isinstance(input_tensor, Tensor) else input_tensor
    return Tensor(hl.max(arr, axis=axis, keepdims=keepdims), name=name)


def reduce_min(input_tensor, axis=None, keepdims=False, name=None):
    """Min reduction"""
    arr = input_tensor._array if isinstance(input_tensor, Tensor) else input_tensor
    return Tensor(hl.min(arr, axis=axis, keepdims=keepdims), name=name)


def reduce_prod(input_tensor, axis=None, keepdims=False, name=None):
    """Product reduction"""
    arr = input_tensor._array if isinstance(input_tensor, Tensor) else input_tensor
    return Tensor(hl.prod(arr, axis=axis, keepdims=keepdims), name=name)


# Tensor manipulation
def reshape(tensor, shape, name=None):
    """Reshape tensor"""
    arr = tensor._array if isinstance(tensor, Tensor) else tensor
    return Tensor(hl.reshape(arr, shape), name=name)


def expand_dims(input, axis, name=None):
    """Add dimension"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.expand_dims(arr, axis=axis), name=name)


def squeeze(input, axis=None, name=None):
    """Remove dimensions of size 1"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.squeeze(arr, axis=axis), name=name)


def concat(values, axis, name=None):
    """Concatenate tensors"""
    arrays = [v._array if isinstance(v, Tensor) else v for v in values]
    return Tensor(hl.concatenate(arrays, axis=axis), name=name)


def stack(values, axis=0, name=None):
    """Stack tensors"""
    arrays = [v._array if isinstance(v, Tensor) else v for v in values]
    return Tensor(hl.stack(arrays, axis=axis), name=name)


def split(value, num_or_size_splits, axis=0, name=None):
    """Split tensor"""
    arr = value._array if isinstance(value, Tensor) else value
    result = hl.split(arr, num_or_size_splits, axis=axis)
    return [Tensor(r, name=name) for r in result]


def tile(input, multiples, name=None):
    """Tile tensor"""
    arr = input._array if isinstance(input, Tensor) else input
    return Tensor(hl.tile(arr, multiples), name=name)


def gather(params, indices, axis=None, name=None):
    """Gather slices"""
    arr = params._array if isinstance(params, Tensor) else params
    idx = indices._array if isinstance(indices, Tensor) else indices
    return Tensor(hl.take(arr, idx, axis=axis), name=name)


def slice(input_, begin, size, name=None):
    """Extract slice"""
    arr = input_._array if isinstance(input_, Tensor) else input_
    slices = tuple(slice(b, b + s) for b, s in zip(begin, size))
    return Tensor(arr[slices], name=name)


# Neural network operations (nn module)
class nn:
    """TensorFlow nn module compatibility"""

    @staticmethod
    def relu(features, name=None):
        """ReLU activation"""
        arr = features._array if isinstance(features, Tensor) else features
        return Tensor(hl.maximum(arr, 0), name=name)

    @staticmethod
    def relu6(features, name=None):
        """ReLU6 activation"""
        arr = features._array if isinstance(features, Tensor) else features
        return Tensor(hl.clip(arr, 0, 6), name=name)

    @staticmethod
    def sigmoid(x, name=None):
        """Sigmoid activation"""
        arr = x._array if isinstance(x, Tensor) else x
        return Tensor(hl.sigmoid(arr), name=name)

    @staticmethod
    def tanh(x, name=None):
        """Tanh activation"""
        arr = x._array if isinstance(x, Tensor) else x
        return Tensor(hl.tanh(arr), name=name)

    @staticmethod
    def softmax(logits, axis=-1, name=None):
        """Softmax activation"""
        arr = logits._array if isinstance(logits, Tensor) else logits
        return Tensor(hl.nn.softmax(arr, axis=axis), name=name)

    @staticmethod
    def log_softmax(logits, axis=-1, name=None):
        """Log softmax"""
        arr = logits._array if isinstance(logits, Tensor) else logits
        return Tensor(hl.nn.log_softmax(arr, axis=axis), name=name)

    @staticmethod
    def softplus(features, name=None):
        """Softplus activation"""
        arr = features._array if isinstance(features, Tensor) else features
        return Tensor(hl.log(1 + hl.exp(arr)), name=name)

    @staticmethod
    def elu(features, name=None):
        """ELU activation"""
        arr = features._array if isinstance(features, Tensor) else features
        return Tensor(hl.where(arr > 0, arr, hl.exp(arr) - 1), name=name)

    @staticmethod
    def conv2d(input, filters, strides, padding, data_format='NHWC', name=None):
        """2D convolution"""
        arr_input = input._array if isinstance(input, Tensor) else input
        arr_filters = filters._array if isinstance(filters, Tensor) else filters
        return Tensor(hl.nn.conv2d(arr_input, arr_filters, strides=strides,
                                   padding=padding, data_format=data_format), name=name)

    @staticmethod
    def max_pool2d(input, ksize, strides, padding, data_format='NHWC', name=None):
        """2D max pooling"""
        arr = input._array if isinstance(input, Tensor) else input
        return Tensor(hl.nn.max_pool2d(arr, ksize=ksize, strides=strides,
                                       padding=padding, data_format=data_format), name=name)

    @staticmethod
    def avg_pool2d(input, ksize, strides, padding, data_format='NHWC', name=None):
        """2D average pooling"""
        arr = input._array if isinstance(input, Tensor) else input
        return Tensor(hl.nn.avg_pool2d(arr, ksize=ksize, strides=strides,
                                       padding=padding, data_format=data_format), name=name)

    @staticmethod
    def batch_normalization(x, mean, variance, offset, scale, variance_epsilon, name=None):
        """Batch normalization"""
        arr_x = x._array if isinstance(x, Tensor) else x
        arr_mean = mean._array if isinstance(mean, Tensor) else mean
        arr_var = variance._array if isinstance(variance, Tensor) else variance
        arr_offset = offset._array if isinstance(offset, Tensor) else offset
        arr_scale = scale._array if isinstance(scale, Tensor) else scale

        normalized = (arr_x - arr_mean) / hl.sqrt(arr_var + variance_epsilon)
        return Tensor(arr_scale * normalized + arr_offset, name=name)

    @staticmethod
    def dropout(x, rate, training=True, name=None):
        """Dropout"""
        if not training or rate == 0:
            return x
        arr = x._array if isinstance(x, Tensor) else x
        keep_prob = 1 - rate
        mask = hl.random.uniform(0, 1, arr.shape) < keep_prob
        return Tensor(arr * mask / keep_prob, name=name)


# Keras-like layers (keras module)
class keras:
    """TensorFlow Keras module compatibility"""

    class layers:
        """Keras layers"""

        class Layer:
            """Base layer class"""
            def __init__(self, name=None):
                self.name = name
                self.trainable = True

            def __call__(self, inputs):
                return self.call(inputs)

            def call(self, inputs):
                raise NotImplementedError

        class Dense(Layer):
            """Dense layer"""
            def __init__(self, units, activation=None, use_bias=True, name=None):
                super().__init__(name=name)
                self.units = units
                self.activation = activation
                self.use_bias = use_bias
                self.kernel = None
                self.bias = None

            def build(self, input_shape):
                self.kernel = Tensor(hl.random.normal(0, 0.01, (input_shape[-1], self.units)))
                if self.use_bias:
                    self.bias = Tensor(hl.zeros(self.units))

            def call(self, inputs):
                if self.kernel is None:
                    self.build(inputs.shape)
                output = matmul(inputs, self.kernel)
                if self.use_bias:
                    output = add(output, self.bias)
                if self.activation is not None:
                    output = self.activation(output)
                return output

        class Conv2D(Layer):
            """2D convolution layer"""
            def __init__(self, filters, kernel_size, strides=(1, 1), padding='valid',
                        activation=None, use_bias=True, name=None):
                super().__init__(name=name)
                self.filters = filters
                self.kernel_size = kernel_size
                self.strides = strides
                self.padding = padding
                self.activation = activation
                self.use_bias = use_bias
                self.kernel = None
                self.bias = None

            def call(self, inputs):
                output = nn.conv2d(inputs, self.kernel, self.strides, self.padding)
                if self.use_bias:
                    output = add(output, self.bias)
                if self.activation is not None:
                    output = self.activation(output)
                return output

        class MaxPooling2D(Layer):
            """2D max pooling layer"""
            def __init__(self, pool_size=(2, 2), strides=None, padding='valid', name=None):
                super().__init__(name=name)
                self.pool_size = pool_size
                self.strides = strides or pool_size
                self.padding = padding

            def call(self, inputs):
                return nn.max_pool2d(inputs, self.pool_size, self.strides, self.padding)

        class Flatten(Layer):
            """Flatten layer"""
            def call(self, inputs):
                arr = inputs._array if isinstance(inputs, Tensor) else inputs
                return Tensor(hl.reshape(arr, (arr.shape[0], -1)))

        class Dropout(Layer):
            """Dropout layer"""
            def __init__(self, rate, name=None):
                super().__init__(name=name)
                self.rate = rate

            def call(self, inputs, training=False):
                return nn.dropout(inputs, self.rate, training=training)


# Random operations
class random:
    """TensorFlow random module compatibility"""

    @staticmethod
    def uniform(shape, minval=0, maxval=1, dtype=None, name=None):
        """Uniform random values"""
        return Tensor(hl.random.uniform(minval, maxval, shape), dtype=dtype, name=name)

    @staticmethod
    def normal(shape, mean=0.0, stddev=1.0, dtype=None, name=None):
        """Normal random values"""
        return Tensor(hl.random.normal(mean, stddev, shape), dtype=dtype, name=name)

    @staticmethod
    def truncated_normal(shape, mean=0.0, stddev=1.0, dtype=None, name=None):
        """Truncated normal random values"""
        return Tensor(hl.random.truncated_normal(mean, stddev, shape), dtype=dtype, name=name)

    @staticmethod
    def set_seed(seed):
        """Set random seed"""
        hl.random.seed(seed)


# GradientTape for automatic differentiation (placeholder)
class GradientTape:
    """Automatic differentiation context (placeholder)"""

    def __init__(self, persistent=False, watch_accessed_variables=True):
        self.persistent = persistent
        self.watch_accessed_variables = watch_accessed_variables

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        pass

    def watch(self, tensor):
        """Watch a tensor"""
        pass

    def gradient(self, target, sources):
        """Compute gradients (placeholder)"""
        warnings.warn("GradientTape.gradient not fully implemented in compatibility layer")
        return None


# Version info
__version__ = "2.13.0"  # Mimics TensorFlow version for compatibility


# Export all public APIs
__all__ = [
    'Tensor', 'constant', 'zeros', 'ones', 'fill', 'zeros_like', 'ones_like',
    'eye', 'range', 'linspace',
    'add', 'subtract', 'multiply', 'divide', 'pow', 'sqrt', 'exp', 'log',
    'sin', 'cos', 'tan', 'tanh', 'sigmoid', 'abs', 'sign', 'maximum', 'minimum',
    'matmul', 'tensordot', 'transpose',
    'reduce_sum', 'reduce_mean', 'reduce_max', 'reduce_min', 'reduce_prod',
    'reshape', 'expand_dims', 'squeeze', 'concat', 'stack', 'split', 'tile', 'gather', 'slice',
    'nn', 'keras', 'random', 'GradientTape'
]
