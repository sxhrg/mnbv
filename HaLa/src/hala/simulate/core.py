"""
HaLa Simulation Engine Core

A from-scratch Simulink-like system simulation engine.
Provides the main simulation engine, block base class, signal representation,
and simulation result container. Uses only numpy -- no scipy dependency.
"""

import numpy as np
from typing import (
    Dict, List, Tuple, Optional, Callable, Any, Union,
)
from dataclasses import dataclass, field


# ---------------------------------------------------------------------------
# Signal
# ---------------------------------------------------------------------------

class Signal:
    """
    Represents a time-varying signal with interpolation support.

    Parameters
    ----------
    name : str
        Human-readable signal name.
    data : array_like, optional
        Signal sample values.
    time : array_like, optional
        Corresponding time stamps (must be monotonically increasing).
    """

    def __init__(self, name: str, data: np.ndarray = None,
                 time: np.ndarray = None):
        self.name = name
        self.data = np.asarray(data, dtype=float) if data is not None else np.array([], dtype=float)
        self.time = np.asarray(time, dtype=float) if time is not None else np.array([], dtype=float)

    # ---- core api --------------------------------------------------------

    def sample(self, t: float) -> float:
        """
        Return the signal value at time *t* via linear interpolation.

        If *t* is outside the recorded time range the nearest boundary value
        is returned (zero-order hold extrapolation).
        """
        if self.data.size == 0:
            return 0.0
        if self.time.size == 0:
            return float(self.data[0]) if self.data.size else 0.0
        if self.data.size == 1:
            return float(self.data[0])

        # Clamp to range
        if t <= self.time[0]:
            return float(self.data[0])
        if t >= self.time[-1]:
            return float(self.data[-1])

        # Binary search for the interval
        idx = np.searchsorted(self.time, t, side='right') - 1
        idx = max(0, min(idx, len(self.time) - 2))

        t0, t1 = self.time[idx], self.time[idx + 1]
        dt = t1 - t0
        if dt == 0:
            return float(self.data[idx])
        alpha = (t - t0) / dt
        return float(self.data[idx] * (1.0 - alpha) + self.data[idx + 1] * alpha)

    # ---- helpers ---------------------------------------------------------

    def append(self, t: float, value: float):
        """Append a single sample."""
        self.time = np.append(self.time, t)
        self.data = np.append(self.data, value)

    def __len__(self):
        return len(self.data)

    def __repr__(self):
        n = len(self.data)
        return f"Signal('{self.name}', samples={n})"


# ---------------------------------------------------------------------------
# Block (base class)
# ---------------------------------------------------------------------------

class Block:
    """
    Base class for all simulation blocks.

    Every block has a fixed number of input and output ports.  During each
    simulation step the engine calls ``update(t, inputs)`` which must return
    a numpy array of output values.

    Parameters
    ----------
    name : str
        Block name (must be unique within a simulation).
    n_inputs : int
        Number of input ports.
    n_outputs : int
        Number of output ports.
    """

    def __init__(self, name: str, n_inputs: int = 1, n_outputs: int = 1):
        self.name = name
        self.n_inputs = n_inputs
        self.n_outputs = n_outputs
        self.state: Dict[str, Any] = {}
        self._outputs = np.zeros(n_outputs)

    def initialize(self, dt: float):
        """Called once before the simulation starts. Override to set up state."""
        pass

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        """
        Compute block outputs from current inputs.

        Parameters
        ----------
        t : float
            Current simulation time.
        inputs : ndarray of shape (n_inputs,)
            Values arriving at each input port.

        Returns
        -------
        outputs : ndarray of shape (n_outputs,)
        """
        raise NotImplementedError(
            f"Block '{self.name}' must implement update()"
        )

    def reset(self):
        """Reset internal state to initial conditions."""
        self.state.clear()
        self._outputs = np.zeros(self.n_outputs)

    def __repr__(self):
        return (f"{self.__class__.__name__}('{self.name}', "
                f"in={self.n_inputs}, out={self.n_outputs})")


# ---------------------------------------------------------------------------
# Connection descriptor
# ---------------------------------------------------------------------------

@dataclass
class Connection:
    """Describes a wire between two block ports."""
    src_block: str
    src_port: int
    dst_block: str
    dst_port: int


# ---------------------------------------------------------------------------
# SimulationResult
# ---------------------------------------------------------------------------

