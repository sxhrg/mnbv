use crate::error::{ErrorCode, RuntimeError, RuntimeResult};
use crate::memory::FragmentationStats;

const WARNING_SET_CAPACITY: usize = 64;
const CRASH_STACK_MAX: usize = 64;

fn invalid_diagnostics(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message).with_context("component", "diagnostics")
}

#[repr(u8)]
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum WarningLevel {
    Info = 0,
    Low = 1,
    Medium = 2,
    High = 3,
    Critical = 4,
}

impl WarningLevel {
    pub const fn as_index(self) -> usize {
        self as usize
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct WarningEntry {
    level: WarningLevel,
    domain: String,
    code: i32,
    message: String,
    file: String,
    line: i32,
    timestamp_us: i64,
}

impl WarningEntry {
    pub fn new(
        level: WarningLevel,
        domain: impl Into<String>,
        code: i32,
        message: impl Into<String>,
        file: impl Into<String>,
        line: i32,
        timestamp_us: i64,
    ) -> RuntimeResult<Self> {
        let domain = domain.into();
        let message = message.into();
        let file = file.into();
        if domain.trim().is_empty() || message.trim().is_empty() || file.trim().is_empty() {
            return Err(invalid_diagnostics("warning entry must include domain, message, and file"));
        }
        Ok(Self {
            level,
            domain,
            code,
            message,
            file,
            line,
            timestamp_us,
        })
    }

    pub const fn level(&self) -> WarningLevel {
        self.level
    }

    pub fn domain(&self) -> &str {
        self.domain.as_str()
    }

    pub const fn code(&self) -> i32 {
        self.code
    }

    pub fn message(&self) -> &str {
        self.message.as_str()
    }

    pub fn file(&self) -> &str {
        self.file.as_str()
    }

    pub const fn line(&self) -> i32 {
        self.line
    }

    pub const fn timestamp_us(&self) -> i64 {
        self.timestamp_us
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct WarningSetSnapshot {
    entries: Vec<WarningEntry>,
    total_count: u32,
    overflow_count: u32,
    min_level: WarningLevel,
}

impl WarningSetSnapshot {
    pub fn new(
        entries: Vec<WarningEntry>,
        total_count: u32,
        overflow_count: u32,
        min_level: WarningLevel,
    ) -> RuntimeResult<Self> {
        if entries.len() > WARNING_SET_CAPACITY {
            return Err(invalid_diagnostics("warning snapshot cannot exceed ring capacity")
                .with_context("capacity", WARNING_SET_CAPACITY.to_string())
                .with_context("observed", entries.len().to_string()));
        }
        if total_count < entries.len() as u32 {
            return Err(invalid_diagnostics("total warning count must cover stored entries"));
        }
        Ok(Self {
            entries,
            total_count,
            overflow_count,
            min_level,
        })
    }

    pub fn entries(&self) -> &[WarningEntry] {
        &self.entries
    }

    pub const fn stored_count(&self) -> usize {
        self.entries.len()
    }

    pub const fn total_count(&self) -> u32 {
        self.total_count
    }

    pub const fn overflow_count(&self) -> u32 {
        self.overflow_count
    }

    pub const fn min_level(&self) -> WarningLevel {
        self.min_level
    }

    pub fn warnings_by_level(&self) -> [u32; 5] {
        let mut counts = [0_u32; 5];
        for entry in &self.entries {
            counts[entry.level().as_index()] += 1;
        }
        counts
    }

    pub fn warning_count(&self, level: WarningLevel) -> u32 {
        self.warnings_by_level()[level.as_index()]
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct CrashEvidence {
    thread_id: u32,
    timestamp_us: i64,
    trigger_message: String,
    stack_frames: Vec<u64>,
    memory: FragmentationStats,
    last_error_domain: String,
    last_error_code: Option<ErrorCode>,
    last_error_message: String,
}

impl CrashEvidence {
    pub fn new(
        thread_id: u32,
        timestamp_us: i64,
        trigger_message: impl Into<String>,
        stack_frames: Vec<u64>,
        memory: FragmentationStats,
        last_error_domain: impl Into<String>,
        last_error_code: Option<ErrorCode>,
        last_error_message: impl Into<String>,
    ) -> RuntimeResult<Self> {
        let trigger_message = trigger_message.into();
        let last_error_domain = last_error_domain.into();
        let last_error_message = last_error_message.into();
        if trigger_message.trim().is_empty() {
            return Err(invalid_diagnostics("crash evidence requires a trigger message"));
        }
        if stack_frames.len() > CRASH_STACK_MAX {
            return Err(invalid_diagnostics("crash evidence stack exceeds maximum captured frames")
                .with_context("capacity", CRASH_STACK_MAX.to_string())
                .with_context("observed", stack_frames.len().to_string()));
        }
        Ok(Self {
            thread_id,
            timestamp_us,
            trigger_message,
            stack_frames,
            memory,
            last_error_domain,
            last_error_code,
            last_error_message,
        })
    }

    pub const fn thread_id(&self) -> u32 {
        self.thread_id
    }

    pub const fn timestamp_us(&self) -> i64 {
        self.timestamp_us
    }

    pub fn trigger_message(&self) -> &str {
        self.trigger_message.as_str()
    }

    pub fn stack_frames(&self) -> &[u64] {
        &self.stack_frames
    }

    pub const fn stack_depth(&self) -> usize {
        self.stack_frames.len()
    }

    pub fn memory(&self) -> &FragmentationStats {
        &self.memory
    }

    pub fn last_error_domain(&self) -> &str {
        self.last_error_domain.as_str()
    }

    pub const fn last_error_code(&self) -> Option<ErrorCode> {
        self.last_error_code
    }

    pub fn last_error_message(&self) -> &str {
        self.last_error_message.as_str()
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct DiagnosticSnapshot {
    timestamp_us: i64,
    memory: FragmentationStats,
    active_context_count: i32,
    total_contexts_created: i32,
    total_warnings: i32,
    warnings_by_level: [u32; 5],
    active_cancel_tokens: i32,
    cancelled_count: i32,
    uptime_us: i64,
    cpu_features: u32,
}

impl DiagnosticSnapshot {
    #[allow(clippy::too_many_arguments)]
    pub fn new(
        timestamp_us: i64,
        memory: FragmentationStats,
        active_context_count: i32,
        total_contexts_created: i32,
        total_warnings: i32,
        warnings_by_level: [u32; 5],
        active_cancel_tokens: i32,
        cancelled_count: i32,
        uptime_us: i64,
        cpu_features: u32,
    ) -> RuntimeResult<Self> {
        if active_context_count < 0
            || total_contexts_created < 0
            || total_warnings < 0
            || active_cancel_tokens < 0
            || cancelled_count < 0
            || uptime_us < 0
        {
            return Err(invalid_diagnostics("diagnostic snapshot counters must be non-negative"));
        }
        Ok(Self {
            timestamp_us,
            memory,
            active_context_count,
            total_contexts_created,
            total_warnings,
            warnings_by_level,
            active_cancel_tokens,
            cancelled_count,
            uptime_us,
            cpu_features,
        })
    }

    pub const fn timestamp_us(&self) -> i64 {
        self.timestamp_us
    }

    pub fn memory(&self) -> &FragmentationStats {
        &self.memory
    }

    pub const fn active_context_count(&self) -> i32 {
        self.active_context_count
    }

    pub const fn total_contexts_created(&self) -> i32 {
        self.total_contexts_created
    }

    pub const fn total_warnings(&self) -> i32 {
        self.total_warnings
    }

    pub const fn active_cancel_tokens(&self) -> i32 {
        self.active_cancel_tokens
    }

    pub const fn cancelled_count(&self) -> i32 {
        self.cancelled_count
    }

    pub const fn uptime_us(&self) -> i64 {
        self.uptime_us
    }

    pub const fn cpu_features(&self) -> u32 {
        self.cpu_features
    }

    pub fn warnings_by_level(&self) -> [u32; 5] {
        self.warnings_by_level
    }

    pub fn warning_count(&self, level: WarningLevel) -> u32 {
        self.warnings_by_level[level.as_index()]
    }
}
