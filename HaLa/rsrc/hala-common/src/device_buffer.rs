//! Safe handle wrapper for the Phase 1 device-buffer ABI surface.

use std::marker::PhantomData;
use std::mem::{size_of, ManuallyDrop};
use std::rc::Rc;

use libc::c_void;

use crate::abi::{handle_snapshot_from_raw, HandleOwnership, HandleSnapshot};
use crate::array::HalaArray;
use crate::dtype::DType;
use crate::error::{self, HalaResult};
use crate::ffi;
use crate::memory::{
    device_buffer_snapshot_from_raw, DeviceBufferCreatePolicy, DeviceBufferSnapshot, DeviceKind,
};

pub type DeviceBuffer = HalaDeviceBuffer;

fn typed_slice_bytes<T>(len: usize, operation: &'static str) -> HalaResult<usize> {
    let elem_size = size_of::<T>();
    if elem_size == 0 {
        return Err(error::invalid_argument(
            "device-buffer typed transfers reject zero-sized types",
        )
        .with_context("operation", operation));
    }

    elem_size.checked_mul(len).ok_or_else(|| {
        error::invalid_argument("device-buffer transfer size overflow")
            .with_context("operation", operation)
            .with_context("len", len.to_string())
            .with_context("elem_size", elem_size.to_string())
    })
}

fn validate_device_handle_snapshot(handle: &ffi::hala_handle_t) -> HalaResult<HandleSnapshot> {
    let snapshot = handle_snapshot_from_raw(handle)?;
    if snapshot.magic != ffi::HALA_HANDLE_MAGIC {
        return Err(error::invalid_argument(
            "handle does not carry the HaLa device-buffer ABI magic",
        )
        .with_context("magic", snapshot.magic.to_string()));
    }
    if snapshot.type_tag != ffi::HALA_HANDLE_DEVICE as u16 {
        return Err(
            error::invalid_argument("handle is not a device-buffer handle")
                .with_context("type_tag", snapshot.type_tag.to_string()),
        );
    }
    if snapshot.pointer_addr == 0 {
        return Err(error::null_pointer("hala_handle_t.ptr"));
    }
    Ok(snapshot)
}

fn ensure_device_handle(handle: &ffi::hala_handle_t) -> HalaResult<HandleSnapshot> {
    validate_device_handle_snapshot(handle)
}

pub fn device_buffer_snapshot_from_handle(
    handle: &ffi::hala_handle_t,
) -> HalaResult<DeviceBufferSnapshot> {
    ensure_device_handle(handle)?;
    let mut raw = ffi::hala_device_buffer_desc_t::default();
    error::check_status(
        unsafe { ffi::hala_device_buffer_describe_handle(handle, &mut raw) },
        "hala_device_buffer_describe_handle",
    )?;
    Ok(device_buffer_snapshot_from_raw(&raw))
}

/// Safe RAII wrapper over a `hala_handle_t` representing a device buffer.
///
/// The wrapper keeps the formal ABI handle as the ownership boundary so
/// release responsibility stays inside the shared handle layer required by
/// Topic 02. Borrowed foreign handles must first be upgraded through
/// `from_handle()` or `take_from_handle()`.
#[derive(Debug)]
pub struct HalaDeviceBuffer {
    handle: ffi::hala_handle_t,
    _not_send_sync: PhantomData<Rc<()>>,
}

impl HalaDeviceBuffer {
    /// Allocate a new native device buffer handle.
    pub fn allocate(size: usize, device_kind: DeviceKind, device_id: i32) -> HalaResult<Self> {
        let handle = unsafe { ffi::hala_device_buffer_new(size, device_kind.to_raw(), device_id) };
        unsafe { Self::from_raw_handle(handle) }.map_err(|err| {
            err.with_context("operation", "hala_device_buffer_new")
                .with_context("size", size.to_string())
                .with_context("device_kind", device_kind.as_str())
                .with_context("device_id", device_id.to_string())
        })
    }

