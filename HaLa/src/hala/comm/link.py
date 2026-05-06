"""
High-level communication link simulation surfaces for Topic 18.

This module turns the lower-level modulation, coding, and channel helpers in
``hala.comm`` into a deterministic link-simulation workflow with four formal
objects:

- ``CommunicationLinkSimulation``
- ``CommunicationLinkScenarioConfigTable``
- ``CommunicationLinkBitErrorStatisticsArchive``
- ``CommunicationLinkReplayRecord``
"""

from __future__ import annotations

from dataclasses import dataclass, fields
import hashlib
import math
from typing import Any, Dict, List, Optional, Sequence, Tuple

import numpy as np

from .coding import (
    convenc,
    hamming_decode,
    hamming_encode,
    polar_decode,
    polar_encode,
    repetition_decode,
    repetition_encode,
    vitdec,
)
from .modulation import (
    bpsk_demodulate,
    bpsk_modulate,
    pskdemod,
    pskmod,
    qam_demodulate,
    qam_modulate,
    qpsk_demodulate,
    qpsk_modulate,
)

HALA_COMM_LINK_VERSION_TAG = "comm.link.v1"
_DEFAULT_PREVIEW_BITS = 64
_DEFAULT_PREVIEW_SYMBOLS = 16


class CommunicationLinkInvalidBitError(ValueError):
    """Raised when a link simulation bit payload contains a non-binary value."""

    def __init__(self, index: int, value: Any):
        self.index = int(index)
        self.value = value.item() if isinstance(value, np.generic) else value
        super().__init__(
            "bit payload must contain only 0 or 1 values "
            f"(invalid bit at index {self.index}: {self.value!r})"
        )


