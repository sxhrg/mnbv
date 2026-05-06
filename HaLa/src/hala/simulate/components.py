"""HaLa block-diagram components."""

from __future__ import annotations

from typing import Callable, Optional, Sequence

import numpy as np

from hala.simulate.core import Block


class StepSource(Block):
    """Step signal source."""

    def __init__(
        self,
        name: str = "Step",
        step_time: float = 1.0,
        initial: float = 0.0,
        final_value: float = 1.0,
    ):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.step_time = float(step_time)
        self.initial = float(initial)
        self.final_value = float(final_value)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        value = self.final_value if t >= self.step_time else self.initial
        return np.array([value], dtype=float)

    def output(self, t: float) -> float:
        return float(self.update(t, np.zeros(0, dtype=float))[0])


class Step(StepSource):
    """Compatibility wrapper for step source."""

    def __init__(
        self,
        name: str = "Step",
        step_time: float = 1.0,
        initial_value: float = 0.0,
        final_value: float = 1.0,
    ):
        super().__init__(
            name=name,
            step_time=step_time,
            initial=initial_value,
            final_value=final_value,
        )


class RampSource(Block):
    """Ramp signal source."""

    def __init__(
        self,
        name: str = "Ramp",
        slope: float = 1.0,
        start_time: float = 0.0,
        initial: float = 0.0,
    ):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.slope = float(slope)
        self.start_time = float(start_time)
        self.initial = float(initial)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        if t >= self.start_time:
            value = self.initial + self.slope * (t - self.start_time)
        else:
            value = self.initial
        return np.array([value], dtype=float)

    def output(self, t: float) -> float:
        return float(self.update(t, np.zeros(0, dtype=float))[0])


class Ramp(RampSource):
    """Compatibility wrapper for ramp source."""

    def __init__(
        self,
        name: str = "Ramp",
        slope: float = 1.0,
        start_time: float = 0.0,
        initial_value: float = 0.0,
    ):
        super().__init__(
            name=name,
            slope=slope,
            start_time=start_time,
            initial=initial_value,
        )


class SineSource(Block):
    """Sinusoidal signal source."""

    def __init__(
        self,
        name: str = "Sine",
        amplitude: float = 1.0,
        frequency: float = 1.0,
        phase: float = 0.0,
        bias: float = 0.0,
    ):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.amplitude = float(amplitude)
        self.frequency = float(frequency)
        self.phase = float(phase)
        self.bias = float(bias)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        value = (
            self.amplitude * np.sin(2.0 * np.pi * self.frequency * t + self.phase)
            + self.bias
        )
        return np.array([value], dtype=float)

    def output(self, t: float) -> float:
        return float(self.update(t, np.zeros(0, dtype=float))[0])


class Sine(SineSource):
    """Compatibility wrapper for sine source."""


class PulseSource(Block):
    """Pulse / square-wave source."""

    def __init__(
        self,
        name: str = "Pulse",
        amplitude: float = 1.0,
        period: float = 1.0,
        duty_cycle: float = 0.5,
    ):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.amplitude = float(amplitude)
        self.period = max(float(period), 1e-12)
        self.duty_cycle = float(np.clip(duty_cycle, 0.0, 1.0))

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        phase = (t % self.period) / self.period
        value = self.amplitude if phase < self.duty_cycle else 0.0
        return np.array([value], dtype=float)

    def output(self, t: float) -> float:
        return float(self.update(t, np.zeros(0, dtype=float))[0])


class Pulse(PulseSource):
    """Compatibility wrapper for pulse source."""


class ConstantSource(Block):
    """Constant-value source."""

    def __init__(self, name: str = "Constant", value: float = 1.0):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.value = float(value)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        return np.array([self.value], dtype=float)

    def output(self, t: float) -> float:
        return float(self.value)


class Constant(ConstantSource):
    """Compatibility wrapper for constant source."""


class NoiseSource(Block):
    """White-noise source."""

    def __init__(
        self,
        name: str = "Noise",
        mean: float = 0.0,
        std: float = 1.0,
        seed: Optional[int] = None,
    ):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.mean = float(mean)
        self.std = float(std)
        if seed is not None:
            self.seed = int(seed)
        self._rng = np.random.RandomState(seed)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        return np.array([self._rng.normal(self.mean, self.std)], dtype=float)

    def output(self, t: float) -> float:
        return float(self.update(t, np.zeros(0, dtype=float))[0])


class CustomSource(Block):
    """User-defined source."""

    def __init__(self, name: str = "Custom", func: Optional[Callable[[float], float]] = None):
        super().__init__(name, n_inputs=0, n_outputs=1)
        self.direct_feedthrough = False
        self.func = func if func is not None else (lambda _t: 0.0)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        return np.array([float(self.func(t))], dtype=float)

    def output(self, t: float) -> float:
        return float(self.update(t, np.zeros(0, dtype=float))[0])


