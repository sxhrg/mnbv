from dataclasses import replace

import numpy as np
import pytest

from hala.comm.coding import convenc, vitdec
from hala.comm.link import (
    HALA_COMM_LINK_VERSION_TAG,
    CommunicationLinkInvalidBitError,
    CommunicationLinkScenarioConfig,
    CommunicationLinkSimulation,
    default_link_scenario_config_table,
    simulate_link,
    simulate_link_table,
)


def _exact_awgn_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="exact_awgn",
        modulation="bpsk",
        channel_model="awgn",
        coding_scheme="none",
        snr_db=float("inf"),
        num_bits=64,
        frame_size=16,
        random_seed=5,
        replay_preview_bits=8,
        replay_preview_symbols=4,
    )


def _repetition_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="repetition_link",
        modulation="qpsk",
        channel_model="rayleigh",
        coding_scheme="repetition",
        snr_db=10.0,
        num_bits=48,
        frame_size=12,
        random_seed=29,
        repetition_factor=3,
        replay_preview_bits=12,
        replay_preview_symbols=6,
    )


def _convolutional_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="exact_awgn_conv",
        modulation="bpsk",
        channel_model="awgn",
        coding_scheme="conv",
        snr_db=float("inf"),
        num_bits=96,
        frame_size=24,
        random_seed=31,
        trellis_constraint_length=3,
        trellis_generators=(7, 5),
        replay_preview_bits=16,
        replay_preview_symbols=8,
    )


def _fixed_alias_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="exact_awgn_qam16_hamming74",
        modulation="qam16",
        channel_model="awgn",
        coding_scheme="hamming74",
        snr_db=float("inf"),
        num_bits=44,
        frame_size=22,
        random_seed=41,
        qam_order=16,
        hamming_r=3,
        replay_preview_bits=22,
        replay_preview_symbols=8,
    )


def _generic_psk_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="exact_awgn_psk8",
        modulation="psk",
        channel_model="awgn",
        coding_scheme="none",
        snr_db=float("inf"),
        num_bits=72,
        frame_size=24,
        random_seed=37,
        psk_order=8,
        replay_preview_bits=18,
        replay_preview_symbols=6,
    )


def _generic_qam_hamming_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="exact_awgn_qam64_hamming1511",
        modulation="qam",
        channel_model="awgn",
        coding_scheme="hamming",
        snr_db=float("inf"),
        num_bits=44,
        frame_size=22,
        random_seed=41,
        qam_order=64,
        hamming_r=4,
        replay_preview_bits=22,
        replay_preview_symbols=8,
    )


def _polar_config() -> CommunicationLinkScenarioConfig:
    return CommunicationLinkScenarioConfig(
        scenario_name="exact_awgn_polar",
        modulation="bpsk",
        channel_model="awgn",
        coding_scheme="polar",
        snr_db=float("inf"),
        num_bits=96,
        frame_size=24,
        random_seed=47,
        polar_codeword_length=16,
        polar_info_length=8,
        polar_decoder="scl",
        polar_list_size=8,
        replay_preview_bits=16,
        replay_preview_symbols=8,
    )


def test_convolutional_codec_round_trip_matches_encoder_state_order():
    trellis = {"k": 1, "n": 2, "K": 3, "generators": [7, 5]}
    bits = np.array([1, 0, 1, 1, 0, 0, 1, 0], dtype=np.uint8)

    encoded = convenc(bits, trellis)
    decoded = vitdec(encoded, trellis, mode="hard")

    assert np.array_equal(decoded[: bits.size], bits)


def test_default_scenario_table_contains_topic_18_defaults():
    table = default_link_scenario_config_table()
    fixed_variant = table.get("rician_qam16_hamming")

    assert table.version_tag == HALA_COMM_LINK_VERSION_TAG
    assert len(table.scenarios) == 3
    assert table.get("awgn_bpsk_baseline").modulation == "bpsk"
    assert table.get("rayleigh_qpsk_baseline").channel_model == "rayleigh"
    assert fixed_variant.modulation == "qam16"
    assert fixed_variant.coding_scheme == "hamming74"


