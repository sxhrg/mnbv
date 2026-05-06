// hala_memory_rs.rs - High-Performance Memory Management in Rust
//
// Features:
// - Zero-copy memory management
// - Lock-free data structures
// - Async memory operations
// - Advanced object pooling

use std::alloc::{alloc, dealloc, Layout};
use std::ptr::{self, NonNull};
use std::sync::atomic::{AtomicU64, AtomicUsize, AtomicPtr, Ordering};
use std::sync::Arc;
use std::cell::UnsafeCell;
use std::marker::PhantomData;

// ================================================================
//  1. Lock-Free Object Pool
// ================================================================

const POOL_SLAB_SIZE: usize = 256;

struct PoolNode<T> {
    data: UnsafeCell<T>,
    next: AtomicPtr<PoolNode<T>>,
}

pub struct LockFreePool<T> {
    head: AtomicPtr<PoolNode<T>>,
    capacity: AtomicUsize,
    allocated: AtomicUsize,
    _marker: PhantomData<T>,
}

impl<T> LockFreePool<T> {
    pub fn new(initial_capacity: usize) -> Self {
        let pool = LockFreePool {
            head: AtomicPtr::new(ptr::null_mut()),
            capacity: AtomicUsize::new(0),
            allocated: AtomicUsize::new(0),
            _marker: PhantomData,
        };

        for _ in 0..initial_capacity {
            pool.expand();
        }

        pool
    }

    fn expand(&self) {
        unsafe {
            let layout = Layout::new::<PoolNode<T>>();
            let ptr = alloc(layout) as *mut PoolNode<T>;
            if ptr.is_null() {
                return;
            }

            ptr::write(ptr, PoolNode {
                data: UnsafeCell::new(std::mem::zeroed()),
                next: AtomicPtr::new(ptr::null_mut()),
            });

            loop {
                let head = self.head.load(Ordering::Acquire);
                (*ptr).next.store(head, Ordering::Release);
                if self.head.compare_exchange(
                    head,
                    ptr,
                    Ordering::Release,
                    Ordering::Acquire
                ).is_ok() {
                    self.capacity.fetch_add(1, Ordering::Relaxed);
                    break;
                }
            }
        }
    }

    pub fn acquire(&self) -> Option<PoolGuard<T>> {
        loop {
            let head = self.head.load(Ordering::Acquire);
            if head.is_null() {
                self.expand();
                continue;
            }

            unsafe {
                let next = (*head).next.load(Ordering::Acquire);
                if self.head.compare_exchange(
                    head,
                    next,
                    Ordering::Release,
                    Ordering::Acquire
                ).is_ok() {
                    self.allocated.fetch_add(1, Ordering::Relaxed);
                    return Some(PoolGuard {
                        node: NonNull::new_unchecked(head),
                        pool: self,
                    });
                }
            }
        }
    }

    fn release(&self, node: NonNull<PoolNode<T>>) {
        unsafe {
            loop {
                let head = self.head.load(Ordering::Acquire);
                node.as_ref().next.store(head, Ordering::Release);
                if self.head.compare_exchange(
                    head,
                    node.as_ptr(),
                    Ordering::Release,
                    Ordering::Acquire
                ).is_ok() {
                    self.allocated.fetch_sub(1, Ordering::Relaxed);
                    break;
                }
            }
        }
    }

    pub fn stats(&self) -> (usize, usize) {
        (self.capacity.load(Ordering::Relaxed),
         self.allocated.load(Ordering::Relaxed))
    }
}

impl<T> Drop for LockFreePool<T> {
    fn drop(&mut self) {
        unsafe {
            let mut current = self.head.load(Ordering::Acquire);
            while !current.is_null() {
                let next = (*current).next.load(Ordering::Acquire);
                let layout = Layout::new::<PoolNode<T>>();
                dealloc(current as *mut u8, layout);
                current = next;
            }
        }
    }
}

unsafe impl<T: Send> Send for LockFreePool<T> {}
unsafe impl<T: Send> Sync for LockFreePool<T> {}

pub struct PoolGuard<'a, T> {
    node: NonNull<PoolNode<T>>,
    pool: &'a LockFreePool<T>,
}

impl<'a, T> PoolGuard<'a, T> {
    pub fn get(&self) -> &T {
        unsafe { &*self.node.as_ref().data.get() }
    }

