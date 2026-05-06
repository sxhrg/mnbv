"""
HaLa Discrete Event Simulation Module

Provides discrete-event simulation primitives: events, queues, resources,
queueing models (M/M/1, M/M/c), Poisson processes, statistical collectors,
Petri net simulation, and state machine simulation. Pure NumPy.
"""

import numpy as np
from typing import (
    Dict, List, Tuple, Optional, Callable, Any, Union,
)
from dataclasses import dataclass, field
import heapq


# ---------------------------------------------------------------------------
# Event & EventQueue
# ---------------------------------------------------------------------------

@dataclass(order=True)
class Event:
    """
    A simulation event scheduled at a specific time.

    Parameters
    ----------
    time : float
        Scheduled event time.
    priority : int
        Tie-breaking priority (lower = higher priority).
    event_type : str
        Descriptive label for the event kind.
    data : dict
        Arbitrary payload carried by the event.
    handler : callable or None
        Function ``handler(engine, event)`` invoked when the event fires.
    """
    time: float
    priority: int = field(default=0, compare=True)
    event_type: str = field(default="generic", compare=False)
    data: dict = field(default_factory=dict, compare=False)
    handler: Any = field(default=None, compare=False, repr=False)


class EventQueue:
    """
    Min-heap priority queue for simulation events.

    Events are ordered first by *time*, then by *priority*.
    """

    def __init__(self):
        self._heap: List[Event] = []
        self._counter = 0

    # ---- public api -------------------------------------------------------

    def push(self, event: Event) -> None:
        """Insert an event into the queue."""
        heapq.heappush(self._heap, event)
        self._counter += 1

    def pop(self) -> Event:
        """Remove and return the earliest event."""
        if not self._heap:
            raise IndexError("pop from empty EventQueue")
        return heapq.heappop(self._heap)

    def peek(self) -> Event:
        """Return the earliest event without removing it."""
        if not self._heap:
            raise IndexError("peek on empty EventQueue")
        return self._heap[0]

    def is_empty(self) -> bool:
        return len(self._heap) == 0

    def __len__(self) -> int:
        return len(self._heap)

    def clear(self) -> None:
        self._heap.clear()
        self._counter = 0


# ---------------------------------------------------------------------------
# Statistical Collector
# ---------------------------------------------------------------------------

class StatCollector:
    """
    Online statistical collector using Welford\'s algorithm.

    Tracks count, mean, variance, min, max and supports confidence intervals.
    """

    def __init__(self, name: str = "stat"):
        self.name = name
        self._n = 0
        self._mean = 0.0
        self._M2 = 0.0
        self._min = float("inf")
        self._max = float("-inf")
        self._values: List[float] = []

    def record(self, x: float) -> None:
        """Record a new observation *x*."""
        self._n += 1
        delta = x - self._mean
        self._mean += delta / self._n
        delta2 = x - self._mean
        self._M2 += delta * delta2
        if x < self._min:
            self._min = x
        if x > self._max:
            self._max = x
        self._values.append(x)

    @property
    def count(self) -> int:
        return self._n

    @property
    def mean(self) -> float:
        return self._mean if self._n > 0 else 0.0

    @property
    def variance(self) -> float:
        if self._n < 2:
            return 0.0
        return self._M2 / (self._n - 1)

    @property
    def std(self) -> float:
        return np.sqrt(self.variance)

    @property
    def minimum(self) -> float:
        return self._min if self._n > 0 else 0.0

    @property
    def maximum(self) -> float:
        return self._max if self._n > 0 else 0.0

    def confidence_interval(self, confidence: float = 0.95) -> Tuple[float, float]:
        """
        Compute a confidence interval for the mean.

        Uses the normal approximation (valid for large *n*).

        Parameters
        ----------
        confidence : float
            Confidence level in (0, 1).  Default 0.95.

        Returns
        -------
        (lower, upper) : tuple of float
        """
        if self._n < 2:
            return (self._mean, self._mean)
        # z-values for common confidence levels
        z_map = {0.90: 1.645, 0.95: 1.960, 0.99: 2.576}
        z = z_map.get(confidence)
        if z is None:
            # Approximate via inverse normal using rational approx
            p = (1.0 + confidence) / 2.0
            # Abramowitz & Stegun 26.2.23
            t = np.sqrt(-2.0 * np.log(1.0 - p))
            c0, c1, c2 = 2.515517, 0.802853, 0.010328
            d1, d2, d3 = 1.432788, 0.189269, 0.001308
            z = t - (c0 + c1 * t + c2 * t * t) / (1 + d1 * t + d2 * t * t + d3 * t ** 3)
        se = self.std / np.sqrt(self._n)
        return (self._mean - z * se, self._mean + z * se)

    def reset(self) -> None:
        self.__init__(self.name)

    def summary(self) -> Dict[str, float]:
        lo, hi = self.confidence_interval()
        return {
            "name": self.name,
            "count": self._n,
            "mean": self.mean,
            "std": self.std,
            "min": self.minimum,
            "max": self.maximum,
            "ci_lower": lo,
            "ci_upper": hi,
        }


