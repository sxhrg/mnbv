//! hala-csrc-ffi — Rust FFI bindings to all HaLa C algorithm libraries
//!
//! This crate provides safe Rust wrappers around the C implementations.
//! The C code is compiled via build.rs using the `cc` crate.

mod validation;

use libc::{c_double, c_int, c_uint, c_void};
use std::os::raw::c_char;

#[cfg(feature = "native-tests")]
pub use hala_common::{
    DeviceBufferCreatePolicy,
    device_buffer_snapshot_from_handle,
    DeviceBuffer,
    DeviceBufferSnapshot,
    DeviceKind,
    DeviceMemType,
    DeviceRouteKind,
    DType,
    HalaArray,
    HalaDeviceBuffer,
};

#[cfg(feature = "native-tests")]
pub mod device {
    use hala_common::{
        DeviceBufferCreatePolicy, DeviceBufferSnapshot, DeviceKind, DType, HalaArray,
        HalaDeviceBuffer, HalaResult,
    };

    pub fn allocate(size: usize, device_kind: DeviceKind, device_id: i32) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::allocate(size, device_kind, device_id)
    }

    pub fn allocate_with_policy(
        size: usize,
        device_kind: DeviceKind,
        device_id: i32,
        policy: DeviceBufferCreatePolicy,
    ) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::allocate_with_policy(size, device_kind, device_id, policy)
    }

    pub fn cpu(size: usize) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::cpu(size)
    }

    pub fn require_backend(
        size: usize,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::require_backend(size, device_kind, device_id)
    }

    pub fn force_staging(
        size: usize,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::force_staging(size, device_kind, device_id)
    }

    pub fn from_bytes(bytes: &[u8], device_kind: DeviceKind, device_id: i32) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::from_bytes(bytes, device_kind, device_id)
    }

    pub fn from_slice<T: Copy>(
        values: &[T],
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::from_slice(values, device_kind, device_id)
    }

    pub fn from_array_f64(
        array: &HalaArray,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::from_array(array, device_kind, device_id)
    }

    pub fn from_array(
        array: &HalaArray,
        device_kind: DeviceKind,
        device_id: i32,
    ) -> HalaResult<HalaDeviceBuffer> {
        HalaDeviceBuffer::from_array(array, device_kind, device_id)
    }

    pub fn upload_array(dst: &mut HalaDeviceBuffer, array: &HalaArray) -> HalaResult<()> {
        dst.upload_array(array)
    }

    pub fn snapshot(buffer: &HalaDeviceBuffer) -> HalaResult<DeviceBufferSnapshot> {
        buffer.descriptor()
    }

    pub fn read_all_bytes(buffer: &HalaDeviceBuffer) -> HalaResult<Vec<u8>> {
        buffer.read_all_bytes()
    }

    pub fn download_vec<T: Copy + Default>(buffer: &HalaDeviceBuffer) -> HalaResult<Vec<T>> {
        buffer.download_vec::<T>()
    }

    pub fn copy_all(dst: &mut HalaDeviceBuffer, src: &HalaDeviceBuffer) -> HalaResult<()> {
        dst.copy_all_from(src)
    }

    pub fn try_clone(buffer: &HalaDeviceBuffer) -> HalaResult<HalaDeviceBuffer> {
        buffer.try_clone()
    }

    pub fn to_array_f64(buffer: &HalaDeviceBuffer, shape: &[i64]) -> HalaResult<HalaArray> {
        buffer.download_array(shape, DType::F64)
    }

    pub fn to_array(buffer: &HalaDeviceBuffer, shape: &[i64], dtype: DType) -> HalaResult<HalaArray> {
        buffer.download_array(shape, dtype)
    }

    pub fn download_into_array(buffer: &HalaDeviceBuffer, array: &mut HalaArray) -> HalaResult<()> {
        buffer.download_into_array(array)
    }
}

// ════════════════════════════════════════════════════════════════
//  Raw FFI declarations (extern "C")
// ════════════════════════════════════════════════════════════════

#[allow(non_camel_case_types)]
type ObjFunc = extern "C" fn(*const c_double, c_int, *mut c_void) -> c_double;
#[allow(non_camel_case_types)]
type GradFunc = extern "C" fn(*const c_double, *mut c_double, c_int, *mut c_void);

#[repr(C)]
pub struct HalaKeypoint {
    pub x: c_int,
    pub y: c_int,
    pub response: f32,
    pub scale: f32,
    pub orientation: f32,
}