    /// Allocate a native device buffer with an explicit backend/fallback policy.
    pub fn allocate_with_policy(
        size: usize,
        device_kind: DeviceKind,
        device_id: i32,
        policy: DeviceBufferCreatePolicy,
    ) -> HalaResult<Self> {
        let handle = unsafe {
            ffi::hala_device_buffer_new_with_policy(
                size,
                device_kind.to_raw(),
                device_id,
                policy.to_raw(),
            )
        };
        unsafe { Self::from_raw_handle(handle) }.map_err(|err| {
            err.with_context("operation", "hala_device_buffer_new_with_policy")
                .with_context("size", size.to_string())
                .with_context("device_kind", device_kind.as_str())
                .with_context("device_id", device_id.to_string())
                .with_context("policy", policy.as_str())
        })
    }

    /// Allocate a CPU-resident device buffer.
    pub fn cpu(size: usize) -> HalaResult<Self> {
        Self::allocate(size, DeviceKind::Cpu, -1)
    }

    /// Allocate a device buffer that must resolve to a native backend path.
    pub fn require_backend(
        size: usize,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<Self> {
        Self::allocate_with_policy(
            size,
            device_kind,
            device_id,
            DeviceBufferCreatePolicy::RequireBackend,
        )
    }

    /// Allocate a device buffer that must stay on the host-visible staging path.
    pub fn force_staging(size: usize, device_kind: DeviceKind, device_id: i32) -> HalaResult<Self> {
        Self::allocate_with_policy(
            size,
            device_kind,
            device_id,
            DeviceBufferCreatePolicy::ForceStaging,
        )
    }

    pub fn from_bytes(bytes: &[u8], device_kind: DeviceKind, device_id: i32) -> HalaResult<Self> {
        let mut buffer = Self::allocate(bytes.len(), device_kind, device_id)?;
        buffer.upload_bytes(bytes)?;
        Ok(buffer)
    }

    pub fn from_slice<T: Copy>(
        src: &[T],
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<Self> {
        let mut buffer = Self::allocate(
            typed_slice_bytes::<T>(src.len(), "from_slice")?,
            device_kind,
            device_id,
        )?;
        buffer.upload_slice(src)?;
        Ok(buffer)
    }

    pub fn from_array_f64(
        array: &HalaArray,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<Self> {
        Self::from_array(array, device_kind, device_id)
    }

    pub fn from_array(
        array: &HalaArray,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<Self> {
        array.to_device_buffer(device_kind, device_id)
    }

    /// Create a new wrapper by sharing a live external device-buffer handle.
    pub fn from_handle(handle: &ffi::hala_handle_t) -> HalaResult<Self> {
        ensure_device_handle(handle)?;
        let shared = unsafe { ffi::hala_device_buffer_share_handle(handle) };
        unsafe { Self::from_raw_handle(shared) }
    }

    /// Consume a caller-owned handle slot into a new wrapper.
    ///
    /// Borrowed handles are upgraded to a shared handle so the wrapper owns
    /// an explicit lifetime claim. Owned and shared handles are moved into the
    /// wrapper and the caller slot is invalidated.
    pub fn take_from_handle(handle: &mut ffi::hala_handle_t) -> HalaResult<Self> {
        let snapshot = ensure_device_handle(handle)?;
        if snapshot.ownership == HandleOwnership::Borrowed {
            let shared = unsafe { ffi::hala_device_buffer_share_handle(handle) };
            *handle = ffi::HALA_HANDLE_NULL;
            return unsafe { Self::from_raw_handle(shared) };
        }

        let moved = *handle;
        *handle = ffi::HALA_HANDLE_NULL;
        unsafe { Self::from_raw_handle(moved) }
    }

    /// Adopt an externally-created device-buffer handle.
    ///
    /// # Safety
    /// The caller must ensure the handle represents a live device buffer and
    /// that transferring release responsibility into this wrapper is valid.
    /// Borrowed handles are rejected here because they need an explicit shared
    /// lifetime claim before entering RAII ownership.
    pub unsafe fn from_raw_handle(handle: ffi::hala_handle_t) -> HalaResult<Self> {
        let snapshot = validate_device_handle_snapshot(&handle)?;
        if snapshot.ownership == HandleOwnership::Borrowed {
            return Err(
                error::invalid_argument("from_raw_handle rejects borrowed device handles")
                    .with_context(
                        "hint",
                        "use HalaDeviceBuffer::from_handle or take_from_handle",
                    ),
            );
        }

        Ok(Self {
            handle,
            _not_send_sync: PhantomData,
        })
    }

    /// Export the owned handle without releasing it on drop.
    pub fn into_raw_handle(self) -> ffi::hala_handle_t {
        let this = ManuallyDrop::new(self);
        this.handle
    }

    pub fn raw_handle(&self) -> &ffi::hala_handle_t {
        &self.handle
    }

    pub fn is_closed(&self) -> bool {
        unsafe { ffi::hala_handle_is_null(&self.handle) }
    }

    pub fn close(&mut self) {
        if self.is_closed() {
            return;
        }
        unsafe { ffi::hala_handle_release(&mut self.handle) };
    }

    pub fn handle_snapshot(&self) -> HalaResult<HandleSnapshot> {
        validate_device_handle_snapshot(&self.handle)
    }

    pub fn descriptor(&self) -> HalaResult<DeviceBufferSnapshot> {
        device_buffer_snapshot_from_handle(&self.handle)
    }

    pub fn len_bytes(&self) -> HalaResult<usize> {
        Ok(self.descriptor()?.size)
    }

    pub fn borrowed_handle(&self) -> HalaResult<ffi::hala_handle_t> {
        let handle = unsafe { ffi::hala_device_buffer_borrow_handle(&self.handle) };
        ensure_device_handle(&handle)?;
        Ok(handle)
    }

    pub fn shared_handle(&self) -> HalaResult<ffi::hala_handle_t> {
        let handle = unsafe { ffi::hala_device_buffer_share_handle(&self.handle) };
        ensure_device_handle(&handle)?;
        Ok(handle)
    }

    pub fn upload_bytes(&mut self, src: &[u8]) -> HalaResult<()> {
        error::check_status(
            unsafe {
                ffi::hala_device_buffer_upload_handle(
                    &self.handle,
                    src.as_ptr() as *const c_void,
                    src.len(),
                )
            },
            "hala_device_buffer_upload_handle",
        )
    }

    pub fn upload_slice<T: Copy>(&mut self, src: &[T]) -> HalaResult<()> {
        let byte_len = typed_slice_bytes::<T>(src.len(), "upload_slice")?;
        error::check_status(
            unsafe {
                ffi::hala_device_buffer_upload_handle(
                    &self.handle,
                    src.as_ptr() as *const c_void,
                    byte_len,
                )
            },
            "hala_device_buffer_upload_handle",
        )
    }

    pub fn upload_array(&mut self, array: &HalaArray) -> HalaResult<()> {
        error::check_status(
            unsafe { ffi::hala_array_upload_to_device_buffer(array.as_ptr(), &self.handle) },
            "hala_array_upload_to_device_buffer",
        )
    }

    pub fn download_bytes(&self, dst: &mut [u8]) -> HalaResult<()> {
        error::check_status(
            unsafe {
                ffi::hala_device_buffer_download_handle(
                    &self.handle,
                    dst.as_mut_ptr() as *mut c_void,
                    dst.len(),
                )
            },
            "hala_device_buffer_download_handle",
        )
    }

    pub fn download_slice<T: Copy>(&self, dst: &mut [T]) -> HalaResult<()> {
        let byte_len = typed_slice_bytes::<T>(dst.len(), "download_slice")?;
        error::check_status(
            unsafe {
                ffi::hala_device_buffer_download_handle(
                    &self.handle,
                    dst.as_mut_ptr() as *mut c_void,
                    byte_len,
                )
            },
            "hala_device_buffer_download_handle",
        )
    }

    pub fn read_all_bytes(&self) -> HalaResult<Vec<u8>> {
        let mut bytes = vec![0u8; self.len_bytes()?];
        self.download_bytes(&mut bytes)?;
        Ok(bytes)
    }

    pub fn download_vec<T: Copy + Default>(&self) -> HalaResult<Vec<T>> {
        let byte_len = self.len_bytes()?;
        let elem_size = size_of::<T>();
        if elem_size == 0 {
            return Err(error::invalid_argument(
                "device-buffer typed downloads reject zero-sized types",
            ));
        }
        if byte_len % elem_size != 0 {
            return Err(error::invalid_argument(
                "device-buffer size is not aligned to the requested element type",
            )
            .with_context("buffer_size", byte_len.to_string())
            .with_context("elem_size", elem_size.to_string()));
        }

        let mut values = vec![T::default(); byte_len / elem_size];
        self.download_slice(&mut values)?;
        Ok(values)
    }

    pub fn download_array_f64(&self, shape: &[i64]) -> HalaResult<HalaArray> {
        self.download_array(shape, DType::F64)
    }

    pub fn download_array(&self, shape: &[i64], dtype: DType) -> HalaResult<HalaArray> {
        let ptr = unsafe {
            ffi::hala_array_from_device_buffer(
                &self.handle,
                i32::try_from(shape.len()).map_err(|_| {
                    error::invalid_argument("array rank does not fit into i32")
                        .with_context("rank", shape.len().to_string())
                })?,
                shape.as_ptr(),
                dtype.to_raw(),
            )
        };
        unsafe { HalaArray::from_raw(ptr) }.map_err(|err| {
            err.with_context("operation", "hala_array_from_device_buffer")
                .with_context("dtype", format!("{dtype:?}"))
        })
    }

    pub fn download_into_array(&self, array: &mut HalaArray) -> HalaResult<()> {
        error::check_status(
            unsafe {
                ffi::hala_array_download_from_device_buffer(array.as_mut_ptr(), &self.handle)
            },
            "hala_array_download_from_device_buffer",
        )
    }

    pub fn copy_from(&mut self, src: &Self, size: usize) -> HalaResult<()> {
        error::check_status(
            unsafe {
                ffi::hala_device_buffer_copy_handle(src.raw_handle(), self.raw_handle(), size)
            },
            "hala_device_buffer_copy_handle",
        )
    }

    pub fn copy_all_from(&mut self, src: &Self) -> HalaResult<()> {
        let src_bytes = src.len_bytes()?;
        let dst_bytes = self.len_bytes()?;
        if src_bytes != dst_bytes {
            return Err(
                error::invalid_argument("device-buffer copy_all requires matching sizes")
                    .with_context("src_bytes", src_bytes.to_string())
                    .with_context("dst_bytes", dst_bytes.to_string()),
            );
        }
        self.copy_from(src, src_bytes)
    }

    pub fn try_clone(&self) -> HalaResult<Self> {
        Self::from_handle(&self.handle)
    }
}

impl Drop for HalaDeviceBuffer {
    fn drop(&mut self) {
        self.close();
    }
}

#[cfg(test)]
mod tests {
    use std::ptr::{self, NonNull};

    use super::*;

    #[test]
    fn raw_handle_wrapper_accepts_device_handles_and_preserves_snapshot() {
        let raw = ffi::hala_handle_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            type_tag: ffi::HALA_HANDLE_DEVICE as u16,
            ownership: ffi::HALA_OWN_OWNED,
            flags: 0,
            generation: 9,
            reserved: 0,
            ptr: NonNull::<c_void>::dangling().as_ptr(),
            ref_count: ptr::null_mut(),
        };

        let buffer = unsafe { HalaDeviceBuffer::from_raw_handle(raw) }.unwrap();
        let snapshot = buffer.handle_snapshot().unwrap();
        assert_eq!(snapshot.type_tag, ffi::HALA_HANDLE_DEVICE as u16);
        assert_eq!(snapshot.generation, 9);
        assert_eq!(snapshot.pointer_addr, raw.ptr as usize);

        let raw_again = buffer.into_raw_handle();
        assert_eq!(raw_again.type_tag, ffi::HALA_HANDLE_DEVICE as u16);
        assert_eq!(raw_again.generation, 9);
    }

    #[test]
    fn raw_handle_wrapper_rejects_non_device_handle_types() {
        let raw = ffi::hala_handle_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            type_tag: ffi::HALA_HANDLE_ARRAY as u16,
            ownership: ffi::HALA_OWN_OWNED,
            flags: 0,
            generation: 3,
            reserved: 0,
            ptr: NonNull::<c_void>::dangling().as_ptr(),
            ref_count: ptr::null_mut(),
        };

        let error = unsafe { HalaDeviceBuffer::from_raw_handle(raw) }.unwrap_err();
        assert!(error.message().contains("device-buffer handle"));
    }

    #[test]
    fn raw_handle_wrapper_rejects_borrowed_handles_without_share_upgrade() {
        let raw = ffi::hala_handle_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            type_tag: ffi::HALA_HANDLE_DEVICE as u16,
            ownership: ffi::HALA_OWN_BORROWED,
            flags: 0,
            generation: 5,
            reserved: 0,
            ptr: NonNull::<c_void>::dangling().as_ptr(),
            ref_count: ptr::null_mut(),
        };

        let error = unsafe { HalaDeviceBuffer::from_raw_handle(raw) }.unwrap_err();
        assert!(error.message().contains("borrowed"));
    }

    #[cfg(hala_native_link)]
    fn ensure_native_runtime() {
        use std::sync::Once;

        static HALA_NATIVE_INIT: Once = Once::new();
        HALA_NATIVE_INIT.call_once(|| unsafe {
            ffi::hala_init();
        });
    }

    #[cfg(hala_native_link)]
    #[test]
    fn native_device_buffer_roundtrip_and_clone_preserve_descriptor_contracts() {
        ensure_native_runtime();

        let payload = vec![3u8, 7, 11, 19, 23, 29, 31, 43];
        let buffer = HalaDeviceBuffer::from_bytes(&payload, DeviceKind::Cuda, 2).unwrap();
        let snapshot = buffer.descriptor().unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cuda);
        assert_eq!(snapshot.device_id, 2);
        assert_eq!(snapshot.memory_class, crate::memory::DeviceMemType::Staging);
        assert_eq!(snapshot.size, payload.len());
        assert!(snapshot.is_host_accessible());
        assert!(snapshot.uses_cpu_fallback());
        assert_eq!(snapshot.ref_count, 1);

        let clone = buffer.try_clone().unwrap();
        let clone_snapshot = clone.descriptor().unwrap();
        assert_eq!(clone_snapshot.buffer_id, snapshot.buffer_id);
        assert_eq!(clone_snapshot.ref_count, 2);

        drop(buffer);

        let after_drop_snapshot = clone.descriptor().unwrap();
        assert_eq!(after_drop_snapshot.ref_count, 1);
        assert_eq!(clone.read_all_bytes().unwrap(), payload);
    }