# ---------------------------------------------------------------------------
# Resource, Store, Container
# ---------------------------------------------------------------------------

class Resource:
    """
    A shared resource with limited capacity (like servers).

    Parameters
    ----------
    capacity : int
        Maximum number of concurrent users.
    """

    def __init__(self, capacity: int = 1):
        if capacity < 1:
            raise ValueError("capacity must be >= 1")
        self.capacity = capacity
        self._users = 0
        self._queue: List[Tuple[float, dict]] = []
        self.wait_stat = StatCollector("resource_wait")
        self.usage_stat = StatCollector("resource_usage")

    @property
    def available(self) -> int:
        return self.capacity - self._users

    @property
    def queue_length(self) -> int:
        return len(self._queue)

    def request(self, time: float, data: Optional[dict] = None) -> bool:
        """
        Request one unit of the resource at *time*.

        Returns True if immediately granted, False if queued.
        """
        if data is None:
            data = {}
        if self._users < self.capacity:
            self._users += 1
            self.wait_stat.record(0.0)
            return True
        self._queue.append((time, data))
        return False

    def release(self, time: float) -> Optional[Tuple[float, dict]]:
        """
        Release one unit at *time*.

        If there are queued requests, the oldest is granted and its
        ``(arrival_time, data)`` tuple is returned.
        """
        if self._users <= 0:
            raise RuntimeError("release called on idle resource")
        self._users -= 1
        self.usage_stat.record(time)
        if self._queue:
            arr_time, data = self._queue.pop(0)
            self._users += 1
            self.wait_stat.record(time - arr_time)
            return (arr_time, data)
        return None


class Store:
    """
    A storage facility for discrete items.

    Parameters
    ----------
    capacity : int
        Maximum number of items.  ``0`` means unlimited.
    """

    def __init__(self, capacity: int = 0):
        self.capacity = capacity
        self._items: List[Any] = []

    @property
    def level(self) -> int:
        return len(self._items)

    def put(self, item: Any) -> bool:
        """Put an item.  Returns False if full."""
        if self.capacity > 0 and len(self._items) >= self.capacity:
            return False
        self._items.append(item)
        return True

    def get(self) -> Any:
        """Get the oldest item (FIFO).  Raises if empty."""
        if not self._items:
            raise IndexError("get from empty Store")
        return self._items.pop(0)

    def is_empty(self) -> bool:
        return len(self._items) == 0


class Container:
    """
    A container for continuous (bulk) material.

    Parameters
    ----------
    capacity : float
        Maximum level.
    init_level : float
        Initial fill level.
    """

    def __init__(self, capacity: float = float("inf"), init_level: float = 0.0):
        self.capacity = capacity
        self._level = float(init_level)

    @property
    def level(self) -> float:
        return self._level

    def put(self, amount: float) -> float:
        """Add *amount*; returns the actually added quantity."""
        if amount < 0:
            raise ValueError("amount must be >= 0")
        added = min(amount, self.capacity - self._level)
        self._level += added
        return added

    def get(self, amount: float) -> float:
        """Remove *amount*; returns the actually removed quantity."""
        if amount < 0:
            raise ValueError("amount must be >= 0")
        removed = min(amount, self._level)
        self._level -= removed
        return removed