extern "C" {
    // ── Image Filters ──
    pub fn hala_image_filter_gaussian(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, sigma: c_double);
    pub fn hala_image_filter_median(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, ksize: c_int);
    pub fn hala_image_filter_bilateral(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, sigma_s: c_double, sigma_r: c_double);
    pub fn hala_image_filter_sobel(src: *const c_double, gx: *mut c_double, gy: *mut c_double, mag: *mut c_double, w: c_int, h: c_int);
    pub fn hala_image_filter_canny(src: *const c_double, dst: *mut u8, w: c_int, h: c_int, low: c_double, high: c_double);
    pub fn hala_image_filter_histogram_eq(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int);
    pub fn hala_image_filter_clahe(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, tile_w: c_int, tile_h: c_int, clip_limit: c_double);
    pub fn hala_image_filter_tv_denoise(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, lambda: c_double, iters: c_int);
    pub fn hala_image_filter_nlmeans(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, patch: c_int, search: c_int, sigma: c_double);
    pub fn hala_image_filter_guided(src: *const c_double, guide: *const c_double, dst: *mut c_double, w: c_int, h: c_int, r: c_int, eps: c_double);
    pub fn hala_image_filter_unsharp(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, sigma: c_double, amount: c_double);

    // ── Image Segmentation ──
    pub fn hala_image_seg_otsu(img: *const c_double, w: c_int, h: c_int) -> c_double;
    pub fn hala_image_seg_adaptive_threshold(img: *const c_double, out: *mut u8, w: c_int, h: c_int, block: c_int, c: c_double);
    pub fn hala_image_seg_watershed(img: *const c_double, labels: *mut c_int, w: c_int, h: c_int);
    pub fn hala_image_seg_kmeans(img: *const c_double, labels: *mut c_int, w: c_int, h: c_int, k: c_int, max_iter: c_int);
    pub fn hala_image_seg_slic(img: *const c_double, labels: *mut c_int, w: c_int, h: c_int, n_segments: c_int, compactness: c_double);
    pub fn hala_image_seg_connected_components(binary: *const u8, labels: *mut c_int, w: c_int, h: c_int, connectivity: c_int);
    pub fn hala_image_seg_chan_vese(img: *const c_double, phi: *mut c_double, w: c_int, h: c_int, iters: c_int, mu: c_double, lambda1: c_double, lambda2: c_double);

    // ── Image Transforms ──
    pub fn hala_image_transform_resize_bilinear(src: *const c_double, dst: *mut c_double, sw: c_int, sh: c_int, dw: c_int, dh: c_int);
    pub fn hala_image_transform_resize_bicubic(src: *const c_double, dst: *mut c_double, sw: c_int, sh: c_int, dw: c_int, dh: c_int);
    pub fn hala_image_transform_rotate(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int, angle: c_double);
    pub fn hala_image_transform_affine(src: *const c_double, dst: *mut c_double, sw: c_int, sh: c_int, dw: c_int, dh: c_int, m: *const c_double);
    pub fn hala_image_transform_distance(binary: *const u8, dist: *mut c_double, w: c_int, h: c_int);
    pub fn hala_image_transform_integral(src: *const c_double, dst: *mut c_double, w: c_int, h: c_int);
    pub fn hala_image_transform_rgb2gray(rgb: *const c_double, gray: *mut c_double, w: c_int, h: c_int);
    pub fn hala_image_transform_rgb2hsv(rgb: *const c_double, hsv: *mut c_double, w: c_int, h: c_int);
    pub fn hala_image_transform_rgb2lab(rgb: *const c_double, lab: *mut c_double, w: c_int, h: c_int);

    // ── Image Morphology ──
    pub fn hala_image_morph_erode(src: *const u8, dst: *mut u8, w: c_int, h: c_int, se: *const u8, sw: c_int, sh: c_int);
    pub fn hala_image_morph_dilate(src: *const u8, dst: *mut u8, w: c_int, h: c_int, se: *const u8, sw: c_int, sh: c_int);
    pub fn hala_image_morph_open(src: *const u8, dst: *mut u8, w: c_int, h: c_int, se: *const u8, sw: c_int, sh: c_int);
    pub fn hala_image_morph_close(src: *const u8, dst: *mut u8, w: c_int, h: c_int, se: *const u8, sw: c_int, sh: c_int);
    pub fn hala_image_morph_skeleton(src: *const u8, dst: *mut u8, w: c_int, h: c_int);
    pub fn hala_image_morph_fill_holes(src: *const u8, dst: *mut u8, w: c_int, h: c_int);

    // ── Image Features ──
    pub fn hala_image_feature_harris(img: *const c_double, w: c_int, h: c_int, out: *mut HalaKeypoint, max_pts: c_int, k: c_double, thresh: c_double) -> c_int;
    pub fn hala_image_feature_fast(img: *const c_double, w: c_int, h: c_int, out: *mut HalaKeypoint, max_pts: c_int, thresh: c_double) -> c_int;
    pub fn hala_image_feature_hog(img: *const c_double, w: c_int, h: c_int, desc: *mut c_double, cell_size: c_int, n_bins: c_int);
    pub fn hala_image_feature_lbp(img: *const c_double, w: c_int, h: c_int, out: *mut u8);
    pub fn hala_image_feature_hu_moments(img: *const c_double, w: c_int, h: c_int, hu: *mut c_double);

    // ── Numeric Advanced ──
    pub fn hala_numeric_cubic_spline(x: *const c_double, y: *const c_double, n: c_int, xi: *const c_double, yi: *mut c_double, ni: c_int);
    pub fn hala_numeric_lagrange_interp(x: *const c_double, y: *const c_double, n: c_int, xi: *const c_double, yi: *mut c_double, ni: c_int);
    pub fn hala_numeric_eigenvalues_qr(a: *const c_double, eigenvalues: *mut c_double, n: c_int, max_iter: c_int);
    pub fn hala_numeric_svd(a: *const c_double, u: *mut c_double, s: *mut c_double, vt: *mut c_double, m: c_int, n: c_int);

    // ── Optimization Advanced ──
    pub fn hala_optim_nelder_mead(f: ObjFunc, x: *mut c_double, n: c_int, data: *mut c_void, tol: c_double, max_iter: c_int) -> c_int;
    pub fn hala_optim_bfgs(f: ObjFunc, g: GradFunc, x: *mut c_double, n: c_int, data: *mut c_void, tol: c_double, max_iter: c_int) -> c_int;
    pub fn hala_optim_lbfgs(f: ObjFunc, g: GradFunc, x: *mut c_double, n: c_int, data: *mut c_void, m: c_int, tol: c_double, max_iter: c_int) -> c_int;
    pub fn hala_optim_simulated_annealing(f: ObjFunc, x: *mut c_double, n: c_int, data: *mut c_void, t0: c_double, alpha: c_double, max_iter: c_int) -> c_int;
    pub fn hala_optim_differential_evolution(f: ObjFunc, x: *mut c_double, n: c_int, data: *mut c_void, lo: *const c_double, hi: *const c_double, pop_size: c_int, max_gen: c_int) -> c_int;

    // ── Statistics Advanced ──
    pub fn hala_stats_normal_pdf(x: c_double, mu: c_double, sigma: c_double) -> c_double;
    pub fn hala_stats_normal_cdf(x: c_double, mu: c_double, sigma: c_double) -> c_double;
    pub fn hala_stats_normal_quantile(p: c_double, mu: c_double, sigma: c_double) -> c_double;
    pub fn hala_stats_linear_regression(x: *const c_double, y: *const c_double, n: c_int, slope: *mut c_double, intercept: *mut c_double, r_squared: *mut c_double);
    pub fn hala_stats_multiple_regression(x: *const c_double, y: *const c_double, beta: *mut c_double, n: c_int, p: c_int);
    pub fn hala_stats_ttest_1sample(x: *const c_double, n: c_int, mu0: c_double) -> c_double;
    pub fn hala_stats_ttest_2sample(x: *const c_double, nx: c_int, y: *const c_double, ny: c_int) -> c_double;
    pub fn hala_stats_kde(x: *const c_double, n: c_int, xi: *const c_double, density: *mut c_double, ni: c_int, bandwidth: c_double);

    // ── Signal Advanced ──
    pub fn hala_signal_lms(x: *const c_double, d: *const c_double, w: *mut c_double, y: *mut c_double, n: c_int, order: c_int, mu: c_double);
    pub fn hala_signal_rls(x: *const c_double, d: *const c_double, w: *mut c_double, y: *mut c_double, n: c_int, order: c_int, lambda: c_double);
    pub fn hala_signal_stft(x: *const c_double, n: c_int, out_real: *mut c_double, out_imag: *mut c_double, fft_size: c_int, hop: c_int, win_size: c_int);
    pub fn hala_signal_mfcc(x: *const c_double, n: c_int, mfcc: *mut c_double, n_mfcc: c_int, n_fft: c_int, hop: c_int, sr: c_int);
    pub fn hala_signal_hilbert(x: *const c_double, env: *mut c_double, phase: *mut c_double, n: c_int);
    pub fn hala_signal_peak_detect(x: *const c_double, n: c_int, peaks: *mut c_int, n_peaks: *mut c_int, min_height: c_double, min_distance: c_int);
    pub fn hala_signal_resample(x: *const c_double, n_in: c_int, y: *mut c_double, n_out: c_int);

    // ── Machine Learning ──
    pub fn hala_ml_kmeans(x: *const c_double, labels: *mut c_int, centers: *mut c_double, n: c_int, d: c_int, k: c_int, max_iter: c_int);
    pub fn hala_ml_knn_classify(x_train: *const c_double, y_train: *const c_int, n_train: c_int, x_test: *const c_double, y_pred: *mut c_int, n_test: c_int, d: c_int, k: c_int);
    pub fn hala_ml_linear_regression(x: *const c_double, y: *const c_double, w: *mut c_double, n: c_int, d: c_int);
    pub fn hala_ml_logistic_regression(x: *const c_double, y: *const c_int, w: *mut c_double, n: c_int, d: c_int, lr: c_double, max_iter: c_int);
    pub fn hala_ml_pca(x: *const c_double, components: *mut c_double, explained: *mut c_double, n: c_int, d: c_int, k: c_int);
    pub fn hala_ml_dbscan(x: *const c_double, labels: *mut c_int, n: c_int, d: c_int, eps: c_double, min_pts: c_int);

    // ── Deep Learning ──
    pub fn hala_dl_gemm(a: *const c_double, b: *const c_double, c: *mut c_double, m: c_int, n: c_int, k: c_int);
    pub fn hala_dl_relu(x: *const c_double, y: *mut c_double, n: c_int);
    pub fn hala_dl_sigmoid(x: *const c_double, y: *mut c_double, n: c_int);
    pub fn hala_dl_softmax(x: *const c_double, y: *mut c_double, n: c_int);
    pub fn hala_dl_conv2d(input: *const c_double, kernel: *const c_double, output: *mut c_double, iw: c_int, ih: c_int, ic: c_int, kw: c_int, kh: c_int, oc: c_int, stride: c_int, pad: c_int);
    pub fn hala_dl_batchnorm(x: *const c_double, y: *mut c_double, gamma: *const c_double, beta: *const c_double, n: c_int, c: c_int);
    pub fn hala_dl_adam_step(params: *mut c_double, grads: *const c_double, m: *mut c_double, v: *mut c_double, n: c_int, lr: c_double, beta1: c_double, beta2: c_double, eps: c_double, t: c_int);

    // ── Symbolic ──
    pub fn hala_sym_number(val: c_double) -> *mut c_void;
    pub fn hala_sym_variable(name: *const c_char) -> *mut c_void;
    pub fn hala_sym_add(a: *mut c_void, b: *mut c_void) -> *mut c_void;
    pub fn hala_sym_mul(a: *mut c_void, b: *mut c_void) -> *mut c_void;
    pub fn hala_sym_diff(expr: *mut c_void, var: *const c_char) -> *mut c_void;
    pub fn hala_sym_simplify(expr: *mut c_void) -> *mut c_void;
    pub fn hala_sym_eval(expr: *mut c_void, vars: *const *const c_char, vals: *const c_double, n_vars: c_int) -> c_double;
    pub fn hala_sym_to_string(expr: *mut c_void, buf: *mut c_char, buf_size: c_int) -> c_int;
    pub fn hala_sym_free_all();

    // ── Communications ──
    pub fn hala_comm_bpsk_mod(bits: *const u8, symbols: *mut c_double, n: c_int);
    pub fn hala_comm_bpsk_demod(symbols: *const c_double, bits: *mut u8, n: c_int);
    pub fn hala_comm_crc32(data: *const u8, n: c_int) -> c_uint;
    pub fn hala_comm_awgn(signal: *mut c_double, n: c_int, snr_db: c_double);

    // ── Control ──
    pub fn hala_control_step_response(num: *const c_double, n_num: c_int, den: *const c_double, n_den: c_int, t: *mut c_double, y: *mut c_double, n_pts: c_int, dt: c_double);
    pub fn hala_control_pid(kp: c_double, ki: c_double, kd: c_double, error: *const c_double, output: *mut c_double, n: c_int, dt: c_double);
    pub fn hala_control_bode(num: *const c_double, n_num: c_int, den: *const c_double, n_den: c_int, freq: *const c_double, mag_db: *mut c_double, phase_deg: *mut c_double, n_freq: c_int);

    // ── Robotics ──
    pub fn hala_robot_fk_2link(l1: c_double, l2: c_double, q1: c_double, q2: c_double, x: *mut c_double, y: *mut c_double);
    pub fn hala_robot_ik_2link(l1: c_double, l2: c_double, x: c_double, y: c_double, q1: *mut c_double, q2: *mut c_double);

    // ── Physics ──
    pub fn hala_phys_nbody(pos: *mut c_double, vel: *mut c_double, mass: *const c_double, n: c_int, dt: c_double, steps: c_int, g: c_double);
    pub fn hala_phys_spring_mass(m: c_double, k: c_double, c: c_double, x0: c_double, v0: c_double, t: *mut c_double, x: *mut c_double, n: c_int, dt: c_double);

    // ── Geometry ──
    pub fn hala_geom_convex_hull(
        px: *const c_double,
        py: *const c_double,
        n: c_int,
        hull_indices: *mut c_int,
        hull_size: *mut c_int,
    );
    pub fn hala_geom_point_in_polygon(px: c_double, py: c_double, poly_x: *const c_double, poly_y: *const c_double, n: c_int) -> c_int;
    pub fn hala_geom_line_intersect(x1: c_double, y1: c_double, x2: c_double, y2: c_double, x3: c_double, y3: c_double, x4: c_double, y4: c_double, ix: *mut c_double, iy: *mut c_double) -> c_int;
}

