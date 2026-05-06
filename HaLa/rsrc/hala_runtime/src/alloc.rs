use crate::error::{ErrorCode, RuntimeError, RuntimeResult};
use std::alloc::{self, Layout};
use std::ptr::NonNull;

/// Phase 1 runtime ABI mirrors `csrc/include/hala_platform.h`.
pub const ABI_REQUIRED_ALIGNMENT: usize = 64;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct AllocRequest {
    size: usize,
    align: usize,
    zeroed: bool,
}

impl AllocRequest {
    pub fn new(size: usize, align: usize) -> RuntimeResult<Self> {
        Self::build(size, align, false)
    }

    pub fn zeroed(size: usize, align: usize) -> RuntimeResult<Self> {
        Self::build(size, align, true)
    }

    fn build(size: usize, align: usize, zeroed: bool) -> RuntimeResult<Self> {
        if size == 0 {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "allocation size must be greater than zero")
                    .with_context("size", size.to_string()),
            );
        }
        if align == 0 || !align.is_power_of_two() {
            return Err(
                RuntimeError::new(
                    ErrorCode::UnsupportedAlignment,
                    "alignment must be a non-zero power of two",
                )
                .with_context("align", align.to_string()),
            );
        }
        if align != ABI_REQUIRED_ALIGNMENT {
            return Err(
                RuntimeError::new(
                    ErrorCode::UnsupportedAlignment,
                    "alignment must match the Phase 1 ABI requirement",
                )
                .with_context("align", align.to_string())
                .with_context("required_align", ABI_REQUIRED_ALIGNMENT.to_string()),
            );
        }
        Ok(Self { size, align, zeroed })
    }

    pub fn size(&self) -> usize {
        self.size
    }

    pub fn align(&self) -> usize {
        self.align
    }

    pub fn zeroed_requested(&self) -> bool {
        self.zeroed
    }

    pub fn layout(&self) -> RuntimeResult<Layout> {
        Ok(Layout::from_size_align(self.size, self.align)?)
    }

    fn with_zeroed(mut self, zeroed: bool) -> Self {
        self.zeroed = zeroed;
        self
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AllocationOwnership {
    Owned,
    Borrowed,
}

#[derive(Debug)]
pub struct Allocation {
    ptr: NonNull<u8>,
    size: usize,
    align: usize,
    ownership: AllocationOwnership,
}

impl Allocation {
    pub fn new_owned(ptr: NonNull<u8>, size: usize, align: usize) -> Self {
        Self {
            ptr,
            size,
            align,
            ownership: AllocationOwnership::Owned,
        }
    }

    pub fn new_borrowed(ptr: NonNull<u8>, size: usize, align: usize) -> Self {
        Self {
            ptr,
            size,
            align,
            ownership: AllocationOwnership::Borrowed,
        }
    }

    pub fn ptr(&self) -> NonNull<u8> {
        self.ptr
    }

    pub fn size(&self) -> usize {
        self.size
    }

    pub fn align(&self) -> usize {
        self.align
    }

    pub fn ownership(&self) -> AllocationOwnership {
        self.ownership
    }

    pub fn layout(&self) -> RuntimeResult<Layout> {
        Ok(Layout::from_size_align(self.size, self.align)?)
    }
}

pub trait Allocator {
    fn allocate(&self, request: AllocRequest) -> RuntimeResult<Allocation>;
    fn allocate_zeroed(&self, request: AllocRequest) -> RuntimeResult<Allocation>;
    fn reallocate(&self, allocation: &mut Allocation, new_size: usize) -> RuntimeResult<()>;
    fn deallocate(&self, allocation: Allocation) -> RuntimeResult<()>;
}

#[derive(Debug, Default, Clone, Copy)]
pub struct SystemAllocator;

impl SystemAllocator {
    fn alloc_impl(&self, request: AllocRequest, force_zeroed: bool) -> RuntimeResult<Allocation> {
        let request = if force_zeroed && !request.zeroed_requested() {
            request.with_zeroed(true)
        } else {
            request
        };
        let layout = request.layout()?;
        let ptr = unsafe {
            if request.zeroed_requested() {
                alloc::alloc_zeroed(layout)
            } else {
                alloc::alloc(layout)
            }
        };
        let ptr = NonNull::new(ptr).ok_or_else(|| {
            RuntimeError::new(ErrorCode::OutOfMemory, "allocator returned null")
                .with_context("size", request.size().to_string())
                .with_context("align", request.align().to_string())
        })?;
        Ok(Allocation::new_owned(ptr, request.size(), request.align()))
    }
}

impl Allocator for SystemAllocator {
    fn allocate(&self, request: AllocRequest) -> RuntimeResult<Allocation> {
        self.alloc_impl(request, false)
    }

    fn allocate_zeroed(&self, request: AllocRequest) -> RuntimeResult<Allocation> {
        self.alloc_impl(request, true)
    }

    fn reallocate(&self, allocation: &mut Allocation, new_size: usize) -> RuntimeResult<()> {
        if allocation.ownership() != AllocationOwnership::Owned {
            return Err(RuntimeError::new(
                ErrorCode::InvalidState,
                "cannot reallocate borrowed allocation",
            ));
        }
        if new_size == 0 {
            return Err(RuntimeError::new(
                ErrorCode::InvalidArgument,
                "reallocation size must be greater than zero",
            ));
        }
        let old_layout = allocation.layout()?;
        let ptr = unsafe { alloc::realloc(allocation.ptr().as_ptr(), old_layout, new_size) };
        let ptr = NonNull::new(ptr).ok_or_else(|| {
            RuntimeError::new(ErrorCode::OutOfMemory, "reallocation failed")
                .with_context("old_size", allocation.size().to_string())
                .with_context("new_size", new_size.to_string())
                .with_context("align", allocation.align().to_string())
        })?;
        allocation.ptr = ptr;
        allocation.size = new_size;
        Ok(())
    }

    fn deallocate(&self, allocation: Allocation) -> RuntimeResult<()> {
        if allocation.ownership() != AllocationOwnership::Owned {
            return Err(RuntimeError::new(
                ErrorCode::InvalidState,
                "cannot deallocate borrowed allocation",
            ));
        }
        let layout = allocation.layout()?;
        unsafe {
            alloc::dealloc(allocation.ptr().as_ptr(), layout);
        }
        Ok(())
    }
}
