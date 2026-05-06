"""
HaLa Deep Learning Python Bindings Example

This module demonstrates how to use HaLa's deep learning capabilities from Python.
"""

import ctypes
import numpy as np
from pathlib import Path

# Load HaLa shared library
hala_lib = ctypes.CDLL("libhala_c_shared.so")  # or .dll on Windows

# ============================================================================
# Type Definitions
# ============================================================================

class HalaTensor(ctypes.Structure):
    """Opaque tensor structure"""
    pass

class HalaResNet(ctypes.Structure):
    """Opaque ResNet model structure"""
    pass

class HalaAdamOptimizer(ctypes.Structure):
    """Opaque Adam optimizer structure"""
    pass

class HalaDataLoader(ctypes.Structure):
    """Opaque data loader structure"""
    pass

class HalaTrainer(ctypes.Structure):
    """Opaque trainer structure"""
    pass

# Enums
HALA_RESNET_18 = 0
HALA_RESNET_34 = 1
HALA_RESNET_50 = 2
HALA_RESNET_101 = 3
HALA_RESNET_152 = 4

HALA_OPTIM_ADAMW = 4

HALA_REDUCTION_MEAN = 1

HALA_F32 = 0
HALA_I64 = 3

# ============================================================================
# Function Declarations
# ============================================================================

# Tensor operations
hala_lib.hala_tensor_from_data.argtypes = [
    ctypes.c_void_p,  # data
    ctypes.c_int32,   # ndim
    ctypes.POINTER(ctypes.c_int64),  # shape
    ctypes.c_int      # dtype
]
hala_lib.hala_tensor_from_data.restype = ctypes.POINTER(HalaTensor)

hala_lib.hala_tensor_data.argtypes = [ctypes.POINTER(HalaTensor)]
hala_lib.hala_tensor_data.restype = ctypes.c_void_p

hala_lib.hala_tensor_decref.argtypes = [ctypes.POINTER(HalaTensor)]
hala_lib.hala_tensor_decref.restype = None

# Model creation
hala_lib.hala_resnet_create.argtypes = [
    ctypes.c_int,     # variant
    ctypes.c_int32,   # num_classes
    ctypes.c_bool     # pretrained
]
hala_lib.hala_resnet_create.restype = ctypes.POINTER(HalaResNet)

hala_lib.hala_resnet_forward.argtypes = [
    ctypes.POINTER(HalaResNet),
    ctypes.POINTER(HalaTensor)
]
hala_lib.hala_resnet_forward.restype = ctypes.POINTER(HalaTensor)

hala_lib.hala_resnet_destroy.argtypes = [ctypes.POINTER(HalaResNet)]
hala_lib.hala_resnet_destroy.restype = None

# Optimizer
hala_lib.hala_adamw_create.argtypes = [
    ctypes.POINTER(ctypes.POINTER(HalaTensor)),  # params
    ctypes.c_int32,   # num_params
    ctypes.c_double,  # lr
    ctypes.c_double,  # beta1
    ctypes.c_double,  # beta2
    ctypes.c_double,  # eps
    ctypes.c_double,  # weight_decay
    ctypes.c_bool     # amsgrad
]
hala_lib.hala_adamw_create.restype = ctypes.POINTER(HalaAdamOptimizer)

hala_lib.hala_adam_step.argtypes = [ctypes.POINTER(HalaAdamOptimizer)]
hala_lib.hala_adam_step.restype = ctypes.c_int

hala_lib.hala_adam_destroy.argtypes = [ctypes.POINTER(HalaAdamOptimizer)]
hala_lib.hala_adam_destroy.restype = None

# Loss functions
hala_lib.hala_cross_entropy.argtypes = [
    ctypes.POINTER(HalaTensor),  # input
    ctypes.POINTER(HalaTensor),  # target
    ctypes.POINTER(HalaTensor),  # weight
    ctypes.c_int,                # reduction
    ctypes.c_int32               # ignore_index
]
hala_lib.hala_cross_entropy.restype = ctypes.POINTER(HalaTensor)

# ============================================================================
# Python Wrapper Classes
# ============================================================================

class Tensor:
    """Python wrapper for HalaTensor"""

    def __init__(self, data=None, shape=None, dtype=HALA_F32, ptr=None):
        if ptr is not None:
            self._ptr = ptr
        elif data is not None:
            if isinstance(data, np.ndarray):
                self._from_numpy(data)
            else:
                raise ValueError("data must be numpy array")
        else:
            raise ValueError("Either data or ptr must be provided")

    def _from_numpy(self, arr):
        """Create tensor from numpy array"""
        arr = np.ascontiguousarray(arr)
        shape = (ctypes.c_int64 * arr.ndim)(*arr.shape)

        if arr.dtype == np.float32:
            dtype = HALA_F32
        elif arr.dtype == np.int64:
            dtype = HALA_I64
        else:
            raise ValueError(f"Unsupported dtype: {arr.dtype}")

        self._ptr = hala_lib.hala_tensor_from_data(
            arr.ctypes.data_as(ctypes.c_void_p),
            arr.ndim,
            shape,
            dtype
        )

    def numpy(self):
        """Convert tensor to numpy array"""
        # This is simplified - real implementation would need to handle
        # shape, dtype, and memory layout properly
        data_ptr = hala_lib.hala_tensor_data(self._ptr)
        # ... conversion logic ...
        return None  # Placeholder

    def __del__(self):
        if hasattr(self, '_ptr') and self._ptr:
            hala_lib.hala_tensor_decref(self._ptr)