// ════════════════════════════════════════════════════════════════
//  Safe Rust wrappers
// ════════════════════════════════════════════════════════════════

pub mod image {
    use super::*;
    use crate::validation::{checked_c_int, row_major_len, validate_row_major_view};
    use hala_runtime::RuntimeResult;

    pub fn try_gaussian_blur(src: &[f64], w: usize, h: usize, sigma: f64) -> RuntimeResult<Vec<f64>> {
        validate_row_major_view(src, &[h, w], "image.src")?;
        let mut dst = vec![0.0; row_major_len(&[h, w], "image.dst")?];
        unsafe {
            hala_image_filter_gaussian(
                src.as_ptr(),
                dst.as_mut_ptr(),
                checked_c_int(w, "w")?,
                checked_c_int(h, "h")?,
                sigma,
            )
        }
        Ok(dst)
    }

    pub fn gaussian_blur(src: &[f64], w: usize, h: usize, sigma: f64) -> Vec<f64> {
        let mut dst = vec![0.0; w * h];
        unsafe { hala_image_filter_gaussian(src.as_ptr(), dst.as_mut_ptr(), w as c_int, h as c_int, sigma) }
        dst
    }

    pub fn try_canny(src: &[f64], w: usize, h: usize, low: f64, high: f64) -> RuntimeResult<Vec<u8>> {
        validate_row_major_view(src, &[h, w], "image.src")?;
        let mut dst = vec![0u8; row_major_len(&[h, w], "image.dst")?];
        unsafe {
            hala_image_filter_canny(
                src.as_ptr(),
                dst.as_mut_ptr(),
                checked_c_int(w, "w")?,
                checked_c_int(h, "h")?,
                low,
                high,
            )
        }
        Ok(dst)
    }