    #[cfg(hala_native_link)]
    #[test]
    fn native_device_buffer_copy_all_uses_handle_copy_path() {
        ensure_native_runtime();

        let source_payload = vec![1u8, 4, 9, 16, 25, 36];
        let source = HalaDeviceBuffer::from_bytes(&source_payload, DeviceKind::Cpu, -1).unwrap();
        let mut target = HalaDeviceBuffer::cpu(source_payload.len()).unwrap();

        target.copy_all_from(&source).unwrap();
        assert_eq!(target.read_all_bytes().unwrap(), source_payload);

        let snapshot = target.descriptor().unwrap();
        assert_eq!(snapshot.device_kind, DeviceKind::Cpu);
        assert_eq!(snapshot.memory_class, crate::memory::DeviceMemType::Host);
        assert!(!snapshot.uses_cpu_fallback());
    }

    #[cfg(hala_native_link)]
    #[test]
    fn native_device_buffer_explicit_array_bridge_roundtrips_f64_payloads() {
        ensure_native_runtime();

        let array = HalaArray::from_slice_f64(&[2, 3], &[1.0, 2.0, 3.0, 4.0, 5.0, 6.0]).unwrap();
        let buffer = HalaDeviceBuffer::from_array_f64(&array, DeviceKind::Cuda, 1).unwrap();
        let restored = buffer.download_array_f64(&[2, 3]).unwrap();

        assert_eq!(
            buffer.descriptor().unwrap().memory_class,
            crate::memory::DeviceMemType::Staging
        );
        assert_eq!(
            restored.try_as_slice_f64().unwrap(),
            &[1.0, 2.0, 3.0, 4.0, 5.0, 6.0]
        );
    }
}