# ---------------------------------------------------------------------------
# Simulation Engine
# ---------------------------------------------------------------------------

class SimulationEngine:
    """
    Core discrete-event simulation engine.

    Maintains a simulation clock and an event queue.  User code schedules
    events via :meth:`schedule` and the engine dispatches them in
    chronological order.

    Parameters
    ----------
    end_time : float
        Maximum simulation time.
    seed : int or None
        Random seed for reproducibility.
    """

    def __init__(self, end_time: float = 1000.0, seed: Optional[int] = None):
        self.end_time = end_time
        self.clock = 0.0
        self.queue = EventQueue()
        self.rng = np.random.default_rng(seed)
        self._event_count = 0
        self._running = False
        self.collectors: Dict[str, StatCollector] = {}

    def schedule(self, delay: float, event_type: str = "generic",
                 data: Optional[dict] = None, handler: Optional[Callable] = None,
                 priority: int = 0) -> Event:
        """Schedule an event *delay* time units from now."""
        if delay < 0:
            raise ValueError("delay must be >= 0")
        evt = Event(
            time=self.clock + delay,
            priority=priority,
            event_type=event_type,
            data=data if data is not None else {},
            handler=handler,
        )
        self.queue.push(evt)
        return evt

    def schedule_at(self, time: float, event_type: str = "generic",
                    data: Optional[dict] = None, handler: Optional[Callable] = None,
                    priority: int = 0) -> Event:
        """Schedule an event at absolute *time*."""
        evt = Event(
            time=time, priority=priority, event_type=event_type,
            data=data if data is not None else {}, handler=handler,
        )
        self.queue.push(evt)
        return evt

    def add_collector(self, name: str) -> StatCollector:
        """Create and register a named statistical collector."""
        sc = StatCollector(name)
        self.collectors[name] = sc
        return sc

    def run(self, callback: Optional[Callable] = None) -> int:
        """
        Execute the simulation until the queue is empty or *end_time* is
        reached.

        Parameters
        ----------
        callback : callable, optional
            ``callback(engine, event)`` called for events without a handler.

        Returns
        -------
        int
            Total number of events processed.
        """
        self._running = True
        processed = 0
        while not self.queue.is_empty() and self._running:
            evt = self.queue.peek()
            if evt.time > self.end_time:
                break
            evt = self.queue.pop()
            self.clock = evt.time
            if evt.handler is not None:
                evt.handler(self, evt)
            elif callback is not None:
                callback(self, evt)
            processed += 1
        self._event_count += processed
        return processed

    def stop(self) -> None:
        """Stop the simulation loop."""
        self._running = False

    @property
    def total_events(self) -> int:
        return self._event_count


# ---------------------------------------------------------------------------
# Poisson Arrival Process
# ---------------------------------------------------------------------------

def poisson_arrivals(engine: SimulationEngine, rate: float,
                     handler: Callable, max_arrivals: int = 0,
                     event_type: str = "arrival") -> None:
    """
    Schedule a Poisson arrival stream.

    Each arrival triggers *handler(engine, event)* and automatically
    schedules the next inter-arrival.

    Parameters
    ----------
    engine : SimulationEngine
    rate : float
        Mean arrival rate (lambda).
    handler : callable
    max_arrivals : int
        Stop after this many arrivals (0 = unlimited).
    event_type : str
    """
    count = [0]

    def _next(eng: SimulationEngine, evt: Event):
        count[0] += 1
        handler(eng, evt)
        if max_arrivals > 0 and count[0] >= max_arrivals:
            return
        ia = eng.rng.exponential(1.0 / rate)
        eng.schedule(ia, event_type=event_type, handler=_next)

    ia = engine.rng.exponential(1.0 / rate)
    engine.schedule(ia, event_type=event_type, handler=_next)


def service_time_exponential(engine: SimulationEngine, mu: float) -> float:
    """Draw an exponential service time with rate *mu*."""
    return engine.rng.exponential(1.0 / mu)


def service_time_normal(engine: SimulationEngine, mean: float,
                        std: float) -> float:
    """Draw a (truncated-positive) normal service time."""
    return max(1e-12, engine.rng.normal(mean, std))


