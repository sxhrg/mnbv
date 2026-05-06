//! Shared runtime contracts for HaLa Phase 1 foundations.

pub mod alloc;
pub mod config;
pub mod diagnostics;
pub mod error;
pub mod exec;
pub mod feature;
pub mod identity;
pub mod lifecycle;
pub mod memory;
pub mod version;

pub use alloc::{AllocRequest, Allocation, AllocationOwnership, Allocator, SystemAllocator};
pub use config::{ConfigLayer, ConfigLayerKind, ConfigValue, LayeredConfig};
pub use diagnostics::{
    CrashEvidence, DiagnosticSnapshot, WarningEntry, WarningLevel, WarningSetSnapshot,
};
pub use error::{normalize_panic, ErrorCategory, ErrorCode, RuntimeError, RuntimeResult};
pub use exec::{execute_task, CancellationToken, TaskOutcome};
pub use feature::{FeatureDecision, FeatureDecisionSource, FeatureGate, FeatureRegistry, FeatureStage};
pub use identity::{ObjectId, ObjectNamespace, StableRef};
pub use lifecycle::{LifecycleMachine, LifecycleState};
pub use memory::{
    DeviceLeaseRecord, DeviceMemoryType, DeviceRuntimeStats, FragmentationStats, LeakRecord, MemoryPoolAsset,
    ObjectPoolConfig, ObjectPoolStats, PagePoolConfig, PagePoolStats,
};
pub use version::{CompatibilityLevel, CompatibilityWindow, MigrationTag, SemanticVersion};
