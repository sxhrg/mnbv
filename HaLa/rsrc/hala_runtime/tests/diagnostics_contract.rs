use hala_runtime::{
    CrashEvidence, DeviceRuntimeStats, DiagnosticSnapshot, ErrorCode, FragmentationStats, WarningEntry,
    WarningLevel, WarningSetSnapshot,
};

fn sample_memory() -> FragmentationStats {
    FragmentationStats::new(
        2,
        1,
        1,
        8192,
        1,
        4,
        1,
        128,
        0.25,
        1,
        512,
        DeviceRuntimeStats::new(1, 0, 1, 24, 1, 40, 1, 32),
        1,
        96,
        5,
        4,
        96,
        192,
        0.5,
    )
    .unwrap()
}

#[test]
fn warning_snapshot_counts_levels_and_respects_ring_capacity() {
    let entries = vec![
        WarningEntry::new(WarningLevel::Low, "core", 1, "low warning", "runtime.c", 10, 100).unwrap(),
        WarningEntry::new(WarningLevel::High, "numeric", 2, "high warning", "runtime.c", 20, 200).unwrap(),
        WarningEntry::new(WarningLevel::High, "numeric", 3, "high warning 2", "runtime.c", 21, 201).unwrap(),
    ];
    let snapshot = WarningSetSnapshot::new(entries, 5, 2, WarningLevel::Info).unwrap();

    assert_eq!(snapshot.stored_count(), 3);
    assert_eq!(snapshot.total_count(), 5);
    assert_eq!(snapshot.overflow_count(), 2);
    assert_eq!(snapshot.warnings_by_level()[WarningLevel::Low as usize], 1);
    assert_eq!(snapshot.warnings_by_level()[WarningLevel::High as usize], 2);
}

#[test]
fn crash_evidence_keeps_runtime_memory_and_last_error() {
    let evidence = CrashEvidence::new(
        11,
        1234,
        "segfault while flushing diagnostics",
        vec![0x10, 0x20, 0x30],
        sample_memory(),
        "core",
        Some(ErrorCode::RuntimeFault),
        "runtime surface fault",
    )
    .unwrap();

    assert_eq!(evidence.thread_id(), 11);
    assert_eq!(evidence.stack_depth(), 3);
    assert_eq!(evidence.memory().leak_count(), 1);
    assert_eq!(evidence.memory().device_runtime().registered_backend_count(), 1);
    assert_eq!(evidence.last_error_code(), Some(ErrorCode::RuntimeFault));
}

#[test]
fn diagnostic_snapshot_freezes_warning_and_cancel_counters() {
    let snapshot = DiagnosticSnapshot::new(
        2222,
        sample_memory(),
        2,
        7,
        5,
        [1, 1, 2, 1, 0],
        3,
        4,
        10_000,
        0x11,
    )
    .unwrap();

    assert_eq!(snapshot.active_context_count(), 2);
    assert_eq!(snapshot.total_contexts_created(), 7);
    assert_eq!(snapshot.total_warnings(), 5);
    assert_eq!(snapshot.warning_count(WarningLevel::Medium), 2);
    assert_eq!(snapshot.active_cancel_tokens(), 3);
    assert_eq!(snapshot.cancelled_count(), 4);
    assert_eq!(snapshot.memory().page_pool_total_pages(), 2);
    assert_eq!(snapshot.memory().device_runtime().staging_fallback_buffer_count(), 1);
}