#[cfg(all(test, feature = "native-tests"))]
mod native_tests {
    use super::*;
    use crate::memory::DeviceMemType;

    #[cfg(hala_native_link)]
    fn ensure_native_runtime() {
        use std::sync::Once;

        static HALA_NATIVE_INIT: Once = Once::new();
        HALA_NATIVE_INIT.call_once(|| unsafe {
            ffi::hala_init();
        });
    }

    #[test]
    fn native_device_buffer_roundtrip_and_share_lifecycle() {
        ensure_native_runtime();

        let mut primary = HalaDeviceBuffer::allocate(16, DeviceKind::Cpu, -1).unwrap();
        primary.upload_bytes(&[1_u8, 2, 3, 4]).unwrap();
        assert_eq!(primary.descriptor().unwrap().ref_count, 1);

        let shared = primary.try_clone().unwrap();
        assert_eq!(primary.descriptor().unwrap().ref_count, 2);
        assert_eq!(shared.descriptor().unwrap().ref_count, 2);

        drop(primary);
        let snapshot = shared.descriptor().unwrap();
        assert_eq!(snapshot.ref_count, 1);
        assert_eq!(&shared.read_all_bytes().unwrap()[..4], &[1_u8, 2, 3, 4]);
    }

    #[test]
    fn native_device_buffer_copy_uses_handle_copy_path() {
        ensure_native_runtime();

        let mut src = HalaDeviceBuffer::allocate(8, DeviceKind::Cpu, -1).unwrap();
        let mut dst = HalaDeviceBuffer::allocate(8, DeviceKind::Cpu, -1).unwrap();

        src.upload_bytes(&[9_u8, 8, 7, 6]).unwrap();
        dst.copy_from(&src, 4).unwrap();

        let payload = dst.read_all_bytes().unwrap();
        assert_eq!(&payload[..4], &[9_u8, 8, 7, 6]);
    }

    #[test]
    fn native_device_buffer_reports_cuda_request_as_staging_fallback() {
        ensure_native_runtime();

        let buffer = HalaDeviceBuffer::allocate(32, DeviceKind::Cuda, 0).unwrap();
        let snapshot = buffer.descriptor().unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cuda);
        assert_eq!(snapshot.memory_class, DeviceMemType::Staging);
        assert!(snapshot.uses_cpu_fallback());
        assert!(snapshot.is_host_accessible());
        assert!(snapshot.is_staging());
        assert!(snapshot.has_host_visible_flag());
    }
}
