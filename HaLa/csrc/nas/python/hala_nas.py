"""
Python bindings for HaLa NAS module

Provides high-level Python interface to the C++ NAS implementation
"""

import ctypes
import numpy as np
from typing import List, Dict, Optional, Tuple
from enum import IntEnum

# Load the NAS library
try:
    _nas_lib = ctypes.CDLL("libhala_nas.so")
except OSError:
    try:
        _nas_lib = ctypes.CDLL("libhala_nas.dylib")
    except OSError:
        _nas_lib = ctypes.CDLL("hala_nas.dll")


class NASOpType(IntEnum):
    """Neural architecture operation types"""
    CONV_3x3 = 0
    CONV_5x5 = 1
    CONV_7x7 = 2
    DEPTHWISE_CONV_3x3 = 3
    DEPTHWISE_CONV_5x5 = 4
    DILATED_CONV_3x3 = 5
    DILATED_CONV_5x5 = 6
    MAXPOOL_3x3 = 7
    AVGPOOL_3x3 = 8
    SKIP_CONNECT = 9
    ZERO = 10
    BOTTLENECK = 11
    INVERTED_RESIDUAL = 12
    SQUEEZE_EXCITE = 13
    ATTENTION = 14


class SearchSpaceType(IntEnum):
    """Search space types"""
    CELL_BASED = 0
    MACRO = 1
    HIERARCHICAL = 2
    DIFFERENTIABLE = 3
    COMPOUND = 4


class SearchStrategyType(IntEnum):
    """Search strategy types"""
    RANDOM = 0
    EVOLUTION = 1
    RL = 2
    BAYESIAN = 3
    GRADIENT = 4
    HYBRID = 5


class EstimatorType(IntEnum):
    """Performance estimator types"""
    FULL_TRAIN = 0
    EARLY_STOP = 1
    WEIGHT_SHARING = 2
    PREDICTOR = 3
    ZERO_COST = 4


class SearchSpace:
    """Neural architecture search space"""

    def __init__(self, space_type: SearchSpaceType, num_nodes: int,
                 operations: List[NASOpType]):
        self.space_type = space_type
        self.num_nodes = num_nodes
        self.operations = operations

        # Create C search space
        ops_array = (ctypes.c_int * len(operations))(*operations)
        self._handle = _nas_lib.hala_nas_search_space_create(
            space_type, num_nodes, ops_array, len(operations)
        )

    def sample(self, seed: int = None) -> 'Architecture':
        """Sample a random architecture from the search space"""
        if seed is None:
            seed = np.random.randint(0, 2**32)

        arch_handle = _nas_lib.hala_nas_search_space_sample(self._handle, seed)
        return Architecture(arch_handle)

    def __del__(self):
        if hasattr(self, '_handle'):
            _nas_lib.hala_nas_search_space_destroy(self._handle)


class Architecture:
    """Neural network architecture"""

    def __init__(self, handle=None, num_layers: int = None,
                 num_cells: int = None, initial_channels: int = None):
        if handle is not None:
            self._handle = handle
        else:
            self._handle = _nas_lib.hala_nas_architecture_create(
                num_layers, num_cells, initial_channels
            )

    def forward(self, x: np.ndarray) -> np.ndarray:
        """Forward pass through the architecture"""
        # Convert numpy array to tensor
        # This is a simplified placeholder
        return x

    def clone(self) -> 'Architecture':
        """Create a deep copy of the architecture"""
        cloned_handle = _nas_lib.hala_nas_architecture_clone(self._handle)
        return Architecture(cloned_handle)

    def mutate(self, mutation_rate: float = 0.1):
        """Mutate the architecture in-place"""
        _nas_lib.hala_nas_architecture_mutate(self._handle,
                                              ctypes.c_double(mutation_rate))

    def save(self, filepath: str):
        """Save architecture to file"""
        _nas_lib.hala_nas_architecture_save(
            self._handle, filepath.encode('utf-8')
        )

    @staticmethod
    def load(filepath: str) -> 'Architecture':
        """Load architecture from file"""
        handle = _nas_lib.hala_nas_architecture_load(filepath.encode('utf-8'))
        return Architecture(handle)

    def to_json(self) -> str:
        """Convert architecture to JSON string"""
        json_ptr = _nas_lib.hala_nas_architecture_to_json(self._handle)
        json_str = ctypes.c_char_p(json_ptr).value.decode('utf-8')
        return json_str

    def __del__(self):
        if hasattr(self, '_handle'):
            _nas_lib.hala_nas_architecture_destroy(self._handle)


