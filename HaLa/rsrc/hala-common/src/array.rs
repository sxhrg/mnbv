//! Safe RAII wrapper around `hala_array_t*`.
//!
//! `HalaArray` owns a reference to a C-allocated `hala_array_t` and
//! automatically decrements the refcount on drop.

use std::ptr::NonNull;
use std::slice;

use hala_containers::{Shape, StridedLayout};

use crate::abi::{handle_snapshot_from_raw, HandleOwnership, HandleSnapshot};
use crate::device_buffer::HalaDeviceBuffer;
use crate::dtype::DType;
use crate::error::{self, HalaResult};
use crate::ffi;
use crate::memory::DeviceKind;

fn validated_rank(ndim: i32) -> HalaResult<usize> {
    if ndim < 0 || ndim as usize > ffi::HALA_MAX_NDIM {
        return Err(
            error::invalid_argument("array rank is outside the supported ABI range")
                .with_context("ndim", ndim.to_string())
                .with_context("max_ndim", ffi::HALA_MAX_NDIM.to_string()),
        );
    }
    Ok(ndim as usize)
}

fn checked_non_negative_i64(value: i64, field: &'static str) -> HalaResult<usize> {
    if value < 0 {
        return Err(
            error::invalid_argument("array metadata must be non-negative")
                .with_context("field", field)
                .with_context("value", value.to_string()),
        );
    }

    usize::try_from(value).map_err(|_| {
        error::invalid_argument("array metadata does not fit into usize")
            .with_context("field", field)
            .with_context("value", value.to_string())
    })
}

fn validated_shape_extents(shape: &[i64]) -> HalaResult<Vec<usize>> {
    let mut extents = Vec::with_capacity(shape.len());
    for (axis, extent) in shape.iter().copied().enumerate() {
        let extent = checked_non_negative_i64(extent, "shape_extent")?;
        if extent == 0 {
            return Err(
                error::invalid_argument("array extent must be greater than zero")
                    .with_context("axis", axis.to_string()),
            );
        }
        extents.push(extent);
    }
    Ok(extents)
}

fn expected_element_count(shape: &[i64]) -> HalaResult<usize> {
    let mut count = 1usize;
    for (axis, extent) in shape.iter().copied().enumerate() {
        let extent = checked_non_negative_i64(extent, "shape_extent")?;
        if extent == 0 {
            return Err(
                error::invalid_argument("array extent must be greater than zero")
                    .with_context("axis", axis.to_string()),
            );
        }
        count = count.checked_mul(extent).ok_or_else(|| {
            error::invalid_argument("array element count overflow")
                .with_context("axis", axis.to_string())
                .with_context("extent", extent.to_string())
        })?;
    }
    Ok(count)
}

fn validate_shape_buffer_len(shape: &[i64], data_len: usize) -> HalaResult<()> {
    let expected = expected_element_count(shape)?;
    if expected != data_len {
        return Err(
            error::invalid_argument("slice length does not match shape element count")
                .with_context("expected_len", expected.to_string())
                .with_context("actual_len", data_len.to_string()),
        );
    }
    Ok(())
}

fn validated_dtype(raw: ffi::hala_dtype_t) -> HalaResult<DType> {
    DType::from_raw(raw).ok_or_else(|| error::invalid_dtype(raw))
}

fn stride_bytes_to_elements(bytes: &[i64], item_size: usize) -> HalaResult<Vec<usize>> {
    if item_size == 0 {
        return Err(error::invalid_argument(
            "element size must be greater than zero",
        ));
    }

    let mut strides = Vec::with_capacity(bytes.len());
    for (axis, stride_bytes) in bytes.iter().copied().enumerate() {
        let stride_bytes = checked_non_negative_i64(stride_bytes, "stride_bytes")?;
        if stride_bytes == 0 {
            return Err(
                error::invalid_argument("array stride must be greater than zero")
                    .with_context("axis", axis.to_string()),
            );
        }
        if stride_bytes % item_size != 0 {
            return Err(
                error::invalid_argument("array stride is not aligned to the dtype size")
                    .with_context("axis", axis.to_string())
                    .with_context("stride_bytes", stride_bytes.to_string())
                    .with_context("dtype_size", item_size.to_string()),
            );
        }
        strides.push(stride_bytes / item_size);
    }
    Ok(strides)
}