def test_topic_18_exports_use_frozen_schema_field_names():
    table = default_link_scenario_config_table()
    table_payload = table.to_dict()
    config = table.get("rician_qam16_hamming")
    config_payload = config.to_dict()
    config_record = config.to_workspace_record()

    assert table_payload["version_tag"] == HALA_COMM_LINK_VERSION_TAG
    assert len(table_payload["scenarios"]) == 3
    assert config_payload["modulation"] == "qam"
    assert config_payload["coding_scheme"] == "hamming"
    assert config_payload["qam_order"] == 16
    assert config_payload["hamming_r"] == 3
    assert config_payload["bits_per_symbol"] == 4
    assert config_record["artifact_family"] == "comm"
    assert config_record["artifact_kind"] == "link_scenario_config"
    assert config_record["payload"]["scenario_name"] == "rician_qam16_hamming"


def test_link_simulation_is_deterministic_for_fixed_seed():
    config = _exact_awgn_config()
    bits = np.array([0, 1, 1, 0, 1, 0, 0, 1, 1, 1, 0, 0], dtype=np.uint8)

    first = simulate_link(config, bits, seed=17)
    second = simulate_link(config, bits, seed=17)

    assert first.link_object.simulation_id == second.link_object.simulation_id
    assert first.replay_record.record_id == second.replay_record.record_id
    assert first.statistics_archive.bit_errors == second.statistics_archive.bit_errors
    assert first.replay_record.tx_bits_preview == second.replay_record.tx_bits_preview
    assert (
        first.replay_record.equalized_symbol_real_preview
        == second.replay_record.equalized_symbol_real_preview
    )


def test_topic_18_stable_ids_match_rust_exact_awgn_contract():
    config = _exact_awgn_config()
    simulation = CommunicationLinkSimulation(config)
    result = simulate_link(config, seed=17)

    assert simulation.simulation_id == "comm.link.exact-awgn.1c09fe5a70ed"
    assert result.replay_record.record_id == "replay.exact-awgn.00f38803ae4a"


def test_topic_18_stable_ids_match_rust_fixed_alias_contract():
    config = _fixed_alias_config()
    simulation = CommunicationLinkSimulation(config)
    result = simulate_link(config)

    assert (
        simulation.simulation_id
        == "comm.link.exact-awgn-qam16-hamming74.9fc62b125d48"
    )
    assert (
        result.replay_record.record_id
        == "replay.exact-awgn-qam16-hamming74.94e7094e2f3e"
    )


def test_exact_awgn_path_has_zero_bit_errors():
    result = simulate_link(_exact_awgn_config())

    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.ber == 0.0
    assert result.statistics_archive.fer == 0.0
    assert np.isinf(result.statistics_archive.measured_snr_db)
    assert result.replay_record.coding_pad_bits == 0


def test_link_run_result_exports_wrap_nested_objects_and_workspace_records():
    result = simulate_link(_exact_awgn_config())
    payload = result.to_dict()
    link_object = payload["link_object"]
    statistics = payload["statistics_archive"]
    replay = payload["replay_record"]
    run_record = result.to_workspace_record()
    stats_record = result.statistics_archive.to_workspace_record()
    replay_record = result.replay_record.to_workspace_record()

    assert link_object["version_tag"] == HALA_COMM_LINK_VERSION_TAG
    assert statistics["ber"] == 0.0
    assert replay["coding_pad_bits"] == 0
    assert run_record["artifact_family"] == "comm"
    assert run_record["artifact_kind"] == "link_run_result"
    assert run_record["payload"]["link_object"]["simulation_id"] == result.link_object.simulation_id
    assert run_record["payload"]["replay_record"]["record_id"] == result.replay_record.record_id
    assert stats_record["artifact_family"] == "comm"
    assert stats_record["artifact_kind"] == "bit_error_statistics_archive"
    assert stats_record["payload"]["simulation_id"] == result.link_object.simulation_id
    assert replay_record["artifact_kind"] == "link_replay_record"
    assert replay_record["payload"]["record_id"] == result.replay_record.record_id