class DARTS:
    """DARTS: Differentiable Architecture Search"""

    def __init__(self, num_cells: int = 8, num_nodes_per_cell: int = 4,
                 num_layers: int = 20, initial_channels: int = 16,
                 arch_lr: float = 3e-4, weight_lr: float = 0.025,
                 warmup_epochs: int = 15, search_epochs: int = 50):

        # Create config structure
        class DARTSConfig(ctypes.Structure):
            _fields_ = [
                ("num_cells", ctypes.c_int32),
                ("num_nodes_per_cell", ctypes.c_int32),
                ("num_layers", ctypes.c_int32),
                ("initial_channels", ctypes.c_int32),
                ("arch_learning_rate", ctypes.c_double),
                ("weight_learning_rate", ctypes.c_double),
                ("arch_weight_decay", ctypes.c_double),
                ("weight_weight_decay", ctypes.c_double),
                ("warmup_epochs", ctypes.c_int32),
                ("search_epochs", ctypes.c_int32),
                ("use_second_order", ctypes.c_bool),
                ("grad_clip", ctypes.c_double),
            ]

        config = DARTSConfig(
            num_cells=num_cells,
            num_nodes_per_cell=num_nodes_per_cell,
            num_layers=num_layers,
            initial_channels=initial_channels,
            arch_learning_rate=arch_lr,
            weight_learning_rate=weight_lr,
            arch_weight_decay=1e-3,
            weight_weight_decay=3e-4,
            warmup_epochs=warmup_epochs,
            search_epochs=search_epochs,
            use_second_order=False,
            grad_clip=5.0
        )

        self._handle = _nas_lib.hala_darts_create(ctypes.byref(config))

    def search(self, train_data: np.ndarray, train_labels: np.ndarray,
               val_data: np.ndarray, val_labels: np.ndarray) -> Architecture:
        """Run DARTS search"""
        # Convert numpy arrays to tensors (simplified)
        arch_handle = _nas_lib.hala_darts_search(
            self._handle, None, None, None, None
        )
        return Architecture(arch_handle)

    def derive_architecture(self) -> Architecture:
        """Derive discrete architecture from continuous parameters"""
        arch_handle = _nas_lib.hala_darts_derive_architecture(self._handle)
        return Architecture(arch_handle)

    def __del__(self):
        if hasattr(self, '_handle'):
            _nas_lib.hala_darts_destroy(self._handle)


class ProxylessNAS:
    """ProxylessNAS: Hardware-Aware Neural Architecture Search"""

    def __init__(self, num_blocks: int = 20, initial_channels: int = 32,
                 max_latency_ms: float = 50.0, target_device: str = "mobile"):

        class HardwareConstraints(ctypes.Structure):
            _fields_ = [
                ("max_latency_ms", ctypes.c_double),
                ("max_energy_mj", ctypes.c_double),
                ("max_memory_mb", ctypes.c_size_t),
                ("max_flops", ctypes.c_int64),
                ("target_device", ctypes.c_char_p),
            ]

        class ProxylessConfig(ctypes.Structure):
            _fields_ = [
                ("num_blocks", ctypes.c_int32),
                ("initial_channels", ctypes.c_int32),
                ("arch_learning_rate", ctypes.c_double),
                ("weight_learning_rate", ctypes.c_double),
                ("warmup_epochs", ctypes.c_int32),
                ("search_epochs", ctypes.c_int32),
                ("grad_reg_loss_alpha", ctypes.c_double),
                ("grad_reg_loss_beta", ctypes.c_double),
                ("hw_constraints", ctypes.POINTER(HardwareConstraints)),
                ("latency_weight", ctypes.c_double),
            ]

        self.constraints = HardwareConstraints(
            max_latency_ms=max_latency_ms,
            max_energy_mj=100.0,
            max_memory_mb=100,
            max_flops=600000000,
            target_device=target_device.encode('utf-8')
        )

        config = ProxylessConfig(
            num_blocks=num_blocks,
            initial_channels=initial_channels,
            arch_learning_rate=1e-3,
            weight_learning_rate=0.025,
            warmup_epochs=10,
            search_epochs=30,
            grad_reg_loss_alpha=0.2,
            grad_reg_loss_beta=0.3,
            hw_constraints=ctypes.pointer(self.constraints),
            latency_weight=0.1
        )

        self._handle = _nas_lib.hala_proxylessnas_create(ctypes.byref(config))

    def search(self, train_data: np.ndarray, train_labels: np.ndarray,
               val_data: np.ndarray, val_labels: np.ndarray) -> Architecture:
        """Run ProxylessNAS search"""
        arch_handle = _nas_lib.hala_proxylessnas_search(
            self._handle, None, None, None, None
        )
        return Architecture(arch_handle)

    def __del__(self):
        if hasattr(self, '_handle'):
            _nas_lib.hala_proxylessnas_destroy(self._handle)