class SimulationResult:
    """
    Container for simulation output data.

    Attributes
    ----------
    time : ndarray
        1-D array of time stamps.
    signals : dict[str, Signal]
        Mapping from ``"block_name.port_index"`` (or user-given alias)
        to the corresponding Signal object.
    """

    def __init__(self):
        self.time: np.ndarray = np.array([], dtype=float)
        self.signals: Dict[str, Signal] = {}

    # ---- access ----------------------------------------------------------

    def __getitem__(self, key: str) -> Signal:
        if key == "time" or key == "t":
            return Signal("time", data=self.time, time=self.time)
        if key in self.signals:
            return self.signals[key]
        raise KeyError(f"Signal '{key}' not found. "
                       f"Available: {list(self.signals.keys())}")

    def add_signal(self, name: str, data: np.ndarray, time: np.ndarray = None):
        """Register a signal in the result set."""
        t = time if time is not None else self.time
        self.signals[name] = Signal(name, data=data, time=t)

    def get_data(self, name: str) -> np.ndarray:
        """Return raw data array for a signal."""
        return self.signals[name].data

    def to_dict(self) -> Dict[str, np.ndarray]:
        """Return a plain dict ``{name: data_array}`` including time."""
        d: Dict[str, np.ndarray] = {"time": self.time}
        for name, sig in self.signals.items():
            d[name] = sig.data
        return d

    # ---- plotting --------------------------------------------------------

    def plot(self, names: List[str] = None, title: str = "Simulation Results",
             xlabel: str = "Time (s)"):
        """
        Plot selected (or all) signals.

        Requires matplotlib.  Returns ``(fig, axes)`` tuple.
        """
        import matplotlib.pyplot as plt

        if names is None:
            names = list(self.signals.keys())

        n = len(names)
        if n == 0:
            raise ValueError("No signals to plot.")

        fig, axes = plt.subplots(n, 1, figsize=(10, 3 * n), sharex=True,
                                 squeeze=False)
        axes = axes.ravel()

        for ax, name in zip(axes, names):
            sig = self.signals[name]
            ax.plot(sig.time, sig.data, linewidth=0.8)
            ax.set_ylabel(name)
            ax.grid(True, alpha=0.3)

        axes[-1].set_xlabel(xlabel)
        axes[0].set_title(title)
        fig.tight_layout()
        return fig, axes

    def __repr__(self):
        n_sig = len(self.signals)
        n_pts = len(self.time)
        return f"SimulationResult(signals={n_sig}, samples={n_pts})"


# ---------------------------------------------------------------------------
# SimulationEngine
# ---------------------------------------------------------------------------