def test_link_scenario_table_run_collects_results_and_workspace_records():
    table = default_link_scenario_config_table()
    collection = simulate_link_table(table)
    payload = collection.to_dict()
    record = collection.to_workspace_record()

    assert collection.scenario_count == 3
    assert collection.total_compared_bits > 0
    assert payload["scenario_count"] == 3
    assert len(payload["run_results"]) == 3
    assert payload["total_bit_errors"] == collection.total_bit_errors
    assert collection.get("awgn_bpsk_baseline").link_object.scenario_config.scenario_name == (
        "awgn_bpsk_baseline"
    )
    assert record["artifact_family"] == "comm"
    assert record["artifact_kind"] == "link_run_collection"
    assert record["payload"]["table_id"] == table.table_id


def test_link_scenario_table_run_accepts_per_scenario_overrides():
    table = default_link_scenario_config_table()
    bits = np.array([0, 1, 1, 0, 1, 0, 0, 1], dtype=np.uint8)

    collection = simulate_link_table(
        table,
        bits_by_scenario={" awgn_bpsk_baseline ": bits},
        seed_overrides={" awgn_bpsk_baseline ": 101},
    )
    direct = simulate_link(table.get("awgn_bpsk_baseline"), bits, seed=101)

    assert (
        collection.get("awgn_bpsk_baseline").replay_record.record_id
        == direct.replay_record.record_id
    )
    assert (
        collection.get("awgn_bpsk_baseline").statistics_archive.bit_errors
        == direct.statistics_archive.bit_errors
    )


def test_link_scenario_table_run_rejects_unknown_override_keys():
    table = default_link_scenario_config_table()

    with pytest.raises(KeyError, match="unknown communication link scenario"):
        simulate_link_table(table, seed_overrides={"missing_scenario": 7})


def test_default_awgn_bpsk_scenario_stays_low_ber():
    table = default_link_scenario_config_table()
    result = simulate_link(table.get("awgn_bpsk_baseline"))

    assert result.statistics_archive.ber < 0.05
    assert result.statistics_archive.measured_snr_db > 4.0
    assert result.statistics_archive.total_source_bits == 4096
    assert result.statistics_archive.bits_per_symbol == 1


def test_invalid_bits_are_rejected_with_exact_position():
    with pytest.raises(CommunicationLinkInvalidBitError) as excinfo:
        simulate_link(_exact_awgn_config(), [0, 1, 2, 1])

    assert excinfo.value.index == 2
    assert excinfo.value.value == 2
    assert "index 2" in str(excinfo.value)


def test_repetition_config_rejects_even_factor():
    with pytest.raises(ValueError, match="repetition_factor must be a positive odd integer"):
        replace(_repetition_config(), repetition_factor=4)


def test_repetition_link_simulation_is_deterministic_for_fixed_seed():
    config = _repetition_config()
    bits = np.array([0, 1, 1, 0, 1, 0, 1, 1, 0, 0, 1, 0], dtype=np.uint8)

    first = simulate_link(config, bits, seed=43)
    second = simulate_link(config, bits, seed=43)

    assert first.statistics_archive.bit_errors == second.statistics_archive.bit_errors
    assert (
        first.statistics_archive.total_encoded_bits
        == second.statistics_archive.total_encoded_bits
    )
    assert first.replay_record.record_id == second.replay_record.record_id
    assert first.replay_record.encoded_bits_preview == second.replay_record.encoded_bits_preview
    assert (
        first.replay_record.channel_coeff_real_preview
        == second.replay_record.channel_coeff_real_preview
    )


def test_convolutional_link_simulation_is_deterministic_for_fixed_seed():
    config = _convolutional_config()
    bits = np.array([1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1], dtype=np.uint8)

    first = simulate_link(config, bits, seed=53)
    second = simulate_link(config, bits, seed=53)

    assert first.statistics_archive.bit_errors == second.statistics_archive.bit_errors
    assert (
        first.statistics_archive.total_encoded_bits
        == second.statistics_archive.total_encoded_bits
    )
    assert first.replay_record.record_id == second.replay_record.record_id
    assert first.replay_record.encoded_bits_preview == second.replay_record.encoded_bits_preview
    assert (
        first.replay_record.equalized_symbol_real_preview
        == second.replay_record.equalized_symbol_real_preview
    )