    pub fn canny(src: &[f64], w: usize, h: usize, low: f64, high: f64) -> Vec<u8> {
        let mut dst = vec![0u8; w * h];
        unsafe { hala_image_filter_canny(src.as_ptr(), dst.as_mut_ptr(), w as c_int, h as c_int, low, high) }
        dst
    }

    pub fn otsu_threshold(img: &[f64], w: usize, h: usize) -> f64 {
        unsafe { hala_image_seg_otsu(img.as_ptr(), w as c_int, h as c_int) }
    }

    pub fn try_histogram_equalize(src: &[f64], w: usize, h: usize) -> RuntimeResult<Vec<f64>> {
        validate_row_major_view(src, &[h, w], "image.src")?;
        let mut dst = vec![0.0; row_major_len(&[h, w], "image.dst")?];
        unsafe {
            hala_image_filter_histogram_eq(
                src.as_ptr(),
                dst.as_mut_ptr(),
                checked_c_int(w, "w")?,
                checked_c_int(h, "h")?,
            )
        }
        Ok(dst)
    }

    pub fn histogram_equalize(src: &[f64], w: usize, h: usize) -> Vec<f64> {
        let mut dst = vec![0.0; w * h];
        unsafe { hala_image_filter_histogram_eq(src.as_ptr(), dst.as_mut_ptr(), w as c_int, h as c_int) }
        dst
    }

