//! Read-only Topic 03 memory bridge helpers for the Phase 1 native surface.

use crate::ffi;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DeviceKind {
    Cpu,
    Cuda,
    DirectX,
    Vulkan,
    OpenCL,
    Unknown(i32),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DeviceMemType {
    Host,
    Pinned,
    Device,
    Managed,
    Staging,
    Unknown(i32),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DeviceRouteKind {
    HostNative,
    BackendNative,
    StagingFallback,
    Unknown(i32),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DeviceBufferCreatePolicy {
    Auto,
    RequireBackend,
    ForceStaging,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DeviceBufferSnapshot {
    pub buffer_id: u32,
    pub lease_id: u32,
    pub ref_count: u32,
    pub flags: u32,
    pub device_kind: DeviceKind,
    pub device_id: i32,
    pub memory_class: DeviceMemType,
    pub route_kind: DeviceRouteKind,
    pub size: usize,
    pub host_accessible: bool,
    pub cpu_fallback_active: bool,
    pub backend_name: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct DeviceLeaseSnapshot {
    pub pointer_addr: usize,
    pub size: usize,
    pub mem_type: DeviceMemType,
    pub device_id: i32,
    pub lease_id: u32,
    pub acquire_time: i64,
    pub is_active: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LeakEntrySnapshot {
    pub pointer_addr: usize,
    pub size: usize,
    pub file: String,
    pub line: i32,
    pub func: String,
    pub timestamp_us: i64,
    pub thread_id: u32,
}

#[derive(Clone, Debug, PartialEq)]
pub struct FragmentationStats {
    pub page_pool_total_pages: usize,
    pub page_pool_active_pages: usize,
    pub page_pool_cached_pages: usize,
    pub page_pool_total_bytes: usize,
    pub obj_pool_count: usize,
    pub obj_pool_total_objects: usize,
    pub obj_pool_active_objects: usize,
    pub obj_pool_total_bytes: usize,
    pub obj_pool_utilization: f64,
    pub lease_active_count: usize,
    pub lease_total_bytes: usize,
    pub leak_count: usize,
    pub leak_bytes: usize,
    pub global_alloc_count: i64,
    pub global_free_count: i64,
    pub global_bytes_current: i64,
    pub global_peak_bytes: i64,
    pub fragmentation_ratio: f64,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AllocatorStats {
    pub alloc_count: i64,
    pub free_count: i64,
    pub bytes_allocated: i64,
    pub peak_bytes: i64,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PagePoolConfig {
    pub page_size: usize,
    pub max_pages: usize,
    pub initial_pages: usize,
    pub use_large_pages: bool,
    pub zero_on_alloc: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ObjectPoolConfig {
    pub object_size: usize,
    pub alignment: usize,
    pub slab_capacity: usize,
    pub max_slabs: usize,
    pub zero_on_alloc: bool,
    pub name: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct PoolSnapshot {
    pub block_count: usize,
    pub block_size: usize,
    pub total_alloc: usize,
    pub total_used: usize,
    pub largest_block_size: usize,
    pub head_present: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ArenaSnapshot {
    pub block_count: usize,
    pub block_size: usize,
    pub total_alloc: usize,
    pub total_used: usize,
    pub largest_block_size: usize,
    pub head_present: bool,
}

impl AllocatorStats {
    pub fn is_empty(&self) -> bool {
        self.alloc_count == 0
            && self.free_count == 0
            && self.bytes_allocated == 0
            && self.peak_bytes == 0
    }

    pub fn outstanding_allocations(&self) -> i64 {
        self.alloc_count.saturating_sub(self.free_count)
    }
}

impl PagePoolConfig {
    pub fn uses_large_pages(&self) -> bool {
        self.use_large_pages
    }

    pub fn zeros_on_alloc(&self) -> bool {
        self.zero_on_alloc
    }
}

impl ObjectPoolConfig {
    pub fn zeros_on_alloc(&self) -> bool {
        self.zero_on_alloc
    }
}

impl PoolSnapshot {
    pub fn is_empty(&self) -> bool {
        self.block_count == 0
            && self.block_size == 0
            && self.total_alloc == 0
            && self.total_used == 0
            && self.largest_block_size == 0
            && !self.head_present
    }
}

impl ArenaSnapshot {
    pub fn is_empty(&self) -> bool {
        self.block_count == 0
            && self.block_size == 0
            && self.total_alloc == 0
            && self.total_used == 0
            && self.largest_block_size == 0
            && !self.head_present
    }
}

impl FragmentationStats {
    pub fn is_empty(&self) -> bool {
        self.page_pool_total_pages == 0
            && self.obj_pool_count == 0
            && self.lease_active_count == 0
            && self.leak_count == 0
            && self.global_bytes_current == 0
    }
}

impl DeviceKind {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Cpu => "cpu",
            Self::Cuda => "cuda",
            Self::DirectX => "directx",
            Self::Vulkan => "vulkan",
            Self::OpenCL => "opencl",
            Self::Unknown(_) => "unknown",
        }
    }

    pub(crate) fn to_raw(self) -> ffi::hala_device_kind_t {
        match self {
            Self::Cpu => ffi::HALA_DEVICE_CPU,
            Self::Cuda => ffi::HALA_DEVICE_CUDA,
            Self::DirectX => ffi::HALA_DEVICE_DIRECTX,
            Self::Vulkan => ffi::HALA_DEVICE_VULKAN,
            Self::OpenCL => ffi::HALA_DEVICE_OPENCL,
            Self::Unknown(value) => value,
        }
    }
}

impl DeviceMemType {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Host => "host",
            Self::Pinned => "pinned",
            Self::Device => "device",
            Self::Managed => "managed",
            Self::Staging => "staging",
            Self::Unknown(_) => "unknown",
        }
    }
}

impl DeviceRouteKind {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::HostNative => "host_native",
            Self::BackendNative => "backend_native",
            Self::StagingFallback => "staging_fallback",
            Self::Unknown(_) => "unknown",
        }
    }
}

impl DeviceBufferCreatePolicy {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Auto => "auto",
            Self::RequireBackend => "require_backend",
            Self::ForceStaging => "force_staging",
        }
    }

    pub(crate) fn to_raw(self) -> ffi::hala_device_buffer_policy_t {
        match self {
            Self::Auto => ffi::HALA_DEVICE_BUFFER_POLICY_AUTO,
            Self::RequireBackend => ffi::HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND,
            Self::ForceStaging => ffi::HALA_DEVICE_BUFFER_POLICY_FORCE_STAGING,
        }
    }
}

impl DeviceBufferSnapshot {
    pub fn has_flag(&self, flag: u32) -> bool {
        self.flags & flag != 0
    }

    pub fn is_host_accessible(&self) -> bool {
        self.host_accessible
    }

    pub fn uses_cpu_fallback(&self) -> bool {
        self.cpu_fallback_active
    }

    pub fn is_staging(&self) -> bool {
        self.memory_class == DeviceMemType::Staging || self.has_flag(ffi::HALA_BFLAG_STAGING)
    }

    pub fn has_host_visible_flag(&self) -> bool {
        self.has_flag(ffi::HALA_BFLAG_HOST_VISIBLE)
    }

    pub fn is_backend_native(&self) -> bool {
        self.route_kind == DeviceRouteKind::BackendNative
            || self.has_flag(ffi::HALA_BFLAG_BACKEND_NATIVE)
    }

    pub fn is_host_native(&self) -> bool {
        self.route_kind == DeviceRouteKind::HostNative
    }

    pub fn is_staging_fallback(&self) -> bool {
        self.route_kind == DeviceRouteKind::StagingFallback || self.uses_cpu_fallback()
    }
}

fn decode_device_kind(raw: i32) -> DeviceKind {
    match raw {
        ffi::HALA_DEVICE_CPU => DeviceKind::Cpu,
        ffi::HALA_DEVICE_CUDA => DeviceKind::Cuda,
        ffi::HALA_DEVICE_DIRECTX => DeviceKind::DirectX,
        ffi::HALA_DEVICE_VULKAN => DeviceKind::Vulkan,
        ffi::HALA_DEVICE_OPENCL => DeviceKind::OpenCL,
        value => DeviceKind::Unknown(value),
    }
}

fn decode_device_mem_type(raw: i32) -> DeviceMemType {
    match raw {
        ffi::HALA_DEV_MEM_HOST => DeviceMemType::Host,
        ffi::HALA_DEV_MEM_PINNED => DeviceMemType::Pinned,
        ffi::HALA_DEV_MEM_DEVICE => DeviceMemType::Device,
        ffi::HALA_DEV_MEM_MANAGED => DeviceMemType::Managed,
        ffi::HALA_DEV_MEM_STAGING => DeviceMemType::Staging,
        value => DeviceMemType::Unknown(value),
    }
}

fn decode_device_route_kind(raw: i32) -> DeviceRouteKind {
    match raw {
        ffi::HALA_DEVICE_ROUTE_HOST_NATIVE => DeviceRouteKind::HostNative,
        ffi::HALA_DEVICE_ROUTE_BACKEND_NATIVE => DeviceRouteKind::BackendNative,
        ffi::HALA_DEVICE_ROUTE_STAGING_FALLBACK => DeviceRouteKind::StagingFallback,
        value => DeviceRouteKind::Unknown(value),
    }
}

pub fn device_buffer_snapshot_from_raw(
    raw: &ffi::hala_device_buffer_desc_t,
) -> DeviceBufferSnapshot {
    let backend_name = if raw.backend_name.is_null() {
        String::new()
    } else {
        unsafe { std::ffi::CStr::from_ptr(raw.backend_name) }
            .to_string_lossy()
            .into_owned()
    };
    DeviceBufferSnapshot {
        buffer_id: raw.buffer_id,
        lease_id: raw.lease_id,
        ref_count: raw.ref_count,
        flags: raw.flags,
        device_kind: decode_device_kind(raw.device_kind),
        device_id: raw.device_id,
        memory_class: decode_device_mem_type(raw.mem_type),
        route_kind: decode_device_route_kind(raw.route_kind),
        size: raw.size,
        host_accessible: raw.host_accessible != 0,
        cpu_fallback_active: raw.cpu_fallback_active != 0,
        backend_name,
    }
}

pub fn device_lease_snapshot_from_raw(raw: &ffi::hala_device_lease_t) -> DeviceLeaseSnapshot {
    DeviceLeaseSnapshot {
        pointer_addr: raw.ptr as usize,
        size: raw.size,
        mem_type: decode_device_mem_type(raw.mem_type),
        device_id: raw.device_id,
        lease_id: raw.lease_id,
        acquire_time: raw.acquire_time,
        is_active: raw.is_active,
    }
}

pub fn leak_entry_snapshot_from_raw(raw: &ffi::hala_leak_entry_t) -> LeakEntrySnapshot {
    let file = if raw.file.is_null() {
        String::new()
    } else {
        unsafe { std::ffi::CStr::from_ptr(raw.file) }
            .to_string_lossy()
            .into_owned()
    };
    let func = if raw.func.is_null() {
        String::new()
    } else {
        unsafe { std::ffi::CStr::from_ptr(raw.func) }
            .to_string_lossy()
            .into_owned()
    };
    LeakEntrySnapshot {
        pointer_addr: raw.ptr as usize,
        size: raw.size,
        file,
        line: raw.line,
        func,
        timestamp_us: raw.timestamp_us,
        thread_id: raw.thread_id,
    }
}

pub fn fragmentation_stats_from_raw(raw: &ffi::hala_frag_stats_t) -> FragmentationStats {
    FragmentationStats {
        page_pool_total_pages: raw.page_pool_total_pages,
        page_pool_active_pages: raw.page_pool_active_pages,
        page_pool_cached_pages: raw.page_pool_cached_pages,
        page_pool_total_bytes: raw.page_pool_total_bytes,
        obj_pool_count: raw.obj_pool_count,
        obj_pool_total_objects: raw.obj_pool_total_objects,
        obj_pool_active_objects: raw.obj_pool_active_objects,
        obj_pool_total_bytes: raw.obj_pool_total_bytes,
        obj_pool_utilization: raw.obj_pool_utilization,
        lease_active_count: raw.lease_active_count,
        lease_total_bytes: raw.lease_total_bytes,
        leak_count: raw.leak_count,
        leak_bytes: raw.leak_bytes,
        global_alloc_count: raw.global_alloc_count,
        global_free_count: raw.global_free_count,
        global_bytes_current: raw.global_bytes_current,
        global_peak_bytes: raw.global_peak_bytes,
        fragmentation_ratio: raw.fragmentation_ratio,
    }
}

pub fn allocator_stats_from_raw(raw: &ffi::hala_mem_stats_t) -> AllocatorStats {
    AllocatorStats {
        alloc_count: raw.alloc_count,
        free_count: raw.free_count,
        bytes_allocated: raw.bytes_allocated,
        peak_bytes: raw.peak_bytes,
    }
}

pub fn page_pool_config_from_raw(raw: &ffi::hala_page_pool_config_t) -> PagePoolConfig {
    PagePoolConfig {
        page_size: raw.page_size,
        max_pages: raw.max_pages,
        initial_pages: raw.initial_pages,
        use_large_pages: raw.use_large_pages,
        zero_on_alloc: raw.zero_on_alloc,
    }
}

pub fn object_pool_config_from_raw(raw: &ffi::hala_obj_pool_config_t) -> ObjectPoolConfig {
    let name = if raw.name.is_null() {
        String::new()
    } else {
        unsafe { std::ffi::CStr::from_ptr(raw.name) }
            .to_string_lossy()
            .into_owned()
    };
    ObjectPoolConfig {
        object_size: raw.object_size,
        alignment: raw.alignment,
        slab_capacity: raw.slab_capacity,
        max_slabs: raw.max_slabs,
        zero_on_alloc: raw.zero_on_alloc,
        name,
    }
}

fn pool_block_chain_metrics(head: *mut ffi::hala_pool_block_t) -> (usize, usize) {
    let mut count = 0usize;
    let mut largest_block_size = 0usize;
    let mut current = head;
    let mut visited = std::collections::BTreeSet::new();

    while !current.is_null() && count < 4096 {
        let address = current as usize;
        if !visited.insert(address) {
            break;
        }
        let block = unsafe { &*current };
        count += 1;
        largest_block_size = largest_block_size.max(block.size);
        current = block.next;
    }

    (count, largest_block_size)
}

pub fn pool_snapshot_from_raw(raw: &ffi::hala_pool_t) -> PoolSnapshot {
    let (block_count, largest_block_size) = pool_block_chain_metrics(raw.head);
    PoolSnapshot {
        block_count,
        block_size: raw.block_size,
        total_alloc: raw.total_alloc,
        total_used: raw.total_used,
        largest_block_size,
        head_present: !raw.head.is_null(),
    }
}

pub fn arena_snapshot_from_raw(raw: &ffi::hala_arena_t) -> ArenaSnapshot {
    let (block_count, largest_block_size) = pool_block_chain_metrics(raw.head);
    ArenaSnapshot {
        block_count,
        block_size: raw.block_size,
        total_alloc: raw.total_alloc,
        total_used: raw.total_used,
        largest_block_size,
        head_present: !raw.head.is_null(),
    }
}

pub fn capture_allocator_stats() -> AllocatorStats {
    let raw = unsafe { ffi::hala_mem_get_stats() };
    allocator_stats_from_raw(&raw)
}

pub fn page_pool_default_config() -> PagePoolConfig {
    let raw = unsafe { ffi::hala_page_pool_config_default() };
    page_pool_config_from_raw(&raw)
}

pub fn reset_allocator_stats() {
    unsafe { ffi::hala_mem_reset_stats() };
}

pub fn capture_global_fragmentation_stats() -> FragmentationStats {
    let mut raw = ffi::hala_frag_stats_t::default();
    unsafe { ffi::hala_mempool_capture_global_stats(&mut raw) };
    fragmentation_stats_from_raw(&raw)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lease_snapshot_preserves_device_semantics() {
        let raw = ffi::hala_device_lease_t {
            ptr: 0x1234usize as *mut libc::c_void,
            size: 512,
            mem_type: ffi::HALA_DEV_MEM_STAGING,
            device_id: 3,
            lease_id: 11,
            acquire_time: 99,
            is_active: true,
        };

        let snapshot = device_lease_snapshot_from_raw(&raw);
        assert_eq!(snapshot.pointer_addr, 0x1234usize);
        assert_eq!(snapshot.mem_type, DeviceMemType::Staging);
        assert_eq!(snapshot.device_id, 3);
        assert!(snapshot.is_active);
    }

    #[test]
    fn device_buffer_snapshot_preserves_host_buffer_metadata() {
        let raw = ffi::hala_device_buffer_desc_t {
            buffer_id: 5,
            lease_id: 8,
            ref_count: 1,
            flags: ffi::HALA_BFLAG_HOST_VISIBLE,
            device_kind: ffi::HALA_DEVICE_CPU,
            device_id: -1,
            mem_type: ffi::HALA_DEV_MEM_HOST,
            route_kind: ffi::HALA_DEVICE_ROUTE_HOST_NATIVE,
            size: 4096,
            host_accessible: 1,
            cpu_fallback_active: 0,
            backend_name: b"cpu-host\0".as_ptr().cast(),
        };

        let snapshot = device_buffer_snapshot_from_raw(&raw);
        assert_eq!(snapshot.device_kind, DeviceKind::Cpu);
        assert_eq!(snapshot.memory_class, DeviceMemType::Host);
        assert_eq!(snapshot.route_kind, DeviceRouteKind::HostNative);
        assert_eq!(snapshot.backend_name, "cpu-host");
        assert_eq!(snapshot.size, 4096);
        assert!(snapshot.is_host_accessible());
        assert!(!snapshot.uses_cpu_fallback());
        assert!(snapshot.is_host_native());
    }

    #[test]
    fn device_buffer_snapshot_preserves_staging_fallback_metadata() {
        let raw = ffi::hala_device_buffer_desc_t {
            buffer_id: 13,
            lease_id: 21,
            ref_count: 2,
            flags: ffi::HALA_BFLAG_STAGING
                | ffi::HALA_BFLAG_CPU_FALLBACK
                | ffi::HALA_BFLAG_HOST_VISIBLE,
            device_kind: ffi::HALA_DEVICE_CUDA,
            device_id: 0,
            mem_type: ffi::HALA_DEV_MEM_STAGING,
            route_kind: ffi::HALA_DEVICE_ROUTE_STAGING_FALLBACK,
            size: 8192,
            host_accessible: 1,
            cpu_fallback_active: 1,
            backend_name: b"host-staging-fallback\0".as_ptr().cast(),
        };

        let snapshot = device_buffer_snapshot_from_raw(&raw);
        assert_eq!(snapshot.device_kind, DeviceKind::Cuda);
        assert_eq!(snapshot.memory_class, DeviceMemType::Staging);
        assert_eq!(snapshot.route_kind, DeviceRouteKind::StagingFallback);
        assert_eq!(snapshot.backend_name, "host-staging-fallback");
        assert!(snapshot.has_flag(ffi::HALA_BFLAG_STAGING));
        assert!(snapshot.has_flag(ffi::HALA_BFLAG_CPU_FALLBACK));
        assert!(snapshot.uses_cpu_fallback());
        assert!(snapshot.is_staging_fallback());
        assert_eq!(snapshot.memory_class.as_str(), "staging");
    }

    #[test]
    fn leak_entry_snapshot_preserves_source_location_fields() {
        let file = std::ffi::CString::new("csrc/tests/test_mempool.c").unwrap();
        let func = std::ffi::CString::new("leak_tracker_records_and_clears_entries").unwrap();
        let raw = ffi::hala_leak_entry_t {
            ptr: 0x3300usize as *mut libc::c_void,
            size: 96,
            file: file.as_ptr(),
            line: 211,
            func: func.as_ptr(),
            timestamp_us: 4567,
            thread_id: 19,
        };

        let snapshot = leak_entry_snapshot_from_raw(&raw);
        assert_eq!(snapshot.pointer_addr, 0x3300usize);
        assert_eq!(snapshot.size, 96);
        assert_eq!(snapshot.file, "csrc/tests/test_mempool.c");
        assert_eq!(snapshot.func, "leak_tracker_records_and_clears_entries");
        assert_eq!(snapshot.line, 211);
        assert_eq!(snapshot.thread_id, 19);
    }

    #[test]
    fn fragmentation_stats_snapshot_preserves_topic03_formal_fields() {
        let raw = ffi::hala_frag_stats_t {
            page_pool_total_pages: 4,
            page_pool_active_pages: 2,
            page_pool_cached_pages: 2,
            page_pool_total_bytes: 8192,
            obj_pool_count: 1,
            obj_pool_total_objects: 8,
            obj_pool_active_objects: 3,
            obj_pool_total_bytes: 512,
            obj_pool_utilization: 0.375,
            lease_active_count: 2,
            lease_total_bytes: 640,
            leak_count: 1,
            leak_bytes: 96,
            global_alloc_count: 9,
            global_free_count: 7,
            global_bytes_current: 128,
            global_peak_bytes: 640,
            fragmentation_ratio: 0.625,
        };

        let snapshot = fragmentation_stats_from_raw(&raw);
        assert_eq!(snapshot.page_pool_total_pages, 4);
        assert_eq!(snapshot.obj_pool_active_objects, 3);
        assert_eq!(snapshot.leak_bytes, 96);
        assert_eq!(snapshot.fragmentation_ratio, 0.625);
        assert!(!snapshot.is_empty());
    }

    #[test]
    fn allocator_stats_snapshot_preserves_global_allocator_fields() {
        let raw = ffi::hala_mem_stats_t {
            alloc_count: 11,
            free_count: 7,
            bytes_allocated: 160,
            peak_bytes: 288,
        };

        let snapshot = allocator_stats_from_raw(&raw);
        assert_eq!(snapshot.alloc_count, 11);
        assert_eq!(snapshot.free_count, 7);
        assert_eq!(snapshot.bytes_allocated, 160);
        assert_eq!(snapshot.peak_bytes, 288);
        assert_eq!(snapshot.outstanding_allocations(), 4);
        assert!(!snapshot.is_empty());
    }

    #[test]
    fn page_pool_config_snapshot_preserves_default_fields() {
        let raw = ffi::hala_page_pool_config_t {
            page_size: 2 * 1024 * 1024,
            max_pages: 256,
            initial_pages: 2,
            use_large_pages: true,
            zero_on_alloc: false,
        };

        let snapshot = page_pool_config_from_raw(&raw);
        assert_eq!(snapshot.page_size, 2 * 1024 * 1024);
        assert_eq!(snapshot.max_pages, 256);
        assert_eq!(snapshot.initial_pages, 2);
        assert!(snapshot.uses_large_pages());
        assert!(!snapshot.zeros_on_alloc());
    }

    #[test]
    fn object_pool_config_snapshot_preserves_name_and_geometry() {
        let name = std::ffi::CString::new("topic03.registry").unwrap();
        let raw = ffi::hala_obj_pool_config_t {
            object_size: 64,
            alignment: 64,
            slab_capacity: 128,
            max_slabs: 4,
            zero_on_alloc: true,
            name: name.as_ptr(),
        };

        let snapshot = object_pool_config_from_raw(&raw);
        assert_eq!(snapshot.object_size, 64);
        assert_eq!(snapshot.alignment, 64);
        assert_eq!(snapshot.slab_capacity, 128);
        assert_eq!(snapshot.max_slabs, 4);
        assert!(snapshot.zeros_on_alloc());
        assert_eq!(snapshot.name, "topic03.registry");
    }

    #[test]
    fn pool_snapshot_preserves_block_chain_metrics() {
        let mut second = ffi::hala_pool_block_t {
            data: 0x2000usize as *mut libc::c_void,
            size: 96,
            used: 64,
            next: std::ptr::null_mut(),
        };
        let mut first = ffi::hala_pool_block_t {
            data: 0x1000usize as *mut libc::c_void,
            size: 128,
            used: 96,
            next: &mut second,
        };
        let raw = ffi::hala_pool_t {
            head: &mut first,
            block_size: 256,
            total_alloc: 224,
            total_used: 160,
        };

        let snapshot = pool_snapshot_from_raw(&raw);
        assert_eq!(snapshot.block_count, 2);
        assert_eq!(snapshot.block_size, 256);
        assert_eq!(snapshot.total_alloc, 224);
        assert_eq!(snapshot.total_used, 160);
        assert_eq!(snapshot.largest_block_size, 128);
        assert!(snapshot.head_present);
        assert!(!snapshot.is_empty());
    }

    #[test]
    fn arena_snapshot_reuses_pool_layout_contract() {
        let raw = ffi::hala_arena_t {
            head: std::ptr::null_mut(),
            block_size: 1024,
            total_alloc: 0,
            total_used: 0,
        };

        let snapshot = arena_snapshot_from_raw(&raw);
        assert_eq!(snapshot.block_count, 0);
        assert_eq!(snapshot.block_size, 1024);
        assert_eq!(snapshot.largest_block_size, 0);
        assert!(!snapshot.head_present);
    }
}