def test_repetition_factor_changes_simulation_identity():
    first = CommunicationLinkSimulation(_repetition_config())
    second = CommunicationLinkSimulation(
        replace(_repetition_config(), repetition_factor=5)
    )

    assert first.simulation_id != second.simulation_id


def test_schema_backed_orders_change_simulation_identity():
    first = CommunicationLinkSimulation(_generic_psk_config())
    second = CommunicationLinkSimulation(
        replace(_generic_psk_config(), psk_order=16)
    )

    assert first.simulation_id != second.simulation_id


def test_exact_awgn_repetition_path_has_zero_bit_errors():
    config = replace(
        _repetition_config(),
        scenario_name="exact_awgn_repetition",
        channel_model="awgn",
        snr_db=float("inf"),
        frame_size=15,
        random_seed=31,
    )

    result = simulate_link(config)

    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.ber == 0.0
    assert result.statistics_archive.fer == 0.0
    assert result.statistics_archive.code_rate == 1.0 / 3.0
    assert result.replay_record.coding_pad_bits == 0


def test_convolutional_link_exact_awgn_has_zero_bit_errors():
    result = simulate_link(_convolutional_config())

    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.ber == 0.0
    assert result.statistics_archive.fer == 0.0
    assert result.statistics_archive.total_source_bits == 96
    assert result.statistics_archive.total_encoded_bits == 192
    assert result.statistics_archive.code_rate == 0.5
    assert np.isinf(result.statistics_archive.measured_snr_db)


def test_fixed_alias_link_exact_awgn_has_zero_bit_errors():
    result = simulate_link(_fixed_alias_config())

    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.ber == 0.0
    assert result.statistics_archive.fer == 0.0
    assert result.statistics_archive.bits_per_symbol == 4
    assert result.statistics_archive.total_encoded_bits == 84
    assert result.statistics_archive.total_symbols == 22
    assert result.statistics_archive.code_rate == 4.0 / 7.0
    assert result.statistics_archive.modulation == "qam"
    assert result.statistics_archive.coding_scheme == "hamming"
    assert np.isinf(result.statistics_archive.measured_snr_db)


def test_generic_psk_link_exact_awgn_has_zero_bit_errors():
    result = simulate_link(_generic_psk_config())

    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.bits_per_symbol == 3
    assert result.statistics_archive.total_symbols == 24
    assert np.isinf(result.statistics_archive.measured_snr_db)


def test_generic_qam_hamming_link_uses_schema_backed_orders():
    config = _generic_qam_hamming_config()
    payload = config.to_dict()
    result = simulate_link(config)

    assert payload["qam_order"] == 64
    assert payload["hamming_r"] == 4
    assert payload["modulation"] == "qam"
    assert payload["coding_scheme"] == "hamming"
    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.bits_per_symbol == 6
    assert result.statistics_archive.total_encoded_bits == 60
    assert result.statistics_archive.code_rate == pytest.approx(11.0 / 15.0)


def test_polar_link_exact_awgn_has_zero_bit_errors():
    config = _polar_config()
    payload = config.to_dict()
    result = simulate_link(config)

    assert payload["coding_scheme"] == "polar"
    assert payload["polar_codeword_length"] == 16
    assert payload["polar_info_length"] == 8
    assert payload["polar_decoder"] == "scl"
    assert result.statistics_archive.bit_errors == 0
    assert result.statistics_archive.ber == 0.0
    assert result.statistics_archive.fer == 0.0
    assert result.statistics_archive.total_encoded_bits == 192
    assert result.statistics_archive.code_rate == 0.5
    assert np.isinf(result.statistics_archive.measured_snr_db)


def test_polar_link_tracks_frame_padding_and_accepts_sc_decoder():
    config = replace(
        _polar_config(),
        scenario_name="exact_awgn_polar_padded",
        num_bits=36,
        frame_size=18,
        polar_decoder="sc",
    )
    result = simulate_link(config)

    assert result.statistics_archive.bit_errors == 0
    assert result.replay_record.coding_pad_bits == 6
    assert result.statistics_archive.total_encoded_bits == 96