    pub fn try_resize_bilinear(src: &[f64], sw: usize, sh: usize, dw: usize, dh: usize) -> RuntimeResult<Vec<f64>> {
        validate_row_major_view(src, &[sh, sw], "image.src")?;
        let mut dst = vec![0.0; row_major_len(&[dh, dw], "image.dst")?];
        unsafe {
            hala_image_transform_resize_bilinear(
                src.as_ptr(),
                dst.as_mut_ptr(),
                checked_c_int(sw, "sw")?,
                checked_c_int(sh, "sh")?,
                checked_c_int(dw, "dw")?,
                checked_c_int(dh, "dh")?,
            )
        }
        Ok(dst)
    }

    pub fn resize_bilinear(src: &[f64], sw: usize, sh: usize, dw: usize, dh: usize) -> Vec<f64> {
        let mut dst = vec![0.0; dw * dh];
        unsafe { hala_image_transform_resize_bilinear(src.as_ptr(), dst.as_mut_ptr(), sw as c_int, sh as c_int, dw as c_int, dh as c_int) }
        dst
    }

    pub fn try_rgb_to_gray(rgb: &[f64], w: usize, h: usize) -> RuntimeResult<Vec<f64>> {
        validate_row_major_view(rgb, &[h, w, 3], "image.rgb")?;
        let mut gray = vec![0.0; row_major_len(&[h, w], "image.gray")?];
        unsafe {
            hala_image_transform_rgb2gray(
                rgb.as_ptr(),
                gray.as_mut_ptr(),
                checked_c_int(w, "w")?,
                checked_c_int(h, "h")?,
            )
        }
        Ok(gray)
    }