class SimulationEngine:
    """
    Main simulation engine (Simulink-like block-diagram executor).

    Parameters
    ----------
    dt : float
        Fixed integration time step (seconds).
    t_end : float
        Simulation end time (seconds).
    method : str
        ODE integration method used for continuous-state blocks.
        One of ``'euler'``, ``'rk4'``, ``'rk45'``.  Default ``'rk4'``.
    """

    def __init__(self, dt: float = 0.001, t_end: float = 10.0,
                 method: str = "rk4"):
        self.dt = dt
        self.t_end = t_end
        self.method = method

        self._blocks: Dict[str, Block] = {}
        self._connections: List[Connection] = []
        self._sorted_blocks: Optional[List[str]] = None

        # Logging
        self._log: Dict[str, List[float]] = {}
        self._time_log: List[float] = []

    # ---- model construction ----------------------------------------------

    def add_block(self, block: Block) -> "SimulationEngine":
        """
        Add a block to the simulation.

        Returns *self* so calls can be chained.
        """
        if block.name in self._blocks:
            raise ValueError(f"Block '{block.name}' already exists.")
        self._blocks[block.name] = block
        self._sorted_blocks = None  # invalidate cached order
        return self

    def connect(self, src_block: Union[str, Block], src_port: int,
                dst_block: Union[str, Block], dst_port: int) -> "SimulationEngine":
        """
        Connect an output port of *src_block* to an input port of *dst_block*.

        Block arguments may be Block instances or name strings.
        """
        src_name = src_block.name if isinstance(src_block, Block) else src_block
        dst_name = dst_block.name if isinstance(dst_block, Block) else dst_block

        if src_name not in self._blocks:
            raise ValueError(f"Source block '{src_name}' not found.")
        if dst_name not in self._blocks:
            raise ValueError(f"Destination block '{dst_name}' not found.")

        sb = self._blocks[src_name]
        db = self._blocks[dst_name]
        if src_port < 0 or src_port >= sb.n_outputs:
            raise ValueError(
                f"Source port {src_port} out of range for block "
                f"'{src_name}' (n_outputs={sb.n_outputs})."
            )
        if dst_port < 0 or dst_port >= db.n_inputs:
            raise ValueError(
                f"Destination port {dst_port} out of range for block "
                f"'{dst_name}' (n_inputs={db.n_inputs})."
            )

        self._connections.append(
            Connection(src_name, src_port, dst_name, dst_port)
        )
        self._sorted_blocks = None
        return self

    # ---- topological sort ------------------------------------------------

    def _topological_sort(self) -> List[str]:
        """
        Return block names in dependency order (Kahn's algorithm).

        Raises RuntimeError on algebraic loops.
        """
        # Build adjacency: block -> set of blocks it feeds into
        in_degree: Dict[str, int] = {name: 0 for name in self._blocks}
        adj: Dict[str, List[str]] = {name: [] for name in self._blocks}

        for conn in self._connections:
            adj[conn.src_block].append(conn.dst_block)
            in_degree[conn.dst_block] += 1

        queue = [name for name, deg in in_degree.items() if deg == 0]
        order: List[str] = []

        while queue:
            node = queue.pop(0)
            order.append(node)
            for neighbor in adj[node]:
                in_degree[neighbor] -= 1
                if in_degree[neighbor] == 0:
                    queue.append(neighbor)

        if len(order) != len(self._blocks):
            raise RuntimeError(
                "Algebraic loop detected -- cannot determine execution order. "
                "Consider inserting a Delay block to break the loop."
            )
        return order

    # ---- simulation execution --------------------------------------------

    def run(self) -> "SimulationResult":
        """
        Execute the simulation from t=0 to t=t_end.

        Returns
        -------
        SimulationResult
            Object containing all recorded signals.
        """
        if not self._blocks:
            raise RuntimeError("No blocks in the simulation.")

        # Determine execution order
        self._sorted_blocks = self._topological_sort()

        # Pre-build a fast connection lookup:
        #   dst_block_name -> list of (src_block_name, src_port, dst_port)
        conn_map: Dict[str, List[Tuple[str, int, int]]] = {
            name: [] for name in self._blocks
        }
        for c in self._connections:
            conn_map[c.dst_block].append((c.src_block, c.src_port, c.dst_port))

        # Initialize blocks
        for name in self._sorted_blocks:
            self._blocks[name].initialize(self.dt)

        # Prepare logging buffers (one list per output port)
        log: Dict[str, List[float]] = {}
        for name, blk in self._blocks.items():
            for p in range(blk.n_outputs):
                key = f"{name}.{p}"
                log[key] = []

        time_log: List[float] = []

        # Cache of latest outputs per block
        outputs_cache: Dict[str, np.ndarray] = {
            name: np.zeros(blk.n_outputs)
            for name, blk in self._blocks.items()
        }

        # Time stepping
        n_steps = int(np.ceil(self.t_end / self.dt))
        t = 0.0

        for step_idx in range(n_steps + 1):
            t = step_idx * self.dt
            if t > self.t_end + 1e-12:
                break

            # Evaluate blocks in topological order
            for bname in self._sorted_blocks:
                blk = self._blocks[bname]

                # Assemble inputs from connections
                inp = np.zeros(blk.n_inputs)
                for src_name, src_port, dst_port in conn_map[bname]:
                    inp[dst_port] += outputs_cache[src_name][src_port]

                # Compute outputs
                out = blk.update(t, inp)
                if out is None:
                    out = np.zeros(blk.n_outputs)
                else:
                    out = np.asarray(out, dtype=float).ravel()
                outputs_cache[bname] = out

            # Record
            time_log.append(t)
            for bname, blk in self._blocks.items():
                cached = outputs_cache[bname]
                for p in range(blk.n_outputs):
                    log[f"{bname}.{p}"].append(float(cached[p]))

        # Build result
        result = SimulationResult()
        result.time = np.array(time_log)
        for key, values in log.items():
            result.add_signal(key, np.array(values), result.time)

        return result

    def get_results(self) -> SimulationResult:
        """Alias for ``run()``."""
        return self.run()

    # ---- utilities -------------------------------------------------------

    @property
    def blocks(self) -> Dict[str, Block]:
        return dict(self._blocks)

    @property
    def connections(self) -> List[Connection]:
        return list(self._connections)

    def summary(self) -> str:
        """Return a human-readable summary of the simulation setup."""
        lines = [
            f"SimulationEngine  dt={self.dt}  t_end={self.t_end}  method={self.method}",
            f"  Blocks ({len(self._blocks)}):",
        ]
        for name, blk in self._blocks.items():
            lines.append(f"    {blk}")
        lines.append(f"  Connections ({len(self._connections)}):")
        for c in self._connections:
            lines.append(
                f"    {c.src_block}[{c.src_port}] -> {c.dst_block}[{c.dst_port}]"
            )
        return "\n".join(lines)

    def __repr__(self):
        return (f"SimulationEngine(blocks={len(self._blocks)}, "
                f"connections={len(self._connections)}, "
                f"dt={self.dt}, t_end={self.t_end})")