    pub fn get_mut(&mut self) -> &mut T {
        unsafe { &mut *self.node.as_ref().data.get() }
    }
}

impl<'a, T> Drop for PoolGuard<'a, T> {
    fn drop(&mut self) {
        self.pool.release(self.node);
    }
}

// ================================================================
//  2. Arena Allocator
// ================================================================

const ARENA_CHUNK_SIZE: usize = 64 * 1024;

struct ArenaChunk {
    data: NonNull<u8>,
    size: usize,
    used: AtomicUsize,
    next: AtomicPtr<ArenaChunk>,
}

impl ArenaChunk {
    fn new(size: usize) -> Option<Box<Self>> {
        unsafe {
            let layout = Layout::from_size_align_unchecked(size, 64);
            let ptr = alloc(layout);
            if ptr.is_null() {
                return None;
            }

            Some(Box::new(ArenaChunk {
                data: NonNull::new_unchecked(ptr),
                size,
                used: AtomicUsize::new(0),
                next: AtomicPtr::new(ptr::null_mut()),
            }))
        }
    }

    fn allocate(&self, size: usize, align: usize) -> Option<NonNull<u8>> {
        let mut current = self.used.load(Ordering::Relaxed);
        loop {
            let aligned = (current + align - 1) & !(align - 1);
            let new_used = aligned + size;

            if new_used > self.size {
                return None;
            }

            match self.used.compare_exchange(
                current,
                new_used,
                Ordering::Release,
                Ordering::Relaxed
            ) {
                Ok(_) => unsafe {
                    return Some(NonNull::new_unchecked(
                        self.data.as_ptr().add(aligned)
                    ));
                },
                Err(actual) => current = actual,
            }
        }
    }
}

impl Drop for ArenaChunk {
    fn drop(&mut self) {
        unsafe {
            let layout = Layout::from_size_align_unchecked(self.size, 64);
            dealloc(self.data.as_ptr(), layout);
        }
    }
}

pub struct Arena {
    current: AtomicPtr<ArenaChunk>,
    chunk_size: usize,
    total_allocated: AtomicUsize,
}

impl Arena {
    pub fn new() -> Self {
        Self::with_chunk_size(ARENA_CHUNK_SIZE)
    }

    pub fn with_chunk_size(chunk_size: usize) -> Self {
        let chunk = ArenaChunk::new(chunk_size).expect("Failed to allocate arena chunk");
        let chunk_ptr = Box::into_raw(chunk);

        Arena {
            current: AtomicPtr::new(chunk_ptr),
            chunk_size,
            total_allocated: AtomicUsize::new(0),
        }
    }

    pub fn allocate<T>(&self) -> Option<NonNull<T>> {
        self.allocate_bytes(std::mem::size_of::<T>(), std::mem::align_of::<T>())
            .map(|ptr| ptr.cast())
    }

    pub fn allocate_bytes(&self, size: usize, align: usize) -> Option<NonNull<u8>> {
        loop {
            let current = self.current.load(Ordering::Acquire);
            if current.is_null() {
                return None;
            }

            unsafe {
                if let Some(ptr) = (*current).allocate(size, align) {
                    self.total_allocated.fetch_add(size, Ordering::Relaxed);
                    return Some(ptr);
                }

                let chunk_size = self.chunk_size.max(size + align);
                let new_chunk = ArenaChunk::new(chunk_size)?;
                let new_chunk_ptr = Box::into_raw(new_chunk);
                (*new_chunk_ptr).next.store(current, Ordering::Release);

                if self.current.compare_exchange(
                    current,
                    new_chunk_ptr,
                    Ordering::Release,
                    Ordering::Acquire
                ).is_err() {
                    Box::from_raw(new_chunk_ptr);
                }
            }
        }
    }

    pub fn reset(&self) {
        unsafe {
            let mut current = self.current.load(Ordering::Acquire);
            while !current.is_null() {
                (*current).used.store(0, Ordering::Release);
                current = (*current).next.load(Ordering::Acquire);
            }
        }
        self.total_allocated.store(0, Ordering::Release);
    }

    pub fn total_allocated(&self) -> usize {
        self.total_allocated.load(Ordering::Relaxed)
    }
}

impl Drop for Arena {
    fn drop(&mut self) {
        unsafe {
            let mut current = self.current.load(Ordering::Acquire);
            while !current.is_null() {
                let next = (*current).next.load(Ordering::Acquire);
                drop(Box::from_raw(current));
                current = next;
            }
        }
    }
}

