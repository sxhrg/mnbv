#![cfg(feature = "native-tests")]

use std::sync::{Mutex, Once, OnceLock};

use hala_common::ffi;
use hala_csrc_ffi::{
    device, DType, DeviceBufferCreatePolicy, DeviceKind, DeviceMemType, DeviceRouteKind,
    HalaArray,
};

fn with_native_runtime<T>(run: impl FnOnce() -> T) -> T {
    static INIT: Once = Once::new();
    static LOCK: OnceLock<Mutex<()>> = OnceLock::new();

    let lock = LOCK.get_or_init(|| Mutex::new(()));
    let _guard = lock.lock().expect("device bridge tests should serialize runtime access");
    INIT.call_once(|| unsafe {
        ffi::hala_init();
    });
    run()
}

#[test]
fn device_module_roundtrip_preserves_cpu_buffer_contract() {
    with_native_runtime(|| {
        let payload = [1_u16, 3, 5, 7, 9, 11];
        let buffer = device::from_slice(&payload, DeviceKind::Cpu, -1).unwrap();
        let snapshot = device::snapshot(&buffer).unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cpu);
        assert_eq!(snapshot.memory_class, DeviceMemType::Host);
        assert_eq!(snapshot.size, std::mem::size_of_val(&payload));
        assert_eq!(snapshot.route_kind, DeviceRouteKind::HostNative);
        assert_eq!(snapshot.backend_name, "cpu-host");
        assert!(snapshot.is_host_accessible());
        assert!(!snapshot.uses_cpu_fallback());
        assert_eq!(buffer.download_vec::<u16>().unwrap(), payload);
    });
}

#[test]
fn device_module_keeps_non_cpu_fallback_visible_to_high_level_rust_callers() {
    with_native_runtime(|| {
        let payload = [8_u8, 6, 7, 5, 3, 0, 9];
        let buffer = device::from_bytes(&payload, DeviceKind::Cuda, 1).unwrap();
        let snapshot = device::snapshot(&buffer).unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cuda);
        assert_eq!(snapshot.memory_class, DeviceMemType::Staging);
        assert_eq!(snapshot.route_kind, DeviceRouteKind::StagingFallback);
        assert_eq!(snapshot.backend_name, "host-staging-fallback");
        assert!(snapshot.uses_cpu_fallback());
        assert!(snapshot.is_host_accessible());
        assert_eq!(buffer.read_all_bytes().unwrap(), payload);
    });
}

#[test]
fn device_module_supports_explicit_copy_and_clone_paths() {
    with_native_runtime(|| {
        let payload = [2_u8, 4, 6, 8, 10, 12];
        let source = device::from_bytes(&payload, DeviceKind::Cpu, -1).unwrap();
        let cloned = source.try_clone().unwrap();
        let mut target = device::cpu(payload.len()).unwrap();

        let source_snapshot = device::snapshot(&source).unwrap();
        let clone_snapshot = device::snapshot(&cloned).unwrap();
        assert_eq!(source_snapshot.buffer_id, clone_snapshot.buffer_id);
        assert_eq!(source_snapshot.lease_id, clone_snapshot.lease_id);
        assert!(clone_snapshot.ref_count >= 2);

        target.copy_all_from(&source).unwrap();
        assert_eq!(target.read_all_bytes().unwrap(), payload);
    });
}

#[test]
fn device_module_supports_explicit_array_bridge_for_f64_payloads() {
    with_native_runtime(|| {
        let array = HalaArray::from_slice_f64(&[2, 3], &[1.0, 2.0, 3.0, 4.0, 5.0, 6.0]).unwrap();
        let buffer = device::from_array_f64(&array, DeviceKind::Cuda, 2).unwrap();
        let restored = device::to_array_f64(&buffer, &[2, 3]).unwrap();
        let snapshot = device::snapshot(&buffer).unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cuda);
        assert_eq!(snapshot.memory_class, DeviceMemType::Staging);
        assert!(snapshot.uses_cpu_fallback());
        assert_eq!(restored.try_as_slice_f64().unwrap(), &[1.0, 2.0, 3.0, 4.0, 5.0, 6.0]);
    });
}

#[test]
fn device_module_supports_typed_array_bridge_beyond_f64() {
    with_native_runtime(|| {
        let array = HalaArray::from_slice_f32(&[2, 2], &[1.5_f32, 2.5, 3.5, 4.5]).unwrap();
        let buffer = device::from_array(&array, DeviceKind::Cpu, -1).unwrap();
        let restored = device::to_array(&buffer, &[2, 2], DType::F32).unwrap();

        assert_eq!(restored.try_dtype().unwrap(), DType::F32);
        let restored_values = restored
            .try_as_slice_f64()
            .err()
            .expect("f32 arrays should not expose the f64-only slice fast path");
        assert!(restored_values.message().contains("HALA_F64"));

        let raw = unsafe { restored.as_ptr().as_ref() }.expect("restored array pointer should stay live");
        let data = unsafe { std::slice::from_raw_parts(raw.data as *const f32, raw.size as usize) };
        assert_eq!(data, &[1.5_f32, 2.5, 3.5, 4.5]);
    });
}

#[test]
fn device_module_supports_in_place_array_upload_and_download_reuse() {
    with_native_runtime(|| {
        let source = HalaArray::from_slice_f64(&[2, 2], &[10.0, 20.0, 30.0, 40.0]).unwrap();
        let mut buffer = device::cpu(source.try_size().unwrap() * std::mem::size_of::<f64>()).unwrap();
        let mut target = HalaArray::zeros(&[2, 2], DType::F64).unwrap();

        device::upload_array(&mut buffer, &source).unwrap();
        device::download_into_array(&buffer, &mut target).unwrap();
        assert_eq!(target.try_as_slice_f64().unwrap(), &[10.0, 20.0, 30.0, 40.0]);
    });
}

#[test]
fn device_module_exposes_explicit_policy_surface_for_strict_and_staging_routes() {
    with_native_runtime(|| {
        let strict_err = device::require_backend(24, DeviceKind::Cuda, 9).unwrap_err();
        assert!(!strict_err.message().is_empty());

        let staging = device::allocate_with_policy(
            24,
            DeviceKind::Cuda,
            9,
            DeviceBufferCreatePolicy::ForceStaging,
        )
        .unwrap();
        let snapshot = device::snapshot(&staging).unwrap();
        assert_eq!(snapshot.route_kind, DeviceRouteKind::StagingFallback);
        assert_eq!(snapshot.backend_name, "host-staging-fallback");
        assert!(snapshot.uses_cpu_fallback());
    });
}
