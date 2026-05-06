#![cfg(feature = "native-tests")]

use std::ffi::CString;

use hala_common::{
    ffi, hala_scheduler_stage_deliverable, hala_scheduler_stage_deliverables, DType, HalaArray,
};

fn native_text(
    operation: &'static str,
    invoke: impl FnOnce(*mut libc::c_char, i32, *mut i32) -> i32,
) -> String {
    let mut buffer = vec![0 as libc::c_char; 16 * 1024];
    let mut written = 0i32;
    let status = invoke(
        buffer.as_mut_ptr(),
        i32::try_from(buffer.len()).expect("buffer length should fit in i32"),
        &mut written,
    );

    assert_eq!(status, ffi::HALA_OK, "{operation} should succeed");
    assert!(
        written >= 0,
        "{operation} should report a non-negative byte count"
    );

    let bytes = buffer
        .iter()
        .position(|value| *value == 0)
        .unwrap_or(buffer.len());
    let bytes = &buffer[..bytes];
    let bytes = bytes
        .iter()
        .map(|value| u8::try_from(*value).expect("native text should stay in utf-8 range"))
        .collect::<Vec<_>>();

    String::from_utf8(bytes).expect("native text should be valid utf-8")
}

#[test]
fn borrowed_and_shared_array_handles_can_be_upgraded_into_rust_raii_wrappers() {
    let array = HalaArray::ones(&[2, 2], DType::F64).unwrap();
    let payload = array.as_slice_f64().unwrap().to_vec();

    let mut borrowed = array.borrowed_handle().unwrap();
    let adopted_from_borrowed = HalaArray::take_from_handle(&mut borrowed).unwrap();
    assert!(unsafe { adopted_from_borrowed.as_ptr().as_ref() }.is_some());
    assert_eq!(
        adopted_from_borrowed.as_slice_f64().unwrap(),
        payload.as_slice()
    );
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 2);
    drop(adopted_from_borrowed);
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 1);

    let mut shared = array.shared_handle().unwrap();
    let adopted_from_shared = HalaArray::take_from_handle(&mut shared).unwrap();
    assert_eq!(
        adopted_from_shared.as_slice_f64().unwrap(),
        payload.as_slice()
    );
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 2);
    drop(adopted_from_shared);
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 1);
}

#[test]
fn array_handle_from_handle_adds_a_shared_claim_without_consuming_the_source_handle() {
    let array = HalaArray::from_slice_f64(&[3], &[1.0, 2.0, 3.0]).unwrap();
    let shared = array.shared_handle().unwrap();
    let adopted = HalaArray::from_handle(&shared).unwrap();

    assert_eq!(adopted.as_slice_f64().unwrap(), &[1.0, 2.0, 3.0]);
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 3);
    drop(adopted);
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 2);

    let mut shared = shared;
    unsafe { hala_common::ffi::hala_handle_release(&mut shared) };
    assert_eq!(unsafe { (*array.as_ptr()).refcount }, 1);
}

#[test]
fn native_stage_deliverable_surface_matches_frozen_operator_inventory() {
    let expected = hala_scheduler_stage_deliverable("scheduler_operator_promotion_inventory")
        .expect("operator promotion inventory deliverable");
    let deliverable_id =
        CString::new(expected.deliverable_id.clone()).expect("deliverable id without interior NUL");

    assert_eq!(
        unsafe { ffi::hala_sched_stage_deliverable_count() },
        hala_scheduler_stage_deliverables().len()
    );

    let deliverable = unsafe { ffi::hala_sched_stage_deliverable_find(deliverable_id.as_ptr()) };
    assert!(
        !deliverable.is_null(),
        "native stage deliverable lookup should find the operator inventory"
    );

    let text = native_text(
        "hala_sched_stage_deliverable_format",
        |buffer, buffer_size, written| unsafe {
            ffi::hala_sched_stage_deliverable_format(deliverable, buffer, buffer_size, written)
        },
    );

    assert!(text.contains("deliverable_id=scheduler_operator_promotion_inventory"));
    assert!(text.contains("category=document"));
    assert!(text.contains("asset_path=assets/operator_promotion_list.json"));
    assert!(text.contains("audience[0]=runtime_and_performance_architect"));
    assert!(text.contains("audience[1]=parallel_algorithm_engineer"));
}

#[test]
fn native_foundation_packet_text_keeps_stage_deliverable_audiences() {
    let expected_count = hala_scheduler_stage_deliverables().len();
    let packet = unsafe { ffi::hala_sched_foundation_packet_get() };

    assert!(!packet.is_null(), "native foundation packet should exist");

    let text = native_text(
        "hala_sched_foundation_packet_format",
        |buffer, buffer_size, written| unsafe {
            ffi::hala_sched_foundation_packet_format(packet, buffer, buffer_size, written)
        },
    );

    assert!(text.contains(&format!("stage_deliverable_count={expected_count}")));
    assert!(text
        .contains("stage_deliverable[10].deliverable_id=scheduler_operator_promotion_inventory"));
    assert!(text.contains("stage_deliverable[10].audience[0]=runtime_and_performance_architect"));
    assert!(text.contains("stage_deliverable[10].audience[1]=parallel_algorithm_engineer"));
}
