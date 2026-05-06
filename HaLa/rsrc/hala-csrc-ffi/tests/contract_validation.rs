use hala_runtime::ErrorCode;

#[test]
fn image_checked_entry_points_reject_shape_mismatch() {
    let error =
        hala_csrc_ffi::image::try_gaussian_blur(&[1.0, 2.0, 3.0], 2, 2, 1.0).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);

    let error = hala_csrc_ffi::image::try_rgb_to_gray(&[1.0; 11], 2, 2).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);
}

#[test]
fn stats_checked_entry_points_reject_short_or_misaligned_inputs() {
    let error = hala_csrc_ffi::stats::try_linear_regression(&[], &[]).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);

    let error = hala_csrc_ffi::stats::try_linear_regression(&[1.0, 2.0], &[1.0]).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);
}

#[test]
fn ml_checked_entry_points_validate_matrix_contracts() {
    let error = hala_csrc_ffi::ml::try_kmeans(&[1.0, 2.0, 3.0], 2, 2, 1, 10).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);

    let error = hala_csrc_ffi::ml::try_pca(&[1.0, 2.0, 3.0, 4.0], 2, 2, 3).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);
}

#[test]
fn signal_checked_entry_points_require_non_empty_data_and_positive_spacing() {
    let error = hala_csrc_ffi::signal::try_hilbert(&[]).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);

    let error = hala_csrc_ffi::signal::try_peak_detect(&[1.0, 2.0, 3.0], 0.5, 0).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);
}

#[test]
fn dl_checked_entry_points_validate_gemm_shapes() {
    let error = hala_csrc_ffi::dl::try_gemm(&[1.0, 2.0, 3.0], &[1.0, 2.0], 2, 2, 2).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);
}

#[test]
fn geometry_checked_entry_points_validate_coordinate_pairs() {
    let error = hala_csrc_ffi::geometry::try_convex_hull(&[0.0, 1.0], &[0.0]).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);

    let error =
        hala_csrc_ffi::geometry::try_point_in_polygon(0.0, 0.0, &[0.0, 1.0], &[0.0, 1.0]).unwrap_err();
    assert_eq!(error.code(), ErrorCode::InvalidArgument);
}