class ResNet:
    """Python wrapper for ResNet model"""

    def __init__(self, variant='resnet50', num_classes=1000, pretrained=False):
        variant_map = {
            'resnet18': HALA_RESNET_18,
            'resnet34': HALA_RESNET_34,
            'resnet50': HALA_RESNET_50,
            'resnet101': HALA_RESNET_101,
            'resnet152': HALA_RESNET_152,
        }

        variant_id = variant_map.get(variant.lower())
        if variant_id is None:
            raise ValueError(f"Unknown variant: {variant}")

        self._ptr = hala_lib.hala_resnet_create(
            variant_id,
            num_classes,
            pretrained
        )

        if not self._ptr:
            raise RuntimeError("Failed to create ResNet model")

    def forward(self, x):
        """Forward pass"""
        if not isinstance(x, Tensor):
            x = Tensor(data=x)

        output_ptr = hala_lib.hala_resnet_forward(self._ptr, x._ptr)
        return Tensor(ptr=output_ptr)

    def __call__(self, x):
        return self.forward(x)

    def __del__(self):
        if hasattr(self, '_ptr') and self._ptr:
            hala_lib.hala_resnet_destroy(self._ptr)


class AdamW:
    """Python wrapper for AdamW optimizer"""

    def __init__(self, params, lr=0.001, betas=(0.9, 0.999),
                 eps=1e-8, weight_decay=0.01):
        # Convert params to C array
        param_array = (ctypes.POINTER(HalaTensor) * len(params))()
        for i, p in enumerate(params):
            param_array[i] = p._ptr

        self._ptr = hala_lib.hala_adamw_create(
            param_array,
            len(params),
            lr,
            betas[0],
            betas[1],
            eps,
            weight_decay,
            False  # amsgrad
        )

        if not self._ptr:
            raise RuntimeError("Failed to create AdamW optimizer")

    def step(self):
        """Perform optimization step"""
        status = hala_lib.hala_adam_step(self._ptr)
        if status != 0:
            raise RuntimeError(f"Optimizer step failed with status {status}")

    def __del__(self):
        if hasattr(self, '_ptr') and self._ptr:
            hala_lib.hala_adam_destroy(self._ptr)


def cross_entropy(input, target, weight=None, reduction='mean', ignore_index=-1):
    """Cross entropy loss function"""
    if not isinstance(input, Tensor):
        input = Tensor(data=input)
    if not isinstance(target, Tensor):
        target = Tensor(data=target)

    weight_ptr = weight._ptr if weight is not None else None

    reduction_map = {'none': 0, 'mean': 1, 'sum': 2}
    reduction_id = reduction_map.get(reduction, 1)

    loss_ptr = hala_lib.hala_cross_entropy(
        input._ptr,
        target._ptr,
        weight_ptr,
        reduction_id,
        ignore_index
    )

    return Tensor(ptr=loss_ptr)


# ============================================================================
# Example Usage
# ============================================================================

def example_training():
    """Example training loop"""
    print("HaLa Deep Learning Python Example")
    print("=" * 50)

    # Create model
    print("\n1. Creating ResNet-50 model...")
    model = ResNet('resnet50', num_classes=1000, pretrained=False)
    print("   Model created successfully")

    # Create dummy data
    print("\n2. Creating dummy data...")
    batch_size = 4
    x = np.random.randn(batch_size, 3, 224, 224).astype(np.float32)
    y = np.random.randint(0, 1000, size=(batch_size,)).astype(np.int64)
    print(f"   Input shape: {x.shape}")
    print(f"   Target shape: {y.shape}")

    # Forward pass
    print("\n3. Forward pass...")
    x_tensor = Tensor(data=x)
    output = model(x_tensor)
    print("   Forward pass completed")

    # Compute loss
    print("\n4. Computing loss...")
    y_tensor = Tensor(data=y)
    loss = cross_entropy(output, y_tensor)
    print("   Loss computed")

    # Backward pass (would be done through autograd)
    print("\n5. Backward pass...")
    print("   (Backward pass would be done through autograd)")

    # Optimizer step
    print("\n6. Optimizer step...")
    print("   (Optimizer step would update parameters)")

    print("\n" + "=" * 50)
    print("Example completed successfully!")


if __name__ == "__main__":
    try:
        example_training()
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()