fn expected_row_major_byte_strides(extents: &[usize], item_size: usize) -> HalaResult<Vec<i64>> {
    let mut strides = vec![0_i64; extents.len()];
    let mut running = item_size;
    for axis in (0..extents.len()).rev() {
        strides[axis] = i64::try_from(running).map_err(|_| {
            error::invalid_argument("row-major stride does not fit into i64")
                .with_context("axis", axis.to_string())
        })?;
        running = running.checked_mul(extents[axis]).ok_or_else(|| {
            error::invalid_argument("row-major stride overflow")
                .with_context("axis", axis.to_string())
                .with_context("extent", extents[axis].to_string())
        })?;
    }
    Ok(strides)
}

fn shape_from_raw(arr: &ffi::hala_array_t) -> HalaResult<Shape> {
    let rank = validated_rank(arr.ndim)?;
    let extents = validated_shape_extents(&arr.shape[..rank])?;
    if extents.is_empty() {
        Ok(Shape::scalar())
    } else {
        Shape::new(extents)
    }
}

fn layout_from_raw(arr: &ffi::hala_array_t, dtype: DType) -> HalaResult<StridedLayout> {
    let rank = validated_rank(arr.ndim)?;
    if rank == 0 {
        return StridedLayout::new(Shape::scalar(), Vec::new(), 0);
    }

    let shape = shape_from_raw(arr)?;
    let strides = stride_bytes_to_elements(&arr.strides[..rank], dtype.size())?;
    StridedLayout::new(shape, strides, 0)
}

fn validated_logical_len(arr: &ffi::hala_array_t, shape: &Shape) -> HalaResult<usize> {
    let size = checked_non_negative_i64(arr.size, "size")?;
    if size != shape.element_count() {
        return Err(
            error::invalid_argument("array size does not match shape element count")
                .with_context("reported_size", size.to_string())
                .with_context("shape_size", shape.element_count().to_string()),
        );
    }
    Ok(size)
}

fn validate_f64_slice_export(
    arr: &ffi::hala_array_t,
    require_writeable: bool,
) -> HalaResult<usize> {
    // Phase 1 的最终规则是：safe-slice export 只接受独占、非 view 的
    // row-major contiguous F64 数组；`base != null` 一律拒绝导出。
    // 这里的 safe-slice 边界只接受能被 `hala_containers` 解释成规范
    // row-major contiguous layout 的数组；仅靠 `base` 非空或 `size`
    // 正常都不足以证明可以把底层内存暴露成 Rust slice。
    if arr.data.is_null() {
        return Err(error::null_pointer("hala_array_t.data"));
    }

    // `base` 非空表示当前数组是 view；Phase 1 fallback 不把 view 暴露成 Rust slice。
    // 共享底层存储的 view 在 Phase 1 fallback 中不允许导出成 Rust slice。
    if !arr.base.is_null() {
        return Err(
            error::invalid_argument("slice export rejects array views with non-null base")
                .with_context("base", "non-null"),
        );
    }

    let dtype = validated_dtype(arr.dtype)?;
    if dtype != DType::F64 {
        return Err(error::invalid_argument("slice export requires HALA_F64")
            .with_context("raw_dtype", arr.dtype.to_string()));
    }

    let rank = validated_rank(arr.ndim)?;
    let shape = if rank == 0 {
        Shape::scalar()
    } else {
        shape_from_raw(arr)?
    };
    let logical_len = validated_logical_len(arr, &shape)?;
    let layout = layout_from_raw(arr, dtype)?;
    if !layout.is_contiguous_row_major() {
        return Err(
            error::invalid_argument("slice export requires a contiguous row-major layout")
                .with_context("rank", rank.to_string()),
        );
    }

    if arr.flags & ffi::HALA_FLAG_CONTIGUOUS == 0 {
        return Err(
            error::invalid_argument("slice export requires HALA_FLAG_CONTIGUOUS")
                .with_context("flags", arr.flags.to_string()),
        );
    }

    if rank > 0 {
        let expected = expected_row_major_byte_strides(shape.extents(), dtype.size())?;
        let actual = &arr.strides[..rank];
        if actual != expected.as_slice() {
            return Err(error::invalid_argument(
                "slice export requires canonical row-major byte strides",
            )
            .with_context("expected", format!("{expected:?}"))
            .with_context("actual", format!("{actual:?}")));
        }
    }

    if require_writeable && arr.flags & ffi::HALA_FLAG_WRITEABLE == 0 {
        return Err(
            error::invalid_argument("mutable slice export requires HALA_FLAG_WRITEABLE")
                .with_context("flags", arr.flags.to_string()),
        );
    }

    Ok(logical_len)
}