class Gain(Block):
    """Scalar gain block."""

    def __init__(self, name: str = "Gain", gain: Optional[float] = None, K: Optional[float] = None):
        super().__init__(name, n_inputs=1, n_outputs=1)
        value = 1.0 if gain is None and K is None else (K if K is not None else gain)
        self.gain = float(value)
        self.K = self.gain

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        signal = float(inputs[0]) if inputs.size else 0.0
        return np.array([self.gain * signal], dtype=float)

    def output(self, t: float, value: float) -> float:
        return float(self.gain * value)


class Sum(Block):
    """Weighted sum block."""

    def __init__(
        self,
        name: str = "Sum",
        n_inputs: int = 2,
        weights: Optional[Sequence[float]] = None,
    ):
        if weights is None:
            weights = tuple(1.0 for _ in range(int(n_inputs)))
        self.weights = np.asarray(weights, dtype=float).ravel()
        super().__init__(name, n_inputs=int(self.weights.size), n_outputs=1)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        values = np.asarray(inputs, dtype=float).ravel()
        if values.size != self.weights.size:
            padded = np.zeros(self.weights.size, dtype=float)
            padded[: min(values.size, padded.size)] = values[: min(values.size, padded.size)]
            values = padded
        return np.array([float(np.dot(self.weights, values))], dtype=float)

    def output(self, t: float, *values: float) -> float:
        return float(self.update(t, np.asarray(values, dtype=float))[0])


class Product(Block):
    """Product block."""

    def __init__(self, name: str = "Product", n_inputs: int = 2):
        super().__init__(name, n_inputs=max(int(n_inputs), 1), n_outputs=1)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        values = np.asarray(inputs, dtype=float).ravel()
        if values.size == 0:
            return np.array([1.0], dtype=float)
        return np.array([float(np.prod(values))], dtype=float)

    def output(self, t: float, *values: float) -> float:
        return float(self.update(t, np.asarray(values, dtype=float))[0])


class Integrator(Block):
    """Forward-Euler integrator."""

    def __init__(self, name: str = "Integrator", initial_value: float = 0.0):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.direct_feedthrough = False
        self.initial_value = float(initial_value)
        self._dt = 0.0

    def initialize(self, dt: float):
        self._dt = float(dt)
        self.state["value"] = self.initial_value

    def reset(self):
        super().reset()
        self.state["value"] = self.initial_value

    def evaluate_output(self, t: float, inputs: np.ndarray) -> np.ndarray:
        del t, inputs
        return np.array([float(self.state.get("value", self.initial_value))], dtype=float)

    def commit_step(self, t: float, inputs: np.ndarray, output: np.ndarray | None = None):
        del t, output
        value = float(self.state.get("value", self.initial_value))
        derivative = float(inputs[0]) if inputs.size else 0.0
        self.state["value"] = value + self._dt * derivative

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        output = self.evaluate_output(t, inputs)
        self.commit_step(t, inputs, output)
        return output


class Derivative(Block):
    """Finite-difference derivative block."""

    def __init__(self, name: str = "Derivative", initial_output: float = 0.0):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.initial_output = float(initial_output)
        self._dt = 0.0

    def initialize(self, dt: float):
        self._dt = max(float(dt), 1e-12)
        self.state["prev_input"] = 0.0
        self.state["prev_output"] = self.initial_output

    def reset(self):
        super().reset()
        self.state["prev_input"] = 0.0
        self.state["prev_output"] = self.initial_output

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        current = float(inputs[0]) if inputs.size else 0.0
        previous = float(self.state.get("prev_input", current))
        derivative = (current - previous) / self._dt
        self.state["prev_input"] = current
        self.state["prev_output"] = derivative
        return np.array([derivative], dtype=float)


class Delay(Block):
    """Discrete delay block."""

    def __init__(self, name: str = "Delay", steps: int = 1, initial_value: float = 0.0):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.direct_feedthrough = False
        self.steps = max(int(steps), 1)
        self.initial_value = float(initial_value)

    def initialize(self, dt: float):
        self.state["buffer"] = [self.initial_value for _ in range(self.steps)]

    def reset(self):
        super().reset()
        self.state["buffer"] = [self.initial_value for _ in range(self.steps)]

    def evaluate_output(self, t: float, inputs: np.ndarray) -> np.ndarray:
        del t, inputs
        buffer = list(self.state.get("buffer", [self.initial_value for _ in range(self.steps)]))
        output = float(buffer[0]) if buffer else self.initial_value
        return np.array([output], dtype=float)

    def commit_step(self, t: float, inputs: np.ndarray, output: np.ndarray | None = None):
        del t, output
        value = float(inputs[0]) if inputs.size else 0.0
        buffer = list(self.state.get("buffer", [self.initial_value for _ in range(self.steps)]))
        if buffer:
            buffer.pop(0)
        buffer.append(value)
        self.state["buffer"] = buffer

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        output = self.evaluate_output(t, inputs)
        self.commit_step(t, inputs, output)
        return output