unsafe impl Send for Arena {}
unsafe impl Sync for Arena {}

// ================================================================
//  3. Reference Counted Memory
// ================================================================

pub struct RefCounted<T> {
    inner: Arc<T>,
}

impl<T> RefCounted<T> {
    pub fn new(value: T) -> Self {
        RefCounted {
            inner: Arc::new(value),
        }
    }

    pub fn get(&self) -> &T {
        &self.inner
    }

    pub fn strong_count(&self) -> usize {
        Arc::strong_count(&self.inner)
    }

    pub fn weak_count(&self) -> usize {
        Arc::weak_count(&self.inner)
    }
}

impl<T> Clone for RefCounted<T> {
    fn clone(&self) -> Self {
        RefCounted {
            inner: Arc::clone(&self.inner),
        }
    }
}

// ================================================================
//  4. Memory Statistics
// ================================================================

pub struct MemoryStats {
    pub allocations: AtomicU64,
    pub deallocations: AtomicU64,
    pub bytes_allocated: AtomicU64,
    pub bytes_deallocated: AtomicU64,
    pub peak_usage: AtomicU64,
}

impl MemoryStats {
    pub fn new() -> Self {
        MemoryStats {
            allocations: AtomicU64::new(0),
            deallocations: AtomicU64::new(0),
            bytes_allocated: AtomicU64::new(0),
            bytes_deallocated: AtomicU64::new(0),
            peak_usage: AtomicU64::new(0),
        }
    }

    pub fn record_allocation(&self, size: u64) {
        self.allocations.fetch_add(1, Ordering::Relaxed);
        let current = self.bytes_allocated.fetch_add(size, Ordering::Relaxed) + size;

        let mut peak = self.peak_usage.load(Ordering::Relaxed);
        while current > peak {
            match self.peak_usage.compare_exchange(
                peak,
                current,
                Ordering::Release,
                Ordering::Relaxed
            ) {
                Ok(_) => break,
                Err(actual) => peak = actual,
            }
        }
    }

    pub fn record_deallocation(&self, size: u64) {
        self.deallocations.fetch_add(1, Ordering::Relaxed);
        self.bytes_deallocated.fetch_add(size, Ordering::Relaxed);
    }

    pub fn current_usage(&self) -> u64 {
        self.bytes_allocated.load(Ordering::Relaxed)
            .saturating_sub(self.bytes_deallocated.load(Ordering::Relaxed))
    }

    pub fn snapshot(&self) -> MemorySnapshot {
        MemorySnapshot {
            allocations: self.allocations.load(Ordering::Relaxed),
            deallocations: self.deallocations.load(Ordering::Relaxed),
            bytes_allocated: self.bytes_allocated.load(Ordering::Relaxed),
            bytes_deallocated: self.bytes_deallocated.load(Ordering::Relaxed),
            peak_usage: self.peak_usage.load(Ordering::Relaxed),
            current_usage: self.current_usage(),
        }
    }
}

#[derive(Debug, Clone, Copy)]
pub struct MemorySnapshot {
    pub allocations: u64,
    pub deallocations: u64,
    pub bytes_allocated: u64,
    pub bytes_deallocated: u64,
    pub peak_usage: u64,
    pub current_usage: u64,
}

// ================================================================
//  5. SIMD Memory Operations
// ================================================================

#[cfg(target_arch = "x86_64")]
use std::arch::x86_64::*;

pub fn memcpy_simd(dst: &mut [u8], src: &[u8]) {
    let len = dst.len().min(src.len());

    #[cfg(target_arch = "x86_64")]
    {
        if is_x86_feature_detected!("avx2") {
            unsafe { memcpy_avx2(dst.as_mut_ptr(), src.as_ptr(), len) };
            return;
        }
        if is_x86_feature_detected!("sse2") {
            unsafe { memcpy_sse2(dst.as_mut_ptr(), src.as_ptr(), len) };
            return;
        }
    }

    dst[..len].copy_from_slice(&src[..len]);
}

#[cfg(target_arch = "x86_64")]
#[target_feature(enable = "avx2")]
unsafe fn memcpy_avx2(dst: *mut u8, src: *const u8, len: usize) {
    let simd_len = len & !31;
    for i in (0..simd_len).step_by(32) {
        let data = _mm256_loadu_si256(src.add(i) as *const __m256i);
        _mm256_storeu_si256(dst.add(i) as *mut __m256i, data);
    }
    ptr::copy_nonoverlapping(src.add(simd_len), dst.add(simd_len), len - simd_len);
}

