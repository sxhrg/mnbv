use hala_runtime::{
    DeviceLeaseRecord, DeviceMemoryType, DeviceRuntimeStats, FragmentationStats, LeakRecord, MemoryPoolAsset,
    ObjectPoolConfig, ObjectPoolStats, PagePoolConfig, PagePoolStats,
};

#[test]
fn page_pool_defaults_and_snapshot_bytes_follow_topic03_contract() {
    let config = PagePoolConfig::default();
    assert_eq!(config.page_size(), 2 * 1024 * 1024);
    assert_eq!(config.max_pages(), 256);
    assert_eq!(config.initial_pages(), 0);
    assert!(!config.use_large_pages());
    assert!(!config.zero_on_alloc());

    let stats = PagePoolStats::new(4096, 3, 2, 1).unwrap();
    assert_eq!(stats.total_bytes().unwrap(), 12_288);
    assert_eq!(stats.active_bytes().unwrap(), 8_192);
}

#[test]
fn object_pool_config_and_stats_validate_capacity_and_utilization() {
    let config = ObjectPoolConfig::new(32, 64, 8, 0, true, "topic03.object_pool").unwrap();
    assert_eq!(config.object_size(), 32);
    assert_eq!(config.alignment(), 64);
    assert_eq!(config.slab_capacity(), 8);
    assert!(config.zero_on_alloc());
    assert_eq!(config.name(), "topic03.object_pool");

    let stats = ObjectPoolStats::new("topic03.object_pool", 32, 8, 2).unwrap();
    assert_eq!(stats.total_bytes().unwrap(), 256);
    assert_eq!(stats.active_bytes().unwrap(), 64);
    assert!((stats.utilization() - 0.25).abs() < 1e-12);
}

#[test]
fn lease_and_leak_records_keep_formal_fields_stable() {
    let lease = DeviceLeaseRecord::new(7, 512, DeviceMemoryType::Staging, 1, 123_456, true).unwrap();
    assert_eq!(lease.lease_id(), 7);
    assert_eq!(lease.size(), 512);
    assert_eq!(lease.mem_type(), DeviceMemoryType::Staging);
    assert_eq!(lease.device_id(), 1);
    assert!(lease.active());

    let leak = LeakRecord::new(
        96,
        "csrc/tests/test_mempool.c",
        250,
        "fragmentation_stats_capture_formal_objects",
        123_456,
        11,
        Some("0x0010".to_string()),
    )
    .unwrap();
    assert_eq!(leak.size(), 96);
    assert_eq!(leak.file(), "csrc/tests/test_mempool.c");
    assert_eq!(leak.line(), 250);
    assert_eq!(leak.func(), "fragmentation_stats_capture_formal_objects");
    assert_eq!(leak.pointer_label(), Some("0x0010"));
}

#[test]
fn fragmentation_stats_aggregate_formal_objects() {
    let page_pool = PagePoolStats::new(4096, 2, 1, 1).unwrap();
    let object_pools = [ObjectPoolStats::new("topic03.registry", 32, 4, 1).unwrap()];
    let leases = [DeviceLeaseRecord::new(9, 512, DeviceMemoryType::Device, 2, 42, true).unwrap()];
    let leaks = [LeakRecord::new(96, "memory.c", 10, "track", 99, 3, None).unwrap()];

    let stats =
        FragmentationStats::from_components(Some(&page_pool), &object_pools, &leases, &leaks, 5, 4, 96, 192)
            .unwrap();

    assert_eq!(stats.page_pool_total_pages(), 2);
    assert_eq!(stats.page_pool_active_pages(), 1);
    assert_eq!(stats.page_pool_cached_pages(), 1);
    assert_eq!(stats.page_pool_total_bytes(), 8192);
    assert_eq!(stats.obj_pool_count(), 1);
    assert_eq!(stats.obj_pool_total_objects(), 4);
    assert_eq!(stats.obj_pool_active_objects(), 1);
    assert_eq!(stats.obj_pool_total_bytes(), 128);
    assert!((stats.obj_pool_utilization() - 0.25).abs() < 1e-12);
    assert_eq!(stats.lease_active_count(), 1);
    assert_eq!(stats.lease_total_bytes(), 512);
    assert_eq!(stats.device_runtime(), &DeviceRuntimeStats::default());
    assert_eq!(stats.leak_count(), 1);
    assert_eq!(stats.leak_bytes(), 96);
    assert_eq!(stats.global_alloc_count(), 5);
    assert_eq!(stats.global_free_count(), 4);
    assert_eq!(stats.global_bytes_current(), 96);
    assert_eq!(stats.global_peak_bytes(), 192);
    assert!(stats.fragmentation_ratio() > 0.5);
    assert!(stats.fragmentation_ratio() < 0.6);
}

#[test]
fn invalid_memory_arguments_are_rejected() {
    let page_error = PagePoolConfig::new(0, 1, 0, false, false).unwrap_err();
    assert_eq!(
        page_error.context().get("asset").map(String::as_str),
        Some(MemoryPoolAsset::PagePool.as_str())
    );

    let object_error = ObjectPoolConfig::new(32, 3, 8, 0, false, "bad.align").unwrap_err();
    assert_eq!(
        object_error.context().get("asset").map(String::as_str),
        Some(MemoryPoolAsset::ObjectPool.as_str())
    );

    let lease_error = DeviceLeaseRecord::new(0, 64, DeviceMemoryType::Host, -1, 0, true).unwrap_err();
    assert_eq!(
        lease_error.context().get("asset").map(String::as_str),
        Some(MemoryPoolAsset::DeviceLease.as_str())
    );
}