    pub fn rgb_to_gray(rgb: &[f64], w: usize, h: usize) -> Vec<f64> {
        let mut gray = vec![0.0; w * h];
        unsafe { hala_image_transform_rgb2gray(rgb.as_ptr(), gray.as_mut_ptr(), w as c_int, h as c_int) }
        gray
    }
}

pub mod stats {
    use super::*;
    use crate::validation::{checked_c_int, ensure_equal_lengths, ensure_non_empty};
    use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

    pub fn normal_pdf(x: f64, mu: f64, sigma: f64) -> f64 {
        unsafe { hala_stats_normal_pdf(x, mu, sigma) }
    }

    pub fn normal_cdf(x: f64, mu: f64, sigma: f64) -> f64 {
        unsafe { hala_stats_normal_cdf(x, mu, sigma) }
    }

    pub fn try_linear_regression(x: &[f64], y: &[f64]) -> RuntimeResult<(f64, f64, f64)> {
        ensure_non_empty("x", x.len())?;
        ensure_equal_lengths("x_len", x.len(), "y_len", y.len())?;
        if x.len() < 2 {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "linear regression requires at least two samples")
                    .with_context("sample_count", x.len().to_string()),
            );
        }

        let mut slope = 0.0;
        let mut intercept = 0.0;
        let mut r_squared = 0.0;
        unsafe {
            hala_stats_linear_regression(
                x.as_ptr(),
                y.as_ptr(),
                checked_c_int(x.len(), "sample_count")?,
                &mut slope,
                &mut intercept,
                &mut r_squared,
            );
        }
        Ok((slope, intercept, r_squared))
    }

    pub fn linear_regression(x: &[f64], y: &[f64]) -> (f64, f64, f64) {
        let mut slope = 0.0;
        let mut intercept = 0.0;
        let mut r_squared = 0.0;
        unsafe {
            hala_stats_linear_regression(
                x.as_ptr(), y.as_ptr(), x.len() as c_int,
                &mut slope, &mut intercept, &mut r_squared,
            );
        }
        (slope, intercept, r_squared)
    }
}

pub mod ml {
    use super::*;
    use crate::validation::{checked_c_int, ensure_at_least, row_major_len, validate_row_major_view};
    use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

