use crate::error::{ErrorCode, RuntimeError, RuntimeResult};

const DEFAULT_PAGE_SIZE: usize = 2 * 1024 * 1024;
const DEFAULT_MAX_PAGES: usize = 256;

fn invalid_memory(message: impl Into<String>) -> RuntimeError {
    RuntimeError::new(ErrorCode::InvalidArgument, message).with_context("component", "memory")
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum DeviceMemoryType {
    Host,
    Pinned,
    Device,
    Managed,
    Staging,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum MemoryPoolAsset {
    PagePool,
    ObjectPool,
    DeviceLease,
    LeakTracker,
    FragmentationStats,
}

impl MemoryPoolAsset {
    pub const fn as_str(self) -> &'static str {
        match self {
            Self::PagePool => "page_pool",
            Self::ObjectPool => "object_pool",
            Self::DeviceLease => "device_lease",
            Self::LeakTracker => "leak_tracker",
            Self::FragmentationStats => "fragmentation_stats",
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PagePoolConfig {
    page_size: usize,
    max_pages: usize,
    initial_pages: usize,
    use_large_pages: bool,
    zero_on_alloc: bool,
}

impl Default for PagePoolConfig {
    fn default() -> Self {
        Self {
            page_size: DEFAULT_PAGE_SIZE,
            max_pages: DEFAULT_MAX_PAGES,
            initial_pages: 0,
            use_large_pages: false,
            zero_on_alloc: false,
        }
    }
}

impl PagePoolConfig {
    pub fn new(
        page_size: usize,
        max_pages: usize,
        initial_pages: usize,
        use_large_pages: bool,
        zero_on_alloc: bool,
    ) -> RuntimeResult<Self> {
        if page_size == 0 {
            return Err(invalid_memory("page size must be greater than zero")
                .with_context("asset", MemoryPoolAsset::PagePool.as_str()));
        }
        if max_pages > 0 && initial_pages > max_pages {
            return Err(invalid_memory("initial page count must not exceed max pages")
                .with_context("asset", MemoryPoolAsset::PagePool.as_str())
                .with_context("initial_pages", initial_pages.to_string())
                .with_context("max_pages", max_pages.to_string()));
        }
        Ok(Self {
            page_size,
            max_pages,
            initial_pages,
            use_large_pages,
            zero_on_alloc,
        })
    }

    pub const fn page_size(&self) -> usize {
        self.page_size
    }

    pub const fn max_pages(&self) -> usize {
        self.max_pages
    }

    pub const fn initial_pages(&self) -> usize {
        self.initial_pages
    }

    pub const fn use_large_pages(&self) -> bool {
        self.use_large_pages
    }

    pub const fn zero_on_alloc(&self) -> bool {
        self.zero_on_alloc
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PagePoolStats {
    page_size: usize,
    total_pages: usize,
    active_pages: usize,
    cached_pages: usize,
}

impl PagePoolStats {
    pub fn new(
        page_size: usize,
        total_pages: usize,
        active_pages: usize,
        cached_pages: usize,
    ) -> RuntimeResult<Self> {
        if page_size == 0 {
            return Err(invalid_memory("page size must be greater than zero")
                .with_context("asset", MemoryPoolAsset::PagePool.as_str()));
        }
        if active_pages + cached_pages > total_pages {
            return Err(invalid_memory("active plus cached pages must not exceed total pages")
                .with_context("asset", MemoryPoolAsset::PagePool.as_str())
                .with_context("total_pages", total_pages.to_string())
                .with_context("active_pages", active_pages.to_string())
                .with_context("cached_pages", cached_pages.to_string()));
        }
        Ok(Self {
            page_size,
            total_pages,
            active_pages,
            cached_pages,
        })
    }

    pub const fn page_size(&self) -> usize {
        self.page_size
    }

    pub const fn total_pages(&self) -> usize {
        self.total_pages
    }

    pub const fn active_pages(&self) -> usize {
        self.active_pages
    }

    pub const fn cached_pages(&self) -> usize {
        self.cached_pages
    }

    pub fn total_bytes(&self) -> RuntimeResult<usize> {
        self.total_pages
            .checked_mul(self.page_size)
            .ok_or_else(|| invalid_memory("page pool byte count overflow"))
    }

    pub fn active_bytes(&self) -> RuntimeResult<usize> {
        self.active_pages
            .checked_mul(self.page_size)
            .ok_or_else(|| invalid_memory("page pool active byte count overflow"))
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ObjectPoolConfig {
    object_size: usize,
    alignment: usize,
    slab_capacity: usize,
    max_slabs: usize,
    zero_on_alloc: bool,
    name: String,
}

impl ObjectPoolConfig {
    pub fn new(
        object_size: usize,
        alignment: usize,
        slab_capacity: usize,
        max_slabs: usize,
        zero_on_alloc: bool,
        name: impl Into<String>,
    ) -> RuntimeResult<Self> {
        let name = name.into();
        if object_size == 0 {
            return Err(invalid_memory("object size must be greater than zero")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str()));
        }
        if alignment == 0 || (alignment & (alignment - 1)) != 0 {
            return Err(invalid_memory("alignment must be a non-zero power of two")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str())
                .with_context("alignment", alignment.to_string()));
        }
        if slab_capacity == 0 {
            return Err(invalid_memory("slab capacity must be greater than zero")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str()));
        }
        if name.trim().is_empty() {
            return Err(invalid_memory("object pool name must not be empty")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str()));
        }
        Ok(Self {
            object_size,
            alignment,
            slab_capacity,
            max_slabs,
            zero_on_alloc,
            name,
        })
    }

    pub const fn object_size(&self) -> usize {
        self.object_size
    }

    pub const fn alignment(&self) -> usize {
        self.alignment
    }

    pub const fn slab_capacity(&self) -> usize {
        self.slab_capacity
    }

    pub const fn max_slabs(&self) -> usize {
        self.max_slabs
    }

    pub const fn zero_on_alloc(&self) -> bool {
        self.zero_on_alloc
    }

    pub fn name(&self) -> &str {
        self.name.as_str()
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ObjectPoolStats {
    name: String,
    object_size: usize,
    total_objects: usize,
    active_objects: usize,
}

impl ObjectPoolStats {
    pub fn new(
        name: impl Into<String>,
        object_size: usize,
        total_objects: usize,
        active_objects: usize,
    ) -> RuntimeResult<Self> {
        let name = name.into();
        if name.trim().is_empty() {
            return Err(invalid_memory("object pool stats name must not be empty")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str()));
        }
        if object_size == 0 {
            return Err(invalid_memory("object size must be greater than zero")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str()));
        }
        if active_objects > total_objects {
            return Err(invalid_memory("active objects must not exceed total objects")
                .with_context("asset", MemoryPoolAsset::ObjectPool.as_str())
                .with_context("total_objects", total_objects.to_string())
                .with_context("active_objects", active_objects.to_string()));
        }
        Ok(Self {
            name,
            object_size,
            total_objects,
            active_objects,
        })
    }

    pub fn name(&self) -> &str {
        self.name.as_str()
    }

    pub const fn object_size(&self) -> usize {
        self.object_size
    }

    pub const fn total_objects(&self) -> usize {
        self.total_objects
    }

    pub const fn active_objects(&self) -> usize {
        self.active_objects
    }

    pub fn total_bytes(&self) -> RuntimeResult<usize> {
        self.total_objects
            .checked_mul(self.object_size)
            .ok_or_else(|| invalid_memory("object pool byte count overflow"))
    }

    pub fn active_bytes(&self) -> RuntimeResult<usize> {
        self.active_objects
            .checked_mul(self.object_size)
            .ok_or_else(|| invalid_memory("object pool active byte count overflow"))
    }

    pub fn utilization(&self) -> f64 {
        if self.total_objects == 0 {
            0.0
        } else {
            self.active_objects as f64 / self.total_objects as f64
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DeviceLeaseRecord {
    lease_id: u32,
    size: usize,
    mem_type: DeviceMemoryType,
    device_id: i32,
    acquire_time_us: i64,
    active: bool,
}

impl DeviceLeaseRecord {
    pub fn new(
        lease_id: u32,
        size: usize,
        mem_type: DeviceMemoryType,
        device_id: i32,
        acquire_time_us: i64,
        active: bool,
    ) -> RuntimeResult<Self> {
        if active && lease_id == 0 {
            return Err(invalid_memory("active leases must use a non-zero lease id")
                .with_context("asset", MemoryPoolAsset::DeviceLease.as_str()));
        }
        if size == 0 {
            return Err(invalid_memory("lease size must be greater than zero")
                .with_context("asset", MemoryPoolAsset::DeviceLease.as_str()));
        }
        Ok(Self {
            lease_id,
            size,
            mem_type,
            device_id,
            acquire_time_us,
            active,
        })
    }

    pub const fn lease_id(&self) -> u32 {
        self.lease_id
    }

    pub const fn size(&self) -> usize {
        self.size
    }

    pub const fn mem_type(&self) -> DeviceMemoryType {
        self.mem_type
    }

    pub const fn device_id(&self) -> i32 {
        self.device_id
    }

    pub const fn acquire_time_us(&self) -> i64 {
        self.acquire_time_us
    }

    pub const fn active(&self) -> bool {
        self.active
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct LeakRecord {
    size: usize,
    file: String,
    line: u32,
    func: String,
    timestamp_us: i64,
    thread_id: u32,
    pointer_label: Option<String>,
}

impl LeakRecord {
    pub fn new(
        size: usize,
        file: impl Into<String>,
        line: u32,
        func: impl Into<String>,
        timestamp_us: i64,
        thread_id: u32,
        pointer_label: Option<String>,
    ) -> RuntimeResult<Self> {
        let file = file.into();
        let func = func.into();
        if size == 0 {
            return Err(invalid_memory("leak record size must be greater than zero")
                .with_context("asset", MemoryPoolAsset::LeakTracker.as_str()));
        }
        if file.trim().is_empty() || func.trim().is_empty() {
            return Err(invalid_memory("leak record must include file and function")
                .with_context("asset", MemoryPoolAsset::LeakTracker.as_str()));
        }
        Ok(Self {
            size,
            file,
            line,
            func,
            timestamp_us,
            thread_id,
            pointer_label,
        })
    }

    pub const fn size(&self) -> usize {
        self.size
    }

    pub fn file(&self) -> &str {
        self.file.as_str()
    }

    pub const fn line(&self) -> u32 {
        self.line
    }

    pub fn func(&self) -> &str {
        self.func.as_str()
    }

    pub const fn timestamp_us(&self) -> i64 {
        self.timestamp_us
    }

    pub const fn thread_id(&self) -> u32 {
        self.thread_id
    }

    pub fn pointer_label(&self) -> Option<&str> {
        self.pointer_label.as_deref()
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct DeviceRuntimeStats {
    registered_backend_count: usize,
    draining_backend_count: usize,
    host_native_buffer_count: usize,
    host_native_buffer_bytes: usize,
    backend_native_buffer_count: usize,
    backend_native_buffer_bytes: usize,
    staging_fallback_buffer_count: usize,
    staging_fallback_buffer_bytes: usize,
}

impl DeviceRuntimeStats {
    #[allow(clippy::too_many_arguments)]
    pub const fn new(
        registered_backend_count: usize,
        draining_backend_count: usize,
        host_native_buffer_count: usize,
        host_native_buffer_bytes: usize,
        backend_native_buffer_count: usize,
        backend_native_buffer_bytes: usize,
        staging_fallback_buffer_count: usize,
        staging_fallback_buffer_bytes: usize,
    ) -> Self {
        Self {
            registered_backend_count,
            draining_backend_count,
            host_native_buffer_count,
            host_native_buffer_bytes,
            backend_native_buffer_count,
            backend_native_buffer_bytes,
            staging_fallback_buffer_count,
            staging_fallback_buffer_bytes,
        }
    }

    pub const fn registered_backend_count(&self) -> usize {
        self.registered_backend_count
    }

    pub const fn draining_backend_count(&self) -> usize {
        self.draining_backend_count
    }

    pub const fn host_native_buffer_count(&self) -> usize {
        self.host_native_buffer_count
    }

    pub const fn host_native_buffer_bytes(&self) -> usize {
        self.host_native_buffer_bytes
    }

    pub const fn backend_native_buffer_count(&self) -> usize {
        self.backend_native_buffer_count
    }

    pub const fn backend_native_buffer_bytes(&self) -> usize {
        self.backend_native_buffer_bytes
    }

    pub const fn staging_fallback_buffer_count(&self) -> usize {
        self.staging_fallback_buffer_count
    }

    pub const fn staging_fallback_buffer_bytes(&self) -> usize {
        self.staging_fallback_buffer_bytes
    }
}

impl Default for DeviceRuntimeStats {
    fn default() -> Self {
        Self::new(0, 0, 0, 0, 0, 0, 0, 0)
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct FragmentationStats {
    page_pool_total_pages: usize,
    page_pool_active_pages: usize,
    page_pool_cached_pages: usize,
    page_pool_total_bytes: usize,
    obj_pool_count: usize,
    obj_pool_total_objects: usize,
    obj_pool_active_objects: usize,
    obj_pool_total_bytes: usize,
    obj_pool_utilization: f64,
    lease_active_count: usize,
    lease_total_bytes: usize,
    device_runtime: DeviceRuntimeStats,
    leak_count: usize,
    leak_bytes: usize,
    global_alloc_count: i64,
    global_free_count: i64,
    global_bytes_current: i64,
    global_peak_bytes: i64,
    fragmentation_ratio: f64,
}

impl FragmentationStats {
    pub fn from_components(
        page_pool: Option<&PagePoolStats>,
        object_pools: &[ObjectPoolStats],
        leases: &[DeviceLeaseRecord],
        leaks: &[LeakRecord],
        global_alloc_count: i64,
        global_free_count: i64,
        global_bytes_current: i64,
        global_peak_bytes: i64,
    ) -> RuntimeResult<Self> {
        let page_pool_total_pages = page_pool.map(PagePoolStats::total_pages).unwrap_or(0);
        let page_pool_active_pages = page_pool.map(PagePoolStats::active_pages).unwrap_or(0);
        let page_pool_cached_pages = page_pool.map(PagePoolStats::cached_pages).unwrap_or(0);
        let page_pool_total_bytes = match page_pool {
            Some(stats) => stats.total_bytes()?,
            None => 0,
        };
        let page_pool_active_bytes = match page_pool {
            Some(stats) => stats.active_bytes()?,
            None => 0,
        };

        let mut obj_pool_total_objects = 0usize;
        let mut obj_pool_active_objects = 0usize;
        let mut obj_pool_total_bytes = 0usize;
        let mut obj_pool_active_bytes = 0usize;
        for stats in object_pools {
            obj_pool_total_objects += stats.total_objects();
            obj_pool_active_objects += stats.active_objects();
            obj_pool_total_bytes = obj_pool_total_bytes
                .checked_add(stats.total_bytes()?)
                .ok_or_else(|| invalid_memory("aggregate object pool bytes overflow"))?;
            obj_pool_active_bytes = obj_pool_active_bytes
                .checked_add(stats.active_bytes()?)
                .ok_or_else(|| invalid_memory("aggregate active object bytes overflow"))?;
        }

        let lease_total_bytes = leases
            .iter()
            .filter(|lease| lease.active())
            .try_fold(0usize, |acc, lease| {
                acc.checked_add(lease.size())
                    .ok_or_else(|| invalid_memory("lease byte count overflow"))
            })?;
        let leak_bytes = leaks.iter().try_fold(0usize, |acc, leak| {
            acc.checked_add(leak.size())
                .ok_or_else(|| invalid_memory("leak byte count overflow"))
        })?;

        let obj_pool_utilization = if obj_pool_total_objects == 0 {
            0.0
        } else {
            obj_pool_active_objects as f64 / obj_pool_total_objects as f64
        };

        let capacity_bytes = page_pool_total_bytes
            .checked_add(obj_pool_total_bytes)
            .ok_or_else(|| invalid_memory("fragmentation capacity byte count overflow"))?;
        let stranded_bytes = (page_pool_total_bytes.saturating_sub(page_pool_active_bytes))
            .checked_add(obj_pool_total_bytes.saturating_sub(obj_pool_active_bytes))
            .ok_or_else(|| invalid_memory("fragmentation stranded byte count overflow"))?;
        let fragmentation_ratio = if capacity_bytes == 0 {
            0.0
        } else {
            stranded_bytes as f64 / capacity_bytes as f64
        };

        Self::new(
            page_pool_total_pages,
            page_pool_active_pages,
            page_pool_cached_pages,
            page_pool_total_bytes,
            object_pools.len(),
            obj_pool_total_objects,
            obj_pool_active_objects,
            obj_pool_total_bytes,
            obj_pool_utilization,
            leases.iter().filter(|lease| lease.active()).count(),
            lease_total_bytes,
            DeviceRuntimeStats::default(),
            leaks.len(),
            leak_bytes,
            global_alloc_count,
            global_free_count,
            global_bytes_current,
            global_peak_bytes,
            fragmentation_ratio,
        )
    }

    #[allow(clippy::too_many_arguments)]
    pub fn new(
        page_pool_total_pages: usize,
        page_pool_active_pages: usize,
        page_pool_cached_pages: usize,
        page_pool_total_bytes: usize,
        obj_pool_count: usize,
        obj_pool_total_objects: usize,
        obj_pool_active_objects: usize,
        obj_pool_total_bytes: usize,
        obj_pool_utilization: f64,
        lease_active_count: usize,
        lease_total_bytes: usize,
        device_runtime: DeviceRuntimeStats,
        leak_count: usize,
        leak_bytes: usize,
        global_alloc_count: i64,
        global_free_count: i64,
        global_bytes_current: i64,
        global_peak_bytes: i64,
        fragmentation_ratio: f64,
    ) -> RuntimeResult<Self> {
        if page_pool_active_pages + page_pool_cached_pages > page_pool_total_pages {
            return Err(invalid_memory("page pool counts are inconsistent")
                .with_context("asset", MemoryPoolAsset::FragmentationStats.as_str()));
        }
        if obj_pool_active_objects > obj_pool_total_objects {
            return Err(invalid_memory("object pool counts are inconsistent")
                .with_context("asset", MemoryPoolAsset::FragmentationStats.as_str()));
        }
        if !(0.0..=1.0).contains(&obj_pool_utilization) {
            return Err(invalid_memory("object pool utilization must stay within [0, 1]")
                .with_context("asset", MemoryPoolAsset::FragmentationStats.as_str()));
        }
        if !(0.0..=1.0).contains(&fragmentation_ratio) {
            return Err(invalid_memory("fragmentation ratio must stay within [0, 1]")
                .with_context("asset", MemoryPoolAsset::FragmentationStats.as_str()));
        }
        Ok(Self {
            page_pool_total_pages,
            page_pool_active_pages,
            page_pool_cached_pages,
            page_pool_total_bytes,
            obj_pool_count,
            obj_pool_total_objects,
            obj_pool_active_objects,
            obj_pool_total_bytes,
            obj_pool_utilization,
            lease_active_count,
            lease_total_bytes,
            device_runtime,
            leak_count,
            leak_bytes,
            global_alloc_count,
            global_free_count,
            global_bytes_current,
            global_peak_bytes,
            fragmentation_ratio,
        })
    }

    pub const fn page_pool_total_pages(&self) -> usize {
        self.page_pool_total_pages
    }

    pub const fn page_pool_active_pages(&self) -> usize {
        self.page_pool_active_pages
    }

    pub const fn page_pool_cached_pages(&self) -> usize {
        self.page_pool_cached_pages
    }

    pub const fn page_pool_total_bytes(&self) -> usize {
        self.page_pool_total_bytes
    }

    pub const fn obj_pool_count(&self) -> usize {
        self.obj_pool_count
    }

    pub const fn obj_pool_total_objects(&self) -> usize {
        self.obj_pool_total_objects
    }

    pub const fn obj_pool_active_objects(&self) -> usize {
        self.obj_pool_active_objects
    }

    pub const fn obj_pool_total_bytes(&self) -> usize {
        self.obj_pool_total_bytes
    }

    pub const fn obj_pool_utilization(&self) -> f64 {
        self.obj_pool_utilization
    }

    pub const fn lease_active_count(&self) -> usize {
        self.lease_active_count
    }

    pub const fn lease_total_bytes(&self) -> usize {
        self.lease_total_bytes
    }

    pub const fn device_runtime(&self) -> &DeviceRuntimeStats {
        &self.device_runtime
    }

    pub const fn leak_count(&self) -> usize {
        self.leak_count
    }

    pub const fn leak_bytes(&self) -> usize {
        self.leak_bytes
    }

    pub const fn global_alloc_count(&self) -> i64 {
        self.global_alloc_count
    }

    pub const fn global_free_count(&self) -> i64 {
        self.global_free_count
    }

    pub const fn global_bytes_current(&self) -> i64 {
        self.global_bytes_current
    }

    pub const fn global_peak_bytes(&self) -> i64 {
        self.global_peak_bytes
    }

    pub const fn fragmentation_ratio(&self) -> f64 {
        self.fragmentation_ratio
    }
}