fn validate_array_handle_snapshot(handle: &ffi::hala_handle_t) -> HalaResult<HandleSnapshot> {
    let snapshot = handle_snapshot_from_raw(handle)?;
    if snapshot.type_tag != ffi::HALA_HANDLE_ARRAY as u16 {
        return Err(error::invalid_argument("handle is not an array handle")
            .with_context("type_tag", snapshot.type_tag.to_string()));
    }
    if snapshot.pointer_addr == 0 {
        return Err(error::null_pointer("hala_handle_t.ptr"));
    }
    Ok(snapshot)
}

fn ensure_array_handle(handle: &ffi::hala_handle_t) -> HalaResult<HandleSnapshot> {
    error::check_status(
        unsafe { ffi::hala_handle_validate(handle, ffi::HALA_HANDLE_ARRAY) },
        "hala_handle_validate(array)",
    )?;
    validate_array_handle_snapshot(handle)
}

/// Safe wrapper around `hala_array_t*` with automatic refcount management.
///
/// # Safety
/// - The inner pointer is always valid (non-null, properly initialized).
/// - Drop calls `hala_array_decref` exactly once.
/// - Clone calls `hala_array_incref`.
/// - Cross-thread send/sync is intentionally not promised until the C runtime
///   proves that the refcount and view/base invariants are thread-safe.
pub struct HalaArray {
    ptr: NonNull<ffi::hala_array_t>,
}

impl HalaArray {
    /// Wrap a raw pointer. Returns Err if null.
    ///
    /// # Safety
    /// The pointer must come from a `hala_array_*` creation function
    /// and the caller transfers ownership of one refcount to this wrapper.
    pub unsafe fn from_raw(ptr: *mut ffi::hala_array_t) -> HalaResult<Self> {
        NonNull::new(ptr)
            .map(|p| Self { ptr: p })
            .ok_or_else(|| error::null_pointer("from_raw"))
    }

    /// Adopt an ABI handle that already owns or shares an array refcount claim.
    ///
    /// # Safety
    /// The caller must guarantee the handle points to a live `hala_array_t`.
    /// Borrowed handles are rejected because they do not transfer a refcount
    /// claim into this RAII wrapper.
    pub unsafe fn from_raw_handle(handle: ffi::hala_handle_t) -> HalaResult<Self> {
        let snapshot = validate_array_handle_snapshot(&handle)?;
        if snapshot.ownership == HandleOwnership::Borrowed {
            return Err(
                error::invalid_argument("from_raw_handle rejects borrowed array handles")
                    .with_context("hint", "use HalaArray::from_handle or take_from_handle"),
            );
        }
        Self::from_raw(handle.ptr as *mut ffi::hala_array_t)
    }

    /// Create a new wrapper by taking an explicit shared claim on a live array handle.
    pub fn from_handle(handle: &ffi::hala_handle_t) -> HalaResult<Self> {
        ensure_array_handle(handle)?;
        let shared = unsafe { ffi::hala_array_share_handle(handle) };
        unsafe { Self::from_raw_handle(shared) }
    }