def service_time_uniform(engine: SimulationEngine, low: float,
                         high: float) -> float:
    """Draw a uniform service time in [low, high]."""
    return engine.rng.uniform(low, high)


# ---------------------------------------------------------------------------
# M/M/1 Queue Model
# ---------------------------------------------------------------------------

class MM1Queue:
    """
    Single-server Markovian queue (M/M/1).

    Parameters
    ----------
    arrival_rate : float
        Mean arrival rate (lambda).
    service_rate : float
        Mean service rate (mu).
    max_customers : int
        Stop after serving this many (0 = run until end_time).
    """

    def __init__(self, arrival_rate: float, service_rate: float,
                 max_customers: int = 0):
        if arrival_rate <= 0 or service_rate <= 0:
            raise ValueError("rates must be positive")
        self.lam = arrival_rate
        self.mu = service_rate
        self.max_customers = max_customers
        self.resource = Resource(capacity=1)
        self.wait_collector = StatCollector("mm1_wait")
        self.system_collector = StatCollector("mm1_system")
        self._served = 0

    def _handle_arrival(self, engine: SimulationEngine, evt: Event):
        arr_time = engine.clock
        granted = self.resource.request(arr_time)
        if granted:
            st = service_time_exponential(engine, self.mu)
            engine.schedule(st, event_type="mm1_departure",
                            data={"arrival_time": arr_time},
                            handler=self._handle_departure)

    def _handle_departure(self, engine: SimulationEngine, evt: Event):
        arr_time = evt.data.get("arrival_time", engine.clock)
        wait = engine.clock - arr_time
        self.wait_collector.record(wait)
        self.system_collector.record(wait)
        self._served += 1
        released = self.resource.release(engine.clock)
        if released is not None:
            old_arr, data = released
            st = service_time_exponential(engine, self.mu)
            engine.schedule(st, event_type="mm1_departure",
                            data={"arrival_time": old_arr},
                            handler=self._handle_departure)
        if self.max_customers > 0 and self._served >= self.max_customers:
            engine.stop()

    def run(self, engine: SimulationEngine) -> Dict[str, Any]:
        """Attach to *engine* and run.  Returns summary statistics."""
        poisson_arrivals(engine, self.lam, self._handle_arrival,
                         event_type="mm1_arrival")
        engine.run()
        rho = self.lam / self.mu
        return {
            "served": self._served,
            "rho": rho,
            "theoretical_wait": rho / (self.mu - self.lam) if self.mu > self.lam else float("inf"),
            "simulated_wait_mean": self.wait_collector.mean,
            "simulated_wait_std": self.wait_collector.std,
        }


# ---------------------------------------------------------------------------
# M/M/c Queue Model
# ---------------------------------------------------------------------------

class MMcQueue:
    """
    Multi-server Markovian queue (M/M/c).

    Parameters
    ----------
    arrival_rate : float
    service_rate : float
        Per-server service rate.
    servers : int
        Number of parallel servers.
    max_customers : int
    """

    def __init__(self, arrival_rate: float, service_rate: float,
                 servers: int = 2, max_customers: int = 0):
        if servers < 1:
            raise ValueError("servers must be >= 1")
        self.lam = arrival_rate
        self.mu = service_rate
        self.c = servers
        self.max_customers = max_customers
        self.resource = Resource(capacity=servers)
        self.wait_collector = StatCollector("mmc_wait")
        self.system_collector = StatCollector("mmc_system")
        self._served = 0

    def _handle_arrival(self, engine: SimulationEngine, evt: Event):
        arr_time = engine.clock
        granted = self.resource.request(arr_time)
        if granted:
            st = service_time_exponential(engine, self.mu)
            engine.schedule(st, event_type="mmc_departure",
                            data={"arrival_time": arr_time},
                            handler=self._handle_departure)

    def _handle_departure(self, engine: SimulationEngine, evt: Event):
        arr_time = evt.data.get("arrival_time", engine.clock)
        sojourn = engine.clock - arr_time
        self.wait_collector.record(sojourn)
        self.system_collector.record(sojourn)
        self._served += 1
        released = self.resource.release(engine.clock)
        if released is not None:
            old_arr, data = released
            st = service_time_exponential(engine, self.mu)
            engine.schedule(st, event_type="mmc_departure",
                            data={"arrival_time": old_arr},
                            handler=self._handle_departure)
        if self.max_customers > 0 and self._served >= self.max_customers:
            engine.stop()

    def run(self, engine: SimulationEngine) -> Dict[str, Any]:
        poisson_arrivals(engine, self.lam, self._handle_arrival,
                         event_type="mmc_arrival")
        engine.run()
        rho = self.lam / (self.c * self.mu)
        return {
            "served": self._served,
            "servers": self.c,
            "rho": rho,
            "simulated_wait_mean": self.wait_collector.mean,
            "simulated_wait_std": self.wait_collector.std,
        }


