use std::panic::{self, UnwindSafe};
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};

use crate::error::{normalize_panic, ErrorCode, RuntimeError, RuntimeResult};

fn cancelled_error(context: &'static str) -> RuntimeError {
    RuntimeError::new(ErrorCode::Cancelled, "execution cancelled cooperatively")
        .with_context("boundary", context)
}

#[derive(Clone, Debug, Default)]
pub struct CancellationToken {
    inner: Arc<AtomicBool>,
}

impl CancellationToken {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn cancel(&self) {
        self.inner.store(true, Ordering::SeqCst);
    }

    pub fn is_cancelled(&self) -> bool {
        self.inner.load(Ordering::SeqCst)
    }

    pub fn check_cancelled(&self) -> RuntimeResult<()> {
        if self.is_cancelled() {
            Err(cancelled_error("token"))
        } else {
            Ok(())
        }
    }

    pub fn check(&self) -> RuntimeResult<()> {
        self.check_cancelled()
    }
}

#[derive(Debug)]
pub enum TaskOutcome<T> {
    Success(T),
    Error(RuntimeError),
    Cancelled(RuntimeError),
    Fault(RuntimeError),
}

impl<T> TaskOutcome<T> {
    pub fn is_terminal(&self) -> bool {
        true
    }

    pub fn is_cancelled(&self) -> bool {
        matches!(self, Self::Cancelled(_))
    }

    pub fn is_fault(&self) -> bool {
        matches!(self, Self::Fault(_))
    }

    pub fn error_code(&self) -> Option<ErrorCode> {
        match self {
            Self::Success(_) => None,
            Self::Cancelled(error) | Self::Error(error) | Self::Fault(error) => Some(error.code()),
        }
    }
}

pub fn execute_task<T, F>(token: &CancellationToken, task: F) -> TaskOutcome<T>
where
    F: FnOnce(&CancellationToken) -> RuntimeResult<T> + UnwindSafe,
{
    if token.is_cancelled() {
        return TaskOutcome::Cancelled(cancelled_error("execute_task.preflight"));
    }

    match panic::catch_unwind(|| task(token)) {
        Ok(Ok(value)) => TaskOutcome::Success(value),
        Ok(Err(error)) if error.code() == ErrorCode::Cancelled => TaskOutcome::Cancelled(error),
        Ok(Err(error)) => TaskOutcome::Error(error),
        Err(payload) => TaskOutcome::Fault(normalize_panic(payload)),
    }
}