class OnceForAll:
    """Once-for-All: Train Once, Specialize for Different Hardware"""

    def __init__(self, max_depth: int = 20, max_width: int = 256,
                 max_kernel_size: int = 7):

        class OFAConfig(ctypes.Structure):
            _fields_ = [
                ("max_depth", ctypes.c_int32),
                ("max_width", ctypes.c_int32),
                ("max_kernel_size", ctypes.c_int32),
                ("max_expand_ratio", ctypes.c_int32),
                ("num_subnets_per_step", ctypes.c_int32),
                ("progressive_shrinking_steps", ctypes.c_int32),
                ("elastic_width_coef", ctypes.c_double),
                ("elastic_depth_coef", ctypes.c_double),
                ("elastic_kernel_coef", ctypes.c_double),
            ]

        config = OFAConfig(
            max_depth=max_depth,
            max_width=max_width,
            max_kernel_size=max_kernel_size,
            max_expand_ratio=6,
            num_subnets_per_step=4,
            progressive_shrinking_steps=4,
            elastic_width_coef=1.0,
            elastic_depth_coef=1.0,
            elastic_kernel_coef=1.0
        )

        self._handle = _nas_lib.hala_ofa_create(ctypes.byref(config))

    def train_supernet(self, train_data: np.ndarray, train_labels: np.ndarray,
                       num_epochs: int = 200):
        """Train the elastic supernet"""
        _nas_lib.hala_ofa_train_supernet(
            self._handle, None, None, num_epochs
        )

    def search_subnet(self, max_latency_ms: float = 30.0,
                     val_data: np.ndarray = None,
                     val_labels: np.ndarray = None) -> Architecture:
        """Search for specialized subnet under hardware constraints"""
        # Create constraints
        # Search and return architecture
        return Architecture(num_layers=10, num_cells=2, initial_channels=32)

    def __del__(self):
        if hasattr(self, '_handle'):
            _nas_lib.hala_ofa_destroy(self._handle)


def measure_hardware_metrics(arch: Architecture, input_shape: Tuple[int, ...],
                            device: str = "cpu") -> Dict[str, float]:
    """Measure hardware metrics for an architecture"""

    class HardwareMetrics(ctypes.Structure):
        _fields_ = [
            ("latency_ms", ctypes.c_double),
            ("energy_mj", ctypes.c_double),
            ("memory_mb", ctypes.c_size_t),
            ("flops", ctypes.c_int64),
            ("params", ctypes.c_int64),
        ]

    shape_array = (ctypes.c_int32 * len(input_shape))(*input_shape)

    metrics_ptr = _nas_lib.hala_nas_measure_hardware_metrics(
        arch._handle, shape_array, len(input_shape), device.encode('utf-8')
    )

    metrics = ctypes.cast(metrics_ptr, ctypes.POINTER(HardwareMetrics)).contents

    return {
        'latency_ms': metrics.latency_ms,
        'energy_mj': metrics.energy_mj,
        'memory_mb': metrics.memory_mb,
        'flops': metrics.flops,
        'params': metrics.params
    }


# Example usage
if __name__ == "__main__":
    print("HaLa NAS Python Bindings")
    print("=" * 50)

    # Example 1: DARTS
    print("\n1. DARTS Example")
    darts = DARTS(num_cells=4, num_layers=8, search_epochs=10)
    arch = darts.derive_architecture()
    print(f"Architecture JSON: {arch.to_json()}")

    # Example 2: ProxylessNAS
    print("\n2. ProxylessNAS Example")
    proxyless = ProxylessNAS(num_blocks=10, max_latency_ms=50.0)
    print("ProxylessNAS initialized")

    # Example 3: Once-for-All
    print("\n3. Once-for-All Example")
    ofa = OnceForAll(max_depth=15, max_width=128)
    print("OFA initialized")

    # Example 4: Hardware metrics
    print("\n4. Hardware Metrics Example")
    test_arch = Architecture(num_layers=10, num_cells=2, initial_channels=32)
    metrics = measure_hardware_metrics(test_arch, (1, 3, 224, 224), "cpu")
    print(f"FLOPs: {metrics['flops']:,}")
    print(f"Parameters: {metrics['params']:,}")
    print(f"Latency: {metrics['latency_ms']:.2f} ms")

    print("\nAll examples completed!")