# ---------------------------------------------------------------------------
# Petri Net Simulation
# ---------------------------------------------------------------------------

class PetriNet:
    """
    A basic Petri net simulator (place/transition net).

    Parameters
    ----------
    seed : int or None
        Random seed for stochastic firing.
    """

    def __init__(self, seed: Optional[int] = None):
        self.places: Dict[str, int] = {}
        self.transitions: Dict[str, dict] = {}
        self.rng = np.random.default_rng(seed)
        self._history: List[Tuple[float, str, Dict[str, int]]] = []

    def add_place(self, name: str, tokens: int = 0) -> None:
        """Add a place with initial token count."""
        self.places[name] = tokens

    def add_transition(self, name: str,
                       inputs: Dict[str, int],
                       outputs: Dict[str, int],
                       rate: float = 1.0) -> None:
        """
        Add a transition.

        Parameters
        ----------
        name : str
        inputs : dict
            ``{place_name: weight}`` consumed from each input place.
        outputs : dict
            ``{place_name: weight}`` produced in each output place.
        rate : float
            Firing rate for stochastic simulation.
        """
        self.transitions[name] = {
            "inputs": inputs, "outputs": outputs, "rate": rate,
        }

    def enabled(self, transition: str) -> bool:
        """Check if *transition* can fire given current marking."""
        info = self.transitions[transition]
        for place, weight in info["inputs"].items():
            if self.places.get(place, 0) < weight:
                return False
        return True

    def fire(self, transition: str) -> None:
        """Fire *transition* (must be enabled)."""
        if not self.enabled(transition):
            raise RuntimeError(f"transition '{transition}' is not enabled")
        info = self.transitions[transition]
        for place, weight in info["inputs"].items():
            self.places[place] -= weight
        for place, weight in info["outputs"].items():
            self.places[place] = self.places.get(place, 0) + weight

    def enabled_transitions(self) -> List[str]:
        """Return list of currently enabled transitions."""
        return [t for t in self.transitions if self.enabled(t)]

    def simulate(self, max_steps: int = 1000,
                 max_time: float = float("inf")) -> List[Tuple[float, str, Dict[str, int]]]:
        """
        Run a stochastic timed Petri net simulation.

        At each step, all enabled transitions compete; the one with the
        smallest exponentially-distributed delay fires first.

        Returns
        -------
        history : list of (time, transition_name, marking_snapshot)
        """
        clock = 0.0
        history: List[Tuple[float, str, Dict[str, int]]] = []
        for _ in range(max_steps):
            enabled = self.enabled_transitions()
            if not enabled:
                break
            # Race: each enabled transition draws an exponential delay
            delays = {}
            for t in enabled:
                rate = self.transitions[t]["rate"]
                delays[t] = self.rng.exponential(1.0 / rate)
            winner = min(delays, key=delays.get)
            clock += delays[winner]
            if clock > max_time:
                break
            self.fire(winner)
            history.append((clock, winner, dict(self.places)))
        self._history = history
        return history


# ---------------------------------------------------------------------------
# State Machine Simulation
# ---------------------------------------------------------------------------

