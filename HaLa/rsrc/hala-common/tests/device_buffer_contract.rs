#![cfg(feature = "native-tests")]

use std::mem;
use std::sync::{Mutex, Once, OnceLock};

use hala_common::{ffi, DeviceKind, DeviceMemType, DeviceRouteKind, HalaDeviceBuffer};

fn with_native_runtime<T>(run: impl FnOnce() -> T) -> T {
    static INIT: Once = Once::new();
    static LOCK: OnceLock<Mutex<()>> = OnceLock::new();

    let lock = LOCK.get_or_init(|| Mutex::new(()));
    let _guard = lock
        .lock()
        .expect("device-buffer tests should serialize runtime access");
    INIT.call_once(|| unsafe {
        ffi::hala_init();
    });
    run()
}

#[test]
fn cpu_device_buffer_roundtrip_preserves_payload_and_descriptor() {
    with_native_runtime(|| {
        let payload = [1_u32, 2, 3, 5, 8, 13];
        let buffer = HalaDeviceBuffer::from_slice(&payload, DeviceKind::Cpu, -1).unwrap();
        let snapshot = buffer.descriptor().unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cpu);
        assert_eq!(snapshot.memory_class, DeviceMemType::Host);
        assert_eq!(snapshot.size, mem::size_of_val(&payload));
        assert_eq!(snapshot.route_kind, DeviceRouteKind::HostNative);
        assert_eq!(snapshot.backend_name, "cpu-host");
        assert!(snapshot.is_host_accessible());
        assert!(!snapshot.uses_cpu_fallback());
        assert!(snapshot.is_host_native());
        assert_eq!(buffer.download_vec::<u32>().unwrap(), payload);
    });
}

#[test]
fn non_cpu_requests_keep_staging_fallback_visible_in_rust_surface() {
    with_native_runtime(|| {
        let payload = [11_u8, 22, 33, 44, 55, 66];
        let buffer = HalaDeviceBuffer::from_bytes(&payload, DeviceKind::Cuda, 0).unwrap();
        let snapshot = buffer.descriptor().unwrap();

        assert_eq!(snapshot.device_kind, DeviceKind::Cuda);
        assert_eq!(snapshot.memory_class, DeviceMemType::Staging);
        assert_eq!(snapshot.route_kind, DeviceRouteKind::StagingFallback);
        assert_eq!(snapshot.backend_name, "host-staging-fallback");
        assert!(snapshot.has_flag(hala_common::ffi::HALA_BFLAG_STAGING));
        assert!(snapshot.uses_cpu_fallback());
        assert!(snapshot.is_staging_fallback());
        assert_eq!(buffer.read_all_bytes().unwrap(), payload);
    });
}

#[test]
fn strict_backend_policy_rejects_unregistered_cuda_route() {
    with_native_runtime(|| {
        let error = HalaDeviceBuffer::require_backend(32, DeviceKind::Cuda, 0).unwrap_err();
        assert!(
            error.message().contains("magic")
                || error.message().contains("null")
                || !error.message().is_empty()
        );
    });
}

#[test]
fn force_staging_policy_keeps_explicit_fallback_metadata_visible() {
    with_native_runtime(|| {
        let payload = [1_u8, 2, 3, 4, 5, 6, 7, 8];
        let buffer = HalaDeviceBuffer::force_staging(payload.len(), DeviceKind::Cuda, 3).unwrap();
        let snapshot = buffer.descriptor().unwrap();

        assert_eq!(snapshot.route_kind, DeviceRouteKind::StagingFallback);
        assert_eq!(snapshot.backend_name, "host-staging-fallback");
        assert_eq!(snapshot.memory_class, DeviceMemType::Staging);
        assert!(snapshot.uses_cpu_fallback());
        assert!(snapshot.is_staging_fallback());
        assert_eq!(buffer.read_all_bytes().unwrap(), vec![0_u8; payload.len()]);
    });
}

#[test]
fn clone_and_copy_paths_reuse_shared_handle_and_copy_payload() {
    with_native_runtime(|| {
        let payload = [3_u8, 1, 4, 1, 5, 9];
        let source = HalaDeviceBuffer::from_bytes(&payload, DeviceKind::Cpu, -1).unwrap();
        let clone = source.try_clone().unwrap();
        let mut target = HalaDeviceBuffer::cpu(payload.len()).unwrap();

        let source_snapshot = source.descriptor().unwrap();
        let clone_snapshot = clone.descriptor().unwrap();
        assert_eq!(source_snapshot.buffer_id, clone_snapshot.buffer_id);
        assert_eq!(source_snapshot.lease_id, clone_snapshot.lease_id);
        assert!(clone_snapshot.ref_count >= 2);

        target.copy_all_from(&source).unwrap();
        assert_eq!(target.read_all_bytes().unwrap(), payload);
    });
}

#[test]
fn borrowed_and_shared_handles_can_be_upgraded_back_into_owned_rust_wrappers() {
    with_native_runtime(|| {
        let payload = [2_u8, 7, 1, 8, 2, 8];
        let source = HalaDeviceBuffer::from_bytes(&payload, DeviceKind::Cpu, -1).unwrap();
        let source_snapshot = source.descriptor().unwrap();

        let mut borrowed = source.borrowed_handle().unwrap();
        let adopted_from_borrowed = HalaDeviceBuffer::take_from_handle(&mut borrowed).unwrap();
        assert!(unsafe { ffi::hala_handle_is_null(&borrowed) });

        let borrowed_snapshot = adopted_from_borrowed.descriptor().unwrap();
        assert_eq!(borrowed_snapshot.buffer_id, source_snapshot.buffer_id);
        assert_eq!(adopted_from_borrowed.read_all_bytes().unwrap(), payload);
        assert!(borrowed_snapshot.ref_count >= 2);

        drop(adopted_from_borrowed);

        let mut shared = source.shared_handle().unwrap();
        let adopted_from_shared = HalaDeviceBuffer::take_from_handle(&mut shared).unwrap();
        assert!(unsafe { ffi::hala_handle_is_null(&shared) });

        let shared_snapshot = adopted_from_shared.descriptor().unwrap();
        assert_eq!(shared_snapshot.buffer_id, source_snapshot.buffer_id);
        assert_eq!(shared_snapshot.lease_id, source_snapshot.lease_id);
        assert!(shared_snapshot.ref_count >= 2);

        drop(adopted_from_shared);

        let final_snapshot = source.descriptor().unwrap();
        assert_eq!(final_snapshot.buffer_id, source_snapshot.buffer_id);
        assert_eq!(final_snapshot.ref_count, 1);
    });
}