def test_fixed_alias_variants_reject_conflicting_schema_parameters():
    with pytest.raises(ValueError, match="qam_order must be 16 when modulation is qam16"):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_qam16_order",
            modulation="qam16",
            qam_order=64,
        )

    with pytest.raises(ValueError, match="hamming_r must be 3 when coding_scheme is hamming74"):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_hamming74_order",
            coding_scheme="hamming74",
            hamming_r=4,
        )

    with pytest.raises(
        ValueError,
        match="polar_info_length must satisfy 0 < polar_info_length <= polar_codeword_length",
    ):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_polar_lengths",
            coding_scheme="polar",
            polar_codeword_length=16,
            polar_info_length=17,
        )

    with pytest.raises(ValueError, match="polar_decoder must be 'sc' or 'scl'"):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_polar_decoder",
            coding_scheme="polar",
            polar_decoder="map",
        )


def test_generic_hamming_config_rejects_platform_oversized_block_lengths():
    with pytest.raises(ValueError, match="hamming_r is too large for the target platform"):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_hamming_platform_limit",
            coding_scheme="hamming",
            hamming_r=np.dtype(np.uintp).itemsize * 8,
        )


@pytest.mark.parametrize(
    ("channel_model", "rician_k_factor"),
    (
        ("awgn", float("nan")),
        ("awgn", float("inf")),
        ("awgn", -1.0),
        ("rician", float("nan")),
        ("rician", float("inf")),
        ("rician", -1.0),
    ),
)
def test_configs_reject_invalid_rician_k_factor(channel_model, rician_k_factor):
    with pytest.raises(
        ValueError,
        match="rician_k_factor must be a finite non-negative value",
    ):
        CommunicationLinkScenarioConfig(
            scenario_name=f"invalid_rician_k_factor_{channel_model}",
            channel_model=channel_model,
            rician_k_factor=rician_k_factor,
        )


def test_convolutional_config_rejects_invalid_octal_generators():
    with pytest.raises(
        ValueError,
        match="trellis_generators must contain positive octal polynomials",
    ):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_conv_digits",
            modulation="bpsk",
            channel_model="awgn",
            coding_scheme="conv",
            trellis_constraint_length=3,
            trellis_generators=(8, 5),
        )

    with pytest.raises(
        ValueError,
        match="trellis_generators must fit within trellis_constraint_length bits",
    ):
        CommunicationLinkScenarioConfig(
            scenario_name="invalid_conv_width",
            modulation="bpsk",
            channel_model="awgn",
            coding_scheme="conv",
            trellis_constraint_length=3,
            trellis_generators=(17, 5),
        )


def test_path_loss_reduces_effective_snr_without_collapsing_noise_floor():
    bits = np.tile(np.array([0, 1], dtype=np.uint8), 64)

    baseline = CommunicationLinkScenarioConfig(
        scenario_name="path_loss_baseline",
        modulation="bpsk",
        channel_model="awgn",
        coding_scheme="none",
        snr_db=6.0,
        num_bits=bits.size,
        frame_size=32,
        random_seed=17,
        path_loss_db=0.0,
        replay_preview_bits=16,
        replay_preview_symbols=8,
    )
    lossy = CommunicationLinkScenarioConfig(
        scenario_name="path_loss_extreme",
        modulation="bpsk",
        channel_model="awgn",
        coding_scheme="none",
        snr_db=6.0,
        num_bits=bits.size,
        frame_size=32,
        random_seed=17,
        path_loss_db=300.0,
        replay_preview_bits=16,
        replay_preview_symbols=8,
    )

    baseline_result = simulate_link(baseline, bits)
    lossy_result = simulate_link(lossy, bits)

    assert baseline_result.statistics_archive.bit_errors < lossy_result.statistics_archive.bit_errors
    assert lossy_result.statistics_archive.noise_power > 0.0
    assert np.isfinite(lossy_result.statistics_archive.measured_snr_db)
    assert (
        baseline_result.statistics_archive.measured_snr_db
        > lossy_result.statistics_archive.measured_snr_db + 20.0
    )