def _plain_value(value: Any) -> Any:
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, np.generic):
        return value.item()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {str(key): _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {
        item.name: _plain_value(getattr(value, item.name))
        for item in fields(value)
    }


def _workspace_record(kind: str, payload: Any) -> Dict[str, Any]:
    return {
        "artifact_family": "comm",
        "artifact_kind": kind,
        "version_tag": HALA_COMM_LINK_VERSION_TAG,
        "payload": _plain_value(payload),
    }


def _slug(value: str) -> str:
    cleaned = []
    previous_was_dash = False
    for char in str(value).strip().lower():
        if char.isalnum():
            cleaned.append(char)
            previous_was_dash = False
            continue
        if not previous_was_dash:
            cleaned.append("-")
            previous_was_dash = True
    result = "".join(cleaned).strip("-")
    return result or "default"


def _digest(value: str) -> str:
    return hashlib.sha1(value.encode("utf-8")).hexdigest()[:12]


_FIXED_MODULATION_ALIASES = {
    "qam16": "qam",
}

_FIXED_CODING_SCHEME_ALIASES = {
    "hamming74": "hamming",
}


def _schema_modulation_name(modulation: str) -> str:
    return _FIXED_MODULATION_ALIASES.get(modulation, modulation)


def _schema_coding_scheme_name(coding_scheme: str) -> str:
    return _FIXED_CODING_SCHEME_ALIASES.get(coding_scheme, coding_scheme)


def _scenario_fingerprint(config: "CommunicationLinkScenarioConfig") -> str:
    modulation = _schema_modulation_name(config.modulation)
    coding_scheme = _schema_coding_scheme_name(config.coding_scheme)
    generator_text = ",".join(str(int(item)) for item in config.trellis_generators)
    fingerprint = (
        f"{config.scenario_name}:{modulation}:{config.channel_model}:"
        f"{coding_scheme}:{float(config.snr_db):.6f}:{float(config.path_loss_db):.6f}:"
        f"{float(config.rician_k_factor):.6f}:{int(config.num_bits)}:{int(config.frame_size)}:"
        f"{int(config.random_seed)}:{int(config.repetition_factor)}:{int(config.replay_preview_bits)}:"
        f"{int(config.replay_preview_symbols)}:{int(config.qam_order)}:{int(config.psk_order)}:"
        f"{int(config.hamming_r)}:{int(config.trellis_constraint_length)}:{generator_text}"
    )
    if coding_scheme == "polar":
        fingerprint += (
            f":{int(config.polar_codeword_length)}:{int(config.polar_info_length)}:"
            f"{config.polar_decoder}:{int(config.polar_list_size)}"
        )
    return fingerprint


def _as_bit_array(bits: Sequence[int] | np.ndarray) -> np.ndarray:
    values = np.asarray(bits, dtype=object).flatten()
    if values.size == 0:
        raise ValueError("bit payload must not be empty")

    result = np.empty(values.size, dtype=np.uint8)
    for index, raw_value in enumerate(values):
        if isinstance(raw_value, (bool, np.bool_)):
            bit_value = int(raw_value)
        elif isinstance(raw_value, (int, np.integer)):
            bit_value = int(raw_value)
        elif isinstance(raw_value, (float, np.floating)):
            numeric_value = float(raw_value)
            if not math.isfinite(numeric_value) or not numeric_value.is_integer():
                raise CommunicationLinkInvalidBitError(index, raw_value)
            bit_value = int(numeric_value)
        else:
            raise CommunicationLinkInvalidBitError(index, raw_value)

        if bit_value not in (0, 1):
            raise CommunicationLinkInvalidBitError(index, raw_value)
        result[index] = bit_value

    return result


def _is_power_of_two(value: int) -> bool:
    return value > 0 and (value & (value - 1)) == 0


def _hamming_block_lengths(r: int) -> Tuple[int, int]:
    word_bits = np.dtype(np.uintp).itemsize * 8
    if r >= word_bits:
        raise ValueError("hamming_r is too large for the target platform")

    n = (1 << r) - 1
    k = n - r
    if k <= 0:
        raise ValueError("hamming_r must describe a valid Hamming code with r >= 2")

    return n, k


def _parse_octal_generator(generator: Any) -> int:
    try:
        numeric_value = int(generator)
    except (TypeError, ValueError):
        raise ValueError("trellis_generators must contain positive octal polynomials") from None

    if numeric_value <= 0:
        raise ValueError("trellis_generators must contain positive octal polynomials")

    generator_text = str(numeric_value)
    if any(digit not in "01234567" for digit in generator_text):
        raise ValueError("trellis_generators must contain positive octal polynomials")

    return int(generator_text, 8)


def _bits_per_symbol(config: "CommunicationLinkScenarioConfig") -> int:
    modulation = _schema_modulation_name(config.modulation)
    if modulation == "bpsk":
        return 1
    if modulation == "qpsk":
        return 2
    if modulation == "psk":
        return int(round(math.log2(config.psk_order)))
    if modulation == "qam":
        return int(round(math.log2(config.qam_order)))
    raise ValueError(f"unsupported modulation: {config.modulation}")


def _code_rate(config: "CommunicationLinkScenarioConfig") -> float:
    scheme = _schema_coding_scheme_name(config.coding_scheme)
    if scheme == "none":
        return 1.0
    if scheme == "hamming":
        n, k = _hamming_block_lengths(int(config.hamming_r))
        return float(k / n)
    if scheme == "conv":
        return float(1.0 / len(config.trellis_generators))
    if scheme == "repetition":
        return float(1.0 / config.repetition_factor)
    if scheme == "polar":
        return float(config.polar_info_length / config.polar_codeword_length)
    raise ValueError(f"unsupported coding scheme: {config.coding_scheme}")


def _trellis(config: "CommunicationLinkScenarioConfig") -> Dict[str, Any]:
    return {
        "k": 1,
        "n": len(config.trellis_generators),
        "K": config.trellis_constraint_length,
        "generators": list(config.trellis_generators),
    }


def _pack_bits(bits: np.ndarray, bits_per_symbol: int) -> np.ndarray:
    n_symbols = bits.size // bits_per_symbol
    reshaped = bits[: n_symbols * bits_per_symbol].reshape(n_symbols, bits_per_symbol)
    weights = (1 << np.arange(bits_per_symbol - 1, -1, -1)).astype(np.int64)
    return (reshaped @ weights).astype(np.int64)


def _unpack_symbols(symbols: np.ndarray, bits_per_symbol: int) -> np.ndarray:
    symbol_values = np.asarray(symbols, dtype=np.int64).flatten()
    result = np.zeros((symbol_values.size, bits_per_symbol), dtype=np.uint8)
    for bit_index in range(bits_per_symbol):
        shift = bits_per_symbol - bit_index - 1
        result[:, bit_index] = ((symbol_values >> shift) & 1).astype(np.uint8)
    return result.reshape(-1)


def _pad_bits(bits: np.ndarray, multiple: int) -> Tuple[np.ndarray, int]:
    pad = (-bits.size) % multiple
    if pad == 0:
        return bits.copy(), 0
    padded = np.concatenate([bits, np.zeros(pad, dtype=np.uint8)])
    return padded, pad


@dataclass(frozen=True)
class CommunicationLinkScenarioConfig:
    scenario_name: str
    modulation: str = "bpsk"
    channel_model: str = "awgn"
    coding_scheme: str = "none"
    snr_db: float = 10.0
    num_bits: int = 4096
    frame_size: int = 1024
    random_seed: int = 7
    qam_order: int = 16
    psk_order: int = 8
    hamming_r: int = 3
    polar_codeword_length: int = 16
    polar_info_length: int = 8
    polar_decoder: str = "scl"
    polar_list_size: int = 8
    repetition_factor: int = 3
    trellis_constraint_length: int = 3
    trellis_generators: Tuple[int, ...] = (7, 5)
    rician_k_factor: float = 5.0
    path_loss_db: float = 0.0
    replay_preview_bits: int = _DEFAULT_PREVIEW_BITS
    replay_preview_symbols: int = _DEFAULT_PREVIEW_SYMBOLS

    def __post_init__(self) -> None:
        modulation = str(self.modulation).strip().lower()
        channel_model = str(self.channel_model).strip().lower()
        coding_scheme = str(self.coding_scheme).strip().lower()
        polar_decoder = str(self.polar_decoder).strip().lower()
        scenario_name = str(self.scenario_name).strip()
        schema_modulation = _schema_modulation_name(modulation)
        schema_coding_scheme = _schema_coding_scheme_name(coding_scheme)

        if not scenario_name:
            raise ValueError("scenario_name must not be empty")
        if modulation not in {"bpsk", "qpsk", "psk", "qam", "qam16"}:
            raise ValueError(f"unsupported modulation: {self.modulation}")
        if channel_model not in {"awgn", "rayleigh", "rician"}:
            raise ValueError(f"unsupported channel model: {self.channel_model}")
        if coding_scheme not in {"none", "hamming", "hamming74", "conv", "repetition", "polar"}:
            raise ValueError(f"unsupported coding scheme: {self.coding_scheme}")
        if self.num_bits <= 0:
            raise ValueError("num_bits must be positive")
        if self.frame_size <= 0:
            raise ValueError("frame_size must be positive")
        if self.random_seed < 0:
            raise ValueError("random_seed must be non-negative")
        if not math.isfinite(float(self.path_loss_db)) or self.path_loss_db < 0.0:
            raise ValueError("path_loss_db must be a finite non-negative value")
        snr_db = float(self.snr_db)
        if not (math.isfinite(snr_db) or (math.isinf(snr_db) and snr_db > 0.0)):
            raise ValueError("snr_db must be finite or +inf")
        if self.replay_preview_bits <= 0 or self.replay_preview_symbols <= 0:
            raise ValueError("preview lengths must be positive")

        if schema_modulation == "psk":
            if self.psk_order < 2 or not _is_power_of_two(self.psk_order):
                raise ValueError("psk_order must be a power of two >= 2")
        if schema_modulation == "qam":
            if modulation == "qam16" and self.qam_order != 16:
                raise ValueError("qam_order must be 16 when modulation is qam16")
            side = int(round(math.sqrt(self.qam_order)))
            if self.qam_order < 4 or side * side != self.qam_order or not _is_power_of_two(self.qam_order):
                raise ValueError("qam_order must be a square power of two, such as 16 or 64")
        if schema_coding_scheme == "hamming":
            if coding_scheme == "hamming74" and self.hamming_r != 3:
                raise ValueError("hamming_r must be 3 when coding_scheme is hamming74")
            if self.hamming_r < 2:
                raise ValueError("hamming_r must be at least 2")
            _hamming_block_lengths(int(self.hamming_r))
        if schema_coding_scheme == "polar":
            if self.polar_codeword_length < 2 or not _is_power_of_two(self.polar_codeword_length):
                raise ValueError("polar_codeword_length must be a power of two >= 2")
            if self.polar_info_length <= 0 or self.polar_info_length > self.polar_codeword_length:
                raise ValueError(
                    "polar_info_length must satisfy 0 < polar_info_length <= polar_codeword_length"
                )
            if polar_decoder not in {"sc", "scl"}:
                raise ValueError("polar_decoder must be 'sc' or 'scl'")
            if self.polar_list_size <= 0:
                raise ValueError("polar_list_size must be positive")
        if schema_coding_scheme == "repetition":
            if self.repetition_factor <= 0 or (self.repetition_factor % 2) == 0:
                raise ValueError("repetition_factor must be a positive odd integer")
        if schema_coding_scheme == "conv":
            if self.trellis_constraint_length < 2:
                raise ValueError("trellis_constraint_length must be at least 2")
            if len(self.trellis_generators) == 0:
                raise ValueError("trellis_generators must not be empty")
            parsed_generators = tuple(
                _parse_octal_generator(generator)
                for generator in self.trellis_generators
            )
            if any(
                parsed_generator >> self.trellis_constraint_length != 0
                for parsed_generator in parsed_generators
            ):
                raise ValueError(
                    "trellis_generators must fit within trellis_constraint_length bits"
                )
        if not math.isfinite(float(self.rician_k_factor)) or self.rician_k_factor < 0.0:
            raise ValueError("rician_k_factor must be a finite non-negative value")

        object.__setattr__(self, "scenario_name", scenario_name)
        object.__setattr__(self, "modulation", modulation)
        object.__setattr__(self, "channel_model", channel_model)
        object.__setattr__(self, "coding_scheme", coding_scheme)
        object.__setattr__(self, "polar_decoder", polar_decoder)
        object.__setattr__(self, "trellis_generators", tuple(int(item) for item in self.trellis_generators))

    def to_dict(self) -> Dict[str, Any]:
        payload = _dataclass_to_dict(self)
        payload["modulation"] = _schema_modulation_name(self.modulation)
        payload["coding_scheme"] = _schema_coding_scheme_name(self.coding_scheme)
        if _schema_coding_scheme_name(self.coding_scheme) != "polar":
            payload.pop("polar_codeword_length", None)
            payload.pop("polar_info_length", None)
            payload.pop("polar_decoder", None)
            payload.pop("polar_list_size", None)
        payload["bits_per_symbol"] = _bits_per_symbol(self)
        payload["code_rate"] = _code_rate(self)
        return payload

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("link_scenario_config", self.to_dict())


@dataclass(frozen=True)
class CommunicationLinkScenarioConfigTable:
    scenarios: Tuple[CommunicationLinkScenarioConfig, ...]
    table_id: str = "comm.link.scenario-table.default"
    version_tag: str = HALA_COMM_LINK_VERSION_TAG

    def __post_init__(self) -> None:
        if len(self.scenarios) == 0:
            raise ValueError("scenario table must contain at least one scenario")
        seen = set()
        for scenario in self.scenarios:
            if scenario.scenario_name in seen:
                raise ValueError(f"duplicate scenario_name in table: {scenario.scenario_name}")
            seen.add(scenario.scenario_name)

    def get(self, scenario_name: str) -> CommunicationLinkScenarioConfig:
        key = str(scenario_name).strip()
        for scenario in self.scenarios:
            if scenario.scenario_name == key:
                return scenario
        raise KeyError(f"unknown communication link scenario: {scenario_name}")

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("link_scenario_config_table", self.to_dict())

    def run(
        self,
        bits_by_scenario: Optional[Dict[str, Sequence[int] | np.ndarray]] = None,
        *,
        seed_overrides: Optional[Dict[str, int]] = None,
    ) -> "CommunicationLinkScenarioRunCollection":
        normalized_bits: Dict[str, Sequence[int] | np.ndarray] = {}
        if bits_by_scenario is not None:
            normalized_bits = {
                str(name).strip(): payload for name, payload in bits_by_scenario.items()
            }
            for scenario_name in normalized_bits:
                self.get(scenario_name)

        normalized_seeds: Dict[str, int] = {}
        if seed_overrides is not None:
            normalized_seeds = {
                str(name).strip(): int(seed) for name, seed in seed_overrides.items()
            }
            for scenario_name in normalized_seeds:
                self.get(scenario_name)

        run_results = tuple(
            simulate_link(
                scenario,
                normalized_bits.get(scenario.scenario_name),
                seed=normalized_seeds.get(scenario.scenario_name),
            )
            for scenario in self.scenarios
        )
        return CommunicationLinkScenarioRunCollection(
            table_id=self.table_id,
            run_results=run_results,
        )


@dataclass(frozen=True)
class CommunicationLinkBitErrorStatisticsArchive:
    simulation_id: str
    scenario_name: str
    modulation: str
    channel_model: str
    coding_scheme: str
    requested_snr_db: float
    compared_bits: int
    bit_errors: int
    frame_count: int
    frame_errors: int
    total_source_bits: int
    total_encoded_bits: int
    total_symbols: int
    bits_per_symbol: int
    code_rate: float
    measured_snr_db: float
    average_evm_percent: float
    average_channel_gain: float
    signal_power: float
    noise_power: float
    version_tag: str = HALA_COMM_LINK_VERSION_TAG

    @property
    def ber(self) -> float:
        if self.compared_bits == 0:
            return 0.0
        return float(self.bit_errors / self.compared_bits)

    @property
    def fer(self) -> float:
        if self.frame_count == 0:
            return 0.0
        return float(self.frame_errors / self.frame_count)

    def to_dict(self) -> Dict[str, Any]:
        payload = _dataclass_to_dict(self)
        payload["ber"] = self.ber
        payload["fer"] = self.fer
        return payload

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("bit_error_statistics_archive", self.to_dict())


@dataclass(frozen=True)
class CommunicationLinkReplayRecord:
    simulation_id: str
    scenario_name: str
    record_id: str
    random_seed: int
    frame_index: int
    source_bit_count: int
    encoded_bit_count: int
    symbol_count: int
    coding_pad_bits: int
    modulation_pad_bits: int
    tx_bits_preview: Tuple[int, ...]
    encoded_bits_preview: Tuple[int, ...]
    decoded_bits_preview: Tuple[int, ...]
    channel_coeff_real_preview: Tuple[float, ...]
    channel_coeff_imag_preview: Tuple[float, ...]
    tx_symbol_real_preview: Tuple[float, ...]
    tx_symbol_imag_preview: Tuple[float, ...]
    rx_symbol_real_preview: Tuple[float, ...]
    rx_symbol_imag_preview: Tuple[float, ...]
    equalized_symbol_real_preview: Tuple[float, ...]
    equalized_symbol_imag_preview: Tuple[float, ...]
    version_tag: str = HALA_COMM_LINK_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("link_replay_record", self.to_dict())


@dataclass(frozen=True)
class CommunicationLinkRunResult:
    link_object: "CommunicationLinkSimulation"
    statistics_archive: CommunicationLinkBitErrorStatisticsArchive
    replay_record: CommunicationLinkReplayRecord

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("link_run_result", self.to_dict())


@dataclass(frozen=True)
class CommunicationLinkScenarioRunCollection:
    table_id: str
    run_results: Tuple[CommunicationLinkRunResult, ...]
    version_tag: str = HALA_COMM_LINK_VERSION_TAG

    def __post_init__(self) -> None:
        if len(self.run_results) == 0:
            raise ValueError("run collection must contain at least one result")
        seen = set()
        for result in self.run_results:
            scenario_name = result.link_object.scenario_config.scenario_name
            if scenario_name in seen:
                raise ValueError(f"duplicate scenario_name in run collection: {scenario_name}")
            seen.add(scenario_name)

    @property
    def scenario_count(self) -> int:
        return len(self.run_results)

    @property
    def total_bit_errors(self) -> int:
        return sum(result.statistics_archive.bit_errors for result in self.run_results)

    @property
    def total_compared_bits(self) -> int:
        return sum(result.statistics_archive.compared_bits for result in self.run_results)

    def get(self, scenario_name: str) -> CommunicationLinkRunResult:
        key = str(scenario_name).strip()
        for result in self.run_results:
            if result.link_object.scenario_config.scenario_name == key:
                return result
        raise KeyError(f"unknown communication link scenario: {scenario_name}")

    def to_dict(self) -> Dict[str, Any]:
        payload = _dataclass_to_dict(self)
        payload["scenario_count"] = self.scenario_count
        payload["total_bit_errors"] = self.total_bit_errors
        payload["total_compared_bits"] = self.total_compared_bits
        return payload

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("link_run_collection", self.to_dict())


@dataclass(frozen=True)
class CommunicationLinkSimulation:
    scenario_config: CommunicationLinkScenarioConfig
    simulation_id: str = ""
    version_tag: str = HALA_COMM_LINK_VERSION_TAG

    def __post_init__(self) -> None:
        if not self.simulation_id:
            digest = _digest(_scenario_fingerprint(self.scenario_config))
            object.__setattr__(
                self,
                "simulation_id",
                f"comm.link.{_slug(self.scenario_config.scenario_name)}.{digest}",
            )

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("link_simulation_object", self.to_dict())

    def run(
        self,
        bits: Optional[Sequence[int] | np.ndarray] = None,
        *,
        seed: Optional[int] = None,
    ) -> CommunicationLinkRunResult:
        run_seed = self.scenario_config.random_seed if seed is None else int(seed)
        if run_seed < 0:
            raise ValueError("seed must be non-negative")
        rng = np.random.default_rng(run_seed)

        if bits is None:
            source_bits = rng.integers(
                0,
                2,
                size=int(self.scenario_config.num_bits),
                dtype=np.uint8,
            )
        else:
            source_bits = _as_bit_array(bits)

        total_errors = 0
        total_compared_bits = 0
        total_frames = 0
        total_frame_errors = 0
        total_encoded_bits = 0
        total_symbols = 0
        total_signal_energy = 0.0
        total_noise_energy = 0.0
        total_reference_energy = 0.0
        total_equalized_error_energy = 0.0
        total_channel_gain = 0.0
        total_channel_samples = 0
        replay_record: Optional[CommunicationLinkReplayRecord] = None

        preview_bits = int(self.scenario_config.replay_preview_bits)
        preview_symbols = int(self.scenario_config.replay_preview_symbols)
        frame_size = int(self.scenario_config.frame_size)
        bits_per_symbol = _bits_per_symbol(self.scenario_config)
        code_rate = _code_rate(self.scenario_config)
        scheme = _schema_coding_scheme_name(self.scenario_config.coding_scheme)

        for frame_index, start in enumerate(range(0, source_bits.size, frame_size)):
            frame_bits = source_bits[start : start + frame_size]
            encoded_bits, coding_pad_bits = _encode_bits(frame_bits, self.scenario_config)
            tx_symbols, modulation_pad_bits = _modulate_bits(encoded_bits, self.scenario_config)
            rx_symbols, equalized_symbols, channel_coeffs = _apply_channel(
                tx_symbols,
                self.scenario_config,
                rng,
            )
            reference_power = float(np.mean(np.abs(tx_symbols) ** 2)) if tx_symbols.size > 0 else 0.0
            if scheme == "polar":
                rx_encoded_bits = _demodulate_llr(
                    equalized_symbols,
                    self.scenario_config,
                    encoded_bits.size,
                    channel_coeffs,
                    reference_power,
                )
            else:
                rx_encoded_bits = _demodulate_bits(
                    equalized_symbols,
                    self.scenario_config,
                    encoded_bits.size,
                )
            decoded_bits = _decode_bits(
                rx_encoded_bits,
                self.scenario_config,
                frame_bits.size,
                coding_pad_bits,
            )

            compared = min(frame_bits.size, decoded_bits.size)
            frame_errors = int(np.sum(frame_bits[:compared] != decoded_bits[:compared]))

            total_errors += frame_errors
            total_compared_bits += compared
            total_frames += 1
            total_frame_errors += int(frame_errors > 0)
            total_encoded_bits += int(encoded_bits.size)
            total_symbols += int(tx_symbols.size)

            clean_symbols = channel_coeffs * tx_symbols
            total_signal_energy += float(np.sum(np.abs(clean_symbols) ** 2))
            total_noise_energy += float(np.sum(np.abs(rx_symbols - clean_symbols) ** 2))
            total_reference_energy += float(np.sum(np.abs(tx_symbols) ** 2))
            total_equalized_error_energy += float(np.sum(np.abs(equalized_symbols - tx_symbols) ** 2))
            total_channel_gain += float(np.sum(np.abs(channel_coeffs)))
            total_channel_samples += int(channel_coeffs.size)

            if replay_record is None:
                replay_record = CommunicationLinkReplayRecord(
                    simulation_id=self.simulation_id,
                    scenario_name=self.scenario_config.scenario_name,
                    record_id=f"replay.{_slug(self.scenario_config.scenario_name)}.{_digest(f'{self.simulation_id}:{run_seed}:{frame_index}')}",
                    random_seed=run_seed,
                    frame_index=frame_index,
                    source_bit_count=int(frame_bits.size),
                    encoded_bit_count=int(encoded_bits.size),
                    symbol_count=int(tx_symbols.size),
                    coding_pad_bits=int(coding_pad_bits),
                    modulation_pad_bits=int(modulation_pad_bits),
                    tx_bits_preview=tuple(int(item) for item in frame_bits[:preview_bits]),
                    encoded_bits_preview=tuple(int(item) for item in encoded_bits[:preview_bits]),
                    decoded_bits_preview=tuple(int(item) for item in decoded_bits[:preview_bits]),
                    channel_coeff_real_preview=tuple(float(item) for item in np.real(channel_coeffs[:preview_symbols])),
                    channel_coeff_imag_preview=tuple(float(item) for item in np.imag(channel_coeffs[:preview_symbols])),
                    tx_symbol_real_preview=tuple(float(item) for item in np.real(tx_symbols[:preview_symbols])),
                    tx_symbol_imag_preview=tuple(float(item) for item in np.imag(tx_symbols[:preview_symbols])),
                    rx_symbol_real_preview=tuple(float(item) for item in np.real(rx_symbols[:preview_symbols])),
                    rx_symbol_imag_preview=tuple(float(item) for item in np.imag(rx_symbols[:preview_symbols])),
                    equalized_symbol_real_preview=tuple(float(item) for item in np.real(equalized_symbols[:preview_symbols])),
                    equalized_symbol_imag_preview=tuple(float(item) for item in np.imag(equalized_symbols[:preview_symbols])),
                )

        if replay_record is None:
            raise RuntimeError("communication link simulation produced no frames")

        if total_noise_energy <= 0.0:
            measured_snr_db = float("inf")
        else:
            measured_snr_db = float(10.0 * np.log10(total_signal_energy / total_noise_energy))

        if total_reference_energy <= 0.0:
            average_evm_percent = 0.0
        else:
            average_evm_percent = float(
                100.0 * np.sqrt(total_equalized_error_energy / total_reference_energy)
            )

        statistics = CommunicationLinkBitErrorStatisticsArchive(
            simulation_id=self.simulation_id,
            scenario_name=self.scenario_config.scenario_name,
            modulation=_schema_modulation_name(self.scenario_config.modulation),
            channel_model=self.scenario_config.channel_model,
            coding_scheme=_schema_coding_scheme_name(self.scenario_config.coding_scheme),
            requested_snr_db=float(self.scenario_config.snr_db),
            compared_bits=int(total_compared_bits),
            bit_errors=int(total_errors),
            frame_count=int(total_frames),
            frame_errors=int(total_frame_errors),
            total_source_bits=int(source_bits.size),
            total_encoded_bits=int(total_encoded_bits),
            total_symbols=int(total_symbols),
            bits_per_symbol=int(bits_per_symbol),
            code_rate=float(code_rate),
            measured_snr_db=float(measured_snr_db),
            average_evm_percent=float(average_evm_percent),
            average_channel_gain=float(total_channel_gain / max(total_channel_samples, 1)),
            signal_power=float(total_signal_energy / max(total_symbols, 1)),
            noise_power=float(total_noise_energy / max(total_symbols, 1)),
        )

        return CommunicationLinkRunResult(
            link_object=self,
            statistics_archive=statistics,
            replay_record=replay_record,
        )


def _encode_bits(
    bits: np.ndarray,
    config: CommunicationLinkScenarioConfig,
) -> Tuple[np.ndarray, int]:
    scheme = _schema_coding_scheme_name(config.coding_scheme)
    if scheme == "none":
        return bits.copy(), 0

    if scheme == "repetition":
        return repetition_encode(bits, config.repetition_factor).astype(np.uint8), 0

    if scheme == "conv":
        encoded = convenc(bits, _trellis(config))
        return np.asarray(encoded, dtype=np.uint8).flatten(), 0

    if scheme == "hamming":
        block_n, block_k = _hamming_block_lengths(int(config.hamming_r))
        padded, pad_bits = _pad_bits(bits, block_k)
        blocks = []
        for start in range(0, padded.size, block_k):
            blocks.append(hamming_encode(padded[start : start + block_k], r=config.hamming_r))
        return np.concatenate(blocks).astype(np.uint8), int(pad_bits)

    if scheme == "polar":
        block_n = int(config.polar_codeword_length)
        block_k = int(config.polar_info_length)
        padded, pad_bits = _pad_bits(bits, block_k)
        blocks = []
        for start in range(0, padded.size, block_k):
            blocks.append(
                np.asarray(
                    polar_encode(padded[start : start + block_k], N=block_n, K=block_k),
                    dtype=np.uint8,
                )
            )
        return np.concatenate(blocks).astype(np.uint8), int(pad_bits)

    raise ValueError(f"unsupported coding scheme: {scheme}")


def _decode_bits(
    encoded_bits: np.ndarray,
    config: CommunicationLinkScenarioConfig,
    target_bits: int,
    coding_pad_bits: int,
) -> np.ndarray:
    scheme = _schema_coding_scheme_name(config.coding_scheme)
    if scheme == "none":
        return encoded_bits[:target_bits].astype(np.uint8, copy=False)

    if scheme == "repetition":
        decoded = repetition_decode(encoded_bits, config.repetition_factor)
        return np.asarray(decoded[:target_bits], dtype=np.uint8)

    if scheme == "conv":
        decoded = vitdec(encoded_bits, _trellis(config), mode="hard")
        return np.asarray(decoded[:target_bits], dtype=np.uint8)

    if scheme == "hamming":
        block_n, _ = _hamming_block_lengths(int(config.hamming_r))
        usable = (encoded_bits.size // block_n) * block_n
        decoded_blocks: List[np.ndarray] = []
        for start in range(0, usable, block_n):
            block = encoded_bits[start : start + block_n]
            decoded_blocks.append(hamming_decode(block, r=config.hamming_r))
        decoded = np.concatenate(decoded_blocks).astype(np.uint8)
        if coding_pad_bits > 0:
            decoded = decoded[:-coding_pad_bits]
        return decoded[:target_bits]

    if scheme == "polar":
        llr = np.asarray(encoded_bits, dtype=float).flatten()
        block_n = int(config.polar_codeword_length)
        block_k = int(config.polar_info_length)
        usable = (llr.size // block_n) * block_n
        decoded_blocks: List[np.ndarray] = []
        for start in range(0, usable, block_n):
            decoded_blocks.append(
                np.asarray(
                    polar_decode(
                        llr[start : start + block_n],
                        N=block_n,
                        K=block_k,
                        method=config.polar_decoder,
                        list_size=config.polar_list_size,
                    ),
                    dtype=np.uint8,
                )
            )
        decoded = np.concatenate(decoded_blocks).astype(np.uint8)
        if coding_pad_bits > 0:
            decoded = decoded[:-coding_pad_bits]
        return decoded[:target_bits]

    raise ValueError(f"unsupported coding scheme: {scheme}")


def _modulate_bits(
    bits: np.ndarray,
    config: CommunicationLinkScenarioConfig,
) -> Tuple[np.ndarray, int]:
    modulation = _schema_modulation_name(config.modulation)
    if modulation == "bpsk":
        return np.asarray(bpsk_modulate(bits), dtype=np.complex128), 0

    if modulation == "qpsk":
        padded, pad_bits = _pad_bits(bits, 2)
        symbols = np.asarray(qpsk_modulate(padded), dtype=np.complex128)
        return symbols, int(pad_bits)

    bits_per_symbol = _bits_per_symbol(config)
    padded, pad_bits = _pad_bits(bits, bits_per_symbol)
    symbol_values = _pack_bits(padded, bits_per_symbol)

    if modulation == "psk":
        symbols = pskmod(symbol_values, config.psk_order)
    elif modulation == "qam":
        symbols = qam_modulate(symbol_values, config.qam_order)
    else:
        raise ValueError(f"unsupported modulation: {modulation}")

    return np.asarray(symbols, dtype=np.complex128), int(pad_bits)


def _demodulate_bits(
    symbols: np.ndarray,
    config: CommunicationLinkScenarioConfig,
    target_encoded_bits: int,
) -> np.ndarray:
    modulation = _schema_modulation_name(config.modulation)
    if modulation == "bpsk":
        bits = bpsk_demodulate(np.real(symbols))
        return np.asarray(bits[:target_encoded_bits], dtype=np.uint8)

    if modulation == "qpsk":
        bits = qpsk_demodulate(symbols)
        return np.asarray(bits[:target_encoded_bits], dtype=np.uint8)

    bits_per_symbol = _bits_per_symbol(config)
    if modulation == "psk":
        symbol_values = pskdemod(symbols, config.psk_order)
    elif modulation == "qam":
        symbol_values = qam_demodulate(symbols, config.qam_order)
    else:
        raise ValueError(f"unsupported modulation: {modulation}")

    bits = _unpack_symbols(symbol_values, bits_per_symbol)
    return np.asarray(bits[:target_encoded_bits], dtype=np.uint8)


def _constellation_map(
    config: CommunicationLinkScenarioConfig,
) -> Tuple[np.ndarray, np.ndarray]:
    modulation = _schema_modulation_name(config.modulation)
    if modulation == "bpsk":
        labels = np.array([[0], [1]], dtype=np.uint8)
        points = np.asarray(bpsk_modulate(labels[:, 0]), dtype=np.complex128)
        return points, labels

    if modulation == "qpsk":
        labels = np.array([[0, 0], [0, 1], [1, 0], [1, 1]], dtype=np.uint8)
        points = np.asarray(qpsk_modulate(labels.reshape(-1)), dtype=np.complex128)
        return points, labels

    bits_per_symbol = _bits_per_symbol(config)
    symbol_values = np.arange(1 << bits_per_symbol, dtype=np.int64)
    labels = _unpack_symbols(symbol_values, bits_per_symbol).reshape(-1, bits_per_symbol)

    if modulation == "psk":
        points = np.asarray(pskmod(symbol_values, config.psk_order), dtype=np.complex128)
        return points, labels

    if modulation == "qam":
        points = np.asarray(qam_modulate(symbol_values, config.qam_order), dtype=np.complex128)
        return points, labels

    raise ValueError(f"unsupported modulation: {modulation}")


def _equalized_noise_power(
    config: CommunicationLinkScenarioConfig,
    channel_coeffs: np.ndarray,
    reference_power: float,
) -> np.ndarray:
    if math.isinf(float(config.snr_db)):
        base_noise_power = 0.0
    else:
        snr_linear = 10.0 ** (float(config.snr_db) / 10.0)
        base_noise_power = 0.0 if reference_power <= 1e-30 else float(reference_power / snr_linear)
    safe_gain = np.maximum(np.abs(channel_coeffs) ** 2, 1e-12)
    return np.full(channel_coeffs.shape, base_noise_power, dtype=float) / safe_gain


def _demodulate_llr(
    symbols: np.ndarray,
    config: CommunicationLinkScenarioConfig,
    target_encoded_bits: int,
    channel_coeffs: np.ndarray,
    reference_power: float,
) -> np.ndarray:
    constellation, labels = _constellation_map(config)
    effective_noise_power = np.maximum(
        _equalized_noise_power(config, channel_coeffs, reference_power),
        1e-12,
    )
    distances = np.abs(
        np.asarray(symbols, dtype=np.complex128).reshape(-1, 1)
        - constellation.reshape(1, -1)
    ) ** 2
    bit_llr = np.empty((distances.shape[0], labels.shape[1]), dtype=float)

    for bit_index in range(labels.shape[1]):
        zero_distances = distances[:, labels[:, bit_index] == 0]
        one_distances = distances[:, labels[:, bit_index] == 1]
        min_zero = np.min(zero_distances, axis=1)
        min_one = np.min(one_distances, axis=1)
        bit_llr[:, bit_index] = (min_one - min_zero) / effective_noise_power

    return bit_llr.reshape(-1)[:target_encoded_bits]


def _apply_channel(
    tx_symbols: np.ndarray,
    config: CommunicationLinkScenarioConfig,
    rng: np.random.Generator,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    channel_model = config.channel_model
    symbols = np.asarray(tx_symbols, dtype=np.complex128).flatten()
    n = int(symbols.size)
    attenuation = 10.0 ** (-float(config.path_loss_db) / 20.0)
    attenuation = max(float(attenuation), 1e-15)

    if channel_model == "awgn":
        channel_coeffs = np.full(n, attenuation + 0.0j, dtype=np.complex128)
    elif channel_model == "rayleigh":
        channel_coeffs = attenuation * (
            rng.normal(size=n) + 1j * rng.normal(size=n)
        ) / math.sqrt(2.0)
    elif channel_model == "rician":
        k_factor = float(config.rician_k_factor)
        los = math.sqrt(k_factor / (k_factor + 1.0)) if k_factor > 0.0 else 0.0
        scatter_scale = 1.0 / math.sqrt(2.0 * (k_factor + 1.0))
        channel_coeffs = attenuation * (
            los + scatter_scale * (rng.normal(size=n) + 1j * rng.normal(size=n))
        )
    else:
        raise ValueError(f"unsupported channel model: {channel_model}")

    clean = channel_coeffs * symbols
    # Anchor the noise floor to the transmit reference power so path loss lowers
    # receive SNR instead of scaling the noise away with the channel.
    reference_power = float(np.mean(np.abs(symbols) ** 2)) if symbols.size > 0 else 0.0
    noisy = clean + _complex_awgn(
        clean,
        float(config.snr_db),
        rng,
        reference_power=reference_power,
    )
    safe_coeffs = np.where(np.abs(channel_coeffs) < 1e-12, 1e-12 + 0.0j, channel_coeffs)
    equalized = noisy / safe_coeffs
    return noisy, equalized, channel_coeffs


def _complex_awgn(
    signal: np.ndarray,
    snr_db: float,
    rng: np.random.Generator,
    *,
    reference_power: Optional[float] = None,
) -> np.ndarray:
    if signal.size == 0:
        return np.zeros_like(signal, dtype=np.complex128)

    if math.isinf(snr_db):
        if snr_db < 0.0:
            raise ValueError("snr_db must be finite or +inf")
        return np.zeros_like(signal, dtype=np.complex128)

    if reference_power is None:
        signal_power = float(np.mean(np.abs(signal) ** 2))
    else:
        signal_power = float(reference_power)
    if (not math.isfinite(signal_power)) or signal_power <= 1e-30:
        return np.zeros_like(signal, dtype=np.complex128)

    snr_linear = 10.0 ** (snr_db / 10.0)
    noise_power = signal_power / snr_linear
    sigma = math.sqrt(noise_power / 2.0)
    return sigma * (
        rng.normal(size=signal.shape) + 1j * rng.normal(size=signal.shape)
    )


def default_link_scenario_config_table() -> CommunicationLinkScenarioConfigTable:
    return CommunicationLinkScenarioConfigTable(
        scenarios=(
            CommunicationLinkScenarioConfig(
                scenario_name="awgn_bpsk_baseline",
                modulation="bpsk",
                channel_model="awgn",
                coding_scheme="none",
                snr_db=6.0,
                num_bits=4096,
                frame_size=512,
                random_seed=11,
            ),
            CommunicationLinkScenarioConfig(
                scenario_name="rayleigh_qpsk_baseline",
                modulation="qpsk",
                channel_model="rayleigh",
                coding_scheme="none",
                snr_db=12.0,
                num_bits=4096,
                frame_size=512,
                random_seed=19,
            ),
            CommunicationLinkScenarioConfig(
                scenario_name="rician_qam16_hamming",
                modulation="qam16",
                qam_order=16,
                channel_model="rician",
                coding_scheme="hamming74",
                hamming_r=3,
                snr_db=18.0,
                num_bits=4096,
                frame_size=512,
                random_seed=23,
                rician_k_factor=6.0,
            ),
        )
    )


def simulate_link(
    config: CommunicationLinkScenarioConfig,
    bits: Optional[Sequence[int] | np.ndarray] = None,
    *,
    seed: Optional[int] = None,
) -> CommunicationLinkRunResult:
    return CommunicationLinkSimulation(config).run(bits, seed=seed)


def simulate_link_table(
    table: CommunicationLinkScenarioConfigTable,
    bits_by_scenario: Optional[Dict[str, Sequence[int] | np.ndarray]] = None,
    *,
    seed_overrides: Optional[Dict[str, int]] = None,
) -> CommunicationLinkScenarioRunCollection:
    return table.run(bits_by_scenario, seed_overrides=seed_overrides)


__all__ = [
    "HALA_COMM_LINK_VERSION_TAG",
    "CommunicationLinkInvalidBitError",
    "CommunicationLinkSimulation",
    "CommunicationLinkScenarioConfig",
    "CommunicationLinkScenarioConfigTable",
    "CommunicationLinkBitErrorStatisticsArchive",
    "CommunicationLinkReplayRecord",
    "CommunicationLinkRunResult",
    "CommunicationLinkScenarioRunCollection",
    "default_link_scenario_config_table",
    "simulate_link",
    "simulate_link_table",
]
