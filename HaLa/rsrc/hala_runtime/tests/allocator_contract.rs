use hala_runtime::{
    AllocRequest, Allocation, AllocationOwnership, Allocator, ErrorCode, RuntimeError, SystemAllocator,
};
use std::ptr::NonNull;

struct AlwaysOomAllocator;

impl Allocator for AlwaysOomAllocator {
    fn allocate(&self, request: AllocRequest) -> hala_runtime::RuntimeResult<Allocation> {
        Err(
            RuntimeError::new(ErrorCode::OutOfMemory, "forced oom")
                .with_context("size", request.size().to_string())
                .with_context("align", request.align().to_string()),
        )
    }

    fn allocate_zeroed(&self, request: AllocRequest) -> hala_runtime::RuntimeResult<Allocation> {
        self.allocate(request)
    }

    fn reallocate(&self, _allocation: &mut Allocation, new_size: usize) -> hala_runtime::RuntimeResult<()> {
        Err(RuntimeError::new(ErrorCode::OutOfMemory, "forced oom").with_context("new_size", new_size.to_string()))
    }

    fn deallocate(&self, _allocation: Allocation) -> hala_runtime::RuntimeResult<()> {
        Ok(())
    }
}

#[test]
fn allocate_reallocate_and_deallocate_follow_contract() {
    let allocator = SystemAllocator;
    let request = AllocRequest::new(32, 64).expect("request should be valid");
    let mut allocation = allocator.allocate(request).expect("allocation should succeed");

    assert_eq!(allocation.size(), 32);
    assert_eq!(allocation.align(), 64);
    assert_eq!(allocation.ownership(), AllocationOwnership::Owned);
    assert_eq!((allocation.ptr().as_ptr() as usize) % 64, 0);

    allocator.reallocate(&mut allocation, 64).expect("reallocation should succeed");
    assert_eq!(allocation.size(), 64);
    assert_eq!(allocation.align(), 64);

    allocator.deallocate(allocation).expect("deallocation should succeed");
}

#[test]
fn zeroed_allocations_are_zero_initialized() {
    let allocator = SystemAllocator;
    let request = AllocRequest::zeroed(16, 64).expect("request should be valid");
    let allocation = allocator.allocate_zeroed(request).expect("zeroed allocation should succeed");

    let bytes = unsafe { std::slice::from_raw_parts(allocation.ptr().as_ptr(), allocation.size()) };
    assert!(bytes.iter().all(|value| *value == 0));

    allocator.deallocate(allocation).expect("deallocation should succeed");
}

#[test]
fn borrowed_allocations_cannot_be_reallocated_or_deallocated() {
    let allocator = SystemAllocator;
    let mut borrowed = Allocation::new_borrowed(NonNull::dangling(), 8, 8);

    let reallocate_error = allocator.reallocate(&mut borrowed, 16).expect_err("borrowed allocation must not reallocate");
    assert_eq!(reallocate_error.code(), ErrorCode::InvalidState);

    let borrowed = Allocation::new_borrowed(NonNull::dangling(), 8, 8);
    let deallocate_error = allocator.deallocate(borrowed).expect_err("borrowed allocation must not deallocate");
    assert_eq!(deallocate_error.code(), ErrorCode::InvalidState);
}

#[test]
fn oom_propagation_is_explicit() {
    let allocator = AlwaysOomAllocator;
    let request = AllocRequest::new(128, 64).expect("request should be valid");
    let error = allocator.allocate(request).expect_err("oom allocator must fail");

    assert_eq!(error.code(), ErrorCode::OutOfMemory);
    assert_eq!(error.context().get("size").map(String::as_str), Some("128"));
}

#[test]
fn invalid_alignment_is_rejected_explicitly() {
    let zero_align = AllocRequest::new(8, 0).expect_err("zero alignment must fail");
    assert_eq!(zero_align.code(), ErrorCode::UnsupportedAlignment);

    let wrong_abi_align = AllocRequest::new(8, 8).expect_err("non-ABI alignment must fail");
    assert_eq!(wrong_abi_align.code(), ErrorCode::UnsupportedAlignment);
    assert_eq!(
        wrong_abi_align.context().get("required_align").map(String::as_str),
        Some("64"),
    );

    let non_power_of_two = AllocRequest::new(8, 3).expect_err("non power-of-two alignment must fail");
    assert_eq!(non_power_of_two.code(), ErrorCode::UnsupportedAlignment);
}

#[test]
fn failed_reallocate_preserves_original_allocation() {
    let allocator = AlwaysOomAllocator;
    let mut allocation = Allocation::new_owned(NonNull::dangling(), 32, 64);
    let original_ptr = allocation.ptr();
    let original_size = allocation.size();

    let error = allocator.reallocate(&mut allocation, 64).expect_err("oom allocator must fail");

    assert_eq!(error.code(), ErrorCode::OutOfMemory);
    assert_eq!(allocation.ptr(), original_ptr);
    assert_eq!(allocation.size(), original_size);
}