    pub fn try_kmeans(data: &[f64], n: usize, d: usize, k: usize, max_iter: usize) -> RuntimeResult<(Vec<i32>, Vec<f64>)> {
        ensure_at_least("n", n, 1)?;
        ensure_at_least("d", d, 1)?;
        ensure_at_least("k", k, 1)?;
        ensure_at_least("max_iter", max_iter, 1)?;
        validate_row_major_view(data, &[n, d], "ml.data")?;
        if k > n {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "k-means cluster count must not exceed sample count")
                    .with_context("k", k.to_string())
                    .with_context("sample_count", n.to_string()),
            );
        }

        let mut labels = vec![0i32; row_major_len(&[n], "ml.labels")?];
        let mut centers = vec![0.0; row_major_len(&[k, d], "ml.centers")?];
        unsafe {
            hala_ml_kmeans(
                data.as_ptr(),
                labels.as_mut_ptr(),
                centers.as_mut_ptr(),
                checked_c_int(n, "n")?,
                checked_c_int(d, "d")?,
                checked_c_int(k, "k")?,
                checked_c_int(max_iter, "max_iter")?,
            );
        }
        Ok((labels, centers))
    }

    pub fn kmeans(data: &[f64], n: usize, d: usize, k: usize, max_iter: usize) -> (Vec<i32>, Vec<f64>) {
        let mut labels = vec![0i32; n];
        let mut centers = vec![0.0; k * d];
        unsafe {
            hala_ml_kmeans(
                data.as_ptr(), labels.as_mut_ptr(), centers.as_mut_ptr(),
                n as c_int, d as c_int, k as c_int, max_iter as c_int,
            );
        }
        (labels, centers)
    }

    pub fn try_pca(data: &[f64], n: usize, d: usize, k: usize) -> RuntimeResult<(Vec<f64>, Vec<f64>)> {
        ensure_at_least("n", n, 1)?;
        ensure_at_least("d", d, 1)?;
        ensure_at_least("k", k, 1)?;
        validate_row_major_view(data, &[n, d], "ml.data")?;
        if k > d {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "pca component count must not exceed feature count")
                    .with_context("k", k.to_string())
                    .with_context("feature_count", d.to_string()),
            );
        }

        let mut components = vec![0.0; row_major_len(&[k, d], "ml.components")?];
        let mut explained = vec![0.0; row_major_len(&[k], "ml.explained")?];
        unsafe {
            hala_ml_pca(
                data.as_ptr(),
                components.as_mut_ptr(),
                explained.as_mut_ptr(),
                checked_c_int(n, "n")?,
                checked_c_int(d, "d")?,
                checked_c_int(k, "k")?,
            );
        }
        Ok((components, explained))
    }

    pub fn pca(data: &[f64], n: usize, d: usize, k: usize) -> (Vec<f64>, Vec<f64>) {
        let mut components = vec![0.0; k * d];
        let mut explained = vec![0.0; k];
        unsafe {
            hala_ml_pca(
                data.as_ptr(), components.as_mut_ptr(), explained.as_mut_ptr(),
                n as c_int, d as c_int, k as c_int,
            );
        }
        (components, explained)
    }
}

pub mod signal {
    use super::*;
    use crate::validation::{
        checked_c_int, checked_output_count, ensure_non_empty, row_major_len,
        validate_row_major_view,
    };
    use hala_runtime::{ErrorCode, RuntimeError, RuntimeResult};

    pub fn try_hilbert(x: &[f64]) -> RuntimeResult<(Vec<f64>, Vec<f64>)> {
        ensure_non_empty("x", x.len())?;
        validate_row_major_view(x, &[x.len()], "signal.x")?;
        let n = checked_c_int(x.len(), "n")?;
        let mut env = vec![0.0; row_major_len(&[x.len()], "signal.env")?];
        let mut phase = vec![0.0; row_major_len(&[x.len()], "signal.phase")?];
        unsafe { hala_signal_hilbert(x.as_ptr(), env.as_mut_ptr(), phase.as_mut_ptr(), n) }
        Ok((env, phase))
    }

    pub fn hilbert(x: &[f64]) -> (Vec<f64>, Vec<f64>) {
        let n = x.len();
        let mut env = vec![0.0; n];
        let mut phase = vec![0.0; n];
        unsafe { hala_signal_hilbert(x.as_ptr(), env.as_mut_ptr(), phase.as_mut_ptr(), n as c_int) }
        (env, phase)
    }

    pub fn try_peak_detect(x: &[f64], min_height: f64, min_distance: usize) -> RuntimeResult<Vec<usize>> {
        ensure_non_empty("x", x.len())?;
        validate_row_major_view(x, &[x.len()], "signal.x")?;
        if min_distance == 0 {
            return Err(
                RuntimeError::new(ErrorCode::InvalidArgument, "minimum peak distance must be greater than zero")
                    .with_context("min_distance", min_distance.to_string()),
            );
        }

        let n = checked_c_int(x.len(), "n")?;
        let mut peaks = vec![0i32; row_major_len(&[x.len()], "signal.peaks")?];
        let mut n_peaks: c_int = 0;
        unsafe {
            hala_signal_peak_detect(
                x.as_ptr(),
                n,
                peaks.as_mut_ptr(),
                &mut n_peaks,
                min_height,
                checked_c_int(min_distance, "min_distance")?,
            );
        }
        let count = checked_output_count(n_peaks, peaks.len(), "n_peaks")?;
        Ok(peaks[..count].iter().map(|&p| p as usize).collect())
    }

