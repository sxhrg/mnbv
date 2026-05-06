use std::array;
use std::mem::MaybeUninit;
use std::ops::{Deref, DerefMut};
use std::slice;

/// Inline-first sequence for tiny container payloads on hot paths.
///
/// This keeps the first `INLINE_CAP` items inside the struct and spills to
/// heap-backed storage only when the logical length grows past that threshold.
#[derive(Debug)]
pub struct SmallBuffer<T, const INLINE_CAP: usize> {
    inline: [MaybeUninit<T>; INLINE_CAP],
    inline_len: usize,
    spill: Option<Vec<T>>,
}

impl<T, const INLINE_CAP: usize> SmallBuffer<T, INLINE_CAP> {
    pub fn new() -> Self {
        Self {
            inline: array::from_fn(|_| MaybeUninit::uninit()),
            inline_len: 0,
            spill: None,
        }
    }

    pub fn len(&self) -> usize {
        self.spill
            .as_ref()
            .map_or(self.inline_len, |spill| spill.len())
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    pub fn is_inline(&self) -> bool {
        self.spill.is_none()
    }

    pub fn capacity(&self) -> usize {
        self.spill
            .as_ref()
            .map_or(INLINE_CAP, |spill| spill.capacity())
    }

    pub fn as_slice(&self) -> &[T] {
        if let Some(spill) = &self.spill {
            spill.as_slice()
        } else {
            unsafe { slice::from_raw_parts(self.inline.as_ptr().cast::<T>(), self.inline_len) }
        }
    }

    pub fn as_mut_slice(&mut self) -> &mut [T] {
        if let Some(spill) = &mut self.spill {
            spill.as_mut_slice()
        } else {
            unsafe { slice::from_raw_parts_mut(self.inline.as_mut_ptr().cast::<T>(), self.inline_len) }
        }
    }

    pub fn get(&self, index: usize) -> Option<&T> {
        self.as_slice().get(index)
    }

    pub fn get_mut(&mut self, index: usize) -> Option<&mut T> {
        self.as_mut_slice().get_mut(index)
    }

    pub fn push(&mut self, value: T) {
        if let Some(spill) = &mut self.spill {
            spill.push(value);
            return;
        }

        if self.inline_len < INLINE_CAP {
            self.inline[self.inline_len].write(value);
            self.inline_len += 1;
            return;
        }

        let mut spill = Vec::with_capacity(INLINE_CAP.max(1) * 2);
        for index in 0..self.inline_len {
            spill.push(unsafe { self.inline[index].assume_init_read() });
        }
        self.inline_len = 0;
        spill.push(value);
        self.spill = Some(spill);
    }

    pub fn pop(&mut self) -> Option<T> {
        if let Some(spill) = &mut self.spill {
            return spill.pop();
        }

        if self.inline_len == 0 {
            return None;
        }

        self.inline_len -= 1;
        Some(unsafe { self.inline[self.inline_len].assume_init_read() })
    }

    pub fn clear(&mut self) {
        if let Some(spill) = &mut self.spill {
            spill.clear();
            return;
        }

        while self.pop().is_some() {}
    }
}

impl<T, const INLINE_CAP: usize> Default for SmallBuffer<T, INLINE_CAP> {
    fn default() -> Self {
        Self::new()
    }
}

impl<T, const INLINE_CAP: usize> Deref for SmallBuffer<T, INLINE_CAP> {
    type Target = [T];

    fn deref(&self) -> &Self::Target {
        self.as_slice()
    }
}

impl<T, const INLINE_CAP: usize> DerefMut for SmallBuffer<T, INLINE_CAP> {
    fn deref_mut(&mut self) -> &mut Self::Target {
        self.as_mut_slice()
    }
}

impl<T, const INLINE_CAP: usize> Drop for SmallBuffer<T, INLINE_CAP> {
    fn drop(&mut self) {
        if self.spill.is_some() {
            return;
        }

        for index in 0..self.inline_len {
            unsafe {
                self.inline[index].assume_init_drop();
            }
        }
    }
}