    /// Consume a caller-owned handle slot into this RAII wrapper.
    pub fn take_from_handle(handle: &mut ffi::hala_handle_t) -> HalaResult<Self> {
        let snapshot = ensure_array_handle(handle)?;
        if snapshot.ownership == HandleOwnership::Borrowed {
            let shared = unsafe { ffi::hala_array_share_handle(handle) };
            *handle = ffi::HALA_HANDLE_NULL;
            return unsafe { Self::from_raw_handle(shared) };
        }

        let moved = *handle;
        *handle = ffi::HALA_HANDLE_NULL;
        unsafe { Self::from_raw_handle(moved) }
    }

    /// Create an uninitialized array.
    pub fn empty(shape: &[i64], dtype: DType) -> HalaResult<Self> {
        let ptr =
            unsafe { ffi::hala_array_empty(shape.len() as i32, shape.as_ptr(), dtype.to_raw()) };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create a zero-filled array.
    pub fn zeros(shape: &[i64], dtype: DType) -> HalaResult<Self> {
        let ptr =
            unsafe { ffi::hala_array_zeros(shape.len() as i32, shape.as_ptr(), dtype.to_raw()) };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create an array filled with ones.
    pub fn ones(shape: &[i64], dtype: DType) -> HalaResult<Self> {
        let ptr =
            unsafe { ffi::hala_array_ones(shape.len() as i32, shape.as_ptr(), dtype.to_raw()) };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create an array filled with a constant value.
    pub fn full(shape: &[i64], dtype: DType, value: f64) -> HalaResult<Self> {
        let ptr = unsafe {
            ffi::hala_array_full(
                shape.len() as i32,
                shape.as_ptr(),
                dtype.to_raw(),
                &value as *const f64 as *const libc::c_void,
            )
        };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create from a slice of f64 data.
    pub fn from_slice_f64(shape: &[i64], data: &[f64]) -> HalaResult<Self> {
        validate_shape_buffer_len(shape, data.len())?;
        let ptr = unsafe {
            ffi::hala_array_from_data(
                data.as_ptr() as *const libc::c_void,
                shape.len() as i32,
                shape.as_ptr(),
                ffi::HALA_F64,
            )
        };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create from a slice of f32 data.
    pub fn from_slice_f32(shape: &[i64], data: &[f32]) -> HalaResult<Self> {
        validate_shape_buffer_len(shape, data.len())?;
        let ptr = unsafe {
            ffi::hala_array_from_data(
                data.as_ptr() as *const libc::c_void,
                shape.len() as i32,
                shape.as_ptr(),
                ffi::HALA_F32,
            )
        };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create evenly spaced values.
    pub fn arange(start: f64, stop: f64, step: f64) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_array_arange(start, stop, step, ffi::HALA_F64) };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create linearly spaced values.
    pub fn linspace(start: f64, stop: f64, num: i64) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_array_linspace(start, stop, num, ffi::HALA_F64) };
        unsafe { Self::from_raw(ptr) }
    }

    /// Create an identity matrix.
    pub fn eye(n: i64) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_array_eye(n, ffi::HALA_F64) };
        unsafe { Self::from_raw(ptr) }
    }

    #[inline]
    pub fn as_ptr(&self) -> *const ffi::hala_array_t {
        self.ptr.as_ptr()
    }

    #[inline]
    pub fn as_mut_ptr(&mut self) -> *mut ffi::hala_array_t {
        self.ptr.as_ptr()
    }

    pub fn into_raw(self) -> *mut ffi::hala_array_t {
        let ptr = self.ptr.as_ptr();
        std::mem::forget(self);
        ptr
    }

    pub fn borrowed_handle(&self) -> HalaResult<ffi::hala_handle_t> {
        let handle = unsafe { ffi::hala_array_borrow(self.ptr.as_ptr()) };
        ensure_array_handle(&handle)?;
        Ok(handle)
    }

    pub fn shared_handle(&self) -> HalaResult<ffi::hala_handle_t> {
        let handle = unsafe { ffi::hala_array_share(self.ptr.as_ptr()) };
        ensure_array_handle(&handle)?;
        Ok(handle)
    }

    pub fn try_ndim(&self) -> HalaResult<usize> {
        let arr = unsafe { self.ptr.as_ref() };
        validated_rank(arr.ndim)
    }

    #[inline]
    pub fn ndim(&self) -> usize {
        self.try_ndim().unwrap_or(0)
    }

    #[inline]
    pub fn size(&self) -> i64 {
        unsafe { (*self.ptr.as_ptr()).size }
    }

    pub fn try_size(&self) -> HalaResult<usize> {
        let arr = unsafe { self.ptr.as_ref() };
        let shape = shape_from_raw(arr)?;
        validated_logical_len(arr, &shape)
    }

    #[inline]
    pub fn dtype(&self) -> DType {
        let raw = unsafe { (*self.ptr.as_ptr()).dtype };
        DType::from_raw(raw).unwrap_or(DType::F64)
    }

    pub fn try_dtype(&self) -> HalaResult<DType> {
        let raw = unsafe { (*self.ptr.as_ptr()).dtype };
        validated_dtype(raw)
    }

    pub fn shape(&self) -> &[i64] {
        unsafe {
            let arr = self.ptr.as_ref();
            let rank = validated_rank(arr.ndim).unwrap_or(0);
            &arr.shape[..rank]
        }
    }

    pub fn try_shape(&self) -> HalaResult<Shape> {
        let arr = unsafe { self.ptr.as_ref() };
        shape_from_raw(arr)
    }

    pub fn strides(&self) -> &[i64] {
        unsafe {
            let arr = self.ptr.as_ref();
            let rank = validated_rank(arr.ndim).unwrap_or(0);
            &arr.strides[..rank]
        }
    }

    pub fn try_layout(&self) -> HalaResult<StridedLayout> {
        let arr = unsafe { self.ptr.as_ref() };
        let dtype = validated_dtype(arr.dtype)?;
        layout_from_raw(arr, dtype)
    }

    pub fn try_as_slice_f64(&self) -> HalaResult<&[f64]> {
        unsafe {
            let arr = self.ptr.as_ref();
            let len = validate_f64_slice_export(arr, false)?;
            Ok(slice::from_raw_parts(arr.data as *const f64, len))
        }
    }

    pub fn as_slice_f64(&self) -> Option<&[f64]> {
        self.try_as_slice_f64().ok()
    }

    pub fn try_as_mut_slice_f64(&mut self) -> HalaResult<&mut [f64]> {
        unsafe {
            let arr = self.ptr.as_mut();
            let len = validate_f64_slice_export(arr, true)?;
            Ok(slice::from_raw_parts_mut(arr.data as *mut f64, len))
        }
    }

    pub fn as_mut_slice_f64(&mut self) -> Option<&mut [f64]> {
        self.try_as_mut_slice_f64().ok()
    }

    pub fn to_device_buffer(
        &self,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        let handle = unsafe {
            ffi::hala_array_to_device_buffer(self.as_ptr(), device_kind.to_raw(), device_id)
        };
        unsafe { HalaDeviceBuffer::from_raw_handle(handle) }.map_err(|err| {
            err.with_context("operation", "hala_array_to_device_buffer")
                .with_context("device_kind", device_kind.as_str())
                .with_context("device_id", device_id.to_string())
        })
    }

    pub fn to_device_buffer_f64(
        &self,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        self.to_device_buffer(device_kind, device_id)
    }

    #[inline]
    pub fn get_f64(&self, index: i64) -> f64 {
        unsafe { ffi::hala_array_get_f64(self.as_ptr(), index) }
    }

    #[inline]
    pub fn set_f64(&mut self, index: i64, value: f64) {
        unsafe { ffi::hala_array_set_f64(self.as_mut_ptr(), index, value) }
    }

    pub fn reshape(&self, new_shape: &[i64]) -> HalaResult<Self> {
        let ptr = unsafe {
            ffi::hala_array_reshape(
                self.ptr.as_ptr(),
                new_shape.len() as i32,
                new_shape.as_ptr(),
            )
        };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn transpose(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_array_transpose(self.ptr.as_ptr(), std::ptr::null()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn add(&self, other: &HalaArray) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_add(self.as_ptr(), other.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn sub(&self, other: &HalaArray) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_sub(self.as_ptr(), other.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn mul(&self, other: &HalaArray) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_mul(self.as_ptr(), other.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn div(&self, other: &HalaArray) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_div(self.as_ptr(), other.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn neg(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_neg(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn abs(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_abs(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn sqrt(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_sqrt(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn exp(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_exp(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn log(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_log(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn sin(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_sin(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn cos(&self) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_cos(self.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn sum(&self, axis: i32) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_sum(self.as_ptr(), axis, false) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn mean(&self, axis: i32) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_mean(self.as_ptr(), axis, false) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn min(&self, axis: i32) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_min_reduce(self.as_ptr(), axis, false) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn max(&self, axis: i32) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_max_reduce(self.as_ptr(), axis, false) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn matmul(&self, other: &HalaArray) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_matmul(self.as_ptr(), other.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }

    pub fn dot(&self, other: &HalaArray) -> HalaResult<Self> {
        let ptr = unsafe { ffi::hala_dot(self.as_ptr(), other.as_ptr()) };
        unsafe { Self::from_raw(ptr) }
    }
}

impl Clone for HalaArray {
    fn clone(&self) -> Self {
        unsafe {
            ffi::hala_array_incref(self.ptr.as_ptr());
        }
        Self { ptr: self.ptr }
    }
}

impl Drop for HalaArray {
    fn drop(&mut self) {
        unsafe {
            ffi::hala_array_decref(self.ptr.as_ptr());
        }
    }
}

impl std::fmt::Debug for HalaArray {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        let shape = self
            .try_shape()
            .map(|shape| shape.extents().to_vec())
            .unwrap_or_default();
        f.debug_struct("HalaArray")
            .field("shape", &shape)
            .field("dtype", &self.dtype())
            .field("size", &self.size())
            .finish()
    }
}

impl std::fmt::Display for HalaArray {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(
            f,
            "HalaArray(shape={:?}, dtype={})",
            self.shape(),
            self.dtype()
        )
    }
}

impl std::ops::Add for &HalaArray {
    type Output = HalaResult<HalaArray>;

    fn add(self, rhs: Self) -> Self::Output {
        self.add(rhs)
    }
}

impl std::ops::Sub for &HalaArray {
    type Output = HalaResult<HalaArray>;

    fn sub(self, rhs: Self) -> Self::Output {
        HalaArray::sub(self, rhs)
    }
}

impl std::ops::Mul for &HalaArray {
    type Output = HalaResult<HalaArray>;

    fn mul(self, rhs: Self) -> Self::Output {
        HalaArray::mul(self, rhs)
    }
}

impl std::ops::Neg for &HalaArray {
    type Output = HalaResult<HalaArray>;

    fn neg(self) -> Self::Output {
        HalaArray::neg(self)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use hala_runtime::ErrorCode;
    use std::ptr::{self, NonNull};

    fn raw_array(
        shape: &[i64],
        strides: &[i64],
        size: i64,
        dtype: ffi::hala_dtype_t,
        flags: u32,
    ) -> ffi::hala_array_t {
        let mut raw = ffi::hala_array_t {
            data: std::ptr::null_mut(),
            shape: [0; ffi::HALA_MAX_NDIM],
            strides: [0; ffi::HALA_MAX_NDIM],
            ndim: shape.len() as i32,
            size,
            dtype,
            refcount: 1,
            flags,
            base: std::ptr::null_mut(),
        };
        raw.shape[..shape.len()].copy_from_slice(shape);
        raw.strides[..strides.len()].copy_from_slice(strides);
        raw
    }

    #[test]
    fn shape_length_validation_rejects_mismatch() {
        let error = validate_shape_buffer_len(&[2, 2], 3).unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
    }

    #[test]
    fn layout_bridge_converts_byte_strides_to_element_strides() {
        let raw = raw_array(
            &[2, 3],
            &[24, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_CONTIGUOUS | ffi::HALA_FLAG_WRITEABLE,
        );
        let layout = layout_from_raw(&raw, DType::F64).unwrap();
        assert_eq!(layout.shape().extents(), &[2, 3]);
        assert_eq!(layout.strides(), &[3, 1]);
        assert!(layout.is_contiguous_row_major());
    }

    #[test]
    fn layout_bridge_rejects_stride_bytes_that_do_not_match_dtype() {
        let raw = raw_array(
            &[2, 3],
            &[12, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_CONTIGUOUS | ffi::HALA_FLAG_WRITEABLE,
        );
        let error = layout_from_raw(&raw, DType::F64).unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
    }

    #[test]
    fn slice_export_rejects_non_contiguous_layouts() {
        let mut data = [0.0_f64; 6];
        let mut raw = raw_array(
            &[2, 3],
            &[32, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_WRITEABLE,
        );
        raw.data = data.as_mut_ptr() as *mut libc::c_void;
        let error = validate_f64_slice_export(&raw, false).unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
    }

    #[test]
    fn mutable_slice_export_requires_writeable_flag() {
        let mut data = [0.0_f64; 6];
        let mut raw = raw_array(
            &[2, 3],
            &[24, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_CONTIGUOUS,
        );
        raw.data = data.as_mut_ptr() as *mut libc::c_void;
        let error = validate_f64_slice_export(&raw, true).unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
    }

    #[test]
    fn base_pointer_does_not_override_non_contiguous_rejection() {
        let mut data = [0.0_f64; 6];
        let mut base = raw_array(
            &[2, 3],
            &[24, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_CONTIGUOUS | ffi::HALA_FLAG_WRITEABLE,
        );
        let mut raw = raw_array(
            &[2, 3],
            &[32, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_WRITEABLE,
        );
        raw.data = data.as_mut_ptr() as *mut libc::c_void;
        raw.base = &mut base;
        let error = validate_f64_slice_export(&raw, false).unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
    }

    #[test]
    fn base_pointer_rejects_view_even_when_layout_is_contiguous() {
        let mut data = [0.0_f64; 6];
        let mut base = raw_array(
            &[2, 3],
            &[24, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_CONTIGUOUS | ffi::HALA_FLAG_WRITEABLE,
        );
        let mut raw = raw_array(
            &[2, 3],
            &[24, 8],
            6,
            ffi::HALA_F64,
            ffi::HALA_FLAG_CONTIGUOUS | ffi::HALA_FLAG_WRITEABLE,
        );
        raw.data = data.as_mut_ptr() as *mut libc::c_void;
        raw.base = &mut base;
        let error = validate_f64_slice_export(&raw, false).unwrap_err();
        assert_eq!(error.code(), ErrorCode::InvalidArgument);
        assert_eq!(
            error.context().get("base").map(String::as_str),
            Some("non-null")
        );
    }

    #[test]
    fn raw_handle_wrapper_accepts_owned_array_handles() {
        let raw = ffi::hala_handle_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            type_tag: ffi::HALA_HANDLE_ARRAY as u16,
            ownership: ffi::HALA_OWN_SHARED,
            flags: 0,
            generation: 7,
            reserved: 0,
            ptr: NonNull::<ffi::hala_array_t>::dangling().as_ptr() as *mut libc::c_void,
            ref_count: NonNull::<i32>::dangling().as_ptr(),
        };

        let array = unsafe { HalaArray::from_raw_handle(raw) }.unwrap();
        assert_eq!(array.as_ptr() as usize, raw.ptr as usize);
    }

    #[test]
    fn raw_handle_wrapper_rejects_borrowed_array_handles() {
        let raw = ffi::hala_handle_t {
            magic: ffi::HALA_HANDLE_MAGIC,
            type_tag: ffi::HALA_HANDLE_ARRAY as u16,
            ownership: ffi::HALA_OWN_BORROWED,
            flags: 0,
            generation: 3,
            reserved: 0,
            ptr: NonNull::<ffi::hala_array_t>::dangling().as_ptr() as *mut libc::c_void,
            ref_count: ptr::null_mut(),
        };

        let error = unsafe { HalaArray::from_raw_handle(raw) }.unwrap_err();
        assert!(error.message().contains("borrowed"));
    }
}
