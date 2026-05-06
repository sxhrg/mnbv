use crate::error::{ErrorCode, RuntimeError, RuntimeResult};

fn invalid_transition(from: LifecycleState, to: LifecycleState) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidState, "invalid lifecycle transition")
        .with_context("from", from.as_str())
        .with_context("to", to.as_str())
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum LifecycleState {
    Created,
    Initializing,
    Ready,
    Suspended,
    Stopping,
    Stopped,
    Failed,
}

impl LifecycleState {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::Created => "created",
            Self::Initializing => "initializing",
            Self::Ready => "ready",
            Self::Suspended => "suspended",
            Self::Stopping => "stopping",
            Self::Stopped => "stopped",
            Self::Failed => "failed",
        }
    }
}

#[derive(Debug, Clone)]
pub struct LifecycleMachine {
    state: LifecycleState,
    revision: u64,
    last_failure: Option<ErrorCode>,
}

impl Default for LifecycleMachine {
    fn default() -> Self {
        Self::new()
    }
}

impl LifecycleMachine {
    pub const fn new() -> Self {
        Self {
            state: LifecycleState::Created,
            revision: 0,
            last_failure: None,
        }
    }

    pub const fn state(&self) -> LifecycleState {
        self.state
    }

    pub const fn revision(&self) -> u64 {
        self.revision
    }

    pub const fn last_failure(&self) -> Option<ErrorCode> {
        self.last_failure
    }

    pub fn can_transition(&self, next: LifecycleState) -> bool {
        if self.state == next {
            return true;
        }

        match (self.state, next) {
            (LifecycleState::Created, LifecycleState::Initializing | LifecycleState::Stopped) => true,
            (LifecycleState::Initializing, LifecycleState::Ready | LifecycleState::Stopping) => true,
            (LifecycleState::Ready, LifecycleState::Suspended | LifecycleState::Stopping) => true,
            (LifecycleState::Suspended, LifecycleState::Ready | LifecycleState::Stopping) => true,
            (LifecycleState::Stopping, LifecycleState::Stopped) => true,
            (LifecycleState::Stopped, LifecycleState::Initializing) => true,
            (LifecycleState::Failed, LifecycleState::Initializing | LifecycleState::Stopping | LifecycleState::Stopped) => true,
            (_, LifecycleState::Failed) => self.state != LifecycleState::Stopped,
            _ => false,
        }
    }

    pub fn transition(&mut self, next: LifecycleState) -> RuntimeResult<()> {
        if !self.can_transition(next) {
            return Err(invalid_transition(self.state, next));
        }
        if self.state == next {
            return Ok(());
        }

        self.state = next;
        self.revision += 1;
        if next != LifecycleState::Failed {
            self.last_failure = None;
        }
        Ok(())
    }

    pub fn fail(&mut self, code: ErrorCode) -> RuntimeResult<()> {
        if !self.can_transition(LifecycleState::Failed) {
            return Err(invalid_transition(self.state, LifecycleState::Failed));
        }
        if self.state != LifecycleState::Failed {
            self.revision += 1;
        }
        self.state = LifecycleState::Failed;
        self.last_failure = Some(code);
        Ok(())
    }
}