#[cfg(target_arch = "x86_64")]
#[target_feature(enable = "sse2")]
unsafe fn memcpy_sse2(dst: *mut u8, src: *const u8, len: usize) {
    let simd_len = len & !15;
    for i in (0..simd_len).step_by(16) {
        let data = _mm_loadu_si128(src.add(i) as *const __m128i);
        _mm_storeu_si128(dst.add(i) as *mut __m128i, data);
    }
    ptr::copy_nonoverlapping(src.add(simd_len), dst.add(simd_len), len - simd_len);
}

pub fn memset_simd(dst: &mut [u8], value: u8) {
    #[cfg(target_arch = "x86_64")]
    {
        if is_x86_feature_detected!("avx2") {
            unsafe { memset_avx2(dst.as_mut_ptr(), value, dst.len()) };
            return;
        }
        if is_x86_feature_detected!("sse2") {
            unsafe { memset_sse2(dst.as_mut_ptr(), value, dst.len()) };
            return;
        }
    }

    dst.fill(value);
}

#[cfg(target_arch = "x86_64")]
#[target_feature(enable = "avx2")]
unsafe fn memset_avx2(dst: *mut u8, value: u8, len: usize) {
    let val = _mm256_set1_epi8(value as i8);
    let simd_len = len & !31;
    for i in (0..simd_len).step_by(32) {
        _mm256_storeu_si256(dst.add(i) as *mut __m256i, val);
    }
    for i in simd_len..len {
        *dst.add(i) = value;
    }
}

#[cfg(target_arch = "x86_64")]
#[target_feature(enable = "sse2")]
unsafe fn memset_sse2(dst: *mut u8, value: u8, len: usize) {
    let val = _mm_set1_epi8(value as i8);
    let simd_len = len & !15;
    for i in (0..simd_len).step_by(16) {
        _mm_storeu_si128(dst.add(i) as *mut __m128i, val);
    }
    for i in simd_len..len {
        *dst.add(i) = value;
    }
}

// ================================================================
//  6. Tests
// ================================================================

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_lock_free_pool() {
        let pool = LockFreePool::<u64>::new(10);

        let mut guard = pool.acquire().unwrap();
        *guard.get_mut() = 42;
        assert_eq!(*guard.get(), 42);

        drop(guard);

        let (capacity, allocated) = pool.stats();
        assert!(capacity >= 10);
        assert_eq!(allocated, 0);
    }

    #[test]
    fn test_arena() {
        let arena = Arena::new();

        let ptr1 = arena.allocate::<u64>().unwrap();
        let ptr2 = arena.allocate::<u64>().unwrap();

        unsafe {
            *ptr1.as_ptr() = 100;
            *ptr2.as_ptr() = 200;

            assert_eq!(*ptr1.as_ptr(), 100);
            assert_eq!(*ptr2.as_ptr(), 200);
        }

        assert!(arena.total_allocated() >= 16);
    }

    #[test]
    fn test_ref_counted() {
        let rc1 = RefCounted::new(42);
        assert_eq!(rc1.strong_count(), 1);

        let rc2 = rc1.clone();
        assert_eq!(rc1.strong_count(), 2);
        assert_eq!(*rc2.get(), 42);

        drop(rc2);
        assert_eq!(rc1.strong_count(), 1);
    }

    #[test]
    fn test_memory_stats() {
        let stats = MemoryStats::new();

        stats.record_allocation(1024);
        stats.record_allocation(2048);

        assert_eq!(stats.allocations.load(Ordering::Relaxed), 2);
        assert_eq!(stats.current_usage(), 3072);

        stats.record_deallocation(1024);
        assert_eq!(stats.current_usage(), 2048);
    }

    #[test]
    fn test_simd_memcpy() {
        let src = vec![1u8; 1024];
        let mut dst = vec![0u8; 1024];

        memcpy_simd(&mut dst, &src);
        assert_eq!(dst, src);
    }

    #[test]
    fn test_simd_memset() {
        let mut buffer = vec![0u8; 1024];
        memset_simd(&mut buffer, 0xFF);

        assert!(buffer.iter().all(|&x| x == 0xFF));
    }
}