    pub fn peak_detect(x: &[f64], min_height: f64, min_distance: usize) -> Vec<usize> {
        let n = x.len();
        let mut peaks = vec![0i32; n];
        let mut n_peaks: c_int = 0;
        unsafe {
            hala_signal_peak_detect(
                x.as_ptr(), n as c_int, peaks.as_mut_ptr(), &mut n_peaks,
                min_height, min_distance as c_int,
            );
        }
        peaks[..n_peaks as usize].iter().map(|&p| p as usize).collect()
    }
}

pub mod dl {
    use super::*;
    use crate::validation::{checked_c_int, ensure_at_least, row_major_len, validate_row_major_view};
    use hala_runtime::RuntimeResult;

    pub fn try_gemm(a: &[f64], b: &[f64], m: usize, n: usize, k: usize) -> RuntimeResult<Vec<f64>> {
        ensure_at_least("m", m, 1)?;
        ensure_at_least("n", n, 1)?;
        ensure_at_least("k", k, 1)?;
        validate_row_major_view(a, &[m, k], "dl.a")?;
        validate_row_major_view(b, &[k, n], "dl.b")?;

        let mut c = vec![0.0; row_major_len(&[m, n], "dl.c")?];
        unsafe {
            hala_dl_gemm(
                a.as_ptr(),
                b.as_ptr(),
                c.as_mut_ptr(),
                checked_c_int(m, "m")?,
                checked_c_int(n, "n")?,
                checked_c_int(k, "k")?,
            )
        }
        Ok(c)
    }

    pub fn gemm(a: &[f64], b: &[f64], m: usize, n: usize, k: usize) -> Vec<f64> {
        let mut c = vec![0.0; m * n];
        unsafe { hala_dl_gemm(a.as_ptr(), b.as_ptr(), c.as_mut_ptr(), m as c_int, n as c_int, k as c_int) }
        c
    }

    pub fn relu(x: &[f64]) -> Vec<f64> {
        let mut y = vec![0.0; x.len()];
        unsafe { hala_dl_relu(x.as_ptr(), y.as_mut_ptr(), x.len() as c_int) }
        y
    }

    pub fn softmax(x: &[f64]) -> Vec<f64> {
        let mut y = vec![0.0; x.len()];
        unsafe { hala_dl_softmax(x.as_ptr(), y.as_mut_ptr(), x.len() as c_int) }
        y
    }
}

pub mod geometry {
    use super::*;
    use crate::validation::{
        checked_c_int, checked_output_count, ensure_at_least, ensure_equal_lengths,
        ensure_non_empty, row_major_len,
    };
    use hala_runtime::RuntimeResult;

    pub fn try_convex_hull(px: &[f64], py: &[f64]) -> RuntimeResult<Vec<usize>> {
        ensure_non_empty("px", px.len())?;
        ensure_equal_lengths("px_len", px.len(), "py_len", py.len())?;
        let n = checked_c_int(px.len(), "n")?;
        let mut indices = vec![0i32; row_major_len(&[px.len()], "geometry.indices")?];
        let mut count = 0;
        unsafe {
            hala_geom_convex_hull(
                px.as_ptr(),
                py.as_ptr(),
                n,
                indices.as_mut_ptr(),
                &mut count,
            )
        };
        let count = checked_output_count(count, indices.len(), "hull_count")?;
        Ok(indices[..count].iter().map(|&i| i as usize).collect())
    }

    pub fn convex_hull(px: &[f64], py: &[f64]) -> Vec<usize> {
        let n = px.len();
        let mut indices = vec![0i32; n];
        let mut count = 0;
        unsafe {
            hala_geom_convex_hull(
                px.as_ptr(),
                py.as_ptr(),
                n as c_int,
                indices.as_mut_ptr(),
                &mut count,
            )
        };
        indices[..count as usize].iter().map(|&i| i as usize).collect()
    }

    pub fn try_point_in_polygon(px: f64, py: f64, poly_x: &[f64], poly_y: &[f64]) -> RuntimeResult<bool> {
        ensure_at_least("polygon_vertex_count", poly_x.len(), 3)?;
        ensure_equal_lengths("poly_x_len", poly_x.len(), "poly_y_len", poly_y.len())?;
        Ok(unsafe {
            hala_geom_point_in_polygon(
                px,
                py,
                poly_x.as_ptr(),
                poly_y.as_ptr(),
                checked_c_int(poly_x.len(), "polygon_vertex_count")?,
            ) != 0
        })
    }

    pub fn point_in_polygon(px: f64, py: f64, poly_x: &[f64], poly_y: &[f64]) -> bool {
        let n = poly_x.len();
        unsafe { hala_geom_point_in_polygon(px, py, poly_x.as_ptr(), poly_y.as_ptr(), n as c_int) != 0 }
    }
}
