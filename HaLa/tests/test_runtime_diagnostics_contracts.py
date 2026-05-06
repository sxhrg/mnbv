import importlib.util
import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
RUNTIME_PATH = ROOT / "src" / "hala" / "core" / "runtime.py"
SPEC = importlib.util.spec_from_file_location("hala_runtime_direct_diagnostics", RUNTIME_PATH)
RUNTIME = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = RUNTIME
assert SPEC.loader is not None
SPEC.loader.exec_module(RUNTIME)

CrashEvidence = RUNTIME.CrashEvidence
DiagnosticSnapshot = RUNTIME.DiagnosticSnapshot
ErrorCode = RUNTIME.ErrorCode
FragmentationStats = RUNTIME.FragmentationStats
WarningEntry = RUNTIME.WarningEntry
WarningLevel = RUNTIME.WarningLevel
WarningSetSnapshot = RUNTIME.WarningSetSnapshot


class RuntimeDiagnosticsContractsTests(unittest.TestCase):
    def _sample_memory(self):
        return FragmentationStats(
            page_pool_total_pages=2,
            page_pool_active_pages=1,
            page_pool_cached_pages=1,
            page_pool_total_bytes=8192,
            obj_pool_count=1,
            obj_pool_total_objects=4,
            obj_pool_active_objects=1,
            obj_pool_total_bytes=128,
            obj_pool_utilization=0.25,
            lease_active_count=1,
            lease_total_bytes=512,
            leak_count=1,
            leak_bytes=96,
            global_alloc_count=5,
            global_free_count=4,
            global_bytes_current=96,
            global_peak_bytes=192,
            fragmentation_ratio=0.5,
            source="native",
        )

    def test_warning_snapshot_counts_levels(self):
        snapshot = WarningSetSnapshot(
            entries=(
                WarningEntry(WarningLevel.LOW, "core", 1, "low warning", "runtime.c", 10, 100),
                WarningEntry(WarningLevel.HIGH, "numeric", 2, "high warning", "runtime.c", 20, 200),
                WarningEntry(WarningLevel.HIGH, "numeric", 3, "high warning 2", "runtime.c", 21, 201),
            ),
            total_count=5,
            overflow_count=2,
            min_level=WarningLevel.INFO,
        )
        self.assertEqual(snapshot.stored_count, 3)
        self.assertEqual(snapshot.warning_count(WarningLevel.HIGH), 2)

    def test_crash_evidence_keeps_stack_and_last_error(self):
        evidence = CrashEvidence(
            thread_id=11,
            timestamp_us=1234,
            trigger_message="segfault while flushing diagnostics",
            stack_frames=(0x10, 0x20, 0x30),
            memory=self._sample_memory(),
            last_error_domain="core",
            last_error_code=ErrorCode.RUNTIME_FAULT,
            last_error_message="runtime surface fault",
        )
        self.assertEqual(evidence.thread_id, 11)
        self.assertEqual(evidence.stack_depth, 3)
        self.assertEqual(evidence.last_error_code, ErrorCode.RUNTIME_FAULT)

    def test_diagnostic_snapshot_keeps_warning_and_cancel_counters(self):
        snapshot = DiagnosticSnapshot(
            timestamp_us=2222,
            memory=self._sample_memory(),
            active_context_count=2,
            total_contexts_created=7,
            total_warnings=5,
            warnings_by_level_counts=(1, 1, 2, 1, 0),
            active_cancel_tokens=3,
            cancelled_count=4,
            uptime_us=10_000,
            cpu_features=0x11,
        )
        self.assertEqual(snapshot.active_context_count, 2)
        self.assertEqual(snapshot.total_contexts_created, 7)
        self.assertEqual(snapshot.warning_count(WarningLevel.MEDIUM), 2)
        self.assertEqual(snapshot.active_cancel_tokens, 3)
        self.assertEqual(snapshot.cancelled_count, 4)


if __name__ == "__main__":
    unittest.main()