class Memory(Delay):
    """One-step memory block."""

    def __init__(self, name: str = "Memory", initial_value: float = 0.0):
        super().__init__(name=name, steps=1, initial_value=initial_value)


class TransferFcn(Block):
    """Discrete direct-form transfer-function block."""

    def __init__(
        self,
        name: str = "TransferFcn",
        numerator: Sequence[float] = (1.0,),
        denominator: Sequence[float] = (1.0,),
    ):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.numerator = np.asarray(tuple(numerator), dtype=float).ravel()
        self.denominator = np.asarray(tuple(denominator), dtype=float).ravel()
        if self.numerator.size == 0:
            self.numerator = np.array([1.0], dtype=float)
        if self.denominator.size == 0:
            self.denominator = np.array([1.0], dtype=float)
        if abs(float(self.denominator[0])) < 1e-12:
            raise ValueError("denominator[0] must be non-zero")
        self.direct_feedthrough = bool(abs(float(self.numerator[0])) > 0.0)

    def initialize(self, dt: float):
        self.state["x_hist"] = [0.0 for _ in range(int(self.numerator.size))]
        self.state["y_hist"] = [0.0 for _ in range(max(int(self.denominator.size) - 1, 0))]

    def reset(self):
        super().reset()
        self.state["x_hist"] = [0.0 for _ in range(int(self.numerator.size))]
        self.state["y_hist"] = [0.0 for _ in range(max(int(self.denominator.size) - 1, 0))]

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        x_hist = list(self.state.get("x_hist", [0.0 for _ in range(int(self.numerator.size))]))
        y_hist = list(self.state.get("y_hist", [0.0 for _ in range(max(int(self.denominator.size) - 1, 0))]))
        input_value = float(inputs[0]) if inputs.size else 0.0
        x_hist = [input_value] + x_hist[:-1]
        numerator_term = float(np.dot(self.numerator, np.asarray(x_hist, dtype=float)))
        denominator_tail = self.denominator[1:] if self.denominator.size > 1 else np.array([], dtype=float)
        feedback_term = float(np.dot(denominator_tail, np.asarray(y_hist, dtype=float))) if y_hist else 0.0
        output = (numerator_term - feedback_term) / float(self.denominator[0])
        if y_hist:
            y_hist = [output] + y_hist[:-1]
        self.state["x_hist"] = x_hist
        self.state["y_hist"] = y_hist
        return np.array([output], dtype=float)


class Saturation(Block):
    """Clamp signal to [lower, upper]."""

    def __init__(self, name: str = "Saturation", lower: float = -1.0, upper: float = 1.0):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.lower = float(lower)
        self.upper = float(upper)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        value = float(inputs[0]) if inputs.size else 0.0
        return np.array([float(np.clip(value, self.lower, self.upper))], dtype=float)

    def output(self, t: float, value: float) -> float:
        return float(np.clip(value, self.lower, self.upper))


class DeadZone(Block):
    """Dead-zone block."""

    def __init__(self, name: str = "DeadZone", start: float = -0.5, end: float = 0.5):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.start = float(start)
        self.end = float(end)

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        value = float(inputs[0]) if inputs.size else 0.0
        if self.start <= value <= self.end:
            output = 0.0
        elif value > self.end:
            output = value - self.end
        else:
            output = value - self.start
        return np.array([output], dtype=float)

    def output(self, t: float, value: float) -> float:
        return float(self.update(t, np.array([value], dtype=float))[0])


class Relay(Block):
    """Two-level relay with hysteresis."""

    def __init__(
        self,
        name: str = "Relay",
        on_value: float = 1.0,
        off_value: float = -1.0,
        switch_on: float = 0.5,
        switch_off: float = -0.5,
    ):
        super().__init__(name, n_inputs=1, n_outputs=1)
        self.on_value = float(on_value)
        self.off_value = float(off_value)
        self.switch_on = float(switch_on)
        self.switch_off = float(switch_off)

    def initialize(self, dt: float):
        self.state["latched"] = self.off_value

    def reset(self):
        super().reset()
        self.state["latched"] = self.off_value

    def update(self, t: float, inputs: np.ndarray) -> np.ndarray:
        value = float(inputs[0]) if inputs.size else 0.0
        latched = float(self.state.get("latched", self.off_value))
        if value >= self.switch_on:
            latched = self.on_value
        elif value <= self.switch_off:
            latched = self.off_value
        self.state["latched"] = latched
        return np.array([latched], dtype=float)


__all__ = [
    "Constant",
    "ConstantSource",
    "CustomSource",
    "DeadZone",
    "Delay",
    "Derivative",
    "Gain",
    "Integrator",
    "Memory",
    "NoiseSource",
    "Product",
    "Pulse",
    "PulseSource",
    "Ramp",
    "RampSource",
    "Relay",
    "Saturation",
    "Sine",
    "SineSource",
    "Step",
    "StepSource",
    "Sum",
    "TransferFcn",
]
