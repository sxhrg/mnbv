import unittest
import importlib.util
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
RUNTIME_PATH = ROOT / "src" / "hala" / "core" / "runtime.py"
SPEC = importlib.util.spec_from_file_location("hala_runtime_direct_contracts", RUNTIME_PATH)
RUNTIME = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = RUNTIME
assert SPEC.loader is not None
SPEC.loader.exec_module(RUNTIME)

DeviceLeaseRecord = RUNTIME.DeviceLeaseRecord
DeviceMemoryType = RUNTIME.DeviceMemoryType
AllocatorStats = RUNTIME.AllocatorStats
ArenaSnapshot = RUNTIME.ArenaSnapshot
FragmentationStats = RUNTIME.FragmentationStats
LeakRecord = RUNTIME.LeakRecord
RuntimeContractError = RUNTIME.RuntimeError
ObjectPoolConfig = RUNTIME.ObjectPoolConfig
ObjectPoolStats = RUNTIME.ObjectPoolStats
PagePoolConfig = RUNTIME.PagePoolConfig
PagePoolStats = RUNTIME.PagePoolStats
PoolSnapshot = RUNTIME.PoolSnapshot
memory_pool_foundation_packet = RUNTIME.memory_pool_foundation_packet


class RuntimeMemoryContractsTests(unittest.TestCase):
    def test_page_and_object_pool_contracts_validate_shape(self):
        page = PagePoolConfig()
        self.assertEqual(page.page_size, 2 * 1024 * 1024)
        self.assertEqual(page.max_pages, 256)

        object_pool = ObjectPoolConfig(object_size=32, alignment=64, slab_capacity=8, name="topic03.object_pool")
        self.assertEqual(object_pool.object_size, 32)
        self.assertEqual(object_pool.alignment, 64)
        self.assertEqual(object_pool.slab_capacity, 8)

        page_stats = PagePoolStats(page_size=4096, total_pages=2, active_pages=1, cached_pages=1)
        object_stats = ObjectPoolStats(name="topic03.object_pool", object_size=32, total_objects=8, active_objects=2)
        self.assertEqual(page_stats.total_bytes, 8192)
        self.assertEqual(object_stats.total_bytes, 256)
        self.assertAlmostEqual(object_stats.utilization, 0.25)

    def test_fragmentation_stats_aggregate_formal_components(self):
        page_stats = PagePoolStats(page_size=4096, total_pages=2, active_pages=1, cached_pages=1)
        object_stats = ObjectPoolStats(name="topic03.registry", object_size=32, total_objects=4, active_objects=1)
        lease = DeviceLeaseRecord(
            lease_id=9,
            size=512,
            mem_type=DeviceMemoryType.STAGING,
            device_id=1,
            acquire_time_us=1234,
        )
        leak = LeakRecord(
            size=96,
            file="csrc/tests/test_mempool.c",
            line=250,
            func="fragmentation_stats_capture_formal_objects",
            timestamp_us=4321,
            thread_id=11,
            pointer_label="0x0100",
        )

        stats = FragmentationStats.from_components(
            page_pool=page_stats,
            object_pools=[object_stats],
            leases=[lease],
            leaks=[leak],
            global_alloc_count=5,
            global_free_count=4,
            global_bytes_current=96,
            global_peak_bytes=192,
        )

        self.assertEqual(stats.page_pool_total_pages, 2)
        self.assertEqual(stats.obj_pool_count, 1)
        self.assertEqual(stats.lease_active_count, 1)
        self.assertEqual(stats.leak_count, 1)
        self.assertGreater(stats.fragmentation_ratio, 0.5)
        self.assertLess(stats.fragmentation_ratio, 0.6)

    def test_leak_record_requires_file_and_function(self):
        with self.assertRaises(RuntimeContractError):
            LeakRecord(
                size=64,
                file="",
                line=12,
                func="allocator_probe",
                timestamp_us=11,
                thread_id=3,
            )
        with self.assertRaises(RuntimeContractError):
            LeakRecord(
                size=64,
                file="csrc/tests/test_mempool.c",
                line=12,
                func="",
                timestamp_us=11,
                thread_id=3,
            )

    def test_allocator_stats_preserve_global_allocator_contract(self):
        stats = AllocatorStats(
            alloc_count=7,
            free_count=5,
            bytes_allocated=128,
            peak_bytes=256,
            source="native",
        )
        self.assertEqual(stats.outstanding_allocations, 2)
        self.assertEqual(stats.to_dict()["peak_bytes"], 256)

        native = type(
            "NativeAllocatorStats",
            (),
            {
                "alloc_count": 9,
                "free_count": 4,
                "bytes_allocated": 192,
                "peak_bytes": 320,
            },
        )()
        mirrored = AllocatorStats.from_native(native)
        self.assertEqual(mirrored.alloc_count, 9)
        self.assertEqual(mirrored.bytes_allocated, 192)
        self.assertEqual(AllocatorStats.empty(source="unavailable").source, "unavailable")

    def test_pool_and_arena_snapshots_preserve_read_only_state_contract(self):
        pool = PoolSnapshot(
            block_count=2,
            block_size=1024,
            total_alloc=1536,
            total_used=512,
            largest_block_size=1024,
            head_present=True,
            source="native",
        )
        arena = ArenaSnapshot(
            block_count=1,
            block_size=2048,
            total_alloc=2048,
            total_used=1024,
            largest_block_size=2048,
            head_present=True,
            source="native",
        )
        self.assertEqual(pool.to_dict()["block_count"], 2)
        self.assertEqual(arena.to_dict()["largest_block_size"], 2048)
        self.assertEqual(PoolSnapshot.empty(source="unavailable").source, "unavailable")
        self.assertEqual(ArenaSnapshot.empty(source="unavailable").source, "unavailable")

    def test_memory_pool_foundation_packet_tracks_assets(self):
        packet = memory_pool_foundation_packet()
        self.assertEqual(packet.packet, "P1-MEMPOOL-FOUNDATION-001")
        self.assertEqual(packet.stage, "foundation_freeze")
        self.assertEqual(packet.workspace_entry_id, "workspace_entry.memory_pool_foundation")
        self.assertTrue(packet.asset_paths)
        self.assertIn("hala.core.runtime.PagePoolConfig", packet.formal_objects)
        self.assertIn("hala_runtime::FragmentationStats", packet.formal_objects)


if __name__ == "__main__":
    unittest.main()