class StateMachine:
    """
    Finite state machine with timed transitions.

    Parameters
    ----------
    initial_state : str
        Starting state name.
    seed : int or None
    """

    def __init__(self, initial_state: str, seed: Optional[int] = None):
        self.current = initial_state
        self.states: Dict[str, dict] = {}
        self.transitions: List[dict] = []
        self.rng = np.random.default_rng(seed)
        self._history: List[Tuple[float, str, str]] = []

    def add_state(self, name: str, on_enter: Optional[Callable] = None,
                  on_exit: Optional[Callable] = None) -> None:
        self.states[name] = {"on_enter": on_enter, "on_exit": on_exit}

    def add_transition(self, source: str, target: str,
                       condition: Optional[Callable] = None,
                       rate: float = 1.0,
                       action: Optional[Callable] = None) -> None:
        """
        Add a transition from *source* to *target*.

        Parameters
        ----------
        condition : callable or None
            ``condition(state_machine) -> bool``.  If None, always eligible.
        rate : float
            Exponential firing rate for stochastic selection.
        action : callable or None
            ``action(state_machine)`` executed on transition.
        """
        self.transitions.append({
            "source": source, "target": target,
            "condition": condition, "rate": rate, "action": action,
        })

    def eligible_transitions(self) -> List[dict]:
        """Return transitions that can fire from the current state."""
        result = []
        for tr in self.transitions:
            if tr["source"] != self.current:
                continue
            if tr["condition"] is not None and not tr["condition"](self):
                continue
            result.append(tr)
        return result

    def step(self) -> Optional[dict]:
        """Execute one stochastic transition.  Returns the fired transition or None."""
        eligible = self.eligible_transitions()
        if not eligible:
            return None
        delays = [self.rng.exponential(1.0 / tr["rate"]) for tr in eligible]
        idx = int(np.argmin(delays))
        tr = eligible[idx]
        # exit current
        if self.current in self.states:
            fn = self.states[self.current].get("on_exit")
            if fn:
                fn(self)
        # action
        if tr["action"]:
            tr["action"](self)
        old = self.current
        self.current = tr["target"]
        # enter new
        if self.current in self.states:
            fn = self.states[self.current].get("on_enter")
            if fn:
                fn(self)
        return tr

    def simulate(self, max_steps: int = 1000,
                 max_time: float = float("inf")) -> List[Tuple[float, str, str]]:
        """
        Run the state machine stochastically.

        Returns
        -------
        history : list of (time, from_state, to_state)
        """
        clock = 0.0
        history = []
        for _ in range(max_steps):
            eligible = self.eligible_transitions()
            if not eligible:
                break
            delays = [self.rng.exponential(1.0 / tr["rate"]) for tr in eligible]
            idx = int(np.argmin(delays))
            dt = delays[idx]
            clock += dt
            if clock > max_time:
                break
            tr = eligible[idx]
            old = self.current
            # exit
            if old in self.states and self.states[old].get("on_exit"):
                self.states[old]["on_exit"](self)
            if tr["action"]:
                tr["action"](self)
            self.current = tr["target"]
            if self.current in self.states and self.states[self.current].get("on_enter"):
                self.states[self.current]["on_enter"](self)
            history.append((clock, old, self.current))
        self._history = history
        return history


# ---------------------------------------------------------------------------
# Convenience: run_mm1, run_mmc
# ---------------------------------------------------------------------------

def run_mm1(arrival_rate: float, service_rate: float,
            end_time: float = 10000.0, seed: Optional[int] = None) -> Dict[str, Any]:
    """
    Quick-run an M/M/1 queue simulation.

    Parameters
    ----------
    arrival_rate, service_rate : float
    end_time : float
    seed : int or None

    Returns
    -------
    dict with simulation statistics.
    """
    engine = SimulationEngine(end_time=end_time, seed=seed)
    model = MM1Queue(arrival_rate, service_rate)
    return model.run(engine)


def run_mmc(arrival_rate: float, service_rate: float, servers: int = 2,
            end_time: float = 10000.0, seed: Optional[int] = None) -> Dict[str, Any]:
    """Quick-run an M/M/c queue simulation."""
    engine = SimulationEngine(end_time=end_time, seed=seed)
    model = MMcQueue(arrival_rate, service_rate, servers=servers)
    return model.run(engine)
