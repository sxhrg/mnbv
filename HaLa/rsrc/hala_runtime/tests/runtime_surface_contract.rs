use std::ptr::NonNull;

use hala_runtime::{
    AllocRequest, Allocation, AllocationOwnership, Allocator, CancellationToken, CompatibilityWindow,
    ConfigLayer, ConfigLayerKind, CrashEvidence, DeviceLeaseRecord, DeviceMemoryType, DeviceRuntimeStats,
    DiagnosticSnapshot, ErrorCode, FeatureGate, FeatureRegistry, FeatureStage, FragmentationStats,
    LeakRecord, LifecycleMachine, LifecycleState, ObjectId, ObjectNamespace, ObjectPoolStats,
    PagePoolStats, RuntimeError, SemanticVersion, StableRef, SystemAllocator, TaskOutcome,
    WarningEntry, WarningLevel, WarningSetSnapshot,
};

fn accepts_allocator(_allocator: &dyn Allocator) {}

#[test]
fn crate_root_reexports_phase1_runtime_surface() {
    let request = AllocRequest::new(64, 64).unwrap();
    assert_eq!(request.size(), 64);
    assert_eq!(request.align(), 64);

    let borrowed = Allocation::new_borrowed(NonNull::dangling(), 64, 64);
    assert_eq!(borrowed.ownership(), AllocationOwnership::Borrowed);

    let error = RuntimeError::new(ErrorCode::InvalidArgument, "runtime surface smoke")
        .with_context("packet", "P1-RUNTIME-ABI-001");
    assert_eq!(error.code(), ErrorCode::InvalidArgument);

    let token = CancellationToken::new();
    token.check().unwrap();

    let stable_ref = ObjectId::new(ObjectNamespace::Asset)
        .stable_ref()
        .with_generation(2)
        .with_fragment("preview.surface")
        .unwrap();
    let parsed_ref: StableRef = stable_ref.to_string().parse().unwrap();
    assert_eq!(parsed_ref.generation(), 2);

    let mut lifecycle = LifecycleMachine::new();
    lifecycle.transition(LifecycleState::Initializing).unwrap();
    lifecycle.transition(LifecycleState::Ready).unwrap();
    assert_eq!(lifecycle.state(), LifecycleState::Ready);

    let window = CompatibilityWindow::new(
        SemanticVersion::new(0, 3, 0),
        SemanticVersion::new(0, 2, 0),
        SemanticVersion::new(0, 2, 5),
    )
    .unwrap();
    assert!(window.allows_reader(SemanticVersion::new(0, 2, 1)));

    let mut config = hala_runtime::LayeredConfig::new();
    let mut defaults = ConfigLayer::new("defaults", ConfigLayerKind::Default).unwrap();
    defaults.insert("runtime.scheduler.threads", 4_i64).unwrap();
    config.push_layer(defaults).unwrap();
    assert_eq!(config.get_integer("runtime.scheduler.threads").unwrap(), Some(4));

    let mut registry = FeatureRegistry::new();
    registry
        .register(
            FeatureGate::new(
                "runtime.experimental_snapshot",
                FeatureStage::Experimental,
                "runtime",
                "snapshot export gate",
            )
            .unwrap(),
        )
        .unwrap();
    assert!(!registry.is_enabled("runtime.experimental_snapshot").unwrap());

    let outcome: TaskOutcome<()> = TaskOutcome::Cancelled(
        RuntimeError::new(ErrorCode::Cancelled, "runtime surface cancellation")
            .with_context("boundary", "runtime_surface_contract"),
    );
    assert!(outcome.is_terminal());
    assert!(outcome.is_cancelled());
    assert_eq!(outcome.error_code(), Some(ErrorCode::Cancelled));

    let allocator = SystemAllocator;
    accepts_allocator(&allocator);

    let page_pool = PagePoolStats::new(4096, 2, 1, 1).unwrap();
    let object_pool = ObjectPoolStats::new("runtime.surface", 32, 4, 2).unwrap();
    let lease = DeviceLeaseRecord::new(5, 256, DeviceMemoryType::Pinned, 0, 1_234, true).unwrap();
    let leak = LeakRecord::new(64, "runtime_surface_contract.rs", 10, "smoke", 2_345, 9, None).unwrap();
    let stats =
        FragmentationStats::from_components(Some(&page_pool), &[object_pool], &[lease], &[leak], 4, 3, 64, 128)
            .unwrap();
    assert_eq!(stats.lease_active_count(), 1);
    assert_eq!(stats.device_runtime(), &DeviceRuntimeStats::default());

    let warnings = WarningSetSnapshot::new(
        vec![WarningEntry::new(WarningLevel::Medium, "core", 42, "surface warning", "runtime.rs", 11, 99).unwrap()],
        1,
        0,
        WarningLevel::Info,
    )
    .unwrap();
    assert_eq!(warnings.warning_count(WarningLevel::Medium), 1);

    let evidence = CrashEvidence::new(
        9,
        123,
        "runtime surface probe",
        vec![0x10, 0x20],
        stats.clone(),
        "core",
        Some(ErrorCode::RuntimeFault),
        "surface failure",
    )
    .unwrap();
    assert_eq!(evidence.stack_depth(), 2);

    let snapshot = DiagnosticSnapshot::new(456, stats, 1, 3, 1, warnings.warnings_by_level(), 1, 1, 5000, 0x1)
        .unwrap();
    assert_eq!(snapshot.warning_count(WarningLevel::Medium), 1);
}
