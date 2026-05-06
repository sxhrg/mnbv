use std::collections::VecDeque;

use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

/// Bounded FIFO queue with explicit overflow diagnostics for Phase 1 plumbing.
#[derive(Clone, Debug)]
pub struct RingQueue<T> {
    storage: VecDeque<T>,
    capacity: usize,
}

impl<T> RingQueue<T> {
    pub fn new(capacity: usize) -> RuntimeResult<Self> {
        Self::with_capacity(capacity)
    }

    pub fn with_capacity(capacity: usize) -> RuntimeResult<Self> {
        if capacity == 0 {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "ring queue capacity must be non-zero")
                    .with_context("capacity", "0"),
            );
        }

        Ok(Self {
            storage: VecDeque::with_capacity(capacity),
            capacity,
        })
    }

    pub fn len(&self) -> usize {
        self.storage.len()
    }

    pub fn is_empty(&self) -> bool {
        self.storage.is_empty()
    }

    pub fn is_full(&self) -> bool {
        self.len() == self.capacity
    }

    pub fn capacity(&self) -> usize {
        self.capacity
    }

    pub fn push_back(&mut self, value: T) -> RuntimeResult<()> {
        if self.is_full() {
            return Err(
                RuntimeError::new(ErrorCode::InvalidState, "ring queue is full")
                    .with_context("capacity", self.capacity.to_string())
                    .with_context("len", self.len().to_string()),
            );
        }

        self.storage.push_back(value);
        Ok(())
    }

    pub fn pop_front(&mut self) -> Option<T> {
        self.storage.pop_front()
    }

    pub fn front(&self) -> Option<&T> {
        self.storage.front()
    }

    pub fn back(&self) -> Option<&T> {
        self.storage.back()
    }

    pub fn clear(&mut self) {
        self.storage.clear();
    }

    pub fn iter(&self) -> impl ExactSizeIterator<Item = &T> + DoubleEndedIterator + '_ {
        self.storage.iter()
    }
}
