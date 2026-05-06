"""FFT module regression tests."""

import numpy as np
import pytest

import hala


class TestFFT:
    def test_fft_basic(self):
        from hala.numeric import fft

        x = np.array([1, 2, 3, 4])
        spectrum = fft(x)

        assert abs(spectrum[0] - 10) < 1e-10

    def test_fft_ifft_roundtrip(self):
        from hala.numeric import fft, ifft

        x = np.random.randn(64)
        recovered = ifft(fft(x))

        assert np.allclose(x, recovered.data.real, atol=1e-10)

    def test_fft_parseval(self):
        from hala.numeric import fft

        x = np.random.randn(128)
        spectrum = fft(x)

        time_energy = np.sum(x**2)
        freq_energy = np.sum(np.abs(spectrum.data) ** 2) / len(x)

        assert abs(time_energy - freq_energy) < 1e-10

    def test_fft2_ifft2_roundtrip(self):
        from hala.numeric import fft2, ifft2

        x = np.random.randn(32, 32)
        recovered = ifft2(fft2(x))

        assert np.allclose(x, recovered.data.real, atol=1e-10)


class TestFFTFreq:
    def test_fftfreq(self):
        from hala.numeric import fftfreq

        freq = fftfreq(8, 0.1)

        assert freq[0] == 0
        assert abs(freq[4] - (-5)) < 1e-10

    def test_rfftfreq(self):
        from hala.numeric import rfftfreq

        freq = rfftfreq(8, 0.1)

        assert freq[0] == 0
        assert len(freq) == 5


class TestFFTShift:
    def test_fftshift(self):
        from hala.numeric import fftshift

        x = np.array([0, 1, 2, 3, -4, -3, -2, -1])
        shifted = fftshift(x)

        assert shifted[0] == -4
        assert shifted[4] == 0

    def test_fftshift_ifftshift_roundtrip(self):
        from hala.numeric import fftshift, ifftshift

        x = np.random.randn(64)
        recovered = ifftshift(fftshift(x))

        assert np.allclose(x, recovered.data)


class TestPowerSpectrum:
    def test_power_spectrum_single_freq(self):
        from hala.numeric import linspace, power_spectrum

        fs = 1000
        t = linspace(0, 1, fs)
        f0 = 50
        signal = np.sin(2 * np.pi * f0 * t.data)

        freq, psd = power_spectrum(signal, fs=fs)
        peak_index = int(np.argmax(psd.data))
        peak_freq = freq[peak_index]

        assert abs(peak_freq - f0) < 2


class TestFFTPublicFoundation:
    def test_fft_public_foundation_packet_is_importable(self):
        packet = hala.fft.fft_foundation_packet()
        freeze = hala.fft.fft_foundation_freeze()
        workspace = hala.fft.fft_workspace_entry()

        assert packet == freeze
        assert packet.packet == "P1-FFT-FOUNDATION-001"
        assert packet.stage.value == "foundation_freeze"
        assert packet.version_semantics == "hala.fft.foundation.v1"
        assert packet.acceptance_report.passed is True
        assert "fft_foundation_freeze" in packet.public_capabilities
        assert "fft_foundation_packet" not in packet.public_capabilities
        assert "fft_foundation_packet" in packet.internal_validation_capabilities
        assert "spectrogram" in packet.public_capabilities
        assert workspace.entry_id == "workspace_entry.fft.signal_analysis"
        assert workspace.foundation_freeze_asset.endswith("fft_foundation_freeze_manifest.json")
        assert tuple(workspace.workflow_ids) == (
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
            "execution_scheduling_and_realtime_pipeline_running",
        )

    def test_fft_foundation_freeze_manifest_uses_canonical_asset_names(self):
        manifest = hala.fft.fft_foundation_freeze_manifest()

        assert manifest["object_type"] == "hala.fft.foundation_freeze_manifest"
        assert "foundation_freeze" in manifest["asset_manifest"]
        assert "foundation_packet" not in manifest["asset_manifest"]
        assert manifest["compatibility_aliases"]["fft_foundation_packet"] == "fft_foundation_freeze"
        assert manifest["workspace_entry"]["foundation_freeze_asset"].endswith(
            "fft_foundation_freeze_manifest.json"
        )

    def test_fft_relationship_matrix_and_shared_foundation_alignment_are_frozen(self):
        packet = hala.fft.fft_foundation_freeze()
        relationship_map = {}
        for item in packet.relationship_matrix:
            relationship_map.setdefault(item.relationship_type.value, set()).add(item.counterpart_id)

        assert relationship_map == {
            "workflow_service": {
                "data_ingestion_and_stream_format_loading",
                "algorithm_selection_and_chain_configuration",
                "execution_scheduling_and_realtime_pipeline_running",
            },
            "reference_only": {"MATLAB Communications Toolbox"},
            "shared_foundation_dependency": {
                "unified_memory_allocator_and_object_pool",
                "array_tensor_and_sparse_container",
                "numeric_and_special_function_core",
                "linear_algebra_and_sparse_solve",
            },
        }
        assert {item.alignment_key for item in packet.shared_foundation_alignment} == {
            "unified_memory_allocator_and_object_pool",
            "array_tensor_and_sparse_container",
            "numeric_and_special_function_core",
            "linear_algebra_and_sparse_solve",
        }

    def test_fft_delivery_categories_are_complete(self):
        checklist = hala.fft.fft_delivery_checklist()
        coverage = hala.fft.fft_delivery_coverage()

        assert {item.category.value for item in checklist} == {
            "functionality",
            "performance",
            "diagnostics",
            "documentation",
            "templates",
            "public_samples",
        }
        assert all(item.ready for item in checklist)
        assert coverage.functionality is True
        assert coverage.performance is True
        assert coverage.diagnostics is True
        assert coverage.documentation is True
        assert coverage.templates is True
        assert coverage.public_samples is True


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
